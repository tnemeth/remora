/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_MANAGERWINDOW_H
#define REMORA_MANAGERWINDOW_H

#include "model/connectionhistory.h"
#include "model/machinestore.h"

#include <KXmlGuiWindow>

#include <QHash>
#include <QPointer>
#include <QUrl>

#include <functional>
#include <optional>

class MachineDetails;
class MachineDialog;
class MachineList;
class MachineModel;
class QDialog;
class QLabel;
class QSplitter;
class QStackedWidget;
class RemoteViewFactory;
class SessionWindow;


/**
 * Main window: the list of machines, and the details of the selected one.
 * Also keeps track of the sessions, even while it is hidden: closing it only hides it.
 * Shows itself when it has an error or a question for the user.
 */
class ManagerWindow : public KXmlGuiWindow
{
    Q_OBJECT

public:
    explicit ManagerWindow(KSharedConfig::Ptr machines = MachineStore::defaultConfig(), QWidget *parent = nullptr);
    ~ManagerWindow() override;

    /**
     * Adds the machines of a file. Asks what to do with those that are already in the list.
     * Then connects to @p connectTo, unless it is empty or the user cancels. See connectToServer().
     */
    void loadFile(const QString &path, const QString &connectTo = QString());
    /**
     * Connects to a machine by name, or to an address as in the quick connection.
     * Only shows the session if there is already one. Shows an error if @p server is neither.
     */
    void connectToServer(const QString &server);
    /**
     * Deletes a machine by name, without asking. Keeps its passwords and its certificate.
     * Returns why it could not, for the command line, or nothing if it is deleted.
     */
    QString deleteServer(const QString &name);
    /** Shows this window above the others. Selects the machine @p id, unless it is empty. */
    void present(const QString &id = QString());

Q_SIGNALS:
    /** This window is closed and no session window is left. */
    void finished();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void loadProtocols();
    void createActions();
    QAction *createAction(const QString &name, const QString &icon, const QString &text, void (ManagerWindow::*slot)());
    QWidget *createContent();
    void updateCurrent();
    /** Only what the page of the selected machine shows about it. */
    void updateDetails();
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
    /** Shows the session of a machine, or starts one. */
    void connectTo(const QString &id);
    /** Replaces the session of a machine, if there is one, to use its new settings. */
    void connectAgain(const QString &id);
    /** Saves what was edited in m_settingsDialog. */
    void applyDialog();
    void disconnectMachine();
    void quickConnect();
    /** Lets the user choose which passwords and certificates to forget. */
    void forget();
    void showHistory();
    void clearAllHistory();
    /** Asks @p question above @p parent, then calls @p clear. Shows an error if it returns false. */
    void confirmClearing(QWidget *parent, const QString &question, const std::function<bool()> &clear);
    /** Lets the user choose which of the questions and warnings turned off to bring back. */
    void restoreQuestions();
    void updateQuestionsAction();
    /** Asks once for all the connected sessions, then closes everything. */
    void quit();
    void closeEverything();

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
    /** @p id is the machine, if any. Null if no plugin supports the address. */
    SessionWindow *createSession(const QUrl &url, const KConfigGroup &settings, const QString &id = QString());
    /** The settings of the quick connections to an address. */
    static KConfigGroup quickSettings(const QUrl &url);
    /** The protocols of the plugins, as URL schemes. */
    QStringList protocols() const;
    /** Opens a dialog of this window, which must be visible. */
    void openDialog(QDialog *dialog);
    /** Calls @p load if the user accepts @p warning about these @p items, or if there are none. */
    void askToLoad(const QString &warning, const QStringList &items, const std::function<void()> &load);
    void checkFinished();
    /** Whether a machine has a session that is not over. */
    bool isActive(const QString &id) const;
    /** Whether the user wants the history of the connections of a machine. */
    bool isRecorded(const QString &id) const;
    /** Takes keys of SavedPasswords and files of RememberedCertificates. Shows what it could not delete. */
    void forgetEntries(const QStringList &passwords, const QStringList &certificates);

    MachineStore *const m_store;
    ConnectionHistory *const m_history;
    MachineModel *const m_model;
    QList<RemoteViewFactory *> m_factories;
    /** By machine. A session that failed keeps its window, to explain why. */
    QHash<QString, SessionWindow *> m_sessions;
    /** The addresses of all the session windows, quick connections included. */
    QHash<SessionWindow *, QUrl> m_windows;

    QPointer<MachineDialog> m_settingsDialog; ///< Of a machine that exists
    QAction *m_showPreviews = nullptr;
    QAction *m_showSessionStatusBars = nullptr;
    QStackedWidget *m_pages = nullptr;
    QSplitter *m_splitter = nullptr;
    MachineList *m_list = nullptr;
    QStackedWidget *m_detailPages = nullptr;
    MachineDetails *m_details = nullptr;
    QLabel *m_summary = nullptr;
};


#endif // REMORA_MANAGERWINDOW_H

