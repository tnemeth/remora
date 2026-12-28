/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    managerwindow.cpp
 *  \brief   Actions of the main window: servers, files, sessions, history and questions.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "managerwindow.h"

#include "forgetdialog.h"
#include "historydialog.h"
#include "machinedetails.h"
#include "machinedialog.h"
#include "machinelist.h"
#include "machinemodel.h"
#include "questions.h"
#include "quickconnectdialog.h"
#include "rememberedcertificates.h"
#include "remotefiles.h"
#include "remoteviewfactory.h"
#include "restoredialog.h"
#include "savedpasswords.h"
#include "serversecrets.h"
#include "sessionwindow.h"
#include "settings.h"
#include "wrappedtext.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KMessageBox>
#include <KMessageDialog>
#include <KMessageWidget>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KStandardAction>
#include <KStandardGuiItem>
#include <KXMLGUIFactory>

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QScreen>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <utility>

using namespace std::chrono_literals;

/*! Time between two images of the preview. */
static constexpr auto PreviewInterval = 10s;
/*! Time before the first image, for the remote desktop to be drawn. */
static constexpr auto FirstPreviewDelay = 1s;


/**
 *  \brief Finds how the history names what became of a new certificate.
 *
 * @param answer  answer of the user or of the settings
 * @return        the result for the history
 */
static Connection::Result historyResult(RemoteConnection::CertificateChange::Answer answer)
{
    using Answer = RemoteConnection::CertificateChange::Answer;

    switch (answer) {
    case Answer::AcceptedOnce:
        return Connection::Result::CertificateAccepted;
    case Answer::Remembered:
        return Connection::Result::CertificateRemembered;
    case Answer::RefusedByUser:
        return Connection::Result::CertificateRefused;
    case Answer::RefusedBySettings:
        break;
    }
    return Connection::Result::CertificateBlocked;
}


/**
 *  \brief Converts a number of lines to pixels.
 *
 *      The main window opens with a width that follows the font, so that its texts are not
 *      folded.
 *
 * @param count  number of lines
 * @return       the height of these lines, in pixels
 */
static int inLines(int count)
{
    return count * QFontMetrics(QApplication::font()).height();
}


/**
 *  \brief Explains why a file cannot be loaded.
 *
 * @param content  result of the reading
 * @param path     path of the file
 * @return         the text for the user, which can be formatted, empty without error
 */
static QString explain(const MachineFile::Content &content, const QString &path)
{
    switch (content.error) {
    case MachineFile::Error::None:
        break;
    case MachineFile::Error::Unreadable:
        return xi18nc("@info", "The file <filename>%1</filename> cannot be read.", path);
    case MachineFile::Error::UnknownFormat:
        return xi18nc("@info", "The file <filename>%1</filename> is not a valid file of Remora.", path);
    case MachineFile::Error::NewerFormat:
        return xi18nc("@info", "The file <filename>%1</filename> comes from a newer version of Remora.", path);
    case MachineFile::Error::Empty:
        return xi18nc("@info", "The file <filename>%1</filename> does not contain any server.", path);
    case MachineFile::Error::InvalidMachine:
        return xi18nc("@info",
                      "<para>Nothing was loaded from <filename>%1</filename>.</para>"
                      "<para>Check the name, protocol, host and port of the server <resource>%2</resource>.</para>",
                      path,
                      content.invalidName);
    case MachineFile::Error::DuplicateName:
        return xi18nc("@info",
                      "<para>Nothing was loaded from <filename>%1</filename>.</para>"
                      "<para>It has several servers with the name <resource>%2</resource>.</para>",
                      path,
                      content.invalidName);
    }
    return {};
}


/**
 *  \brief Gives the kind of files to load and save.
 *
 * @return  the filter for a file dialog
 */
static QString fileFilter()
{
    return i18nc("@item:inlistbox file type", "Remora servers (*.remora)");
}


/**
 *  \brief Shows a window above the others.
 *
 * @param window  window to show, even if it is minimized
 */
static void bringToFront(QWidget *window)
{
    window->setWindowState(window->windowState() & ~Qt::WindowMinimized);
    window->show();
    window->raise();
    window->activateWindow();
}


/**
 *  \brief Opens the state of the main window, such as its sizes.
 *
 * @return  the group of the state file
 */
static KConfigGroup stateGroup()
{
    return KSharedConfig::openStateConfig()->group(QStringLiteral("ManagerWindow"));
}


/**
 *  \brief Opens the choices of the user in the menus.
 *
 * @return  the group of the configuration file
 */
static KConfigGroup optionsGroup()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("ManagerWindow"));
}


ManagerWindow::ManagerWindow(KSharedConfig::Ptr machines, QWidget *parent)
    : KXmlGuiWindow(parent)
    , m_store(new MachineStore(std::move(machines), this))
    , m_history(new ConnectionHistory(ConnectionHistory::defaultConfig(), this))
    , m_model(new MachineModel(m_store, this))
{
    loadProtocols();
    createActions();
    setCentralWidget(createContent());
    m_summary = new QLabel(this);
    statusBar()->addWidget(m_summary);
    // The height does not follow the font: the list and the details scroll
    const QSize size = QSize(inLines(61), 700).boundedTo(screen()->availableSize() * 0.9);
    setupGUI(size, Keys | StatusBar | Save | Create, QStringLiteral("remoraui.rc"));
    setAttribute(Qt::WA_DeleteOnClose, false); // Still needed by the sessions

    connect(m_list, &MachineList::currentChanged, this, &ManagerWindow::updateCurrent);
    connect(m_list, &MachineList::activated, this, &ManagerWindow::connectMachine);
    connect(m_list, &MachineList::menuRequested, this, &ManagerWindow::showMenu);
    connect(m_store, &MachineStore::changed, this, &ManagerWindow::updateSummary);
    connect(m_history, &ConnectionHistory::changed, this, [this] {
        updateDetails();
        updateActions();
    });
    connect(
        m_store,
        &MachineStore::saveFailed,
        this,
        [this] {
            KMessageBox::error(this, i18nc("@info", "Remora could not save the list of servers. Check the free space and the permissions of your settings folder."));
        },
        Qt::QueuedConnection);

    auto *previewTimer = new QTimer(this);
    connect(previewTimer, &QTimer::timeout, this, [this] {
        if (isVisible()) {
            updatePreview();
        }
    });
    previewTimer->start(PreviewInterval);

    m_list->selectFirst();
    updateCurrent();
    updateSummary();
}


