/*
    SPDX-FileCopyrightText: 2007-2013 Urs Wolfer <uwolfer@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef VNCCLIENTTHREAD_H
#define VNCCLIENTTHREAD_H

#include "remoteview.h"
#include "vncquality.h"
#include "vncservercertificate.h"

#include <QByteArrayList>
#include <QImage>
#include <QPoint>
#include <QRegion>
#include <QSize>
#include <QTemporaryFile>
#include <QThread>

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

extern "C" {
#include <rfb/rfbclient.h>
}

struct addrinfo;

class ClientEvent
{
public:
    virtual ~ClientEvent();

    virtual bool fire(rfbClient *) = 0;
    virtual bool flushOnStop() const
    {
        return false;
    }
};

class ServerDrawsCursorEvent : public ClientEvent
{
public:
    explicit ServerDrawsCursorEvent(bool serverDraws)
        : m_serverDraws(serverDraws)
    {
    }

    bool fire(rfbClient *) override;

private:
    bool m_serverDraws;
};

class UpdateQualityEvent : public ClientEvent
{
public:
    explicit UpdateQualityEvent(const VncQualitySettings &settings)
        : m_settings(settings)
    {
    }

    bool fire(rfbClient *) override;

private:
    VncQualitySettings m_settings;
};

class KeyClientEvent : public ClientEvent
{
public:
    KeyClientEvent(int key, quint32 keycode, int pressed)
        : m_key(key)
        , m_keycode(keycode)
        , m_pressed(pressed)
    {
    }

    bool fire(rfbClient *) override;
    bool flushOnStop() const override
    {
        return !m_pressed;
    }

private:
    int m_key;
    quint32 m_keycode; // XT scan code for QEMU extended key events, or 0
    int m_pressed;
};

class PointerClientEvent : public ClientEvent
{
public:
    /** @p isMove tells that no button changed since the previous event. */
    PointerClientEvent(int x, int y, int buttonMask, bool isMove)
        : m_x(x)
        , m_y(y)
        , m_buttonMask(buttonMask)
        , m_isMove(isMove)
    {
    }

    bool fire(rfbClient *) override;

    bool isMove() const
    {
        return m_isMove;
    }
    void moveTo(int x, int y)
    {
        m_x = x;
        m_y = y;
    }

private:
    int m_x;
    int m_y;
    int m_buttonMask;
    bool m_isMove;
};

class ClientCutEvent : public ClientEvent
{
public:
    explicit ClientCutEvent(const QString &text)
        : text(text)
    {
    }

    bool fire(rfbClient *) override;

private:
    QString text;
};

class VncClientThread : public QThread
{
    Q_OBJECT

public:
    enum ColorDepth {
        bpp32,
        bpp16,
        bpp8,
    };
    Q_ENUM(ColorDepth)

    // Why the connection failed
    enum class FailureReason {
        ServerNotFound,
        ConnectionRefused,
        NoResponse,
        NetworkUnreachable,
        CouldNotConnect,
        AuthenticationFailed,
        TooManyAuthenticationTries,
        UnsupportedAuthenticationType,
        ServerClosedConnection,
        ConnectionInterrupted,
        EncryptionNotOffered,
        CertificateNotOffered, // Encrypted, but nothing proves who the server is
        EncryptionFailed,
        AuthorityUnreadable,
        UnknownCertificate,
        ChangedCertificate, // Not the one that the user accepted before
        WrongCertificateName,
        ExpiredCertificate,
        CertificateNotYetValid,
        ClientCertificateUnreadable,
        ClientKeyUnreadable,
        ClientKeyEncrypted,
        ClientKeyMismatch,
    };
    Q_ENUM(FailureReason)

    struct FrameUpdate {
        QRegion dirtyRegion;
        QSize size;
    };

    struct EncryptionSettings {
        bool required = false; // With a server certificate
        QString serverName; // The certificate is for this name, not for an SSH tunnel
        QString authorityFile;
        QString clientCertificateFile;
        QString clientKeyFile;
        bool askIfUnknown = false; // With certificateRequest(), instead of refusing
        VncServerCertificate::Chain rememberedCertificate; // Trusted whatever its authority and name
    };

