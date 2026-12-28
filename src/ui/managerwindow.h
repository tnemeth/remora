/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    managerwindow.h
 *  \brief   Main window of Remora, and management of the sessions.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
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
 *  \brief Main window: the list of machines, and the details of the selected one.
 *
 *      Also keeps track of the sessions, even while it is hidden: closing it only hides it.
 *      Shows itself when it has an error or a question for the user.
 */
class ManagerWindow : public KXmlGuiWindow
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the window, without showing it.
     *
     * @param machines  file of the machines, another one in the tests
     * @param parent    owner of this window
     */
    explicit ManagerWindow(KSharedConfig::Ptr machines = MachineStore::defaultConfig(), QWidget *parent = nullptr);

    /**
     *  \brief Remembers the width of the list.
     */
    ~ManagerWindow() override;

    /**
     *  \brief Adds the machines of a file.
     *
     *      Asks what to do with those that are already in the list, and warns about those that
     *      share something or are not secure.
     *
     * @param path       path of the file
     * @param connectTo  server to connect to once the file is loaded, see connectToServer(), or
     *                   an empty text for none
     */
    void loadFile(const QString &path, const QString &connectTo = QString());

    /**
     *  \brief Connects to a machine by name, or to an address as in the quick connection.
     *
     *      Only shows the session if there is already one. Shows an error if the server is
     *      neither.
     *
     * @param server  name of a machine, or address
     */
    void connectToServer(const QString &server);

    /**
     *  \brief Deletes a machine by name, without asking.
     *
     *      Keeps its passwords and its certificate.
     *
     * @param name  name of the machine
     * @return      why it could not be deleted, for the command line, or an empty text if it is
     *              deleted
     */
    QString deleteServer(const QString &name);

    /**
     *  \brief Shows this window above the others.
     *
     * @param id  machine to select, or an empty text to keep the selection
     */
    void present(const QString &id = QString());

Q_SIGNALS:
    /**
     *  \brief Emitted when this window is closed and no session window is left.
     */
    void finished();

protected:
    /**
     *  \brief Hides the window, and checks whether the program can exit.
     *
     * @param event  event of the window system
     */
    void closeEvent(QCloseEvent *event) override;

