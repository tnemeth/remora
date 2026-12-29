/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sessionwindow.h
 *  \brief   Window of a remote session.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_SESSIONWINDOW_H
#define REMORA_SESSIONWINDOW_H

#include <KConfigGroup>

#include <QDateTime>
#include <QElapsedTimer>
#include <QKeyCombination>
#include <QMainWindow>
#include <QPixmap>
#include <QPointer>
#include <QSize>
#include <QTimer>
#include <QUrl>

#include <memory>
#include <optional>

#include "questions.h"
#include "remoteview.h"
#include "zoommenu.h"

class DisconnectedPage;
class EdgeScroller;
class FilesAccountDialog;
class KMessageDialog;
class KMessageWidget;
class QAction;
class QLabel;
class QMenu;
class QScrollArea;
class QToolButton;
class RemoteViewFactory;
class ServerWatch;
class SessionBar;
class SharedFolderDialog;


/**
 *  \brief Shows one remote session.
 *
 *      Closing it asks for confirmation while connected, then ends the session and deletes the
 *      window. After an error, it stays open to explain it and to reconnect, by itself if the
 *      user has chosen it.
 */
class SessionWindow : public QMainWindow
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the window, without connecting.
     *
     * @param factory   plugin of the protocol
     * @param url       address of the server
     * @param settings  settings of the engine for this machine
     * @param parent    owner of this window
     */
    SessionWindow(RemoteViewFactory *factory, const QUrl &url, const KConfigGroup &settings, QWidget *parent = nullptr);

    /**
     *  \brief Deletes the view without listening to its last signals.
     */
    ~SessionWindow() override;

    /**
     *  \brief Shows the window, then connects: the engine needs the final size and screen.
     */
    void open();

    /**
     *  \brief Ends the session and closes the window, without asking.
     */
    void endSession();

    /**
     *  \brief Connects again in this window, with the account of the last session. Only after
     *         it has ended.
     */
    void reconnect();

    /**
     *  \brief Replaces the session, or the page that explains why it ended, to use the new
     *         settings.
     */
    void restart();

    /**
     *  \brief Gives the address for the next session of this window, when the user has changed
     *         it.
     *
     * @param url      new address
     * @param factory  plugin of another protocol, or a null pointer to keep the current one
     */
    void setNextUrl(const QUrl &url, RemoteViewFactory *factory = nullptr);

    /**
     *  \brief Gives the remote desktop.
     *
     * @return  the view, or a null pointer once the session has ended
     */
    RemoteView *view() const;

    /**
     *  \brief Gives the image of the remote desktop as it is now.
     *
     * @return  the image, null when not connected
     */
    QPixmap screenshot() const;

    /**
     *  \brief Shows or hides the status bar. Full screen never has one.
     *
     * @param shown  whether to show it
     */
    void setStatusBarShown(bool shown);

    /**
     *  \brief Chooses whether the buttons of the bar at the top have texts.
     *
     * @param iconsOnly  whether to always hide the texts, otherwise only when they do not fit
     */
    void setBarIconsOnly(bool iconsOnly);

    /**
     *  \brief Describes the state of a session.
     *
     * @param status  state to describe
     * @return        a short text for the user
     */
    static QString statusText(RemoteConnection::RemoteStatus status);

Q_SIGNALS:
    /**
     *  \brief Emitted when the state of the session changes.
     *
     * @param status  new state
     */
    void statusChanged(RemoteConnection::RemoteStatus status);

    /**
     *  \brief Emitted when a session starts, for the history of the connections. Emitted again
     *         after each reconnection.
     */
    void sessionStarted();

    /**
     *  \brief Emitted when the session is over, after sessionStarted().
     *
     * @param reason  why it is over, empty if the user ended it
     */
    void sessionEnded(const QString &reason);

    /**
     *  \brief Emitted when an attempt of the user failed.
     *
     *      Not emitted for the automatic ones, which can be numerous.
     *
     * @param start   when the attempt started
     * @param reason  why it failed
     */
    void connectionFailed(const QDateTime &start, const QString &reason);

    /**
     *  \brief Emitted when the certificate is not the one accepted before, once it is known
     *         whether the new one is accepted. It comes before the start of the session.
     *
     * @param change  what became of the new certificate
     */
    void certificateChanged(const RemoteConnection::CertificateChange &change);

    /**
     *  \brief Emitted when the user wants to see the main window.
     */
    void managerRequested();

    /**
     *  \brief Emitted when the user does not want to see a question or a warning again.
     */
    void questionStopped();

    /**
     *  \brief Emitted when the user has shown or hidden the status bar from this window.
     *
     *      The choice is for all the sessions.
     *
     * @param shown  whether to show the status bar
     */
    void statusBarToggled(bool shown);

    /**
     *  \brief Emitted when the user wants to see the files of the server.
     *
     * @param address  address of the files
     */
    void filesRequested(const QUrl &address);

