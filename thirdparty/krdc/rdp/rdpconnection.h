/*
    SPDX-FileCopyrightText: 2002 Arend van Beelen jr. <arend@auton.nl>
    SPDX-FileCopyrightText: 2007 Urs Wolfer <uwolfer@kde.org>
    SPDX-FileCopyrightText: 2023 Arjen Hiemstra <ahiemstra@heimr.nl>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef RDPCONNECTION_H
#define RDPCONNECTION_H

#include "rdphostsettings.h"
#include "rdpsession.h"
#include "remoteconnection.h"

#include <QHash>
#include <QPoint>

#include <memory>
#include <optional>

#define TCP_PORT_RDP 3389

class RdpConnection : public RemoteConnection
{
    Q_OBJECT

public:
    RdpConnection(const QUrl &url, const KConfigGroup &configGroup);
    ~RdpConnection() override;

    bool supportsScaling() const override;
    bool supportsLocalCursor() const override;
    bool supportsViewOnly() const override;
    bool supportsClipboardSharing() const override;
    bool supportsFolderSharing() const override;
    QString sharedFolder() const override;
    void setSharedFolder(const QString &folder) override;
    Encryption encryption() const override;

    QSize framebufferSize() const override;
    void withFramebuffer(const std::function<void(const QImage &)> &use) override;

    /** Framebuffer pixels per device independent pixel of the local screen. */
    qreal outputScale() const;
    /** The monitors of the remote desktop, known once sessionStarted() was emitted. */
    QList<RdpSession::MonitorGeometry> monitors() const;
    /** Asks the server for another desktop size, if the resolution follows the window. */
    void requestResize(const QSize &size);

    /** Sends the state of the lock keys. */
    void syncKeyState();
    /** Whether to send typed characters instead of key positions. */
    bool sendsText() const;
    /** Types characters composed with dead keys, the Compose key or an input method. */
    void sendComposedText(const QString &text);

    void sendMouseEvent(QMouseEvent *event) override;
    void sendWheelEvent(QWheelEvent *event) override;

    /** Answers certificateConfirmationRequested(). To refuse, call cancel(). */
    void acceptCertificate(bool remember);
    /** Answers gatewayConsentRequested(). To decline, call cancel(). */
    void acceptGatewayConsent();

    RdpHostSettings *hostSettings() override;
    void updateConfiguration() override;

Q_SIGNALS:
    /** Emitted when the remote desktop is ready, before the status changes to Connected. */
    void sessionStarted();
    /** Emitted when the server moved its cursor. It does not report the pointer's movement here. */
    void cursorPositionChanged(QPoint position);

    /** Answer with acceptCertificate() or cancel(). */
    void certificateConfirmationRequested(const QString &title, const QString &question, const QString &details);
    /** The gateway's terms have to be accepted. Answer with acceptGatewayConsent() or cancel(). */
    void gatewayConsentRequested(const QString &message);

protected:
    bool startConnection() override;
    void startQuittingConnection() override;

    void handleKeyEvent(QKeyEvent *event) override;
    bool typeCharacter(char32_t character) override;
    void handleLocalClipboardChanged(const QMimeData *data) override;

private:
    QSize initialSize() const;
    void readLoginPassword();
    void readOutputScaleFactors();
    void readGatewayPassword();
    void readProxyPassword();
    void startSession();
    void refuseServerAddress(const QString &message);

    void askForLogin();
    // Connects again with another login, as the saved one was rejected
    void askForLoginAgain();
    LoginRequest loginRequest();
    // Before the session starts, as FreeRDP has no way to ask for this one
    void askForProxyPassword();
    // Connects again with another password, as the proxy refused the last one
    void askForProxyPasswordAgain();
    LoginRequest proxyLoginRequest() const;
    void setProxyPassword(const QString &password, bool savePassword);
    ConnectionError proxyLoginError() const;
    void onProxyAnswered(RdpProxy::Answer answer);
    void storeProxyPassword();
    void setLogin(const Login &login, bool savePassword);
    QString passwordKey() const;
    QString gatewayPasswordKey() const;
    QString proxyPasswordKey() const;
    QString gatewayMessageKey() const;

    void onGatewayAuthRequested(const QString &user, const QString &domain);
    void onVerifyCertificate(const QString &certificate, bool gateway);
    void onVerifyChangedCertificate(const QString &oldCertificate, const QString &newCertificate, const QString &newFingerprint, bool gateway);
    void onCertificateRefused(const QString &reason, const QString &details, const QString &changedFingerprint, bool gateway);
    void confirmCertificate(const QString &title, const QString &question, const QString &details);
    void onLogonError(const QString &error);
    void handleError(unsigned int error);
    void updateClipboardExchange();

    void sendKeyAsText(QKeyEvent *event);
    bool sendTextOf(const QKeyEvent *event);
    static quint32 usScanCode(const QKeyEvent *event);

    QString m_user;
    QString m_domain;
    QString m_password;
    bool m_savePassword = false;
    bool m_passwordTyped = false; // and not saved
    bool m_keptPasswordRefused = false; // It was only in memory
    bool m_passwordFromWallet = false;
    bool m_retryLogin = false;
    ConnectionError m_retryLoginError;
    Login m_enteredGatewayLogin;
    bool m_saveGatewayPassword = false;
    QString m_gatewayMessage; // to accept
    QString m_proxyKey; // The proxy and account of the password below, which no other one may get
    std::optional<QString> m_proxyPassword;
    bool m_proxyPasswordRead = false; // Saved or kept in memory, not typed for this connection
    bool m_saveProxyPassword = false;
    bool m_proxyPasswordTyped = false; // and not saved
    bool m_savedProxyPasswordRefused = false; // It was in the keychain
    bool m_proxyRefusedLogin = false; // A better reason than the error of FreeRDP
    bool m_retryProxyLogin = false;

    std::unique_ptr<RdpHostSettings> m_hostSettings;
    std::shared_ptr<RdpSession> m_session;
    QString m_sharedFolder;

    // The scan code sent for each key held down by its own scan code, 0 if none was sent
    QHash<quint32, quint32> m_sentScanCodes;
};

#endif
