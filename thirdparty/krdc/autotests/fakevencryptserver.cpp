/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "fakevencryptserver.h"

#include <QFile>
#include <QtEndian>

#include <openssl/ssl.h>

#include <csignal>
#include <fcntl.h>
#include <memory>
#include <sys/socket.h>
#include <unistd.h>

static constexpr quint16 DesktopSize = 16;

// Thrown when the client leaves or refuses the encryption, which many tests expect
struct ConnectionClosed {
};

static QByteArray number(quint32 value)
{
    QByteArray bytes(sizeof(value), Qt::Uninitialized);
    qToBigEndian(value, bytes.data());
    return bytes;
}

static QByteArray shortNumber(quint16 value)
{
    QByteArray bytes(sizeof(value), Qt::Uninitialized);
    qToBigEndian(value, bytes.data());
    return bytes;
}

class FakeVeNCryptServer::Connection
{
public:
    explicit Connection(int socket)
        : m_socket(socket)
    {
    }

    void write(const QByteArray &data)
    {
        for (qsizetype done = 0; done < data.size();) {
            const char *start = data.constData() + done;
            const int size = int(data.size() - done);
            const auto count = m_ssl ? SSL_write(m_ssl.get(), start, size) : ::write(m_socket, start, size_t(size));
            if (count <= 0) {
                throw ConnectionClosed();
            }
            done += count;
        }
    }

    QByteArray read(qsizetype size)
    {
        QByteArray data(size, Qt::Uninitialized);
        for (qsizetype done = 0; done < size;) {
            char *start = data.data() + done;
            const int left = int(size - done);
            const auto count = m_ssl ? SSL_read(m_ssl.get(), start, left) : ::read(m_socket, start, size_t(left));
            if (count <= 0) {
                throw ConnectionClosed();
            }
            done += count;
        }
        return data;
    }

    quint32 readNumber()
    {
        return qFromBigEndian<quint32>(read(sizeof(quint32)).constData());
    }

    void startTls(const Options &options, bool withCertificate)
    {
        m_context.reset(SSL_CTX_new(TLS_server_method()));
        bool ok = bool(m_context);
        if (ok && withCertificate) {
            const QByteArray file = QFile::encodeName(options.certificateFile);
            ok = SSL_CTX_use_certificate_chain_file(m_context.get(), file.constData()) == 1
                && SSL_CTX_use_PrivateKey_file(m_context.get(), file.constData(), SSL_FILETYPE_PEM) == 1;
        } else if (ok) {
            // Anonymous encryption was removed from TLS 1.3
            SSL_CTX_set_dh_auto(m_context.get(), 1);
            ok = SSL_CTX_set_max_proto_version(m_context.get(), TLS1_2_VERSION) == 1
                && SSL_CTX_set_cipher_list(m_context.get(), "aNULL:@SECLEVEL=0") == 1;
        }
        if (ok && !options.clientAuthorityFile.isEmpty()) {
            const QByteArray file = QFile::encodeName(options.clientAuthorityFile);
            ok = SSL_CTX_load_verify_locations(m_context.get(), file.constData(), nullptr) == 1;
            SSL_CTX_set_client_CA_list(m_context.get(), SSL_load_client_CA_file(file.constData()));
            SSL_CTX_set_verify(m_context.get(), SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, nullptr);
        }
        if (!ok) {
            qFatal("Cannot set up TLS");
        }

        std::unique_ptr<SSL, decltype(&SSL_free)> ssl(SSL_new(m_context.get()), SSL_free);
        if (!ssl || SSL_set_fd(ssl.get(), m_socket) != 1) {
            qFatal("Cannot start TLS");
        }
        if (SSL_accept(ssl.get()) != 1) {
            throw ConnectionClosed();
        }
        m_ssl = std::move(ssl);
    }

private:
    const int m_socket;
    std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> m_context{nullptr, SSL_CTX_free};
    std::unique_ptr<SSL, decltype(&SSL_free)> m_ssl{nullptr, SSL_free};
};

