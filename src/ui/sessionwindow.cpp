/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sessionwindow.cpp
 *  \brief   Life of a session: connection, bar, status, errors and reconnection.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "sessionwindow.h"

#include "disconnectedpage.h"
#include "displayform.h"
#include "edgescroller.h"
#include "filesaccountdialog.h"
#include "hostsettings.h"
#include "model/machine.h"
#include "remotefiles.h"
#include "remoteviewfactory.h"
#include "serverwatch.h"
#include "sessionbar.h"
#include "sharedfolderdialog.h"
#include "wrappedtext.h"

#include <KLocalizedString>
#include <KMessageDialog>
#include <KMessageWidget>
#include <KStandardGuiItem>
#include <KUser>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QFileDialog>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScopedValueRollback>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtMath>

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>

using namespace std::chrono_literals;


namespace
{
/*! Time under which the user could miss that an attempt failed. */
constexpr std::chrono::milliseconds RecentAttempt = 500ms;
/*! Length of a session that was not cut by the problem of the previous one. */
constexpr std::chrono::milliseconds StableSession = 1min;

/*! Largest number of lines of a message of the gateway.
 *
 *      A message above the remote desktop must leave it most of the window.
 */
constexpr qsizetype MaximumMessageLines = 10;
/*! Largest number of characters of a message of the gateway. */
constexpr qsizetype MaximumMessageLength = 1000;

/*! Smallest room given to a remote desktop.
 *
 *      Even with a tiny desktop, the window has messages to show. Its bar can need more width.
 */
constexpr QSize SmallestArea(320, 200);

/*! Time without a change after which the messages above a remote desktop have their final size.
 *
 *      They can be animated.
 */
constexpr std::chrono::milliseconds MessageDelay = 100ms;


/**
 *  \brief Tells whether the windows are shown with Wayland.
 *
 *      A window then knows neither its place nor the size of its title bar, and cannot move.
 *
 * @return  whether this is Wayland, otherwise it is X11 or a test
 */
bool isWayland()
{
    return QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
}


/**
 *  \brief Tells whether the server ended the session without saying why.
 *
 *      VNC does not say that the user logged out: the server only closes the connection.
 *
 * @param error  why the session is over
 * @return       whether it can be a logout
 */
bool isClosedWithoutReason(const ConnectionError &error)
{
    return error.stage == ConnectionError::Stage::SessionEnded && error.message.isEmpty();
}


/**
 *  \brief Gives the reason to keep in the history.
 *
 *      The history must not keep the account: the message can contain it, except when the
 *      server ends the session.
 *
 * @param error  why the session is over
 * @return       a short text for the user
 */
QString shortReason(const ConnectionError &error)
{
    return error.stage == ConnectionError::Stage::SessionEnded && !error.message.isEmpty() ? error.message : error.title;
}


/**
 *  \brief Tells the view how much room it has, so it can scale or change the remote resolution.
 */
class SessionArea : public QScrollArea
{
public:
    /*! Same constructors as the base class. */
    using QScrollArea::QScrollArea;


protected:
    /**
     *  \brief Gives the new size to the view.
     *
     * @param event  event with the new size
     */
    void resizeEvent(QResizeEvent *event) override
    {
        QScrollArea::resizeEvent(event);
        if (auto *view = qobject_cast<RemoteView *>(widget())) {
            view->scaleResize(width() - 2 * frameWidth(), height() - 2 * frameWidth());
        }
    }
};
}


SessionWindow::SessionWindow(RemoteViewFactory *factory, const QUrl &url, const KConfigGroup &settings, QWidget *parent)
    : QMainWindow(parent)
    , m_factory(factory)
    , m_settings(settings)
    , m_url(url)
    , m_keptPasswords(std::make_shared<RemoteConnection::KeptPasswords>())
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(url.toDisplayString(QUrl::StripTrailingSlash));
    resize(1024, 768);
    m_fitTimer.setSingleShot(true);
    m_fitTimer.setInterval(MessageDelay);
    connect(&m_fitTimer, &QTimer::timeout, this, &SessionWindow::fitToDesktop);
    createStatusBar();
    createView();
}


void SessionWindow::createView()
{
    m_area = new SessionArea(this);
    m_view = m_factory->createView(m_factory->createConnection(m_url, m_settings), this);
    if (HostSettings::autoReconnect(m_settings)) {
        m_view->connection()->setKeptPasswords(m_keptPasswords);
    } else {
        m_keptPasswords->clear();
    }
    m_urlReplaced = false;
    m_protocolLabel->setText(m_url.scheme().toUpper());
    m_serverLabel->setText(Machine::serverOf(m_url).authority());

    m_area->setFrameStyle(QFrame::NoFrame);
    m_area->setAlignment(Qt::AlignCenter);

    const auto createMessage = [this](const char *name, KMessageWidget::MessageType type) {
        auto *message = new KMessageWidget(this);
        message->setObjectName(QLatin1String(name));
        message->setMessageType(type);
        message->setPosition(KMessageWidget::Header);
        message->setWordWrap(true);
        keepAllLines(message);
        message->hide();
        message->installEventFilter(this);
        return message;
    };
    m_securityWarning = createMessage("securityWarning", KMessageWidget::Warning);
    addHidingChoices();
    m_gatewayMessage = createMessage("gatewayMessage", KMessageWidget::Information);

    auto *content = new QWidget(this);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    // Otherwise the layout centers them, as if their text had fewer lines, and they cover the area
    layout->addWidget(m_securityWarning, 0, Qt::AlignTop);
    layout->addWidget(m_gatewayMessage, 0, Qt::AlignTop);
    layout->addWidget(m_area, 1);
    setCentralWidget(content);

    const HostSettings *hostSettings = m_view->connection()->hostSettings();
    m_view->showLocalCursor(hostSettings->showLocalCursor() ? RemoteView::CursorOn : RemoteView::CursorOff);
    m_view->connection()->setViewOnly(hostSettings->viewOnly());
    m_area->setWidget(m_view);
    m_edgeScroller = new EdgeScroller(m_area);
    createBar();

    connect(m_view->connection(), &RemoteConnection::statusChanged, this, &SessionWindow::updateStatus);
    connect(m_view->connection(), &RemoteConnection::connectionError, this, &SessionWindow::handleError);
    connect(m_view->connection(), &RemoteConnection::disconnected, this, &SessionWindow::handleDisconnected);
    connect(m_view->connection(), &RemoteConnection::framebufferResized, this, &SessionWindow::showResolution);
    connect(m_view->connection(), &RemoteConnection::framebufferResized, this, &SessionWindow::fitToDesktop);
    connect(m_view->connection(), &RemoteConnection::gatewayMessage, this, &SessionWindow::showGatewayMessage);
    connect(m_view->connection(), &RemoteConnection::certificateChanged, this, &SessionWindow::certificateChanged);
    connect(m_view, &RemoteView::keyboardCapturedChanged, m_keyboardLabel, &QWidget::setVisible);
    connect(m_view->connection(), &RemoteConnection::typingStarted, this, [this] {
        statusBar()->showMessage(i18nc("@info:status", "Typing the text of the clipboard…"));
    });
    connect(m_view->connection(), &RemoteConnection::typingFinished, this, &SessionWindow::showTypingResult);
    connect(m_view, &RemoteView::keyboardReleaseRequested, this, [this] {
        setFocus(Qt::OtherFocusReason);
    });
}