private:
    /**
     *  \brief Loads the plugins of the engine, one for each protocol.
     */
    void loadProtocols();

    /**
     *  \brief Creates the actions of the menus and buttons.
     */
    void createActions();

    /**
     *  \brief Creates an action of this window.
     *
     * @param name  name of the action, as in remoraui.rc
     * @param icon  name of the icon
     * @param text  text of the action
     * @param slot  what the action does
     * @return      the action
     */
    QAction *createAction(const QString &name, const QString &icon, const QString &text, void (ManagerWindow::*slot)());

    /**
     *  \brief Creates the welcome page, the list and the details.
     *
     * @return  the content of the window
     */
    QWidget *createContent();

    /**
     *  \brief Updates everything that depends on the selected machine.
     */
    void updateCurrent();

    /**
     *  \brief Updates only what the page of the selected machine shows about it.
     */
    void updateDetails();

    /**
     *  \brief Turns off the actions that cannot be used now.
     */
    void updateActions();

    /**
     *  \brief Updates the number of servers in the status bar, and the welcome page.
     */
    void updateSummary();

    /**
     *  \brief Shows the session of the selected machine as it is now. The image is never kept
     *         elsewhere.
     */
    void updatePreview();

    /**
     *  \brief Opens the menu of the selected machine or group.
     *
     * @param globalPosition  where to open the menu, on the screen
     */
    void showMenu(const QPoint &globalPosition);

    /**
     *  \brief Lets the user describe a new machine.
     */
    void newMachine();

    /**
     *  \brief Opens the settings of the selected machine.
     */
    void configureMachine();

    /**
     *  \brief Copies the selected machine.
     */
    void duplicateMachine();

    /**
     *  \brief Asks for a file, then loads it.
     */
    void loadMachines();

    /**
     *  \brief Saves the selected machine to a file.
     */
    void saveMachine();

    /**
     *  \brief Saves all the machines to a file.
     */
    void saveAllMachines();

    /**
     *  \brief Asks for confirmation, then deletes the selected machine.
     *
     *      Also offers to forget the passwords and the certificate that only this machine uses.
     */
    void removeMachine();

    /**
     *  \brief Moves the selected machine one line up.
     */
    void moveUp();

    /**
     *  \brief Moves the selected machine one line down.
     */
    void moveDown();

    /**
     *  \brief Moves the selected machine inside its group.
     *
     * @param rows  number of lines, negative to move up
     */
    void moveBy(int rows);

    /**
     *  \brief Asks for the new name of the selected group.
     */
    void renameGroup();

    /**
     *  \brief Connects to the selected machine.
     */
    void connectMachine();

    /**
     *  \brief Shows the session of a machine, or starts one.
     *
     * @param id  id of the machine
     */
    void connectTo(const QString &id);

    /**
     *  \brief Replaces the session of a machine, if there is one, to use its new settings.
     *
     * @param id  id of the machine
     */
    void connectAgain(const QString &id);

    /**
     *  \brief Saves what was edited in m_settingsDialog.
     */
    void applyDialog();

    /**
     *  \brief Ends the session of the selected machine.
     */
    void disconnectMachine();

    /**
     *  \brief Asks for an address, then connects to it.
     */
    void quickConnect();

    /**
     *  \brief Lets the user choose which passwords and certificates to forget.
     */
    void forget();

    /**
     *  \brief Shows the history of the selected machine.
     */
    void showHistory();

    /**
     *  \brief Asks for confirmation, then erases the history of all the machines.
     */
    void clearAllHistory();

    /**
     *  \brief Asks for confirmation before erasing a history. Shows an error if it is still on
     *         the disk.
     *
     * @param parent    window that asks the question
     * @param question  text of the question
     * @param clear     erases the history, and returns whether it is done
     */
    void confirmClearing(QWidget *parent, const QString &question, const std::function<bool()> &clear);

    /**
     *  \brief Lets the user choose which of the questions and warnings turned off to bring
     *         back.
     */
    void restoreQuestions();

    /**
     *  \brief Turns off the action that restores the questions when there is nothing to
     *         restore.
     */
    void updateQuestionsAction();

    /**
     *  \brief Asks once for all the connected sessions, then closes everything.
     */
    void quit();

    /**
     *  \brief Ends all the sessions and closes this window.
     */
    void closeEverything();

    /**
     *  \brief Adds the machines of a file, and selects the first one.
     *
     * @param entries    machines and settings
     * @param replace    whether to replace the machines of the same name, otherwise the new
     *                   ones get another name
     * @param connectTo  server to connect to, see loadFile()
     */
    void addLoaded(const QList<MachineFile::Entry> &entries, bool replace, const QString &connectTo);

    /**
     *  \brief Asks for a file, then saves machines to it.
     *
     * @param machines  machines to save
     * @param name      suggested file name, without extension
     */
    void saveToFile(const QList<Machine> &machines, const QString &name);

    /**
     *  \brief Finds a machine from its name.
     *
     * @param name  name of the machine, ignoring case
     * @return      the first machine with this name, or nothing
     */
    std::optional<Machine> machineNamed(const QString &name) const;

    /**
     *  \brief Chooses a name that no other machine has.
     *
     * @param name  name of the machine to copy
     * @return      the name of the copy
     */
    QString copyName(const QString &name) const;

    /**
     *  \brief Tells whether a machine of a file is already in the list, with the same settings.
     *
     * @param entry  machine of the file
     * @return       whether there is nothing to load
     */
    bool isUnchanged(const MachineFile::Entry &entry) const;

    /**
     *  \brief Shows an error, without waiting for the user to close the message.
     *
     * @param message  text of the error
     * @param names    servers or files that the error is about
     */
    void showError(const QString &message, const QStringList &names = {});

    /**
     *  \brief Lists the names of all the machines but one.
     *
     * @param id  id of the machine to leave out, or an empty text for none
     * @return    the names
     */
    QStringList otherNames(const QString &id) const;

    /**
     *  \brief Finds the plugin for an address.
     *
     * @param url  address of a server
     * @return     the plugin, or a null pointer if none supports the address
     */
    RemoteViewFactory *factoryFor(const QUrl &url) const;

    /**
     *  \brief Creates the window of a session, without opening it.
     *
     * @param url       address of the server
     * @param settings  settings of the session
     * @param id        id of the machine, or an empty text for a quick connection
     * @return          the window, or a null pointer if no plugin supports the address
     */
    SessionWindow *createSession(const QUrl &url, const KConfigGroup &settings, const QString &id = QString());

    /**
     *  \brief Gives the settings of the quick connections to an address.
     *
     * @param url  address of the server
     * @return     the group with the settings
     */
    static KConfigGroup quickSettings(const QUrl &url);

    /**
     *  \brief Lists the protocols of the plugins.
     *
     * @return  the URL schemes
     */
    QStringList protocols() const;

    /**
     *  \brief Opens a dialog of this window, which is shown first if needed.
     *
     * @param dialog  dialog to open
     */
    void openDialog(QDialog *dialog);

    /**
     *  \brief Warns the user before loading a file.
     *
     * @param warning  text of the warning
     * @param items    servers that the warning is about, without which nothing is asked
     * @param load     what to do if the user accepts
     */
    void askToLoad(const QString &warning, const QStringList &items, const std::function<void()> &load);

    /**
     *  \brief Emits finished() if no window is left.
     */
    void checkFinished();

    /**
     *  \brief Tells whether a machine has a session that is not over.
     *
     * @param id  id of the machine
     * @return    whether there is a session, connected or not yet
     */
    bool isActive(const QString &id) const;

    /**
     *  \brief Tells whether the user wants the history of the connections of a machine.
     *
     * @param id  id of the machine
     * @return    whether to record the next connections
     */
    bool isRecorded(const QString &id) const;

    /**
     *  \brief Deletes passwords and certificates. Shows what it could not delete.
     *
     * @param passwords     keys of SavedPasswords
     * @param certificates  files of RememberedCertificates
     */
    void forgetEntries(const QStringList &passwords, const QStringList &certificates);

    MachineStore *const m_store;            /*!< Machines.                       */
    ConnectionHistory *const m_history;     /*!< History of the connections.     */
    MachineModel *const m_model;            /*!< Machines, for the list.         */
    QList<RemoteViewFactory *> m_factories; /*!< Plugins, one for each protocol. */

    /*! By machine.
     *
     *      A session that failed keeps its window, to explain why.
     */
    QHash<QString, SessionWindow *> m_sessions;
    /*! The addresses of all the session windows, quick connections included. */
    QHash<SessionWindow *, QUrl> m_windows;

    QPointer<MachineDialog> m_settingsDialog;   /*!< Settings of a machine that exists, null when closed. */
    QAction *m_showPreviews = nullptr;          /*!< Whether to show the previews.                        */
    QAction *m_showSessionStatusBars = nullptr; /*!< Whether the sessions have a status bar.              */
    QAction *m_toolbarIconsOnly = nullptr;      /*!< Whether the buttons of the details have no texts.    */
    QAction *m_barIconsOnly = nullptr;          /*!< Whether the bar of the sessions has no texts.        */
    QStackedWidget *m_pages = nullptr;          /*!< Welcome page, or list and details.                   */
    QSplitter *m_splitter = nullptr;            /*!< List and details.                                    */
    MachineList *m_list = nullptr;              /*!< List of the machines.                                */
    QStackedWidget *m_detailPages = nullptr;    /*!< Nothing selected, or details.                        */
    MachineDetails *m_details = nullptr;        /*!< Details of the selected machine.                     */
    QLabel *m_summary = nullptr;                /*!< Number of servers, in the status bar.                */
};


#endif // REMORA_MANAGERWINDOW_H