ManagerWindow::~ManagerWindow()
{
    stateGroup().writeEntry("Splitter", m_splitter->saveState());
}


void ManagerWindow::present(const QString &id)
{
    if (!id.isEmpty()) {
        m_list->select(id);
    }
    bringToFront(this);
    updatePreview();
}


void ManagerWindow::closeEvent(QCloseEvent *event)
{
    KXmlGuiWindow::closeEvent(event);
    if (event->isAccepted()) {
        // Only hidden after this event
        QMetaObject::invokeMethod(this, &ManagerWindow::checkFinished, Qt::QueuedConnection);
    }
}


void ManagerWindow::checkFinished()
{
    if (isHidden() && m_windows.isEmpty()) {
        Q_EMIT finished();
    }
}


void ManagerWindow::openDialog(QDialog *dialog)
{
    if (isHidden()) {
        present();
    }
    dialog->open();
}


void ManagerWindow::loadProtocols()
{
    const QList<KPluginMetaData> plugins = KPluginMetaData::findPlugins(QStringLiteral("remora"));
    for (const KPluginMetaData &plugin : plugins) {
        // Not owned by this window, which can be deleted before the sessions
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(plugin, qApp);
        if (result) {
            m_factories.append(result.plugin);
        } else {
            qWarning("Cannot load %s: %s", qPrintable(plugin.fileName()), qPrintable(result.errorString));
        }
    }
}


QAction *ManagerWindow::createAction(const QString &name, const QString &icon, const QString &text, void (ManagerWindow::*slot)())
{
    auto *action = new QAction(QIcon::fromTheme(icon), text, this);
    connect(action, &QAction::triggered, this, slot);
    actionCollection()->addAction(name, action);
    return action;
}


void ManagerWindow::createActions()
{
    KActionCollection *actions = actionCollection();
    KStandardAction::quit(this, &ManagerWindow::quit, actions);

    QAction *newAction =
        createAction(QStringLiteral("new_machine"), QStringLiteral("list-add"), i18nc("@action", "New Server…"), &ManagerWindow::newMachine);
    actions->setDefaultShortcut(newAction, QKeySequence::New);

    QAction *quickAction =
        createAction(QStringLiteral("quick_connect"), QStringLiteral("quickopen"), i18nc("@action", "Quick Connect…"), &ManagerWindow::quickConnect);
    quickAction->setEnabled(!m_factories.isEmpty());

    QAction *loadAction =
        createAction(QStringLiteral("load_machines"), QStringLiteral("document-open"), i18nc("@action", "Load Servers…"), &ManagerWindow::loadMachines);
    actions->setDefaultShortcut(loadAction, QKeySequence::Open);
    createAction(QStringLiteral("save_all_machines"),
                 QStringLiteral("document-save-all"),
                 i18nc("@action", "Save All Servers…"),
                 &ManagerWindow::saveAllMachines);
    createAction(QStringLiteral("save_machine"), QStringLiteral("document-save-as"), i18nc("@action", "Save to a File…"), &ManagerWindow::saveMachine);

    QAction *configureAction =
        createAction(QStringLiteral("configure_machine"), QStringLiteral("configure"), i18nc("@action", "Configure…"), &ManagerWindow::configureMachine);
    configureAction->setIconText(i18nc("@action:button", "Configure"));
    actions->setDefaultShortcut(configureAction, Qt::CTRL | Qt::Key_E);

    createAction(QStringLiteral("show_history"), QStringLiteral("view-history"), i18nc("@action", "Show History"), &ManagerWindow::showHistory);

    createAction(QStringLiteral("duplicate_machine"), QStringLiteral("edit-copy"), i18nc("@action", "Duplicate"), &ManagerWindow::duplicateMachine);

    QAction *removeAction =
        createAction(QStringLiteral("remove_machine"), QStringLiteral("edit-delete"), i18nc("@action", "Delete…"), &ManagerWindow::removeMachine);
    removeAction->setIconText(i18nc("@action:button", "Delete"));
    actions->setDefaultShortcut(removeAction, QKeySequence::Delete);

    QAction *upAction = createAction(QStringLiteral("move_up"), QStringLiteral("go-up"), i18nc("@action", "Move Up"), &ManagerWindow::moveUp);
    actions->setDefaultShortcut(upAction, Qt::CTRL | Qt::SHIFT | Qt::Key_Up);
    QAction *downAction = createAction(QStringLiteral("move_down"), QStringLiteral("go-down"), i18nc("@action", "Move Down"), &ManagerWindow::moveDown);
    actions->setDefaultShortcut(downAction, Qt::CTRL | Qt::SHIFT | Qt::Key_Down);

    createAction(QStringLiteral("rename_group"), QStringLiteral("edit-rename"), i18nc("@action", "Rename Group…"), &ManagerWindow::renameGroup);

    QAction *connectAction =
        createAction(QStringLiteral("connect_machine"), QStringLiteral("network-connect"), i18nc("@action", "Connect"), &ManagerWindow::connectMachine);
    actions->setDefaultShortcut(connectAction, Qt::CTRL | Qt::Key_Return);
    createAction(QStringLiteral("disconnect_machine"),
                 QStringLiteral("network-disconnect"),
                 i18nc("@action", "Disconnect"),
                 &ManagerWindow::disconnectMachine);

    createAction(QStringLiteral("forget"),
                 QStringLiteral("document-decrypt"),
                 i18nc("@action:inmenu", "Forget Passwords and Certificates…"),
                 &ManagerWindow::forget);
    createAction(QStringLiteral("clear_history"),
                 QStringLiteral("edit-clear-history"),
                 i18nc("@action:inmenu", "Clear All Connection History…"),
                 &ManagerWindow::clearAllHistory);
    createAction(QStringLiteral("restore_questions"),
                 QStringLiteral("edit-undo"),
                 i18nc("@action:inmenu", "Restore Hidden Questions and Warnings…"),
                 &ManagerWindow::restoreQuestions);
    updateQuestionsAction();

    m_showPreviews = new QAction(QIcon::fromTheme(QStringLiteral("view-preview")), i18nc("@option:check", "Show Previews"), this);
    m_showPreviews->setCheckable(true);
    m_showPreviews->setChecked(optionsGroup().readEntry("ShowPreviews", true));
    actions->addAction(QStringLiteral("show_previews"), m_showPreviews);
    connect(m_showPreviews, &QAction::toggled, this, [this](bool shown) {
        KConfigGroup options = optionsGroup();
        options.writeEntry("ShowPreviews", shown);
        options.sync();
        updatePreview();
    });

    m_showSessionStatusBars = new QAction(QIcon::fromTheme(QStringLiteral("kt-show-statusbar")), i18nc("@option:check", "Show Status Bar in Sessions"), this);
    m_showSessionStatusBars->setCheckable(true);
    m_showSessionStatusBars->setChecked(optionsGroup().readEntry("ShowSessionStatusBars", true));
    actions->addAction(QStringLiteral("show_session_status_bars"), m_showSessionStatusBars);
    connect(m_showSessionStatusBars, &QAction::toggled, this, [this](bool shown) {
        KConfigGroup options = optionsGroup();
        options.writeEntry("ShowSessionStatusBars", shown);
        options.sync();
        for (auto it = m_windows.keyBegin(); it != m_windows.keyEnd(); ++it) {
            (*it)->setStatusBarShown(shown);
        }
    });

    m_toolbarIconsOnly = new QAction(QIcon::fromTheme(QStringLiteral("view-list-icons")), i18nc("@option:check", "Show Only Icons in the Toolbar"), this);
    m_toolbarIconsOnly->setCheckable(true);
    m_toolbarIconsOnly->setChecked(optionsGroup().readEntry("ToolbarIconsOnly", false));
    actions->addAction(QStringLiteral("toolbar_icons_only"), m_toolbarIconsOnly);
    connect(m_toolbarIconsOnly, &QAction::toggled, this, [this](bool iconsOnly) {
        KConfigGroup options = optionsGroup();
        options.writeEntry("ToolbarIconsOnly", iconsOnly);
        options.sync();
        m_details->setIconsOnly(iconsOnly);
    });

    m_barIconsOnly = new QAction(QIcon::fromTheme(QStringLiteral("view-list-icons")), i18nc("@option:check", "Show Only Icons in the Top Bar of Sessions"), this);
    m_barIconsOnly->setCheckable(true);
    m_barIconsOnly->setChecked(optionsGroup().readEntry("SessionBarIconsOnly", false));
    actions->addAction(QStringLiteral("session_bar_icons_only"), m_barIconsOnly);
    connect(m_barIconsOnly, &QAction::toggled, this, [this](bool iconsOnly) {
        KConfigGroup options = optionsGroup();
        options.writeEntry("SessionBarIconsOnly", iconsOnly);
        options.sync();
        for (auto it = m_windows.keyBegin(); it != m_windows.keyEnd(); ++it) {
            (*it)->setBarIconsOnly(iconsOnly);
        }
    });
}


