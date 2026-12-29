/*
    SPDX-FileCopyrightText: 2007-2013 Urs Wolfer <uwolfer@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef VNCCONNECTION_H
#define VNCCONNECTION_H

#include "remoteconnection.h"
#include "vncclientthread.h"
#include "vnchostsettings.h"

#include <QDeadlineTimer>
#include <QHash>

#include <memory>

class VncConnection : public RemoteConnection
{
    Q_OBJECT

public:
    VncConnection(const QUrl &url, const KConfigGroup &configGroup);
    ~VncConnection() override;

    bool supportsScaling() const override;
    bool supportsLocalCursor() const override;
    bool supportsViewOnly() const override;
    bool supportsClipboardSharing() const override;
    bool supportsRefresh() const override;
    void refresh() override;
    Encryption encryption() const override;

    QSize framebufferSize() const override;
    void withFramebuffer(const std::function<void(const QImage &)> &use) override;

    void sendMouseEvent(QMouseEvent *event) override;
    void sendWheelEvent(QWheelEvent *event) override;

    /** Whether the server draws its cursor into the framebuffer, instead of sending the shape with cursorChanged(). */
    void setServerDrawsCursor(bool serverDraws);

    /** Whether the remote desktop follows the size of the window. */
    bool resizesDesktop() const;
    /** Asks the server for another desktop size, if resizesDesktop(). */
    void requestDesktopSize(const QSize &size);

    /** Answers certificateConfirmationRequested(). To refuse, call cancel(). */
    void acceptCertificate(bool remember);
    /** Answers readableLoginConfirmationRequested(). To refuse, call cancel(). */
    void acceptReadableLogin();

    VncHostSettings *hostSettings() override;
    void updateConfiguration() override;

Q_SIGNALS:
    /** Emitted when the server takes requestDesktopSize(), though it may still refuse a size. */
    void desktopResizable();
    /** Emitted when something else than this connection moved the remote cursor, in framebuffer pixels. */
    void cursorMoved(const QPoint &position);
    /** Emitted when the server certificate is unknown. Answer with acceptCertificate() or cancel(). */
    void certificateConfirmationRequested(const QString &title, const QString &question, const QString &details);
    /**
     * Emitted when others on the network could read the user name and the password.
     * Answer with acceptReadableLogin() or cancel().
     */
    void readableLoginConfirmationRequested();

protected:
    bool startConnection() override;
    void startQuittingConnection() override;

    void handleKeyEvent(QKeyEvent *event) override;
    bool typeCharacter(char32_t character) override;
    void handleLocalClipboardChanged(const QMimeData *data) override;

private:
    void updateImage();
    void setCut(const QString &text);
    void requestPassword(bool includingUsername, bool readable, bool rejected);
    void readPassword(bool includingUsername, bool rejected);
    void confirmCertificate(const QByteArrayList &certificate);
    void askForPassword(bool includingUsername, bool rejected);
    void requestKeyPassphrase(const QString &keyFile, bool rejected);
    void askForKeyPassphrase(const QString &keyFile, const QString &error, bool save);
    void storeKeyPassphrase();
    // The same for all the accounts of the server
    QString keyPassphraseKey() const;
    void outputErrorMessage(VncClientThread::FailureReason reason, const QString &details);

    VncClientThread *m_vncThread;
    std::unique_ptr<VncHostSettings> m_hostSettings;
    int m_serverPort; // m_port becomes the local one of the SSH tunnel, which changes each time
    bool m_initDone = false;
    Encryption m_encryption = Encryption::Unknown;
    VncServerCertificate::Chain m_unknownCertificate; // while the user is asked about it
    QSize m_framebufferSize;
    QSize m_requestedDesktopSize; // invalid until the server takes requests

    bool m_firstPasswordTry = true;
    bool m_savePassword = false;
    bool m_keepPassword = false; // last choice to save it, for the next try
    bool m_readableLoginAccepted = false;
    std::function<void()> m_onReadableLoginAccepted;
    QString m_username;
    QString m_password;
    QString m_walletPassword; // null unless it was tried

    // Of the client certificate
    QString m_typedPassphrase; // null unless the user typed it
    bool m_savePassphrase = false;
    bool m_storedPassphraseTried = false; // saved, or kept in memory

    QDeadlineTimer m_ignoreCursorMoves; // Krfb reports the moves made here too, a bit later
    int m_buttonMask = 0;
    int m_wheelRemainderV = 0;
    int m_wheelRemainderH = 0;
    int m_scrollMultiplier = 1;
    struct PressedKey {
        rfbKeySym keysym = 0;
        quint32 keycode = 0;
    };
    QHash<quint32, PressedKey> m_pressedKeys; // by native scan code, to release what was pressed
};

#endif
