/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef FAKEVENCRYPTSERVER_H
#define FAKEVENCRYPTSERVER_H

#include <QByteArray>
#include <QString>
#include <QTcpServer>

#include <atomic>
#include <mutex>
#include <optional>
#include <thread>

/**
 * A VNC server on a free loopback port with a choice of security types, encrypted or not. It
 * accepts any password, then shows a small black desktop. It serves one client at a time, in its
 * own thread.
 */
class FakeVeNCryptServer : public QTcpServer
{
public:
    enum SecurityType : quint32 {
        NoAuth = 1,
        VncAuth = 2,
        VeNCrypt = 19,
        // Types of VeNCrypt, which also accepts NoAuth and VncAuth
        Plain = 256,
        TlsNone = 257, // Encrypted without a certificate
        TlsVnc = 258,
        TlsPlain = 259,
        X509None = 260,
        X509Vnc = 261,
        X509Plain = 262,
    };

    struct Options {
        SecurityType veNCryptType = X509None;
        /** The only type offered. */
        SecurityType securityType = VeNCrypt;
        /** Speaks RFB 3.3, where the server imposes the security type. */
        bool oldProtocol = false;
        /** PEM file with the certificate, any others to send with it, and its key. Read again for each client. */
        QString certificateFile = {};
        /** Requires a client certificate from this authority unless empty. */
        QString clientAuthorityFile = {};
    };

    struct Login {
        QByteArray username;
        QByteArray password; ///< Empty for VncAuth, which does not send it
    };

    explicit FakeVeNCryptServer(const Options &options);
    ~FakeVeNCryptServer() override;

    /** What the last client sent to log in, if anything. */
    std::optional<Login> login();
    void forgetLogin();
    bool isServing() const;

protected:
    void incomingConnection(qintptr socket) override;

private:
    class Connection;

    void serve(int socket);
    void serveSecurity(Connection &connection);
    void stop();

    const Options m_options;
    std::thread m_thread;
    int m_socket = -1;
    std::atomic_bool m_serving = false;
    std::mutex m_mutex; // protects m_login
    std::optional<Login> m_login;
};

#endif
