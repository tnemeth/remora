/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "managerwindow.h"

#include "machinedetails.h"
#include "machinedialog.h"
#include "machinelist.h"
#include "machinemodel.h"
#include "quickconnectdialog.h"
#include "remoteviewfactory.h"
#include "savedpasswords.h"
#include "sessionwindow.h"
#include "settings.h"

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
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

static KConfigGroup stateGroup()
{
    return KSharedConfig::openStateConfig()->group(QStringLiteral("ManagerWindow"));
}

/** The entries of the keychain for a machine, unless another machine has the same server. */
static QStringList savedPasswords(const MachineStore &store, const Machine &machine)
{
    const int port = Machine::defaultPort(machine.protocol);
    const auto sameServer = [&machine, port](const Machine &other) {
        return other.id != machine.id && other.protocol == machine.protocol && other.url().host() == machine.url().host()
            && other.url().port(port) == machine.url().port(port);
    };
    const QList<Machine> machines = store.machines();
    if (std::any_of(machines.begin(), machines.end(), sameServer)) {
        return {};
    }
    return SavedPasswords::keysForServer(machine.url(), port);
}

ManagerWindow::ManagerWindow(KSharedConfig::Ptr machines, QWidget *parent)
    : KXmlGuiWindow(parent)
    , m_store(new MachineStore(std::move(machines), this))
    , m_model(new MachineModel(m_store, this))
{
    loadProtocols();
    createActions();
    setCentralWidget(createContent());
    m_summary = new QLabel(this);
    statusBar()->addWidget(m_summary);
    setupGUI(QSize(900, 600), Keys | StatusBar | Save | Create, QStringLiteral("remoraui.rc"));

    connect(m_list, &MachineList::currentChanged, this, &ManagerWindow::updateCurrent);
    connect(m_list, &MachineList::activated, this, &ManagerWindow::connectMachine);
    connect(m_list, &MachineList::menuRequested, this, &ManagerWindow::showMenu);
    connect(m_store, &MachineStore::changed, this, &ManagerWindow::updateSummary);
    connect(
        m_store,
        &MachineStore::saveFailed,
        this,
        [this] {
            KMessageBox::error(this, i18nc("@info", "Remora could not save the list of machines. Check the free space and the permissions of your settings folder."));
        },
        Qt::QueuedConnection);

    m_list->selectFirst();
    updateCurrent();
    updateSummary();
}

ManagerWindow::~ManagerWindow()
{
    stateGroup().writeEntry("Splitter", m_splitter->saveState());
}

void ManagerWindow::loadProtocols()
{
    const QList<KPluginMetaData> plugins = KPluginMetaData::findPlugins(QStringLiteral("remora"));
    for (const KPluginMetaData &plugin : plugins) {
        // Not owned by this window, which can close before the sessions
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
    // Also closes the session windows
    KStandardAction::quit(qApp, &QApplication::closeAllWindows, actions);

    QAction *newAction =
        createAction(QStringLiteral("new_machine"), QStringLiteral("list-add"), i18nc("@action", "New Machine…"), &ManagerWindow::newMachine);
    actions->setDefaultShortcut(newAction, QKeySequence::New);

    QAction *quickAction =
        createAction(QStringLiteral("quick_connect"), QStringLiteral("network-connect"), i18nc("@action", "Quick Connection…"), &ManagerWindow::quickConnect);
    quickAction->setEnabled(!m_factories.isEmpty());

    QAction *configureAction =
        createAction(QStringLiteral("configure_machine"), QStringLiteral("configure"), i18nc("@action", "Configure…"), &ManagerWindow::configureMachine);
    configureAction->setIconText(i18nc("@action:button", "Configure"));
    actions->setDefaultShortcut(configureAction, Qt::CTRL | Qt::Key_E);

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

    createAction(QStringLiteral("forget_passwords"),
                 QStringLiteral("edit-clear-history"),
                 i18nc("@action:inmenu", "Forget Saved Passwords…"),
                 &ManagerWindow::forgetPasswords);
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
        layout->addWidget(error);
    }

    auto *welcome = new QWidget(content);
    auto *welcomeText = new QLabel(i18nc("@info", "Welcome to Remora. Add a first machine to connect to it."), welcome);
    welcomeText->setAlignment(Qt::AlignCenter);
    welcomeText->setWordWrap(true);
    auto *newButton = new QPushButton(QIcon::fromTheme(QStringLiteral("list-add")), i18nc("@action:button", "New Machine…"), welcome);
    connect(newButton, &QPushButton::clicked, this, &ManagerWindow::newMachine);
    auto *welcomeLayout = new QVBoxLayout(welcome);
    welcomeLayout->addStretch();
    welcomeLayout->addWidget(welcomeText);
    welcomeLayout->addWidget(newButton, 0, Qt::AlignHCenter);
    welcomeLayout->addStretch();

    m_splitter = new QSplitter(content);
    m_list = new MachineList(m_model, m_splitter);
    m_list->addButton(actionCollection()->action(QStringLiteral("new_machine")), Qt::ToolButtonIconOnly);
    m_list->addButton(actionCollection()->action(QStringLiteral("quick_connect")), Qt::ToolButtonTextBesideIcon);
    m_detailPages = new QStackedWidget(m_splitter);
    auto *noSelection = new QLabel(i18nc("@info", "Select a machine to see its details."), m_detailPages);
    noSelection->setAlignment(Qt::AlignCenter);
    noSelection->setWordWrap(true);
    m_details = new MachineDetails(
        {
            actionCollection()->action(QStringLiteral("connect_machine")),
            actionCollection()->action(QStringLiteral("disconnect_machine")),
            actionCollection()->action(QStringLiteral("configure_machine")),
            actionCollection()->action(QStringLiteral("remove_machine")),
        },
        m_detailPages);
    m_detailPages->addWidget(noSelection);
    m_detailPages->addWidget(m_details);
    m_splitter->addWidget(m_list);
    m_splitter->addWidget(m_detailPages);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setStretchFactor(1, 1);
    if (!m_splitter->restoreState(stateGroup().readEntry("Splitter", QByteArray()))) {
        m_splitter->setSizes({280, 620});
    }

    m_pages = new QStackedWidget(content);
    m_pages->addWidget(welcome);
    m_pages->addWidget(m_splitter);
    layout->addWidget(m_pages);
    return content;
}