    explicit VncClientThread(QObject *parent = nullptr);
    ~VncClientThread() override;
    FrameUpdate takePendingUpdate();
    template<typename Fn>
    void withImage(Fn &&fn)
    {
        std::scoped_lock locker(m_imageMutex);
        fn(std::as_const(m_image));
    }
    void stop();
    void shutdownWrite();
    void setHost(const QString &host);
    void setPort(int port);
    void setQualitySettings(VncColorDepth colorDepth, const VncQualitySettings &settings);
    void updateQualitySettings(const VncQualitySettings &settings);
    /** Call it before start(). */
    void setEncryptionSettings(const EncryptionSettings &settings);
    void provideCredentials(const QString &password, const QString &username = QString());
    void cancelCredentials();
    /** Answers certificateRequest(). */
    void provideCertificateAnswer(bool accepted);
    /** Whether the server draws its cursor into the image, instead of sending the shape with gotCursor(). */
    void setServerDrawsCursor(bool serverDraws);
    /** Asks the server for another desktop size, in pixels. Nothing happens if it cannot change it. */
    void requestDesktopSize(const QSize &size);

    ColorDepth colorDepth() const;

Q_SIGNALS:
    void imageUpdated();
    void gotCut(const QString &text);
    void gotCursor(const QImage &image, const QPoint &hotspot);
    /** Emitted when the server may never show a cursor. */
    void localCursorNeeded();
    /** @p readable means that others on the network could read what is sent. */
    /** @param rejected whether the server rejected the previous password, rather than the connection being lost */
    void passwordRequest(bool includingUsername, bool readable, bool rejected);
    /** The server certificate, a VncServerCertificate::Chain, is unknown. */
    void certificateRequest(const QByteArrayList &certificate);
    void outputErrorMessage(VncClientThread::FailureReason reason, const QString &details);

    void clientConnected(RemoteView::Encryption encryption);

public Q_SLOTS:
    void mouseEvent(int x, int y, int buttonMask);
    void keyEvent(int key, quint32 keycode, bool pressed);
    void clientCut(const QString &text);

protected:
    void run() override;

private:
    void setClientColorDepth(rfbClient *cl, ColorDepth cd);
    void setColorDepth(ColorDepth colorDepth);

    // These static methods are callback functions for libvncclient. Each
    // of them calls back into the corresponding member function via some
    // TLS-based logic.
    static rfbBool newclientStatic(rfbClient *cl);
    static void updatefbStaticPartial(rfbClient *cl, int x, int y, int w, int h);
    static void updateFbStaticFinished(rfbClient *cl);
    static void cuttextStatic(rfbClient *cl, const char *text, int textlen);
    static void cuttextUtf8Static(rfbClient *cl, const char *text, int textlen);
    static char *passwdHandlerStatic(rfbClient *cl);
    static rfbCredential *credentialHandlerStatic(rfbClient *cl, int credentialType);
    static void outputHandlerStatic(const char *format, ...);
    static void cursorShapeHandlerStatic(rfbClient *cl, int xhot, int yhot, int width, int height, int bpp);

    // Member functions corresponding to the above static methods.
    rfbBool newclient();
    void updatefbPartial(int x, int y, int w, int h);
    void updatefbFinished();
    void cuttext(const char *text, int textlen, bool utf8);
    char *passwdHandler();
    rfbCredential *credentialHandler(int credentialType);
    void outputHandler(const char *format, va_list args);

    rfbCredential *certificateCredential();

    bool waitForCredentials(bool includingUsername, bool readable, QString &password, QString &username);

    bool isEncryptedWithCertificate() const;
    // Whether the login would be sent as is, or with a protection that is easy to break.
    bool isLoginReadable() const;
    // Returns false, after reporting why, if the settings require more than what the server negotiated.
    bool checkEncryption();
    // Returns false, after reporting why, if the server does not show the certificate that the user accepted.
    bool checkAcceptedCertificate();
    // After a failure. Returns true to try again, with the certificate just refused or without the one accepted before.
    bool reconsiderCertificate();
    bool waitForCertificateAnswer();

    enum class CredentialState {
        Idle,
        Waiting,
        Provided,
        Canceled,
    };