void SessionWindow::createBar()
{
    // Deleted with the area, like the bar
    const auto createAction = [this](const char *name, const char *icon, const QString &text, const QString &toolTip) {
        auto *action = new QAction(QIcon::fromTheme(QLatin1String(icon)), text, m_area);
        action->setObjectName(QLatin1String(name));
        action->setToolTip(toolTip);
        return action;
    };

    QAction *manager =
        createAction("showManager", "view-list-details", i18nc("@action:button", "Show Servers"), i18nc("@info:tooltip", "Open the main window of Remora"));
    connect(manager, &QAction::triggered, this, &SessionWindow::managerRequested);

    m_fullScreenAction = createAction("fullScreen", "view-fullscreen", QString(), QString());
    // The first one is the main Enter key, the other one is on the numeric keypad
    m_fullScreenAction->setShortcuts({Qt::CTRL | Qt::ALT | Qt::Key_Return, Qt::CTRL | Qt::ALT | Qt::Key_Enter});
    connect(m_fullScreenAction, &QAction::triggered, this, &SessionWindow::toggleFullScreen);
    addAction(m_fullScreenAction); // The bar can be folded
    m_view->setLocalAction(m_fullScreenAction);

    QAction *zoom = createAction("zoom", "zoom", QString(), QString());
    m_zoomMenu = new ZoomMenu(m_view, m_area, m_zoomChoice);
    zoom->setMenu(m_zoomMenu);
    const auto showZoom = [zoom](int percent) {
        zoom->setText(i18nc("@action:button %1 is a number", "Zoom: %1 %", percent));
        // The button only has its icon in a narrow window
        zoom->setToolTip(i18nc("@info:tooltip %1 is a number", "Enlarge or reduce the image of the remote desktop, now at %1 %", percent));
    };
    showZoom(m_zoomMenu->percent());
    connect(m_zoomMenu, &ZoomMenu::percentChanged, zoom, showZoom);

    QAction *keys = createAction("sendKeys",
                                 "input-keyboard",
                                 i18nc("@action:button", "Send Keys"),
                                 i18nc("@info:tooltip", "Send special keys or the text of the clipboard to the remote desktop"));
    keys->setMenu(createKeysMenu());

    QAction *screenshot = createAction("screenshot",
                                       "camera-photo",
                                       i18nc("@action:button", "Save Screenshot…"),
                                       i18nc("@info:tooltip", "Save an image of the remote desktop to a file"));
    connect(screenshot, &QAction::triggered, this, &SessionWindow::saveScreenshot);

    QAction *refresh = createAction("refresh",
                                    "view-refresh",
                                    i18nc("@action:button reload the image of the remote desktop", "Refresh"),
                                    i18nc("@info:tooltip", "Ask the server for the whole image again, if a part of it is wrong"));
    refresh->setVisible(m_view->connection()->supportsRefresh());
    connect(refresh, &QAction::triggered, m_view->connection(), &RemoteConnection::refresh);

    QAction *folder = createAction("sharedFolder",
                                   "folder-network",
                                   i18nc("@action:button", "Share Folder…"),
                                   i18nc("@info:tooltip", "Choose the folder of this computer that the remote desktop can use"));
    folder->setVisible(m_view->connection()->supportsFolderSharing());
    connect(folder, &QAction::triggered, this, &SessionWindow::chooseSharedFolder);

    QAction *files = createAction("files",
                                  "folder-remote",
                                  i18nc("@action:button", "Open Files"),
                                  i18nc("@info:tooltip", "Open the files of the server in your file manager, with SSH"));
    files->setVisible(m_url.scheme() == QLatin1String("vnc")); // RDP has the shared folder
    connect(files, &QAction::triggered, this, &SessionWindow::openFiles);

    m_statusBarAction = createAction("showStatusBar",
                                     "kt-show-statusbar",
                                     i18nc("@action:button", "Status Bar"),
                                     i18nc("@info:tooltip", "Show the status bar in all the sessions"));
    m_statusBarAction->setCheckable(true);
    m_statusBarAction->setChecked(m_statusBarShown);
    // Only when the user clicks, not when the main window changes it
    connect(m_statusBarAction, &QAction::triggered, this, [this](bool shown) {
        setStatusBarShown(shown);
        Q_EMIT statusBarToggled(shown);
    });

    m_minimizeAction =
        createAction("minimize", "window-minimize", i18nc("@action:button", "Minimize"), i18nc("@info:tooltip", "Minimize this window"));
    connect(m_minimizeAction, &QAction::triggered, this, &QWidget::showMinimized);

    QAction *end =
        createAction("disconnect", "network-disconnect", i18nc("@action:button", "Disconnect"), i18nc("@info:tooltip", "End the session and close this window"));
    connect(end, &QAction::triggered, this, &SessionWindow::endSession);

    m_connectedActions = {m_fullScreenAction, zoom, screenshot, refresh, folder, files};
    keys->setEnabled(false);
    if (!m_view->connection()->viewOnly()) {
        m_connectedActions.append(keys);
    }
    for (QAction *action : std::as_const(m_connectedActions)) {
        action->setEnabled(false);
    }
    m_bar = new SessionBar(m_area,
                           {manager, m_fullScreenAction, zoom, keys, screenshot, refresh, folder, files, m_statusBarAction, m_minimizeAction, end});
    m_bar->setIconsOnly(m_barIconsOnly);
    updateFullScreen();
}