void ManagerWindow::updateCurrent()
{
    if (const auto machine = m_store->machine(m_list->currentId())) {
        m_details->showMachine(*machine);
        m_detailPages->setCurrentIndex(1);
    } else {
        m_detailPages->setCurrentIndex(0);
    }
    updateActions();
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
    enable("duplicate_machine", selected);
    enable("remove_machine", selected && !active);
    enable("move_up", selected && position > 0);
    enable("move_down", selected && position < last);
    enable("rename_group", !m_list->currentGroup().isEmpty());
    enable("connect_machine", selected && !active && factoryFor(machine->url()) != nullptr);
    enable("disconnect_machine", active);
}

void ManagerWindow::updateSummary()
{
    const qsizetype machines = m_store->machines().size();
    const auto connected = std::count_if(m_sessions.cbegin(), m_sessions.cend(), [](const SessionWindow *window) {
        return window->view() && window->view()->status() == RemoteView::Connected;
    });
    m_summary->setText(i18nc("@info:status %1 is the number of machines, %2 how many are connected",
                             "%1, %2",
                             i18ncp("@info:status", "%1 machine", "%1 machines", machines),
                             i18ncp("@info:status", "%1 connected", "%1 connected", connected)));
    m_pages->setCurrentIndex(machines == 0 ? 0 : 1);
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
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        const Machine edited = dialog->machine();
        KConfigGroup settings = m_store->settings(edited.id);
        dialog->saveSettings(settings);
        m_store->update(edited); // Also writes the settings to the disk
    });
    dialog->open();
}

void ManagerWindow::duplicateMachine()
{
    const auto machine = m_store->machine(m_list->currentId());
    if (!machine) {
        return;
    }
    const QStringList taken = otherNames(QString());
    QString name = i18nc("@item name of a duplicated machine", "%1 (copy)", machine->name);
    for (int copy = 2; taken.contains(name, Qt::CaseInsensitive); ++copy) {
        name = i18nc("@item name of a duplicated machine, %2 is a number from 2", "%1 (copy %2)", machine->name, copy);
    }
    m_list->select(m_store->duplicate(machine->id, name));
}