protected:
    /**
     *  \brief Follows the full screen, and gives the keyboard back to the remote desktop.
     *
     * @param event  event to check
     */
    void changeEvent(QEvent *event) override;

    /**
     *  \brief Asks for confirmation while connected, otherwise ends the session.
     *
     * @param event  event of the window system
     */
    void closeEvent(QCloseEvent *event) override;

    /**
     *  \brief Follows the height of the messages above the remote desktop.
     *
     * @param watched  one of these messages
     * @param event    event to check
     * @return         whether the event stops here
     */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /**
     *  \brief Creates the view for m_url, and what surrounds it.
     */
    void createView();

    /**
     *  \brief Connects. The window must be visible.
     */
    void start();

    /**
     *  \brief Adds the bar at the top of the remote desktop.
     */
    void createBar();

    /**
     *  \brief Creates the texts of the status bar.
     */
    void createStatusBar();

    /**
     *  \brief Enters or leaves the full screen, on the screen where the window is.
     */
    void toggleFullScreen();

    /**
     *  \brief Adapts the content to the state of the window.
     */
    void updateFullScreen();

    /**
     *  \brief Creates the menu with the key combinations that this computer would keep for
     *         itself, and the text of the clipboard.
     *
     * @return  the menu
     */
    QMenu *createKeysMenu();

    /**
     *  \brief Sends a key combination to the remote desktop.
     *
     * @param keys  keys to press together
     */
    void sendKeys(QKeyCombination keys);

    /**
     *  \brief Presses the keys of each character of the clipboard, for the places where pasting
     *         does not work.
     */
    void typeClipboard();

    /**
     *  \brief Tells whether the whole text was typed.
     *
     * @param skipped  number of characters that could not be typed
     */
    void showTypingResult(int skipped);

    /**
     *  \brief Takes a screenshot now, then asks where to save it.
     */
    void saveScreenshot();

    /**
     *  \brief Lets the user choose, change or stop the shared folder of this session.
     */
    void chooseSharedFolder();

    /**
     *  \brief Changes the shared folder.
     *
     * @param folder    folder in the form of the engine's settings, empty to share nothing
     * @param remember  whether the next sessions share it too
     */
    void shareFolder(const QString &folder, bool remember);

    /**
     *  \brief Asks to open the files of the server. Asks for the SSH account first, if it is
     *         not known.
     */
    void openFiles();

    /**
     *  \brief Shows the size of the remote desktop in the status bar.
     */
    void showResolution();

    /**
     *  \brief Gives the window the size of the remote desktop, or less if the screen is too
     *         small.
     *
     *      Does nothing unless the settings of the server ask for it, or if the user has
     *      resized the window or changed the zoom. With Wayland, a window that would be too
     *      large is maximized.
     */
    void fitToDesktop();

    /**
     *  \brief Gives their final size to the messages and to the remote desktop.
     */
    void settleLayouts();

    /**
     *  \brief Computes how large the remote desktop can be on the screen.
     *
     * @param around  what the window has around the desktop
     * @return        the largest size, at least one pixel
     */
    QSize roomForDesktop(const QSize &around) const;

    /**
     *  \brief Computes the size of the image of a remote desktop.
     *
     * @param desktop  size of the desktop on the screen, without zoom
     * @return         the size with the zoom
     */
    QSize zoomedSize(const QSizeF &desktop) const;

    /**
     *  \brief Computes the size of the window for a remote desktop.
     *
     * @param desktop  size of the desktop on the screen, without zoom
     * @param around   what the window has around the desktop
     * @return         the size, which leaves the borders of the window on the screen
     */
    QSize sizeForDesktop(const QSizeF &desktop, const QSize &around) const;

    /**
     *  \brief Gives the room that the window system takes around the window.
     *
     * @return  the size of the title bar and borders, estimated until they are known
     */
    QSize decorationSize() const;

    /**
     *  \brief Moves the window if it goes beyond the screen. Wayland does not allow it.
     */
    void keepOnScreen();

    /**
     *  \brief Asks whether to end the session.
     */
    void confirmClosing();

    /**
     *  \brief Adapts the window to the state of the session.
     *
     * @param status  new state
     */
    void updateStatus(RemoteConnection::RemoteStatus status);

    /**
     *  \brief Warns the user if the session is not secure, unless the warning is hidden.
     */
    void showSecurity();

    /**
     *  \brief Shows a message of the gateway, or only its beginning if it is long.
     *
     * @param text  message, chosen by the gateway
     */
    void showGatewayMessage(const QString &text);

    /**
     *  \brief Tells what to warn about in this session.
     *
     * @return  the warning, or nothing
     */
    std::optional<Questions::Warning> securityWarning() const;

    /**
     *  \brief Adds the button that hides the warning for good.
     */
    void addHidingChoices();

    /**
     *  \brief Finds the buttons of the warning.
     *
     * @return  the one that opens the choices of addHidingChoices(), and the one that only
     *          closes the warning
     */
    QList<QToolButton *> warningButtons() const;

    /**
     *  \brief Hides the current warning for good.
     *
     * @param scope  whether this is for the server or for its protocol
     */
    void hideSecurityWarning(Questions::Scope scope);

    /**
     *  \brief Remembers an error, and ends the session if it is fatal.
     *
     * @param error  error of the engine
     */
    void handleError(const ConnectionError &error);

    /**
     *  \brief Closes the window or explains what happened, once the connection is over.
     */
    void handleDisconnected();

    /**
     *  \brief Replaces the remote desktop by the page that explains why the session is over.
     *
     * @param error  why it is over
     */
    void endWithError(const ConnectionError &error);

    /**
     *  \brief Ends the session, if any.
     *
     * @param error  why it is over, or nothing if the user ended it
     */
    void releaseView(const std::optional<ConnectionError> &error = std::nullopt);

    /**
     *  \brief Remembers for this server whether to reconnect automatically.
     *
     * @param reconnect  choice of the user
     */
    void setAutoReconnect(bool reconnect);

    /**
     *  \brief Chooses the time before the next automatic attempt.
     *
     * @param error  why the last session is over
     * @return       the time, in seconds, longer after each attempt
     */
    int reconnectDelay(const ConnectionError &error) const;

    /**
     *  \brief Reconnects after some time or, if the server cannot be reached, as soon as it
     *         answers.
     *
     * @param page   page that shows the countdown
     * @param delay  time to wait, in seconds
     */
    void waitToReconnect(DisconnectedPage *page, int delay);

    /**
     *  \brief Cancels waitToReconnect().
     *
     * @param page  page that shows the countdown
     */
    void stopWaiting(DisconnectedPage *page);

    /**
     *  \brief Stops checking whether the server can be reached.
     */
    void stopWatching();

    /**
     *  \brief Finds what to connect to first: the server, or its SSH server.
     *
     * @return  the address, invalid if a gateway or a proxy is in between
     */
    QUrl firstServer() const;

    RemoteViewFactory *m_factory;  /*!< Plugin of the protocol.                 */
    const KConfigGroup m_settings; /*!< Settings of the engine for this server. */
    QUrl m_url;                    /*!< Address of the server.                  */

    /*! Passwords typed but not saved, to reconnect without the user.
     *
     *      Empty unless the user has chosen to reconnect automatically.
     */
    const std::shared_ptr<RemoteConnection::KeptPasswords> m_keptPasswords;

    /*! Zoom that the user has chosen before the last disconnection, to reconnect with it. */
    std::optional<ZoomMenu::Choice> m_zoomChoice;

    bool m_urlReplaced = false;                  /*!< Whether setNextUrl() was used since the session started.       */
    QPointer<KMessageDialog> m_closeQuestion;    /*!< Confirmation before closing, null when closed.                 */
    QPointer<SharedFolderDialog> m_folderDialog; /*!< Choice of the shared folder, null when closed.                 */
    QPointer<FilesAccountDialog> m_filesDialog;  /*!< Question about the SSH account, null when closed.              */
    QPointer<ServerWatch> m_serverWatch;         /*!< Checks the server while waiting to reconnect.                  */
    KMessageWidget *m_securityWarning = nullptr; /*!< Warning above the remote desktop.                              */
    KMessageWidget *m_gatewayMessage = nullptr;  /*!< Message of the gateway, above the remote desktop.              */
    QScrollArea *m_area = nullptr;               /*!< Scroll area of the view.                                       */
    RemoteView *m_view = nullptr;                /*!< Remote desktop, null once the session has ended.               */
    SessionBar *m_bar = nullptr;                 /*!< Bar over the remote desktop.                                   */
    EdgeScroller *m_edgeScroller = nullptr;      /*!< Scrolls with the mouse at an edge, in full screen.             */
    ZoomMenu *m_zoomMenu = nullptr;              /*!< Zoom of the remote desktop.                                    */
    QSize m_fittedSize;                          /*!< Last size given by fitToDesktop(), invalid before.             */
    bool m_isFitting = false;                    /*!< Whether fitToDesktop() is changing the window.                 */
    QTimer m_fitTimer;                           /*!< Calls fitToDesktop() once the messages have their final size.  */
    QAction *m_fullScreenAction = nullptr;       /*!< Enters or leaves the full screen.                              */
    QAction *m_minimizeAction = nullptr;         /*!< Minimizes the window, in full screen.                          */
    QAction *m_statusBarAction = nullptr;        /*!< Shows or hides the status bar.                                 */
    bool m_isFullScreen = false;                 /*!< What the content is adapted to.                                */
    bool m_warningSetAside = false;              /*!< Whether the warning comes back after the full screen.          */
    bool m_statusBarShown = true;                /*!< Whether the user wants the status bar.                         */
    bool m_barIconsOnly = false;                 /*!< Whether the user wants no texts in the bar.                    */
    QList<QAction *> m_connectedActions;         /*!< Those of the bar that need a connected session.                */
    QLabel *m_statusLabel = nullptr;             /*!< State of the session.                                          */
    QLabel *m_keyboardLabel = nullptr;           /*!< Shown while the keyboard is captured.                          */
    QLabel *m_resolutionLabel = nullptr;         /*!< Size of the remote desktop.                                    */
    QLabel *m_protocolLabel = nullptr;           /*!< Protocol.                                                      */
    QLabel *m_serverLabel = nullptr;             /*!< Host and port of the server.                                   */
    std::optional<ConnectionError> m_error;      /*!< Last error of the current session.                             */
    bool m_wasConnected = false;                 /*!< Whether the current session was established.                   */
    bool m_automaticAttempt = false;             /*!< Whether the user did not ask for the current attempt.          */
    QDateTime m_startedAt;                       /*!< Start of the current attempt.                                  */
    QDateTime m_retriedAt;                       /*!< The last reconnect(), until it succeeds.                       */
    QElapsedTimer m_connectedTime;               /*!< Since the last session was established.                        */
    bool m_recovering = false;                   /*!< An established session was lost, and trying again can help.    */
    bool m_reconnectStopped = false;             /*!< Whether the user stopped the attempts, until the next session. */
    unsigned int m_attempts = 0;                 /*!< Automatic attempts since the last stable session.              */
    bool m_detailsShown = false;                 /*!< Whether the page that explains the error shows its details.    */
};


#endif // REMORA_SESSIONWINDOW_H