void SessionWindow::createStatusBar()
{
    const auto createLabel = [this](const char *name) {
        auto *label = new QLabel(this);
        label->setObjectName(QLatin1String(name));
        label->setTextFormat(Qt::PlainText);
        return label;
    };
    m_statusLabel = createLabel("status");
    m_keyboardLabel = createLabel("keyboard");
    m_resolutionLabel = createLabel("resolution");
    m_protocolLabel = createLabel("protocol");
    m_serverLabel = createLabel("server");

    m_keyboardLabel->setText(i18nc("@info:status", "Keyboard captured"));
    const QString captured = i18nc("@info:tooltip", "All the keys go to the remote desktop, even the shortcuts of this computer.");
    const QString hostKey = RemoteView::hostKeyName();
    m_keyboardLabel->setToolTip(hostKey.isEmpty() ? captured
                                                  : i18nc("@info:tooltip %1 is the previous sentence, %2 a key",
                                                          "%1 To use them here, press %2 alone.",
                                                          captured,
                                                          hostKey));
    m_resolutionLabel->setToolTip(i18nc("@info:tooltip", "Resolution of the remote desktop"));

    statusBar()->addWidget(m_statusLabel, 1);
    // Those that come and go are first, so that the others stay in place
    for (QLabel *label : {m_keyboardLabel, m_resolutionLabel, m_protocolLabel, m_serverLabel}) {
        statusBar()->addPermanentWidget(label);
    }
    m_keyboardLabel->hide();
    m_resolutionLabel->hide();
    // By default, a window can become too narrow for the texts of its status bar
    statusBar()->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}


SessionWindow::~SessionWindow()
{
    if (RemoteView *view = std::exchange(m_view, nullptr)) {
        // They emit signals while they are deleted
        view->connection()->disconnect(this);
        view->disconnect(this);
        delete view;
    }
}


void SessionWindow::open()
{
    // Before showing the window, so that the window system finds a good place for it
    const QSizeF desktop = DisplayForm::chosenSize(m_url.scheme(), m_settings, screen());
    const bool isSizeKnown = !desktop.isEmpty() && DisplayForm::fitsDesktop(m_url.scheme(), m_settings);
    if (isSizeKnown) {
        resize(sizeForDesktop(desktop, QSize(0, m_statusBarShown ? statusBar()->sizeHint().height() : 0)));
    }
    show();
    if (isSizeKnown) {
        // The status bar only has its final height now, and the title bar a bit later. Without waiting for the
        // connection, when the user would see the window change.
        settleLayouts();
        resize(sizeForDesktop(desktop, size() - m_area->size()));
        m_fitTimer.start();
    }
    start();
}


void SessionWindow::start()
{
    m_view->setFocus(Qt::OtherFocusReason);
    m_startedAt = QDateTime::currentDateTime();
    updateStatus(m_view->connection()->status());
    m_view->connection()->start();
}


void SessionWindow::endSession()
{
    releaseView(); // Nothing is left to confirm
    close();
}


void SessionWindow::reconnect()
{
    if (m_view) {
        return;
    }
    stopWatching();
    m_error.reset();
    m_wasConnected = false;
    m_retriedAt = QDateTime::currentDateTime();
    createView();
    // The engine needs the final size, which Qt would only give to the new widgets later
    centralWidget()->show();
    layout()->activate();
    centralWidget()->layout()->activate();
    start();
}


void SessionWindow::setAutoReconnect(bool reconnect)
{
    KConfigGroup group = m_settings;
    if (reconnect) {
        HostSettings::setAutoReconnect(group, true);
    } else {
        group.deleteEntry("autoReconnect"); // As the settings of the server do
        m_keptPasswords->clear();
    }
    group.sync();
}


int SessionWindow::reconnectDelay(const ConnectionError &error) const
{
    constexpr std::array Delays{5, 10, 30, 60};
    const int delay = Delays[std::min<std::size_t>(m_attempts, Delays.size() - 1)];
    // A server that restarts needs some time, and the user may want to stop after logging out
    return isClosedWithoutReason(error) ? std::max(delay, 10) : delay;
}


QUrl SessionWindow::firstServer() const
{
    QUrl server = Machine::serverOf(m_url);
    const HostSettings settings(m_settings);
    if (settings.useSshTunnel()) {
        server.setPort(settings.sshTunnelPort());
        return server;
    }
    // The settings of an RDP session, see RdpHostSettings
    const bool direct = !m_settings.readEntry("useGateway", false) && !m_settings.readEntry("useProxy", false);
    return direct || m_url.scheme() != QLatin1String("rdp") ? server : QUrl();
}


void SessionWindow::waitToReconnect(DisconnectedPage *page, int delay)
{
    page->startCountdown(delay);
    const QUrl server = firstServer();
    if (!server.isValid()) {
        return;
    }
    stopWatching();
    m_serverWatch = new ServerWatch(server.host(), static_cast<quint16>(server.port()), page);
    connect(m_serverWatch, &ServerWatch::unreachable, page, &DisconnectedPage::waitForServer);
    connect(m_serverWatch, &ServerWatch::back, this, [this, page] {
        page->stopCountdown();
        m_attempts = 0; // The next problem is another one
        m_automaticAttempt = true;
        reconnect();
    });
    m_serverWatch->start();
}