QWidget *ManagerWindow::createContent()
{
    auto *content = new QWidget(this);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins({});
    if (m_factories.isEmpty()) {
        auto *error = new KMessageWidget(i18nc("@info", "The RDP and VNC plugins were not found. Check that Remora is correctly installed."), content);
        error->setMessageType(KMessageWidget::Error);
        error->setCloseButtonVisible(false);
        error->setWordWrap(true);
        keepAllLines(error);
        layout->addWidget(error, 0, Qt::AlignTop); // Otherwise centered, before it gets the height of its lines
    }

    auto *welcome = new QWidget(content);
    auto *welcomeIcon = new QLabel(welcome);
    welcomeIcon->setPixmap(QApplication::windowIcon().pixmap(QSize(64, 64), devicePixelRatio()));
    auto *welcomeText = new QLabel(i18nc("@info", "Welcome to Remora. Add a first server to connect to it."), welcome);
    welcomeText->setAlignment(Qt::AlignCenter);
    welcomeText->setWordWrap(true);
    auto *newButton = new QPushButton(QIcon::fromTheme(QStringLiteral("list-add")), i18nc("@action:button", "New Server…"), welcome);
    connect(newButton, &QPushButton::clicked, this, &ManagerWindow::newMachine);
    auto *loadButton = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")), i18nc("@action:button", "Load Servers…"), welcome);
    connect(loadButton, &QPushButton::clicked, this, &ManagerWindow::loadMachines);
    auto *quickButton = new QPushButton(QIcon::fromTheme(QStringLiteral("quickopen")), i18nc("@action:button", "Quick Connect…"), welcome);
    quickButton->setObjectName(QStringLiteral("welcomeQuickConnect"));
    quickButton->setEnabled(!m_factories.isEmpty());
    connect(quickButton, &QPushButton::clicked, this, &ManagerWindow::quickConnect);
    auto *welcomeButtons = new QVBoxLayout; // Gives them the same width
    for (QPushButton *button : {newButton, quickButton, loadButton}) {
        welcomeButtons->addWidget(button);
    }
    auto *centeredButtons = new QHBoxLayout;
    centeredButtons->addStretch();
    centeredButtons->addLayout(welcomeButtons);
    centeredButtons->addStretch();
    auto *welcomeLayout = new QVBoxLayout(welcome);
    welcomeLayout->addStretch();
    welcomeLayout->addWidget(welcomeIcon, 0, Qt::AlignHCenter);
    welcomeLayout->addWidget(welcomeText);
    welcomeLayout->addLayout(centeredButtons);
    welcomeLayout->addStretch();

    m_splitter = new QSplitter(content);
    m_list = new MachineList(m_model, m_splitter);
    m_list->addButton(actionCollection()->action(QStringLiteral("new_machine")), Qt::ToolButtonIconOnly);
    m_list->addButton(actionCollection()->action(QStringLiteral("quick_connect")), Qt::ToolButtonTextBesideIcon);
    m_detailPages = new QStackedWidget(m_splitter);
    auto *noSelection = new QLabel(i18nc("@info", "Select a server to see its details."), m_detailPages);
    noSelection->setAlignment(Qt::AlignCenter);
    noSelection->setWordWrap(true);
    m_details = new MachineDetails(
        {
            // The most used first, in the same order as in the menu
            {actionCollection()->action(QStringLiteral("connect_machine")), actionCollection()->action(QStringLiteral("disconnect_machine"))},
            {actionCollection()->action(QStringLiteral("configure_machine")), actionCollection()->action(QStringLiteral("show_history"))},
            {actionCollection()->action(QStringLiteral("remove_machine"))},
        },
        m_detailPages);
    m_detailPages->addWidget(noSelection);
    m_details->setIconsOnly(m_toolbarIconsOnly->isChecked());
    m_detailPages->addWidget(m_details);
    m_splitter->addWidget(m_list);
    m_splitter->addWidget(m_detailPages);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setStretchFactor(1, 1);
    if (!m_splitter->restoreState(stateGroup().readEntry("Splitter", QByteArray()))) {
        m_splitter->setSizes({inLines(15), inLines(46)});
    }

    m_pages = new QStackedWidget(content);
    m_pages->addWidget(welcome);
    m_pages->addWidget(m_splitter);
    layout->addWidget(m_pages);
    return content;
}


