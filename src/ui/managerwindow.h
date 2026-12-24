/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "model/machinestore.h"

#include <KXmlGuiWindow>

#include <QHash>
#include <QUrl>

#include <optional>

class MachineDetails;
class MachineList;
class MachineModel;
class QLabel;
class QSplitter;
class QStackedWidget;
class RemoteViewFactory;
class SessionWindow;

/** Main window: the list of machines, and the details of the selected one. */
class ManagerWindow : public KXmlGuiWindow
{
    Q_OBJECT

public:
    explicit ManagerWindow(KSharedConfig::Ptr machines = MachineStore::defaultConfig(), QWidget *parent = nullptr);
    ~ManagerWindow() override;

    /**
     * Adds the machines of a file. Asks what to do with those that are already in the list.
     * Then connects to the machine named @p connectTo, unless it is empty or the user cancels.
     */
    void loadFile(const QString &path, const QString &connectTo = QString());
    /** Shows an error if no machine has this name. */
    void connectToName(const QString &name);

private:
    void loadProtocols();
    void createActions();
    QAction *createAction(const QString &name, const QString &icon, const QString &text, void (ManagerWindow::*slot)());
    QWidget *createContent();
    void updateCurrent();
    void updateActions();
    void updateSummary();
    /** Shows the session of the selected machine as it is now. The image is never kept elsewhere. */
    void updatePreview();
    void showMenu(const QPoint &globalPosition);

    void newMachine();
    void configureMachine();
    void duplicateMachine();
    void loadMachines();
    void saveMachine();
    void saveAllMachines();
    void removeMachine();
    void moveUp();
    void moveDown();
    void moveBy(int rows);
    void renameGroup();
    void connectMachine();
    void disconnectMachine();
    void quickConnect();
    void forgetPasswords();
    void forgetCertificates();

    /** Adds machines, or replaces those of the same name, and selects the first one. See loadFile(). */
    void addLoaded(const QList<MachineFile::Entry> &entries, bool replace, const QString &connectTo);
    /** Asks for a file, then saves these machines to it. @p name is the suggested file name. */
    void saveToFile(const QList<Machine> &machines, const QString &name);
    std::optional<Machine> machineNamed(const QString &name) const;
    /** A name for a copy that no other machine has. */
    QString copyName(const QString &name) const;
    /** Whether a machine of the list is the same as @p entry, settings included. */
    bool isUnchanged(const MachineFile::Entry &entry) const;
    /** Does not wait for the user to close the message. */
    void showError(const QString &message, const QStringList &names = {});
    /** The names of all the machines but one. */
    QStringList otherNames(const QString &id) const;
    RemoteViewFactory *factoryFor(const QUrl &url) const;
    /** Null if no plugin supports the address. */
    SessionWindow *createSession(const QUrl &url, const KConfigGroup &settings) const;
    /** Whether a machine has a session that is not over. */
    bool isActive(const QString &id) const;
    void showForgetErrors(const QStringList &errors);

    MachineStore *const m_store;
    MachineModel *const m_model;
    QList<RemoteViewFactory *> m_factories;
    /** By machine. A session that failed keeps its window, to explain why. */
    QHash<QString, SessionWindow *> m_sessions;

    QAction *m_showPreviews = nullptr;
    QStackedWidget *m_pages = nullptr;
    QSplitter *m_splitter = nullptr;
    MachineList *m_list = nullptr;
    QStackedWidget *m_detailPages = nullptr;
    MachineDetails *m_details = nullptr;
    QLabel *m_summary = nullptr;
};