void SessionWindow::stopWatching()
{
    if (m_serverWatch) {
        m_serverWatch->disconnect();
        m_serverWatch->deleteLater(); // It may be emitting the signal that got us here
        m_serverWatch.clear();
    }
}


void SessionWindow::stopWaiting(DisconnectedPage *page)
{
    stopWatching();
    page->stopCountdown();
}


void SessionWindow::restart()
{
    releaseView();
    if (isFullScreen()) {
        toggleFullScreen(); // As after an error
    }
    m_zoomChoice.reset(); // To use the new settings
    m_fittedSize = {};
    m_warningSetAside = false;
    m_keyboardLabel->hide();
    m_resolutionLabel->hide();
    statusBar()->clearMessage();
    m_recovering = false;
    m_reconnectStopped = false;
    m_attempts = 0;
    reconnect();
}


void SessionWindow::setNextUrl(const QUrl &url, RemoteViewFactory *factory)
{
    if (factory) {
        m_factory = factory;
    }
    m_url = url;
    m_urlReplaced = true;
}


RemoteView *SessionWindow::view() const
{
    return m_view;
}


QPixmap SessionWindow::screenshot() const
{
    return m_view && m_view->connection()->status() == RemoteConnection::Connected ? m_view->takeScreenshot() : QPixmap();
}


QMenu *SessionWindow::createKeysMenu()
{
    auto *menu = new QMenu(m_area);
    menu->setObjectName(QStringLiteral("keysMenu"));
    const auto addKeys = [this](QMenu *parent, const QString &name, const QString &text, QKeyCombination keys) {
        QAction *action = parent->addAction(text, this, [this, keys] {
            sendKeys(keys);
        });
        action->setObjectName(name);
    };
    constexpr Qt::KeyboardModifiers CtrlAlt = Qt::ControlModifier | Qt::AltModifier;
    addKeys(menu, QStringLiteral("ctrlAltDel"), i18nc("@action:inmenu keys to send", "Ctrl+Alt+Del"), QKeyCombination(CtrlAlt, Qt::Key_Delete));
    addKeys(menu, QStringLiteral("meta"), i18nc("@action:inmenu key to send", "Meta (Windows Key)"), QKeyCombination(Qt::Key_Meta));
    addKeys(menu, QStringLiteral("printScreen"), i18nc("@action:inmenu key to send", "Print Screen"), QKeyCombination(Qt::Key_Print));

    // Only VNC can show the real screen of a Linux computer
    if (m_url.scheme() == QLatin1String("vnc")) {
        QMenu *terminals = menu->addMenu(i18nc("@title:menu the text consoles of Linux", "Virtual Terminals"));
        terminals->setObjectName(QStringLiteral("virtualTerminals"));
        for (int number = 1; number <= 12; ++number) {
            addKeys(terminals,
                    QStringLiteral("terminal%1").arg(number),
                    i18nc("@action:inmenu keys to send, %1 is the number of the key", "Ctrl+Alt+F%1", number),
                    QKeyCombination(CtrlAlt, static_cast<Qt::Key>(Qt::Key_F1 + number - 1)));
        }
    }

    menu->addSeparator();
    QAction *type = menu->addAction(i18nc("@action:inmenu", "Type Clipboard Text"), this, &SessionWindow::typeClipboard);
    type->setObjectName(QStringLiteral("typeClipboard"));
    QAction *stop = menu->addAction(i18nc("@action:inmenu", "Stop Typing"), m_view->connection(), &RemoteConnection::stopTyping);
    stop->setObjectName(QStringLiteral("stopTyping"));
    connect(menu, &QMenu::aboutToShow, this, [this, type, stop] {
        const QMimeData *content = QApplication::clipboard()->mimeData();
        const bool typing = m_view && m_view->connection()->isTyping();
        type->setVisible(!typing);
        type->setEnabled(content && content->hasText());
        stop->setVisible(typing);
    });
    return menu;
}


void SessionWindow::sendKeys(QKeyCombination keys)
{
    if (!m_view) {
        return; // The session ended while the menu was open
    }
    m_view->setFocus(Qt::OtherFocusReason); // The next keys are often a password
    m_view->connection()->sendKeyCombination(keys);
}


void SessionWindow::typeClipboard()
{
    if (!m_view) {
        return;
    }
    QString text = QApplication::clipboard()->text();
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    m_view->setFocus(Qt::OtherFocusReason);
    m_view->connection()->typeText(text);
}