void ManagerWindow::updateCurrent()
{
    updateDetails();
    updateActions();
    updatePreview();
}


void ManagerWindow::updateDetails()
{
    if (const auto machine = m_store->machine(m_list->currentId())) {
        m_details->showMachine(*machine, m_store->settings(machine->id), HistoryDialog::lastConnection(*m_history, machine->id));
        m_detailPages->setCurrentIndex(1);
    } else {
        m_detailPages->setCurrentIndex(0);
    }
}


void ManagerWindow::updatePreview()
{
    const bool shown = m_showPreviews->isChecked();
    const SessionWindow *window = m_sessions.value(m_list->currentId());
    m_details->setPreviewVisible(shown);
    m_details->setPreview(shown && window ? window->screenshot() : QPixmap());
}


void ManagerWindow::updateActions()
{
    const auto machine = m_store->machine(m_list->currentId());
    const bool selected = machine.has_value();
    const bool active = selected && isActive(machine->id);
    qsizetype position = 0;
    qsizetype last = 0;
    if (selected) {
        const QList<Machine> machines = m_store->machinesInGroup(machine->group);
        position = machines.indexOf(*machine);
        last = machines.size() - 1;
    }

    const auto enable = [this](const char *name, bool enabled) {
        actionCollection()->action(QLatin1String(name))->setEnabled(enabled);
    };
    enable("configure_machine", selected);
    enable("show_history", selected);
    enable("clear_history", !m_history->isEmpty());
    enable("duplicate_machine", selected);
    enable("save_machine", selected);
    enable("remove_machine", selected && !active);
    enable("move_up", selected && position > 0);
    enable("move_down", selected && position < last);
    enable("rename_group", !m_list->currentGroup().isEmpty());
    enable("connect_machine", selected && !active && factoryFor(machine->url()) != nullptr);
    enable("disconnect_machine", active);
    if (m_settingsDialog) {
        m_settingsDialog->setConnected(isActive(m_settingsDialog->machine().id));
    }
}


void ManagerWindow::updateSummary()
{
    const qsizetype machines = m_store->machines().size();
    const auto connected = std::count_if(m_windows.keyBegin(), m_windows.keyEnd(), [](const SessionWindow *window) {
        return window->view() && window->view()->connection()->status() == RemoteConnection::Connected;
    });
    m_summary->setText(i18nc("@info:status %1 is the number of servers, %2 how many are connected",
                             "%1, %2",
                             i18ncp("@info:status", "%1 server", "%1 servers", machines),
                             i18ncp("@info:status", "%1 connected", "%1 connected", connected)));
    m_pages->setCurrentIndex(machines == 0 ? 0 : 1);
    actionCollection()->action(QStringLiteral("save_all_machines"))->setEnabled(machines > 0);
}


void ManagerWindow::showMenu(const QPoint &globalPosition)
{
    if (!m_list->currentId().isEmpty()) {
        if (auto *menu = qobject_cast<QMenu *>(guiFactory()->container(QStringLiteral("machine"), this))) {
            menu->popup(globalPosition);
        }
        return;
    }
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addAction(actionCollection()->action(QStringLiteral("rename_group")));
    menu->popup(globalPosition);
}


void ManagerWindow::newMachine()
{
    Machine machine;
    machine.group = m_list->currentGroup();
    auto *dialog = new MachineDialog(machine, m_store->groups(), otherNames(QString()), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        const QString id = m_store->add(dialog->machine());
        KConfigGroup settings = m_store->settings(id);
        dialog->saveSettings(settings);
        settings.sync();
        m_list->select(id);
        updateCurrent(); // It can be selected since before its settings were known
    });
    dialog->open();
}


void ManagerWindow::configureMachine()
{
    const auto machine = m_store->machine(m_list->currentId());
    if (!machine) {
        return;
    }
    auto *dialog = new MachineDialog(*machine, m_store->groups(), otherNames(machine->id), this);
    dialog->loadSettings(m_store->settings(machine->id));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    m_settingsDialog = dialog;
    dialog->setConnected(isActive(machine->id));
    connect(dialog, &QDialog::accepted, this, &ManagerWindow::applyDialog);
    connect(dialog, &MachineDialog::applyRequested, this, &ManagerWindow::applyDialog);
    connect(dialog, &MachineDialog::connectRequested, this, [this, id = machine->id] {
        applyDialog();
        connectAgain(id);
    });
    dialog->open();
}