FakeVeNCryptServer::FakeVeNCryptServer(const Options &options)
    : m_options(options)
{
    if (!listen(QHostAddress::LocalHost)) {
        qFatal("Cannot listen: %s", qPrintable(errorString()));
    }
}

FakeVeNCryptServer::~FakeVeNCryptServer()
{
    close();
    stop();
}

void FakeVeNCryptServer::stop()
{
    if (m_thread.joinable()) {
        shutdown(m_socket, SHUT_RDWR);
        m_thread.join();
        ::close(m_socket);
        m_socket = -1;
    }
}

std::optional<FakeVeNCryptServer::Login> FakeVeNCryptServer::login()
{
    const std::scoped_lock locker(m_mutex);
    return m_login;
}

void FakeVeNCryptServer::forgetLogin()
{
    const std::scoped_lock locker(m_mutex);
    m_login.reset();
}

bool FakeVeNCryptServer::isServing() const
{
    return m_serving;
}

void FakeVeNCryptServer::incomingConnection(qintptr socket)
{
    stop();
    m_socket = int(socket);
    fcntl(m_socket, F_SETFL, fcntl(m_socket, F_GETFL) & ~O_NONBLOCK);
    m_serving = true;
    m_thread = std::thread(&FakeVeNCryptServer::serve, this, m_socket);
}

void FakeVeNCryptServer::serveSecurity(Connection &connection)
{
    SecurityType type = m_options.securityType;
    if (m_options.oldProtocol) {
        connection.write(number(type));
    } else {
        connection.write(QByteArray(1, '\1') + char(type));
        connection.read(1);
    }

    if (type == VeNCrypt) {
        type = m_options.veNCryptType;
        connection.write(QByteArray("\0\2", 2)); // Version
        connection.read(2);
        connection.write(QByteArray("\0\1", 2) + number(type)); // Version accepted, one type
        connection.read(4);
        if (type >= TlsNone) {
            connection.write(QByteArray(1, '\1'));
            connection.startTls(m_options, type >= X509None);
        }
    }

    switch (type) {
    case VncAuth:
    case TlsVnc:
    case X509Vnc: {
        connection.write(QByteArray(16, 'c'));
        connection.read(16);
        const std::scoped_lock locker(m_mutex);
        m_login = Login();
        break;
    }
    case Plain:
    case TlsPlain:
    case X509Plain: {
        const quint32 usernameSize = connection.readNumber();
        const quint32 passwordSize = connection.readNumber();
        Login login;
        login.username = connection.read(usernameSize);
        login.password = connection.read(passwordSize);
        const std::scoped_lock locker(m_mutex);
        m_login = login;
        break;
    }
    case NoAuth:
    case TlsNone:
    case X509None:
    case VeNCrypt:
        if (m_options.oldProtocol) {
            return; // It has no result without a login
        }
        break;
    }
    connection.write(number(0)); // Accepted
}

void FakeVeNCryptServer::serve(int socket)
{
    sigset_t sigpipe;
    sigemptyset(&sigpipe);
    sigaddset(&sigpipe, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &sigpipe, nullptr);

    try {
        Connection connection(socket);
        connection.write(m_options.oldProtocol ? "RFB 003.003\n" : "RFB 003.008\n");
        connection.read(12);
        serveSecurity(connection);

        connection.read(1); // Whether to share the desktop
        const QByteArray size = shortNumber(DesktopSize) + shortNumber(DesktopSize);
        const QByteArray pixelFormat("\x20\x18\0\1\0\xff\0\xff\0\xff\x10\x08\0\0\0\0", 16);
        const QByteArray name("FakeVeNCrypt");
        connection.write(size + pixelFormat + number(quint32(name.size())) + name);

        connection.read(1); // The client has started to send its settings
        const QByteArray header("\0\0\0\1\0\0\0\0", 8); // One rectangle, at the top left
        connection.write(header + size + number(0) + QByteArray(DesktopSize * DesktopSize * 4, '\0'));
        while (true) {
            connection.read(1);
        }
    } catch (const ConnectionClosed &) {
        shutdown(socket, SHUT_RDWR);
    }
    m_serving = false;
}