void SessionWindow::showTypingResult(int skipped)
{
    statusBar()->clearMessage();
    if (skipped == 0) {
        return;
    }
    // Not in the status bar, which can be hidden
    auto *dialog = new KMessageDialog(KMessageDialog::Information,
                                      i18ncp("@info",
                                             "%1 character of the clipboard could not be typed on the remote desktop.",
                                             "%1 characters of the clipboard could not be typed on the remote desktop.",
                                             skipped),
                                      this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Type Clipboard Text"));
    dialog->setButtons(KStandardGuiItem::ok());
    dialog->open();
}


void SessionWindow::saveScreenshot()
{
    const QPixmap image = screenshot();
    if (image.isNull()) {
        return;
    }
    static const QRegularExpression notInFileNames(QStringLiteral("[/\\\\:]+"));
    const QString title = windowTitle().replace(notInFileNames, QStringLiteral("-"));
    const QString time = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH-mm-ss"));

    auto *dialog = new QFileDialog(this,
                                   i18nc("@title:window", "Save Screenshot"),
                                   QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
                                   i18nc("@item:inlistbox file type", "PNG images (*.png)"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setAcceptMode(QFileDialog::AcceptSave);
    dialog->setDefaultSuffix(QStringLiteral("png"));
    dialog->selectFile(QStringLiteral("%1 %2.png").arg(title, time));
    connect(dialog, &QFileDialog::fileSelected, this, [this, image](const QString &path) {
        if (image.save(path, "PNG")) {
            statusBar()->showMessage(i18nc("@info:status", "Screenshot saved."), 5000);
            return;
        }
        auto *error = new KMessageDialog(KMessageDialog::Error, xi18nc("@info", "The file <filename>%1</filename> cannot be written.", path), this);
        error->setAttribute(Qt::WA_DeleteOnClose);
        error->setButtons(KStandardGuiItem::ok()); // There is none by default
        error->open();
    });
    dialog->open();
}


void SessionWindow::chooseSharedFolder()
{
    if (m_folderDialog) {
        return;
    }
    const QString remembered = m_view->connection()->hostSettings()->configGroup().readEntry("shareMedia", QString());
    auto *dialog = new SharedFolderDialog(m_view->connection()->sharedFolder(), remembered, this);
    m_folderDialog = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        shareFolder(dialog->folder(), dialog->isRemembered());
    });
    dialog->open();
}


void SessionWindow::shareFolder(const QString &folder, bool remember)
{
    if (!m_view) {
        return;
    }
    if (folder != m_view->connection()->sharedFolder()) {
        m_view->connection()->setSharedFolder(folder);
        statusBar()->showMessage(folder.isEmpty() ? i18nc("@info:status", "No folder is shared any more.") : i18nc("@info:status", "Shared folder changed."),
                                 5000);
    }
    KConfigGroup group = m_view->connection()->hostSettings()->configGroup();
    // Unchecking the box of the remembered folder forgets it. Another folder leaves it as it is.
    const bool forget = !remember && folder == group.readEntry("shareMedia", QString());
    if (remember || forget) {
        if (folder.isEmpty() || forget) {
            group.deleteEntry("shareMedia"); // As the settings of the server do
        } else {
            group.writeEntry("shareMedia", folder);
        }
        group.sync();
    }
}


void SessionWindow::openFiles()
{
    if (m_filesDialog) {
        return;
    }
    const QUrl desktop = m_view->connection()->url();
    KConfigGroup settings = m_view->connection()->hostSettings()->configGroup();
    if (!RemoteFiles::needsAccount(settings)) {
        Q_EMIT filesRequested(RemoteFiles::address(desktop, settings));
        return;
    }
    const QString account = desktop.userName().isEmpty() ? KUser().loginName() : desktop.userName();
    auto *dialog = new FilesAccountDialog(desktop.host(), account, this);
    m_filesDialog = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, desktop, settings]() mutable {
        RemoteFiles::saveAccount(settings, dialog->account(), dialog->port());
        Q_EMIT filesRequested(RemoteFiles::address(desktop, settings));
    });
    dialog->open();
}


void SessionWindow::showResolution()
{
    const QSize resolution = m_view->connection()->framebufferSize();
    if (resolution.isEmpty()) {
        return;
    }
    // As strings, to have no thousands separators
    const QString width = QString::number(resolution.width());
    const QString height = QString::number(resolution.height());
    m_resolutionLabel->setText(i18nc("@info:status width and height in pixels", "%1 × %2", width, height));
    m_resolutionLabel->show();
}


void SessionWindow::fitToDesktop()
{
    if (!m_view || !DisplayForm::fitsDesktop(m_url.scheme(), m_settings) || (windowState() & (Qt::WindowFullScreen | Qt::WindowMaximized))) {
        return;
    }
    const bool isConnected = m_view->connection()->status() == RemoteConnection::Connected;
    const QSizeF desktop = isConnected ? m_view->actualSize() : DisplayForm::chosenSize(m_url.scheme(), m_settings, screen());
    if (desktop.isEmpty()) {
        return; // Not known yet
    }
    if (m_fittedSize.isValid() && size() != m_fittedSize) {
        return; // Changed by the user
    }
    if (m_zoomMenu->choice()) {
        return; // The user looks at a detail, or wants an image that follows the window
    }
    const QScopedValueRollback fitting(m_isFitting, true);
    const bool isFirst = !m_fittedSize.isValid();
    const QSize before = size();
    // The height of the messages depends on the width: the first size may not be the right one
    for (int i = 0; i < 3; ++i) {
        settleLayouts();
        const QSize around = size() - m_area->size();
        const QSize room = roomForDesktop(around);
        const QSize image = zoomedSize(desktop);
        if (isWayland() && (image.width() > room.width() || image.height() > room.height())) {
            // Only the window system can place such a large window with its title bar on the screen
            m_fittedSize = QSize(0, 0); // The user chooses the next sizes
            setWindowState(windowState() | Qt::WindowMaximized);
            return;
        }
        const QSize wanted = sizeForDesktop(desktop, around);
        if (wanted == size()) {
            break;
        }
        resize(wanted);
    }
    m_fittedSize = size();
    if (isFirst || size() != before) { // Otherwise, the user may have moved it
        keepOnScreen();
    }
}


void SessionWindow::settleLayouts()
{
    // A message only knows its number of lines once it has its width, which changes the layouts again
    for (int i = 0; i < 4; ++i) {
        const bool isWindowChanged = layout()->activate();
        const bool isContentChanged = centralWidget()->layout()->activate();
        if (!isWindowChanged && !isContentChanged) {
            return;
        }
    }
}


QSize SessionWindow::roomForDesktop(const QSize &around) const
{
    return (screen()->availableGeometry().size() - decorationSize() - around).expandedTo(QSize(1, 1));
}


QSize SessionWindow::zoomedSize(const QSizeF &desktop) const
{
    const QSizeF size = desktop * m_zoomMenu->fixedZoom();
    // Without the errors of the floating-point numbers, which would add a pixel
    return QSize(qCeil(size.width() - 0.001), qCeil(size.height() - 0.001));
}