    std::unique_ptr<uint8_t[]> m_frameBuffer; // private to libvncclient on this thread
    std::mutex m_imageMutex;
    QImage m_image; // owning copy shared with the GUI under m_imageMutex
    QRegion m_dirtyRegion; // accumulated damage for the GUI under m_imageMutex
    bool m_updatePending = false;
    QRegion m_frameDirtyRegion; // worker-only damage for the in-progress RFB update
    bool m_frameReallocated = false;
    rfbClient *cl;
    struct DnsLookup;
    std::shared_ptr<DnsLookup> m_dnsLookup; // active getaddrinfo() worker state, guarded by m_mutex
    int m_stopSocket = -1; // duplicate of cl->sock for stop(), as libvncclient may close its own at any time
    QString m_host;
    std::mutex m_credentialMutex;
    std::condition_variable m_credentialCondition;
    CredentialState m_credentialState = CredentialState::Idle;
    QString m_password;
    QString m_username;
    bool m_credentialsCanceled = false;
    std::optional<bool> m_certificateAnswer; // guarded by m_credentialMutex
    VncServerCertificate::Chain m_acceptedCertificate; // the only one trusted, unless empty
    VncServerCertificate::Chain m_refusedCertificate; // in the current connection attempt
    std::unique_ptr<QTemporaryFile> m_trustFile; // libvncclient reads m_acceptedCertificate from it
    int m_port = 0;
    bool m_serverDrawsCursor = false;
    QSize m_requestedDesktopSize; // not sent yet, empty if there is none
    std::mutex m_mutex; // protects m_host, m_port, m_serverDrawsCursor, m_stopSocket, m_requestedDesktopSize, and m_eventQueue
    VncQualitySettings m_qualitySettings;
    EncryptionSettings m_encryptionSettings;
    ColorDepth m_colorDepth = bpp32;
    std::deque<std::unique_ptr<ClientEvent>> m_eventQueue;
    int m_lastButtonMask = 0; // of the last mouse event queued, also protected by m_mutex
    int m_wakePipe[2] = {-1, -1}; // interrupts the wait for server messages when there is something to send
    // color table for 8bit indexed colors
    QList<QRgb> m_colorTable;
    // Set on this thread, delivered from the GUI thread by checkOutputErrorMessage()
    std::mutex m_failureMutex;
    std::optional<FailureReason> m_pendingFailure;
    bool m_failureSet = false; // since the current connection attempt began
    // raw libvncclient or operating system message for the pending failure
    QString m_pendingFailureDetails;
    bool m_passwordError = false;
    bool m_passwordRejected = false; // only used by this thread

    // Initialise the VNC client library object.
    bool clientCreate();
    // Run clientCreate(), again after each wrong password or accepted certificate; returns false if it failed or was stopped.
    bool clientCreateWithRetries();
    // Queue an event and wake this thread to send it; m_mutex must be held.
    void queueEvent(std::unique_ptr<ClientEvent> event);
    // Stop waiting for the server, to send what the GUI thread asks for.
    void wake();
    // Whether the server sent data that was read from the socket, but not handled yet.
    bool hasBufferedInput() const;
    // Send the events queued by the GUI thread; returns false if one could not be sent.
    bool sendQueuedEvents();
    // Send the size asked by the GUI thread, once the server has told its screen; returns false if it could not be sent.
    bool sendDesktopSize();
    // Flush queued key releases before closing a healthy connection, without blocking if the socket cannot write.
    void flushKeyReleases();

    // Open the TCP connection to the server; returns the socket, or -1 after reporting why it failed.
    int connectToServer(int timeoutSeconds);
    // Resolve the server's addresses; returns nullptr if stopped, or after reporting why it failed.
    addrinfo *lookUpHost(const QString &hostName, int portNumber);
    // Wait for a non-blocking connect(); returns 0 or the errno it failed with.
    int waitForConnected(int sock, int timeoutSeconds);
    void setPendingFailure(FailureReason reason, const QString &details);
    void dropPendingFailure();
    bool isFailureSet();

    // Uninitialise the VNC client library object.
    void clientDestroy();
    void closeStopSocket();

private Q_SLOTS:
    void checkOutputErrorMessage();
};

#endif
