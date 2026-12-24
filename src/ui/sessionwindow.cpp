/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionwindow.h"

#include "hostsettings.h"
#include "remoteviewfactory.h"
#include "sessionbar.h"

#include <KLocalizedString>
#include <KMessageDialog>
#include <KMessageWidget>
#include <KStandardGuiItem>

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <utility>

using namespace std::chrono_literals;

namespace
{
/** A new attempt can fail at once, with the same message. It goes away this long to be noticed. */
constexpr std::chrono::milliseconds RetryNotice = 500ms;

/** Tells the view how much room it has, so it can scale or change the remote resolution. */
class SessionArea : public QScrollArea
{
public:
    using QScrollArea::QScrollArea;

protected:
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
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(url.toDisplayString(QUrl::StripTrailingSlash));
    resize(1024, 768);
    createView();
}

void SessionWindow::createView()
{
    m_area = new SessionArea(this);
    m_view = m_factory->createView(this, m_url, m_settings);
    m_urlReplaced = false;

    m_area->setFrameStyle(QFrame::NoFrame);
    m_area->setAlignment(Qt::AlignCenter);

    m_securityWarning = new KMessageWidget(this);
    m_securityWarning->setMessageType(KMessageWidget::Warning);
    m_securityWarning->setPosition(KMessageWidget::Header);
    m_securityWarning->setWordWrap(true);
    m_securityWarning->hide();
    addHidingChoices();

    auto *content = new QWidget(this);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    layout->addWidget(m_securityWarning);
    layout->addWidget(m_area, 1);
    setCentralWidget(content);

    const HostSettings *hostSettings = m_view->hostSettings();
    m_view->showLocalCursor(hostSettings->showLocalCursor() ? RemoteView::CursorOn : RemoteView::CursorOff);
    m_view->setViewOnly(hostSettings->viewOnly());
    m_view->setZoomFactor(hostSettings->zoomFactor() / 100.0);
    // The RDP view has its own setting, which it already follows. This call would overwrite it.
    if (!m_view->scaling()) {
        m_view->enableScaling(hostSettings->windowedScale());
    }
    m_area->setWidget(m_view);
    connect(new SessionBar(m_area), &SessionBar::managerRequested, this, &SessionWindow::managerRequested);

    connect(m_view, &RemoteView::statusChanged, this, &SessionWindow::updateStatus);
    connect(m_view, &RemoteView::connectionError, this, &SessionWindow::handleError);
    connect(m_view, &RemoteView::disconnected, this, &SessionWindow::handleDisconnected);
    connect(m_view, &RemoteView::keyboardReleaseRequested, this, [this] {
        setFocus(Qt::OtherFocusReason);
    });
}

SessionWindow::~SessionWindow()
{
    if (RemoteView *view = std::exchange(m_view, nullptr)) {
        // Views emit signals while they are deleted
        view->disconnect(this);
        delete view;
    }
}

void SessionWindow::open()
{
    show();
    start();
}

void SessionWindow::start()
{
    m_view->setFocus(Qt::OtherFocusReason);
    updateStatus(m_view->status());
    m_view->start();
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

void SessionWindow::setNextUrl(const QUrl &url)
{
    m_url = url;
    m_urlReplaced = true;
}

RemoteView *SessionWindow::view() const
{
    return m_view;
}

QPixmap SessionWindow::screenshot() const
{
    return m_view && m_view->status() == RemoteView::Connected ? m_view->takeScreenshot() : QPixmap();
}

QString SessionWindow::statusText(RemoteView::RemoteStatus status)
{
    switch (status) {
    case RemoteView::Connecting:
        return i18nc("@info:status", "Connecting…");
    case RemoteView::Authenticating:
        return i18nc("@info:status", "Authenticating…");
    case RemoteView::Preparing:
        return i18nc("@info:status", "Preparing the session…");
    case RemoteView::Connected:
        return i18nc("@info:status", "Connected");
    case RemoteView::Disconnecting:
        return i18nc("@info:status", "Disconnecting…");
    case RemoteView::Disconnected:
        return i18nc("@info:status", "Disconnected");
    }
    return {};
}

void SessionWindow::closeEvent(QCloseEvent *event)
{
    // Never holds back the end of the desktop session
    if (m_view && m_view->status() == RemoteView::Connected && !qApp->isSavingSession() && Questions::isAsked(Questions::Question::CloseSession)) {
        event->ignore();
        confirmClosing();
        return;
    }
    releaseView();
    QMainWindow::closeEvent(event);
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
    dialog->setCaption(i18nc("@title:window", "Close Session"));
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

void SessionWindow::updateStatus(RemoteView::RemoteStatus status)
{
    if (!m_view) {
        return;
    }
    if (status == RemoteView::Connected) {
        m_wasConnected = true;
        m_retriedAt = {};
        // Warnings from the connection phase do not explain a later disconnection
        m_error.reset();
        showSecurity();
    }
    statusBar()->showMessage(statusText(status));
    Q_EMIT statusChanged(status);
}

std::optional<Questions::Warning> SessionWindow::securityWarning() const
{
    // The tunnel encrypts the connection, and has checked the key of the server
    if (!m_view || m_view->usesSshTunnel()) {
        return std::nullopt;
    }
    switch (m_view->encryption()) {
    case RemoteView::Encryption::Unknown:
    case RemoteView::Encryption::Encrypted:
        break;
    case RemoteView::Encryption::NotSecure:
        return Questions::Warning::NotSecure;
    case RemoteView::Encryption::ServerNotVerified:
        return Questions::Warning::ServerNotVerified;
    }
    return std::nullopt;
}

void SessionWindow::showSecurity()
{
    const auto warning = securityWarning();
    if (!warning || !Questions::isShown(*warning, m_view->url())) {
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
}

void SessionWindow::hideSecurityWarning(Questions::Scope scope)
{
    const auto warning = securityWarning();
    if (!warning) {
        return; // The session ended while the menu was open
    }
    Questions::stopShowing(*warning, m_view->url(), scope);
    m_securityWarning->animatedHide();
    Q_EMIT questionStopped();
}

void SessionWindow::handleError(const ConnectionError &error)
{
    // Only the first fatal error is the cause, the next ones come from the teardown
    if (!m_view || m_view->canceledByUser() || (m_error && m_error->fatal)) {
        return;
    }
    m_error = error;
    if (error.fatal) {
        // VNC does not say that the user logged out, unlike RDP: the server only closes
        // the connection. A reason worth reading comes with a message.
        const bool loggedOut = m_wasConnected && error.stage == ConnectionError::Stage::SessionEnded && error.message.isEmpty();
        // The view is still emitting this signal: release it later
        QMetaObject::invokeMethod(
            this,
            [this, view = m_view, error, loggedOut] {
                if (!m_view || m_view != view) {
                    return; // Already over, or replaced by reconnect()
                }
                if (loggedOut) {
                    endSession();
                } else {
                    endWithError(error);
                }
            },
            Qt::QueuedConnection);
    } else {
        statusBar()->showMessage(error.title);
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
            if (m_view->canceledByUser()) {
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
    releaseView();

    // One short sentence. The log has the details.
    const QString reason = error.message.isEmpty() ? error.title : error.message;
    auto *content = new QWidget(this);
    // Escaped, as the text can come from the server
    auto *message = new KMessageWidget(QLatin1String("<qt>") + reason.toHtmlEscaped() + QLatin1String("</qt>"), content);
    message->setMessageType(KMessageWidget::Error);
    message->setIcon(QIcon::fromTheme(QStringLiteral("dialog-error")));
    message->setCloseButtonVisible(false);
    message->setWordWrap(true);
    auto *reconnectButton = new QPushButton(QIcon::fromTheme(QStringLiteral("view-refresh")), i18nc("@action:button", "Reconnect"), content);
    reconnectButton->setObjectName(QStringLiteral("reconnect"));
    reconnectButton->setAutoDefault(true); // Enter also presses it
    connect(reconnectButton, &QPushButton::clicked, this, &SessionWindow::reconnect);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(24);
    layout->addStretch();
    layout->addWidget(message);
    layout->addWidget(reconnectButton, 0, Qt::AlignHCenter);
    if (m_retriedAt.isValid()) {
        auto *retried = new QLabel(i18nc("@info %1 is a time", "Last attempt at %1", QLocale().toString(m_retriedAt.time(), QStringLiteral("HH:mm:ss"))), content);
        retried->setObjectName(QStringLiteral("retried"));
        layout->addWidget(retried, 0, Qt::AlignHCenter);

        const std::chrono::milliseconds elapsed(m_retriedAt.msecsTo(QDateTime::currentDateTime()));
        if (elapsed < RetryNotice) {
            QSizePolicy policy = message->sizePolicy();
            policy.setRetainSizeWhenHidden(true); // The button stays in place
            message->setSizePolicy(policy);
            message->hide();
            QTimer::singleShot(RetryNotice, message, &QWidget::show);
        }
    }
    layout->addStretch();
    setCentralWidget(content); // Deletes the previous one
    reconnectButton->setFocus(Qt::OtherFocusReason);
    m_securityWarning = nullptr;
    m_area = nullptr;
    statusBar()->showMessage(statusText(RemoteView::Disconnected));
    Q_EMIT statusChanged(RemoteView::Disconnected);
}

void SessionWindow::releaseView()
{
    RemoteView *view = std::exchange(m_view, nullptr);
    if (!view) {
        return;
    }
    // Quitting emits signals, which must not reach the next session
    view->disconnect(this);
    if (!m_urlReplaced) {
        m_url = view->url(); // With the account that the user typed, if any
    }
    if (m_closeQuestion) {
        m_closeQuestion->reject(); // The session ended before the answer
    }
    if (!view->isQuitting()) {
        view->startQuitting();
    }
    m_area->takeWidget();
    view->deleteLater();
}