QSize SessionWindow::sizeForDesktop(const QSizeF &desktop, const QSize &around) const
{
    const QSize room = roomForDesktop(around);
    QSize area = zoomedSize(desktop);
    // A scroll bar for one side takes some room from the other one, which can then need its own
    const bool tooWide = area.width() > room.width();
    const bool tooHigh = area.height() > room.height();
    if (tooWide) {
        area.rheight() += m_area->horizontalScrollBar()->sizeHint().height();
    }
    if (tooHigh) {
        area.rwidth() += m_area->verticalScrollBar()->sizeHint().width();
    }
    return area.expandedTo(SmallestArea).expandedTo(QSize(m_area->minimumWidth(), 0)).boundedTo(room) + around;
}


QSize SessionWindow::decorationSize() const
{
    const int titleBar = style()->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, this);
    if (isWayland()) {
        return QSize(0, std::max(titleBar, 2 * fontMetrics().height())); // Never known: rather too much
    }
    const QSize known = frameGeometry().size() - size();
    return known.isNull() ? QSize(0, titleBar) : known; // Unknown before the window is shown
}


void SessionWindow::keepOnScreen()
{
    if (isWayland()) {
        return;
    }
    const QRect available = screen()->availableGeometry();
    const QRect frame = frameGeometry();
    const QPoint place(std::max(available.left(), std::min(frame.left(), available.right() + 1 - frame.width())),
                       std::max(available.top(), std::min(frame.top(), available.bottom() + 1 - frame.height())));
    if (place != frame.topLeft()) {
        move(place);
    }
}


QString SessionWindow::statusText(RemoteConnection::RemoteStatus status)
{
    switch (status) {
    case RemoteConnection::Connecting:
        return i18nc("@info:status", "Connecting…");
    case RemoteConnection::Authenticating:
        return i18nc("@info:status", "Authenticating…");
    case RemoteConnection::Preparing:
        return i18nc("@info:status", "Preparing the session…");
    case RemoteConnection::Connected:
        return i18nc("@info:status", "Connected");
    case RemoteConnection::Disconnecting:
        return i18nc("@info:status", "Disconnecting…");
    case RemoteConnection::Disconnected:
        return i18nc("@info:status", "Disconnected");
    }
    return {};
}


void SessionWindow::setStatusBarShown(bool shown)
{
    m_statusBarShown = shown;
    statusBar()->setVisible(shown && !isFullScreen());
    if (m_statusBarAction) {
        m_statusBarAction->setChecked(shown);
    }
}


void SessionWindow::setBarIconsOnly(bool iconsOnly)
{
    m_barIconsOnly = iconsOnly;
    if (m_bar) {
        m_bar->setIconsOnly(iconsOnly);
    }
}


void SessionWindow::toggleFullScreen()
{
    setWindowState(windowState() ^ Qt::WindowFullScreen);
}


void SessionWindow::updateFullScreen()
{
    m_isFullScreen = isFullScreen();
    statusBar()->setVisible(m_statusBarShown && !m_isFullScreen);
    if (!m_view) {
        return;
    }

    const QString shortcut = m_fullScreenAction->shortcuts().constLast().toString(QKeySequence::NativeText);
    if (m_isFullScreen) {
        m_fullScreenAction->setText(i18nc("@action:button", "Leave Full Screen"));
        m_fullScreenAction->setIcon(QIcon::fromTheme(QStringLiteral("view-restore")));
        m_fullScreenAction->setToolTip(i18nc("@info:tooltip %1 is a shortcut", "Go back to a window (%1)", shortcut));
    } else {
        m_fullScreenAction->setText(i18nc("@action:button", "Full Screen"));
        m_fullScreenAction->setIcon(QIcon::fromTheme(QStringLiteral("view-fullscreen")));
        m_fullScreenAction->setToolTip(i18nc("@info:tooltip %1 is a shortcut", "Show the remote desktop on the whole screen (%1)", shortcut));
    }
    m_minimizeAction->setVisible(m_isFullScreen); // Otherwise, the title bar has it
    m_statusBarAction->setVisible(!m_isFullScreen);

    // The user has already seen it, and it would push the remote desktop down
    if (m_isFullScreen && !m_securityWarning->isHidden()) {
        m_securityWarning->hide();
        m_warningSetAside = true;
    } else if (!m_isFullScreen && std::exchange(m_warningSetAside, false)) {
        m_securityWarning->show();
    }
    m_bar->setFullScreen(m_isFullScreen);
    m_edgeScroller->setEnabled(m_isFullScreen); // In a window, the mouse crosses the edges to leave it
    m_view->switchFullscreen(m_isFullScreen);
}


void SessionWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    // Also when the window manager does it. Minimizing does not leave the full screen.
    if (event->type() == QEvent::WindowStateChange && m_isFullScreen != isFullScreen()) {
        updateFullScreen();
    }
    // Qt gives the focus back to the last widget that had it, which is this window after the host key
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && m_view) {
        m_view->setFocus(Qt::ActiveWindowFocusReason);
    }
}


void SessionWindow::closeEvent(QCloseEvent *event)
{
    // Never holds back the end of the desktop session
    if (m_view && m_view->connection()->status() == RemoteConnection::Connected && !qApp->isSavingSession() && Questions::isAsked(Questions::Question::CloseSession)) {
        event->ignore();
        confirmClosing();
        return;
    }
    releaseView();
    QMainWindow::closeEvent(event);
}