void ManagerWindow::removeMachine()
{
    const auto machine = m_store->machine(m_list->currentId());
    if (!machine || isActive(machine->id)) {
        return;
    }
    auto *dialog = new KMessageDialog(KMessageDialog::WarningContinueCancel,
                                      xi18nc("@info", "<para>Delete the machine <resource>%1</resource> and its settings?</para>", machine->name),
                                      this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Delete Machine"));
    dialog->setButtons(KStandardGuiItem::del(), KGuiItem(), KStandardGuiItem::cancel());
    const QStringList passwords = savedPasswords(*m_store, *machine);
    if (!passwords.isEmpty()) {
        dialog->setDontAskAgainText(i18nc("@option:check", "Also forget its saved passwords"));
    }
    connect(dialog, &QDialog::finished, this, [this, dialog, passwords, id = machine->id](int result) {
        if (result != KMessageDialog::PrimaryAction || isActive(id)) {
            return;
        }
        if (SessionWindow *window = m_sessions.value(id)) {
            window->close();
        }
        m_store->remove(id);
        if (!passwords.isEmpty() && dialog->isDontAskAgainChecked()) {
            SavedPasswords::forget(passwords, this, [this](const SavedPasswords::Result &forgotten) {
                showForgetErrors(forgotten.errors);
            });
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
    const auto machine = m_store->machine(m_list->currentId());
    if (!machine) {
        return;
    }
    const QString id = machine->id;
    SessionWindow *previous = m_sessions.value(id);
    if (previous && previous->view()) {
        previous->raise();
        previous->activateWindow();
        return;
    }

    SessionWindow *window = createSession(machine->url(), m_store->settings(id));
    if (!window) {
        return;
    }
    window->setWindowTitle(machine->name);
    m_sessions[id] = window;
    if (previous) {
        previous->close(); // Only showed why the last session ended
    }
    connect(window, &SessionWindow::statusChanged, this, [this, id](RemoteView::RemoteStatus status) {
        m_model->setStatus(id, SessionWindow::statusText(status));
        updateActions();
        updateSummary();
    });
    connect(window, &QObject::destroyed, this, [this, id, window] {
        if (m_sessions.value(id) != window) {
            return; // Replaced by a new session
        }
        m_sessions.remove(id);
        m_model->setStatus(id, SessionWindow::statusText(RemoteView::Disconnected));
        updateActions();
        updateSummary();
    });
    window->open();
}

void ManagerWindow::disconnectMachine()
{
    if (SessionWindow *window = m_sessions.value(m_list->currentId())) {
        window->close();
    }
}

void ManagerWindow::quickConnect()
{
    QStringList protocols;
    for (const RemoteViewFactory *factory : std::as_const(m_factories)) {
        protocols.append(factory->scheme());
    }
    auto *dialog = new QuickConnectDialog(protocols, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        const QUrl url = dialog->url();
        KConfigGroup settings =
            Settings::self()->config()->group(QStringLiteral("hostpreferences")).group(url.toDisplayString(QUrl::StripTrailingSlash));
        dialog->saveSecurity(settings);
        if (SessionWindow *window = createSession(url, settings)) {
            window->open();
        }
    });
    dialog->open();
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

RemoteViewFactory *ManagerWindow::factoryFor(const QUrl &url) const
{
    const auto it = std::find_if(m_factories.begin(), m_factories.end(), [&url](const RemoteViewFactory *factory) {
        return factory->supportsUrl(url);
    });
    return it == m_factories.end() ? nullptr : *it;
}

SessionWindow *ManagerWindow::createSession(const QUrl &url, const KConfigGroup &settings) const
{
    RemoteViewFactory *factory = factoryFor(url);
    // Without parent, to have its own place in the task bar
    return factory ? new SessionWindow(factory, url, settings) : nullptr;
}

bool ManagerWindow::isActive(const QString &id) const
{
    const SessionWindow *window = m_sessions.value(id);
    return window && window->view();
}

void ManagerWindow::forgetPasswords()
{
    const QStringList keys = SavedPasswords::keys();
    if (keys.isEmpty()) {
        KMessageBox::information(this, i18nc("@info", "Remora has no saved passwords."));
        return;
    }

    const auto answer = KMessageBox::warningContinueCancelList(this,
                                                               i18nc("@info", "Remora will forget the passwords of these connections:"),
                                                               keys,
                                                               i18nc("@title:window", "Forget Saved Passwords"),
                                                               KGuiItem(i18nc("@action:button", "Forget"), QStringLiteral("edit-delete")));
    if (answer != KMessageBox::Continue) {
        return;
    }

    SavedPasswords::forgetAll(this, [this](const SavedPasswords::Result &result) {
        showForgetErrors(result.errors);
    });
}

void ManagerWindow::showForgetErrors(const QStringList &errors)
{
    if (!errors.isEmpty()) {
        KMessageBox::errorList(this, i18nc("@info", "Some passwords could not be deleted from the keychain:"), errors);
    }
}
