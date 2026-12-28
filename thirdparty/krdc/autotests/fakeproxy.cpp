/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "fakeproxy.h"

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QMutexLocker>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtEndian>

class FakeProxy::Server : public QTcpServer
{
public:
    Server(FakeProxy &proxy, Type type);

private:
    enum class Step {
        Start,
        SocksPassword,
        SocksTarget,
        Connected,
    };

    void read(QTcpSocket *client);
    void readHttp(QTcpSocket *client);
    void readSocks(QTcpSocket *client);
    void refuse(QTcpSocket *client, const QByteArray &answer);
    void connectTo(QTcpSocket *client, const QString &host, quint16 port, const QByteArray &answer);

    FakeProxy &m_proxy;
    const Type m_type;
    QHash<QTcpSocket *, Step> m_steps;
    QHash<QTcpSocket *, QByteArray> m_received;
};

FakeProxy::FakeProxy(Type type)
{
    auto *server = new Server(*this, type);
    server->moveToThread(&m_thread);
    QObject::connect(&m_thread, &QThread::finished, server, &QObject::deleteLater);
    m_thread.start();
    QMetaObject::invokeMethod(
        server,
        [this, server] {
            if (!server->listen(QHostAddress::LocalHost)) {
                qFatal("Cannot listen: %s", qPrintable(server->errorString()));
            }
            m_port = server->serverPort();
        },
        Qt::BlockingQueuedConnection);
}

FakeProxy::~FakeProxy()
{
    m_thread.quit();
    m_thread.wait();
}

QStringList FakeProxy::targets() const
{
    const QMutexLocker lock(&m_mutex);
    return m_targets;
}

void FakeProxy::addTarget(const QString &target)
{
    const QMutexLocker lock(&m_mutex);
    m_targets.append(target);
}

FakeProxy::Server::Server(FakeProxy &proxy, Type type)
    : m_proxy(proxy)
    , m_type(type)
{
    connect(this, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket *client = nextPendingConnection()) {
            m_steps.insert(client, Step::Start);
            connect(client, &QTcpSocket::readyRead, this, [this, client] {
                read(client);
            });
            connect(client, &QTcpSocket::disconnected, this, [this, client] {
                m_steps.remove(client);
                m_received.remove(client);
                client->deleteLater();
            });
        }
    });
}

void FakeProxy::Server::read(QTcpSocket *client)
{
    if (m_steps.value(client) == Step::Connected) {
        return; // See connectTo()
    }
    m_received[client] += client->readAll();
    if (m_type == Type::Http) {
        readHttp(client);
    } else {
        readSocks(client);
    }
}

void FakeProxy::Server::refuse(QTcpSocket *client, const QByteArray &answer)
{
    ++m_proxy.refusals;
    client->write(answer);
    client->disconnectFromHost();
}

void FakeProxy::Server::connectTo(QTcpSocket *client, const QString &host, quint16 port, const QByteArray &answer)
{
    m_proxy.addTarget(QStringLiteral("%1:%2").arg(host).arg(port));
    m_steps.insert(client, Step::Connected);
    auto *server = new QTcpSocket(client);
    connect(server, &QTcpSocket::connected, client, [client, server, answer] {
        client->write(answer);
        const auto forward = [client, server] {
            server->write(client->readAll());
        };
        connect(client, &QTcpSocket::readyRead, server, forward);
        forward();
    });
    connect(server, &QTcpSocket::readyRead, client, [client, server] {
        client->write(server->readAll());
    });
    connect(server, &QTcpSocket::disconnected, client, &QTcpSocket::disconnectFromHost);
    connect(server, &QTcpSocket::errorOccurred, client, &QTcpSocket::disconnectFromHost);
    server->connectToHost(host, port);
}

void FakeProxy::Server::readHttp(QTcpSocket *client)
{
    const QByteArray request = m_received.value(client);
    if (!request.contains("\r\n\r\n")) {
        return;
    }
    const QByteArray login = "\r\nProxy-Authorization: Basic " + QByteArray("carol:secret").toBase64() + "\r\n";
    if (!request.contains(login)) {
        refuse(client, "HTTP/1.1 407 Proxy Authentication Required\r\nProxy-Authenticate: Basic realm=\"test\"\r\n\r\n");
        return;
    }
    const QByteArray target = request.split(' ').value(1);
    const qsizetype separator = target.lastIndexOf(':');
    connectTo(client, QString::fromLatin1(target.first(separator)), target.sliced(separator + 1).toUShort(), "HTTP/1.1 200 Connection established\r\n\r\n");
}

// RFC 1928, and RFC 1929 for the password. The client waits for each answer, so there is one message at a time.
void FakeProxy::Server::readSocks(QTcpSocket *client)
{
    const QByteArray message = m_received.value(client);
    if (message.size() < 2) {
        return;
    }
    const auto length = [&message](qsizetype index) {
        return qsizetype(quint8(message.at(index)));
    };

    switch (m_steps.value(client)) {
    case Step::Start:
        if (message.size() < 2 + length(1)) {
            return;
        }
        if (!message.sliced(2).contains('\x02')) {
            refuse(client, QByteArray::fromHex("05ff"));
            return;
        }
        m_steps.insert(client, Step::SocksPassword);
        m_received.remove(client);
        client->write(QByteArray::fromHex("0502"));
        return;
    case Step::SocksPassword: {
        const qsizetype passwordLength = 2 + length(1);
        if (message.size() <= passwordLength || message.size() < passwordLength + 1 + length(passwordLength)) {
            return;
        }
        if (message.sliced(2, length(1)) != "carol" || message.sliced(passwordLength + 1) != "secret") {
            refuse(client, QByteArray::fromHex("0101"));
            return;
        }
        m_steps.insert(client, Step::SocksTarget);
        m_received.remove(client);
        client->write(QByteArray::fromHex("0100"));
        return;
    }
    case Step::SocksTarget: {
        static constexpr qsizetype AddressStart = 4;
        static constexpr char Ipv4 = 1;
        static constexpr char Name = 3;
        if (message.size() <= AddressStart) {
            return;
        }
        const bool isName = message.at(3) == Name;
        if (!isName && message.at(3) != Ipv4) {
            qFatal("Address type not supported");
        }
        const qsizetype start = isName ? AddressStart + 1 : AddressStart;
        const qsizetype size = isName ? length(AddressStart) : 4;
        if (message.size() < start + size + 2) {
            return;
        }
        const QByteArray address = message.sliced(start, size);
        const QString host = isName ? QString::fromLatin1(address) : QHostAddress(qFromBigEndian<quint32>(address.constData())).toString();
        connectTo(client, host, qFromBigEndian<quint16>(message.constData() + start + size), QByteArray::fromHex("05000001000000000000"));
        return;
    }
    case Step::Connected:
        return;
    }
}