bool SessionWindow::eventFilter(QObject *watched, QEvent *event)
{
    // Only the messages are watched
    if (!m_isFitting && (event->type() == QEvent::Resize || event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
        m_fitTimer.start();
    }
    return QMainWindow::eventFilter(watched, event);
}


void SessionWindow::confirmClosing()
{
    if (m_closeQuestion) {
        return;
    }
    auto *dialog =
        new KMessageDialog(KMessageDialog::WarningContinueCancel, xi18nc("@info", "Disconnect from <resource>%1</resource>?", windowTitle()), this);
    m_closeQuestion = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Disconnect"));
    dialog->setButtons(KGuiItem(i18nc("@action:button", "Disconnect"), QStringLiteral("network-disconnect")), KGuiItem(), KStandardGuiItem::cancel());
    dialog->setDontAskAgainText(i18nc("@option:check", "Do not ask again"));
    connect(dialog, &QDialog::finished, this, [this, dialog](int result) {
        if (result != KMessageDialog::PrimaryAction) {
            return;
        }
        if (dialog->isDontAskAgainChecked()) {
            Questions::stopAsking(Questions::Question::CloseSession);
            Q_EMIT questionStopped();
        }
        // The dialog, a child of this window, is still emitting this signal
        QMetaObject::invokeMethod(this, &SessionWindow::endSession, Qt::QueuedConnection);
    });
    dialog->open();
}


void SessionWindow::updateStatus(RemoteConnection::RemoteStatus status)
{
    if (!m_view) {
        return;
    }
    if (status == RemoteConnection::Connected) {
        if (!std::exchange(m_wasConnected, true)) {
            m_connectedTime.start();
            Q_EMIT sessionStarted();
        }
        m_reconnectStopped = false;
        m_retriedAt = {};
        // Warnings from the connection phase do not explain a later disconnection
        m_error.reset();
        showSecurity();
        fitToDesktop(); // Once the warning is there
    }
    for (QAction *action : std::as_const(m_connectedActions)) {
        action->setEnabled(status == RemoteConnection::Connected);
    }
    m_statusLabel->setText(statusText(status));
    Q_EMIT statusChanged(status);
}


std::optional<Questions::Warning> SessionWindow::securityWarning() const
{
    // The tunnel encrypts the connection, and has checked the key of the server
    if (!m_view || m_view->connection()->usesSshTunnel()) {
        return std::nullopt;
    }
    switch (m_view->connection()->encryption()) {
    case RemoteConnection::Encryption::Unknown:
    case RemoteConnection::Encryption::Encrypted:
        break;
    case RemoteConnection::Encryption::NotSecure:
        return Questions::Warning::NotSecure;
    case RemoteConnection::Encryption::ServerNotVerified:
        return Questions::Warning::ServerNotVerified;
    }
    return std::nullopt;
}


void SessionWindow::showSecurity()
{
    const auto warning = securityWarning();
    if (!warning || !Questions::isShown(*warning, m_view->connection()->url())) {
        return;
    }
    switch (*warning) {
    case Questions::Warning::NotSecure:
        m_securityWarning->setText(
            i18nc("@info", "This session is not secure. Others on the network could see the remote desktop and what you type, or change them."));
        break;
    case Questions::Warning::ServerNotVerified:
        m_securityWarning->setText(
            i18nc("@info", "This session is encrypted, but nothing proves that this is the right server. Someone could be intercepting the connection."));
        break;
    }
    // The one with only an icon would be smaller
    const auto buttons = warningButtons();
    int height = 0;
    for (const QToolButton *button : buttons) {
        height = std::max(height, button->sizeHint().height());
    }
    for (QToolButton *button : buttons) {
        button->setMinimumSize(height, height);
    }
    m_securityWarning->show();
}


void SessionWindow::showGatewayMessage(const QString &text)
{
    QStringList lines = text.left(MaximumMessageLength).split(QLatin1Char('\n'));
    const bool cut = text.size() > MaximumMessageLength || lines.size() > MaximumMessageLines;
    lines = lines.first(std::min(lines.size(), MaximumMessageLines));
    if (cut) {
        lines.last().append(QChar(0x2026)); // …
    }
    // Says who is speaking: the text could look like a message from Remora
    lines.prepend(i18nc("@info followed by the message", "Message from the gateway:"));
    const QString html = lines.join(QLatin1Char('\n')).toHtmlEscaped().replace(QLatin1Char('\n'), QLatin1String("<br>"));
    m_gatewayMessage->setText(QStringLiteral("<qt>%1</qt>").arg(html));
    m_gatewayMessage->show(); // Also in full screen, as it can announce a restart
}


QList<QToolButton *> SessionWindow::warningButtons() const
{
    // Not kept: the message widget creates them itself, and can replace them
    return m_securityWarning->findChildren<QToolButton *>();
}


void SessionWindow::addHidingChoices()
{
    auto *menu = new QMenu(m_securityWarning);
    menu->setObjectName(QStringLiteral("hideWarningMenu"));
    QAction *forServer = menu->addAction(i18nc("@action:inmenu Do not show this warning again", "For This Server"), this, [this] {
        hideSecurityWarning(Questions::Scope::Server);
    });
    forServer->setObjectName(QStringLiteral("hideForServer"));
    QAction *forProtocol =
        menu->addAction(i18nc("@action:inmenu Do not show this warning again. %1 is VNC or RDP", "For All %1 Servers", m_url.scheme().toUpper()), this, [this] {
            hideSecurityWarning(Questions::Scope::Protocol);
        });
    forProtocol->setObjectName(QStringLiteral("hideForProtocol"));

    auto *hide = new QAction(i18nc("@action:button", "Do Not Show Again…"), m_securityWarning);
    hide->setObjectName(QStringLiteral("hideWarning"));
    connect(hide, &QAction::triggered, menu, [this, hide, menu] {
        const auto buttons = warningButtons();
        for (const QToolButton *button : buttons) {
            if (button->defaultAction() == hide) {
                menu->popup(button->mapToGlobal(button->rect().bottomLeft()));
                return;
            }
        }
    });
    m_securityWarning->addAction(hide);

    // The message widget gives no parent to the layout of its buttons, which then ignores the right-to-left languages
    QLayout *layout = m_securityWarning->layout();
    for (int i = 0; i < layout->count(); ++i) {
        if (QLayout *buttons = layout->itemAt(i)->layout()) {
            buttons->setParent(layout);
        }
    }
}


void SessionWindow::hideSecurityWarning(Questions::Scope scope)
{
    const auto warning = securityWarning();
    if (!warning) {
        return; // The session ended while the menu was open
    }
    Questions::stopShowing(*warning, m_view->connection()->url(), scope);
    m_securityWarning->animatedHide();
    Q_EMIT questionStopped();
}


void SessionWindow::handleError(const ConnectionError &error)
{
    // Only the first fatal error is the cause, the next ones come from the teardown
    if (!m_view || m_view->connection()->canceledByUser() || (m_error && m_error->fatal)) {
        return;
    }
    m_error = error;
    if (error.fatal) {
        // Probably a logout, but it can also be a server that restarts: the user has chosen.
        // A reason worth reading comes with a message.
        const bool loggedOut = m_wasConnected && isClosedWithoutReason(error) && !HostSettings::autoReconnect(m_settings);
        // The view is still emitting this signal: release it later
        QMetaObject::invokeMethod(
            this,
            [this, view = m_view, error, loggedOut] {
                if (!m_view || m_view != view) {
                    return; // Already over, or replaced by reconnect()
                }
                if (loggedOut) {
                    releaseView(error);
                    endSession();
                } else {
                    endWithError(error);
                }
            },
            Qt::QueuedConnection);
    } else {
        m_statusLabel->setText(error.title);
    }
}


void SessionWindow::handleDisconnected()
{
    // The reason may arrive just after this signal
    QMetaObject::invokeMethod(
        this,
        [this, view = m_view] {
            if (!m_view || m_view != view) {
                return; // Already over, or replaced by reconnect()
            }
            if (m_view->connection()->canceledByUser()) {
                endSession();
            } else if (m_error && m_error->fatal) {
                // handleError() already deals with it
            } else if (m_error) {
                endWithError(*m_error);
            } else {
                endWithError(ConnectionError::create(m_wasConnected ? ConnectionError::Stage::SessionEnded : ConnectionError::Stage::Unknown));
            }
        },
        Qt::QueuedConnection);
}


void SessionWindow::endWithError(const ConnectionError &error)
{
    releaseView(error);
    if (!HostSettings::autoReconnect(m_settings)) {
        m_keptPasswords->clear(); // The user can have changed this during the session
    }

    if (m_wasConnected) {
        m_recovering = true;
        if (m_connectedTime.hasExpired(StableSession.count())) {
            m_attempts = 0;
        }
    }
    // Trying again would not help with the other errors, such as a refused password
    m_recovering = m_recovering && error.transient;

    auto *page = new DisconnectedPage(error, m_url.scheme().toUpper() + QLatin1Char(' ') + Machine::serverOf(m_url).authority(), this);
    connect(page, &DisconnectedPage::reconnectRequested, this, &SessionWindow::reconnect);
    connect(page, &DisconnectedPage::waited, this, [this] {
        ++m_attempts;
        m_automaticAttempt = true;
        reconnect();
    });
    connect(page, &DisconnectedPage::stopped, this, [this, page] {
        stopWaiting(page);
        m_reconnectStopped = true;
    });
    connect(page, &DisconnectedPage::closeRequested, this, &QWidget::close);
    connect(page, &DisconnectedPage::detailsToggled, this, [this](bool shown) {
        m_detailsShown = shown;
    });
    connect(page, &DisconnectedPage::detailsCopied, this, [this] {
        statusBar()->showMessage(i18nc("@info:status", "Details copied."), 5000);
    });
    page->setDetailsShown(m_detailsShown);
    if (m_retriedAt.isValid()) {
        const std::chrono::milliseconds elapsed(m_retriedAt.msecsTo(QDateTime::currentDateTime()));
        page->showAttempt(m_retriedAt.time(), elapsed < RecentAttempt);
    }
    if (m_recovering) {
        const int delay = reconnectDelay(error);
        const bool automatic = HostSettings::autoReconnect(m_settings);
        page->offerAutoReconnect(m_url.scheme(), automatic);
        connect(page, &DisconnectedPage::autoReconnectToggled, this, [this, page, delay](bool checked) {
            setAutoReconnect(checked);
            m_reconnectStopped = false; // A new choice
            if (checked) {
                waitToReconnect(page, delay);
            } else {
                stopWaiting(page);
            }
        });
        if (automatic && !m_reconnectStopped) {
            waitToReconnect(page, delay);
        }
    }
    setCentralWidget(page); // Deletes the previous one
    page->setFocus(Qt::OtherFocusReason);
    m_securityWarning = nullptr;
    m_gatewayMessage = nullptr;
    m_area = nullptr;
    m_bar = nullptr;
    m_zoomMenu = nullptr;
    m_fullScreenAction = nullptr;
    m_minimizeAction = nullptr;
    m_statusBarAction = nullptr;
    m_warningSetAside = false;
    m_connectedActions.clear();
    if (isFullScreen()) {
        toggleFullScreen(); // The bar that leaves it is gone
    }
    m_keyboardLabel->hide();
    m_resolutionLabel->hide();
    m_statusLabel->setText(statusText(RemoteConnection::Disconnected));
    Q_EMIT statusChanged(RemoteConnection::Disconnected);
}


void SessionWindow::releaseView(const std::optional<ConnectionError> &error)
{
    RemoteView *view = std::exchange(m_view, nullptr);
    if (!view) {
        return;
    }
    // Quitting emits signals, which must not reach the next session
    view->connection()->disconnect(this);
    view->disconnect(this);
    // Except this one: quitting refuses the new certificate if the user has not answered yet
    connect(view->connection(), &RemoteConnection::certificateChanged, this, &SessionWindow::certificateChanged);
    if (!m_urlReplaced) {
        m_url = view->connection()->url(); // With the account that the user typed, if any
    }
    m_zoomChoice = m_zoomMenu->choice();
    if (m_closeQuestion) {
        m_closeQuestion->reject(); // The session ended before the answer
    }
    if (m_folderDialog) {
        m_folderDialog->reject();
    }
    if (m_filesDialog) {
        m_filesDialog->reject();
    }
    if (!view->connection()->isQuitting()) {
        view->connection()->startQuitting();
    }
    m_area->takeWidget();
    view->deleteLater();

    const bool automatic = std::exchange(m_automaticAttempt, false);
    if (m_wasConnected) {
        Q_EMIT sessionEnded(error ? shortReason(*error) : QString());
    } else if (error && !automatic) {
        Q_EMIT connectionFailed(m_startedAt, shortReason(*error));
    }
}

