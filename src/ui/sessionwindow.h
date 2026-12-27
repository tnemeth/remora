/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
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
#include <QUrl>

#include <memory>
#include <optional>

#include "questions.h"
#include "remoteview.h"

class DisconnectedPage;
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
 * Shows one remote session. Closing it asks for confirmation while connected, then ends the
 * session and deletes the window. After an error, it stays open to explain it and to reconnect,
 * by itself if the user has chosen it.
 */
class SessionWindow : public QMainWindow
{
    Q_OBJECT

public:
    /** @p settings are the engine's settings for this machine. */
    SessionWindow(RemoteViewFactory *factory, const QUrl &url, const KConfigGroup &settings, QWidget *parent = nullptr);
    ~SessionWindow() override;

    /** Shows the window, then connects: the engine needs the final size and screen. */
    void open();

    /** Ends the session and closes the window, without asking. */
    void endSession();

    /** Connects again in this window, with the account of the last session. Only after it has ended. */
    void reconnect();

    /** Replaces the session, or the page that explains why it ended, to use the new settings. */
    void restart();

    /**
     * The address for the next session of this window, when the user has changed it.
     * @p factory is for another protocol. Null keeps the current one.
     */
    void setNextUrl(const QUrl &url, RemoteViewFactory *factory = nullptr);

    /** Null once the session has ended. */
    RemoteView *view() const;

    /** The remote desktop as it is now. Null when not connected. */
    QPixmap screenshot() const;

    /** Full screen never has a status bar. */
    void setStatusBarShown(bool shown);

    static QString statusText(RemoteConnection::RemoteStatus status);

Q_SIGNALS:
    void statusChanged(RemoteConnection::RemoteStatus status);
    /** For the history of the connections. Emitted again after each reconnection. */
    void sessionStarted();
    /** Follows sessionStarted(). @p reason is empty if the user ended the session. */
    void sessionEnded(const QString &reason);
    /** An attempt of the user failed. Not emitted for the automatic ones, which can be numerous. */
    void connectionFailed(const QDateTime &start, const QString &reason);
    /** The user wants to see the main window. */
    void managerRequested();
    /** The user does not want to see a question or a warning again. */
    void questionStopped();
    /** The user has shown or hidden the status bar from this window. The choice is for all the sessions. */
    void statusBarToggled(bool shown);
    /** The user wants to see the files of the server, which are at this address. */
    void filesRequested(const QUrl &address);

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    /** Creates the view for m_url, and what surrounds it. */
    void createView();
    /** Connects. The window must be visible. */
    void start();
    /** Adds the bar at the top of the remote desktop. */
    void createBar();
    void createStatusBar();
    /** Uses the screen where the window is. */
    void toggleFullScreen();
    /** Adapts the content to the state of the window. */
    void updateFullScreen();
    /** The key combinations that this computer would keep for itself, and the text of the clipboard. */
    QMenu *createKeysMenu();
    void sendKeys(QKeyCombination keys);
    /** Presses the keys of each character, for the places where pasting does not work. */
    void typeClipboard();
    void showTypingResult(int skipped);
    /** Takes a screenshot now, then asks where to save it. */
    void saveScreenshot();
    /** Lets the user choose, change or stop the shared folder of this session. */
    void chooseSharedFolder();
    void shareFolder(const QString &folder, bool remember);
    /** Asks for the SSH account first, if it is not known. */
    void openFiles();
    void showResolution();
    void confirmClosing();
    void updateStatus(RemoteConnection::RemoteStatus status);
    void showSecurity();
    /** Shows @p text, or only its beginning if it is long. The gateway chooses it. */
    void showGatewayMessage(const QString &text);
    /** What to warn about in this session, if anything. */
    std::optional<Questions::Warning> securityWarning() const;
    /** Adds the button that hides the warning for good. */
    void addHidingChoices();
    /** The buttons of the warning: the one that opens these choices, and the one that only closes it. */
    QList<QToolButton *> warningButtons() const;
    void hideSecurityWarning(Questions::Scope scope);
    void handleError(const ConnectionError &error);
    void handleDisconnected();
    void endWithError(const ConnectionError &error);
    /** Ends the session, if any. Without @p error, the user ended it. */
    void releaseView(const std::optional<ConnectionError> &error = std::nullopt);
    /** Remembers the choice for this server. */
    void setAutoReconnect(bool reconnect);
    /** How many seconds to wait before the next automatic attempt. */
    int reconnectDelay(const ConnectionError &error) const;
    /** Reconnects after @p delay seconds or, if the server cannot be reached, as soon as it answers. */
    void waitToReconnect(DisconnectedPage *page, int delay);
    void stopWaiting(DisconnectedPage *page);
    void stopWatching();
    /** What to connect to first: the server, or its SSH server. Invalid if a gateway or a proxy is in between. */
    QUrl firstServer() const;

    RemoteViewFactory *m_factory;
    const KConfigGroup m_settings;
    QUrl m_url;
    /** Typed but not saved, to reconnect without the user. Empty unless the user has chosen to reconnect automatically. */
    const std::shared_ptr<RemoteConnection::KeptPasswords> m_keptPasswords;
    bool m_urlReplaced = false; ///< By setNextUrl(), since the session started
    QPointer<KMessageDialog> m_closeQuestion;
    QPointer<SharedFolderDialog> m_folderDialog;
    QPointer<FilesAccountDialog> m_filesDialog;
    QPointer<ServerWatch> m_serverWatch; ///< While waiting to reconnect
    KMessageWidget *m_securityWarning = nullptr;
    KMessageWidget *m_gatewayMessage = nullptr;
    QScrollArea *m_area = nullptr;
    RemoteView *m_view = nullptr;
    SessionBar *m_bar = nullptr;
    QAction *m_fullScreenAction = nullptr;
    QAction *m_minimizeAction = nullptr;
    QAction *m_statusBarAction = nullptr;
    bool m_isFullScreen = false; ///< What the content is adapted to
    bool m_warningSetAside = false; ///< Until the end of the full screen
    bool m_statusBarShown = true;
    QList<QAction *> m_connectedActions; ///< Those of the bar that need a connected session
    QLabel *m_statusLabel = nullptr;
    QLabel *m_keyboardLabel = nullptr;
    QLabel *m_resolutionLabel = nullptr;
    QLabel *m_protocolLabel = nullptr;
    QLabel *m_serverLabel = nullptr;
    std::optional<ConnectionError> m_error;
    bool m_wasConnected = false;
    bool m_automaticAttempt = false; ///< Not asked by the user
    QDateTime m_startedAt; ///< The current attempt
    QDateTime m_retriedAt; ///< The last reconnect(), until it succeeds
    QElapsedTimer m_connectedTime; ///< Since the last session was established
    bool m_recovering = false; ///< An established session was lost, and trying again can help
    bool m_reconnectStopped = false; ///< By the user, until the next session
    unsigned int m_attempts = 0; ///< Automatic ones, since the last stable session
    bool m_detailsShown = false; ///< In the page that explains the error
};


#endif // REMORA_SESSIONWINDOW_H