void ManagerWindow::applyDialog()
{
    const Machine edited = m_settingsDialog->machine();
    const auto previous = m_store->machine(edited.id);
    if (!previous) {
        return; // Deleted from the command line in the meantime
    }
    KConfigGroup settings = m_store->settings(edited.id);
    m_settingsDialog->applySettings(settings);
    m_store->update(edited); // Also writes the settings to the disk
    SessionWindow *window = m_sessions.value(edited.id);
    if (window && previous->url() != edited.url()) {
        window->setNextUrl(edited.url(), factoryFor(edited.url()));
    }
}


void ManagerWindow::duplicateMachine()
{
    const auto machine = m_store->machine(m_list->currentId());
    if (!machine) {
        return;
    }
    m_list->select(m_store->duplicate(machine->id, copyName(machine->name)));
}


void ManagerWindow::loadMachines()
{
    auto *dialog = new QFileDialog(this, i18nc("@title:window", "Load Servers"), QString(), fileFilter());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    connect(dialog, &QFileDialog::fileSelected, this, [this](const QString &path) {
        loadFile(path);
    });
    dialog->open();
}


void ManagerWindow::loadFile(const QString &path, const QString &connectTo)
{
    const MachineFile::Content content = MachineFile::read(path);
    if (content.error != MachineFile::Error::None) {
        showError(explain(content, path));
        return;
    }

    QStringList existing;
    QStringList active;
    QStringList notSecure;
    QStringList shares;
    for (const MachineFile::Entry &entry : content.entries) {
        if (isUnchanged(entry)) {
            continue;
        }
        if (const auto machine = machineNamed(entry.machine.name)) {
            existing.append(machine->name);
            if (isActive(machine->id)) {
                active.append(machine->name);
            }
        }
        if (!entry.sharedFolder().isEmpty()) {
            shares.append(i18nc("@item:inlistbox %1 is a server, %2 a folder", "%1: %2", entry.machine.name, entry.sharedFolder()));
        }
        if (entry.sharesMicrophone()) {
            shares.append(i18nc("@item:inlistbox %1 is a server", "%1: microphone", entry.machine.name));
        }
        if (entry.sharesPrinters()) {
            shares.append(i18nc("@item:inlistbox %1 is a server", "%1: printers", entry.machine.name));
        }
        if (entry.lowersEncryption()) {
            notSecure.append(entry.machine.name);
        }
    }

    const auto add = [this, entries = content.entries, existing, active, connectTo] {
        if (existing.isEmpty()) {
            addLoaded(entries, false, connectTo);
            return;
        }
        auto *dialog = new KMessageDialog(KMessageDialog::QuestionTwoActionsCancel,
                                          i18nc("@info", "These servers are already in the list, with other settings. Replace them?"),
                                          this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setCaption(i18nc("@title:window", "Load Servers"));
        dialog->setListWidgetItems(existing);
        dialog->setButtons(KGuiItem(i18nc("@action:button", "Replace"), QStringLiteral("document-replace")),
                           KGuiItem(i18nc("@action:button", "Keep Both"), QStringLiteral("edit-copy")),
                           KStandardGuiItem::cancel());
        connect(dialog, &QDialog::finished, this, [this, entries, active, connectTo](int result) {
            if (result == KMessageDialog::PrimaryAction && !active.isEmpty()) {
                showError(i18nc("@info", "Nothing was loaded. Disconnect from these servers before replacing them:"), active);
            } else if (result == KMessageDialog::PrimaryAction || result == KMessageDialog::SecondaryAction) {
                addLoaded(entries, result == KMessageDialog::PrimaryAction, connectTo);
            }
        });
        openDialog(dialog);
    };

    // The file can come from someone else
    askToLoad(i18nc("@info", "These servers can be used without a secure connection. Others on the network could then see or change the session. Load them?"),
              notSecure,
              [this, shares, add] {
                  askToLoad(i18nc("@info", "When connected, these servers will have access to a part of this computer. Load them?"), shares, add);
              });
}


void ManagerWindow::askToLoad(const QString &warning, const QStringList &items, const std::function<void()> &load)
{
    if (items.isEmpty()) {
        load();
        return;
    }
    auto *dialog = new KMessageDialog(KMessageDialog::WarningContinueCancel, warning, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Load Servers"));
    dialog->setListWidgetItems(items);
    dialog->setButtons(KGuiItem(i18nc("@action:button", "Load"), QStringLiteral("document-open")), KGuiItem(), KStandardGuiItem::cancel());
    connect(dialog, &QDialog::finished, this, [load](int result) {
        if (result == KMessageDialog::PrimaryAction) {
            load();
        }
    });
    openDialog(dialog);
}


void ManagerWindow::addLoaded(const QList<MachineFile::Entry> &entries, bool replace, const QString &connectTo)
{
    QString first;
    QString wanted;
    for (const MachineFile::Entry &entry : entries) {
        Machine machine = entry.machine;
        const auto existing = machineNamed(machine.name);
        QString id;
        if (existing && isUnchanged(entry)) {
            id = existing->id;
        } else if (existing && replace) {
            id = existing->id;
            if (SessionWindow *window = m_sessions.value(id)) {
                window->close(); // Only showed why the last session ended
            }
            machine.id = id;
            m_store->replace(machine, entry.settings);
        } else {
            if (existing) {
                machine.name = copyName(machine.name);
            }
            id = m_store->add(machine, entry.settings);
        }
        if (first.isEmpty()) {
            first = id;
        }
        // Not found by name later: a copy has another one
        if (entry.machine.name.compare(connectTo, Qt::CaseInsensitive) == 0) {
            wanted = id;
        }
    }
    m_list->select(wanted.isEmpty() ? first : wanted);
    if (!wanted.isEmpty()) {
        connectMachine();
    } else if (!connectTo.isEmpty()) {
        connectToServer(connectTo);
    }
}


void ManagerWindow::connectToServer(const QString &server)
{
    if (const auto machine = machineNamed(server)) {
        m_list->select(machine->id);
        connectMachine();
        return;
    }
    if (!server.contains(QLatin1String("://"))) {
        showError(xi18nc("@info", "No server has the name <resource>%1</resource>.", server));
        return;
    }
    const QString problem = QuickConnectDialog::problem(server, protocols());
    if (!problem.isEmpty()) {
        showError(problem);
        return;
    }

    const QUrl url = QuickConnectDialog::parseAddress(server);
    for (auto it = m_windows.cbegin(); it != m_windows.cend(); ++it) {
        if (it.value() == url && it.key()->view()) {
            bringToFront(it.key());
            return;
        }
    }
    if (SessionWindow *window = createSession(url, quickSettings(url))) {
        window->open();
    }
}


QString ManagerWindow::deleteServer(const QString &name)
{
    const QList<Machine> machines = m_store->machinesNamed(name);
    if (machines.isEmpty()) {
        return i18n("No server has the name “%1”.", name);
    }
    if (machines.size() > 1) {
        return i18n("Several servers have the name “%1”. None was deleted.", name);
    }
    const QString id = machines.first().id;
    if (isActive(id)) {
        return i18n("The server “%1” has an open session. Disconnect it before deleting it.", name);
    }
    if (SessionWindow *window = m_sessions.value(id)) {
        window->close(); // It only explains why the session is over
    }

    bool saved = true;
    const auto connection = connect(m_store, &MachineStore::saveFailed, this, [&saved] {
        saved = false;
    });
    m_store->remove(id);
    m_history->clear(id);
    disconnect(connection);
    return saved ? QString() : i18n("Remora could not save the list of servers. Check the free space and the permissions of your settings folder.");
}


void ManagerWindow::saveMachine()
{
    if (const auto machine = m_store->machine(m_list->currentId())) {
        QString name = machine->name;
        saveToFile({*machine}, name.replace(QLatin1Char('/'), QLatin1Char('-')));
    }
}


void ManagerWindow::saveAllMachines()
{
    saveToFile(m_store->machines(), i18nc("@item suggested file name", "servers"));
}


void ManagerWindow::saveToFile(const QList<Machine> &machines, const QString &name)
{
    auto *dialog = new QFileDialog(this, i18nc("@title:window", "Save Servers"), QString(), fileFilter());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setAcceptMode(QFileDialog::AcceptSave);
    dialog->setDefaultSuffix(QStringLiteral("remora"));
    dialog->selectFile(name + QLatin1String(".remora"));
    connect(dialog, &QFileDialog::fileSelected, this, [this, machines](const QString &path) {
        QList<MachineFile::Entry> entries;
        for (const Machine &machine : machines) {
            entries.append({.machine = machine, .settings = MachineFile::knownSettings(m_store->settings(machine.id))});
        }
        if (!MachineFile::write(path, entries)) {
            showError(xi18nc("@info", "The file <filename>%1</filename> cannot be written.", path));
        }
    });
    dialog->open();
}


void ManagerWindow::removeMachine()
{
    const auto machine = m_store->machine(m_list->currentId());
    if (!machine || isActive(machine->id)) {
        return;
    }
    QList<Machine> others = m_store->machines();
    others.removeIf([&machine](const Machine &other) {
        return other.id == machine->id;
    });
    const ServerSecrets::Entries secrets =
        ServerSecrets::usedOnlyBy(*machine, others, {.passwords = SavedPasswords::keys(), .certificates = RememberedCertificates::files()});
    QStringList remembered;
    for (const QString &key : secrets.passwords) {
        remembered.append(ServerSecrets::readPassword(key).text);
    }
    if (!secrets.certificates.isEmpty()) {
        remembered.append(i18nc("@item:inlistbox", "Certificate"));
    }

    const QString question = remembered.isEmpty()
        ? xi18nc("@info", "<para>Delete the server <resource>%1</resource> and its settings?</para>", machine->name)
        : xi18nc("@info",
                 "<para>Delete the server <resource>%1</resource> and its settings?</para>"
                 "<para>Remora also remembers for this server:</para>",
                 machine->name);
    auto *dialog = new KMessageDialog(KMessageDialog::WarningContinueCancel, question, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Delete Server"));
    dialog->setButtons(KStandardGuiItem::del(), KGuiItem(), KStandardGuiItem::cancel());
    if (!remembered.isEmpty()) {
        dialog->setListWidgetItems(remembered);
        dialog->setDontAskAgainText(secrets.certificates.isEmpty()    ? i18nc("@option:check", "Also forget its saved passwords")
                                        : secrets.passwords.isEmpty() ? i18nc("@option:check", "Also forget its certificate")
                                                                      : i18nc("@option:check", "Also forget its saved passwords and its certificate"));
    }
    connect(dialog, &QDialog::finished, this, [this, dialog, secrets, hasSecrets = !remembered.isEmpty(), id = machine->id](int result) {
        if (result != KMessageDialog::PrimaryAction || isActive(id)) {
            return;
        }
        if (SessionWindow *window = m_sessions.value(id)) {
            window->close();
        }
        m_store->remove(id);
        m_history->clear(id);
        if (hasSecrets && dialog->isDontAskAgainChecked()) {
            forgetEntries(secrets.passwords, secrets.certificates);
        }
    });
    dialog->open();
}


void ManagerWindow::moveUp()
{
    moveBy(-1);
}


void ManagerWindow::moveDown()
{
    moveBy(1);
}


void ManagerWindow::moveBy(int rows)
{
    if (const auto machine = m_store->machine(m_list->currentId())) {
        m_store->move(machine->id, machine->group, m_store->machinesInGroup(machine->group).indexOf(*machine) + rows);
    }
}


void ManagerWindow::renameGroup()
{
    const QString group = m_list->currentGroup();
    if (group.isEmpty()) {
        return;
    }
    const QString name = QInputDialog::getText(this,
                                               i18nc("@title:window", "Rename Group"),
                                               i18nc("@label:textbox", "Name of the group:"),
                                               QLineEdit::Normal,
                                               group);
    m_store->renameGroup(group, name); // Ignores an empty name, as when the user cancels
}


void ManagerWindow::connectMachine()
{
    connectTo(m_list->currentId());
}


void ManagerWindow::connectAgain(const QString &id)
{
    SessionWindow *window = m_sessions.value(id);
    const auto machine = m_store->machine(id);
    if (!window || !machine) {
        connectTo(id);
        return;
    }
    window->setWindowTitle(machine->name);
    window->restart();
    bringToFront(window);
}


void ManagerWindow::connectTo(const QString &id)
{
    const auto machine = m_store->machine(id);
    if (!machine) {
        return;
    }
    SessionWindow *previous = m_sessions.value(id);
    if (previous && previous->view()) {
        bringToFront(previous);
        return;
    }

    SessionWindow *window = createSession(machine->url(), m_store->settings(id), id);
    if (!window) {
        present(); // It tells that the plugins are missing
        return;
    }
    window->setWindowTitle(machine->name);
    m_sessions[id] = window;
    if (previous) {
        previous->close(); // Only showed why the last session ended
    }
    connect(window, &SessionWindow::statusChanged, this, [this, id](RemoteConnection::RemoteStatus status) {
        m_model->setStatus(id, status);
        updateActions();
        if (status == RemoteConnection::Connected) {
            // The remote desktop is not drawn yet
            QTimer::singleShot(FirstPreviewDelay, this, &ManagerWindow::updatePreview);
        } else {
            updatePreview();
        }
    });
    connect(window, &SessionWindow::sessionStarted, this, [this, id] {
        if (isRecorded(id)) {
            m_history->start(id);
        }
    });
    connect(window, &SessionWindow::sessionEnded, this, [this, id](const QString &reason) {
        m_history->end(id, reason); // Even if the user has stopped recording since the start
    });
    connect(window, &SessionWindow::connectionFailed, this, [this, id](const QDateTime &start, const QString &reason) {
        if (isRecorded(id)) {
            m_history->fail(id, start, reason);
        }
    });
    connect(window, &SessionWindow::certificateChanged, this, [this, id](const RemoteConnection::CertificateChange &change) {
        if (isRecorded(id)) {
            m_history->addCertificateChange(id, historyResult(change.answer), change.fingerprint, change.gateway);
        }
    });
    connect(window, &QObject::destroyed, this, [this, id, window] {
        if (m_sessions.value(id) != window) {
            return; // Replaced by a new session
        }
        m_sessions.remove(id);
        m_model->setStatus(id, RemoteConnection::Disconnected);
        updateCurrent(); // The session can change the scaling
    });
    window->open();
}


void ManagerWindow::disconnectMachine()
{
    if (SessionWindow *window = m_sessions.value(m_list->currentId())) {
        window->endSession();
    }
}


void ManagerWindow::quickConnect()
{
    auto *dialog = new QuickConnectDialog(protocols(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        const QUrl url = dialog->url();
        KConfigGroup settings = quickSettings(url);
        dialog->saveSecurity(settings);
        if (SessionWindow *window = createSession(url, settings)) {
            window->open();
        }
    });
    dialog->open();
}


KConfigGroup ManagerWindow::quickSettings(const QUrl &url)
{
    return Settings::self()->config()->group(QStringLiteral("hostpreferences")).group(url.toDisplayString(QUrl::StripTrailingSlash));
}


QStringList ManagerWindow::protocols() const
{
    QStringList schemes;
    for (const RemoteViewFactory *factory : m_factories) {
        schemes.append(factory->scheme());
    }
    return schemes;
}


QStringList ManagerWindow::otherNames(const QString &id) const
{
    QStringList names;
    const QList<Machine> machines = m_store->machines();
    for (const Machine &machine : machines) {
        if (machine.id != id) {
            names.append(machine.name);
        }
    }
    return names;
}


std::optional<Machine> ManagerWindow::machineNamed(const QString &name) const
{
    const QList<Machine> machines = m_store->machinesNamed(name);
    return machines.isEmpty() ? std::nullopt : std::optional(machines.first());
}


QString ManagerWindow::copyName(const QString &name) const
{
    const QStringList taken = otherNames(QString());
    QString copied = i18nc("@item name of a duplicated server", "%1 (copy)", name);
    for (int copy = 2; taken.contains(copied, Qt::CaseInsensitive); ++copy) {
        copied = i18nc("@item name of a duplicated server, %2 is a number from 2", "%1 (copy %2)", name, copy);
    }
    return copied;
}


bool ManagerWindow::isUnchanged(const MachineFile::Entry &entry) const
{
    auto machine = machineNamed(entry.machine.name);
    if (!machine) {
        return false;
    }
    const MachineFile::Settings settings = MachineFile::knownSettings(m_store->settings(machine->id));
    machine->id.clear(); // The machines of a file have none
    return *machine == entry.machine && settings == entry.settings;
}


void ManagerWindow::showError(const QString &message, const QStringList &names)
{
    auto *dialog = new KMessageDialog(KMessageDialog::Error, message, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setButtons(KStandardGuiItem::ok()); // There is none by default
    if (!names.isEmpty()) {
        dialog->setListWidgetItems(names);
    }
    openDialog(dialog);
}


RemoteViewFactory *ManagerWindow::factoryFor(const QUrl &url) const
{
    const auto it = std::find_if(m_factories.begin(), m_factories.end(), [&url](const RemoteViewFactory *factory) {
        return factory->supportsUrl(url);
    });
    return it == m_factories.end() ? nullptr : *it;
}


SessionWindow *ManagerWindow::createSession(const QUrl &url, const KConfigGroup &settings, const QString &id)
{
    RemoteViewFactory *factory = factoryFor(url);
    if (!factory) {
        return nullptr;
    }
    // Without parent, to have its own place in the task bar
    auto *window = new SessionWindow(factory, url, settings);
    window->setStatusBarShown(m_showSessionStatusBars->isChecked());
    window->setBarIconsOnly(m_barIconsOnly->isChecked());
    m_windows.insert(window, url);
    connect(window, &SessionWindow::statusChanged, this, &ManagerWindow::updateSummary);
    connect(window, &SessionWindow::questionStopped, this, &ManagerWindow::updateQuestionsAction);
    connect(window, &SessionWindow::statusBarToggled, m_showSessionStatusBars, &QAction::setChecked);
    connect(window, &SessionWindow::filesRequested, window, [window](const QUrl &address) {
        RemoteFiles::open(address, window);
    });
    connect(window, &SessionWindow::managerRequested, this, [this, id] {
        present(id);
    });
    connect(window, &QObject::destroyed, this, [this, window] {
        m_windows.remove(window);
        updateSummary();
        checkFinished();
    });
    return window;
}


bool ManagerWindow::isActive(const QString &id) const
{
    const SessionWindow *window = m_sessions.value(id);
    return window && window->view();
}


bool ManagerWindow::isRecorded(const QString &id) const
{
    return m_store->settings(id).readEntry("recordHistory", true);
}


void ManagerWindow::quit()
{
    QStringList connected;
    for (auto it = m_windows.keyBegin(); it != m_windows.keyEnd(); ++it) {
        const RemoteView *view = (*it)->view();
        if (view && view->connection()->status() == RemoteConnection::Connected) {
            connected.append((*it)->windowTitle());
        }
    }
    if (connected.isEmpty() || !Questions::isAsked(Questions::Question::Quit)) {
        closeEverything();
        return;
    }
    connected.sort(Qt::CaseInsensitive);

    auto *dialog = new KMessageDialog(KMessageDialog::WarningContinueCancel, i18nc("@info", "Quit Remora and disconnect from these servers?"), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Quit Remora"));
    dialog->setListWidgetItems(connected);
    dialog->setButtons(KStandardGuiItem::quit(), KGuiItem(), KStandardGuiItem::cancel());
    dialog->setDontAskAgainText(i18nc("@option:check", "Do not ask again"));
    connect(dialog, &QDialog::finished, this, [this, dialog](int result) {
        if (result != KMessageDialog::PrimaryAction) {
            return;
        }
        if (dialog->isDontAskAgainChecked()) {
            Questions::stopAsking(Questions::Question::Quit);
            updateQuestionsAction();
        }
        closeEverything();
    });
    openDialog(dialog);
}


void ManagerWindow::closeEverything()
{
    const QList<SessionWindow *> windows = m_windows.keys();
    for (SessionWindow *window : windows) {
        window->endSession();
    }
    close(); // The program exits once the last session window is deleted
}


void ManagerWindow::restoreQuestions()
{
    auto *dialog = new RestoreDialog(Questions::stoppedQuestions(), Questions::hiddenWarnings(), m_store->machines(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        const auto questions = dialog->questions();
        for (const Questions::Question question : questions) {
            Questions::askAgain(question);
        }
        const auto warnings = dialog->warnings();
        for (const Questions::HiddenWarning &warning : warnings) {
            Questions::showAgain(warning);
        }
        updateQuestionsAction();
        statusBar()->showMessage(i18nc("@info:status", "The chosen questions and warnings are restored."), 5000);
    });
    dialog->open();
}


void ManagerWindow::updateQuestionsAction()
{
    actionCollection()->action(QStringLiteral("restore_questions"))->setEnabled(Questions::anyStopped());
}


void ManagerWindow::forget()
{
    const QStringList passwords = SavedPasswords::keys();
    const QStringList certificates = RememberedCertificates::files();
    if (passwords.isEmpty() && certificates.isEmpty()) {
        auto *message = new KMessageDialog(KMessageDialog::Information, i18nc("@info", "Remora has no saved passwords or remembered certificates."), this);
        message->setAttribute(Qt::WA_DeleteOnClose);
        message->setCaption(i18nc("@title:window", "Forget Passwords and Certificates"));
        message->setButtons(KStandardGuiItem::ok());
        message->open();
        return;
    }

    auto *dialog = new ForgetDialog(passwords, certificates, m_store->machines(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        forgetEntries(dialog->passwords(), dialog->certificates());
    });
    dialog->open();
}


void ManagerWindow::showHistory()
{
    const auto machine = m_store->machine(m_list->currentId());
    if (!machine) {
        return;
    }
    auto *dialog = new HistoryDialog(m_history, *machine, isRecorded(machine->id), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &HistoryDialog::clearRequested, this, [this, dialog, id = machine->id, name = machine->name] {
        confirmClearing(dialog, xi18nc("@info", "Clear the connection history of <resource>%1</resource>?", name), [this, id] {
            return m_history->clear(id);
        });
    });
    dialog->open();
}


void ManagerWindow::clearAllHistory()
{
    confirmClearing(this, i18nc("@info", "Clear the connection history of all the servers?"), [this] {
        return m_history->clearAll();
    });
}


void ManagerWindow::confirmClearing(QWidget *parent, const QString &question, const std::function<bool()> &clear)
{
    auto *dialog = new KMessageDialog(KMessageDialog::WarningContinueCancel, question, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Clear History"));
    dialog->setButtons(KStandardGuiItem::clear(), KGuiItem(), KStandardGuiItem::cancel());
    connect(dialog, &QDialog::finished, this, [this, clear](int result) {
        if (result == KMessageDialog::PrimaryAction && !clear()) {
            showError(i18nc("@info", "Remora could not erase the history from the disk. Check the free space and the permissions of your state folder."));
        }
    });
    dialog->open();
}


void ManagerWindow::forgetEntries(const QStringList &passwords, const QStringList &certificates)
{
    const QStringList failed = RememberedCertificates::forget(certificates);
    SavedPasswords::forget(passwords, this, [this, failed](const SavedPasswords::Result &result) {
        const QStringList errors = failed + result.errors;
        if (!errors.isEmpty()) {
            showError(i18nc("@info", "Remora could not forget everything. Check the keychain and the permissions of these files:"), errors);
        }
    });
}

