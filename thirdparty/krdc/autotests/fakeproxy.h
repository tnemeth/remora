/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef FAKEPROXY_H
#define FAKEPROXY_H

#include <QMutex>
#include <QStringList>
#include <QThread>

#include <atomic>

/**
 * An HTTP or SOCKS5 proxy on a free loopback port, which only accepts the user "carol" with the
 * password "secret". It has its own thread, as FakeRdpServer blocks the one of the test while it
 * waits for data that comes through the proxy.
 */
class FakeProxy
{
public:
    enum class Type {
        Http,
        Socks,
    };

    explicit FakeProxy(Type type);
    ~FakeProxy();

    quint16 serverPort() const
    {
        return m_port;
    }

    /** The servers it was asked to connect to, as host:port, after a right login. */
    QStringList targets() const;

    /** How many times a wrong or missing login was refused. */
    std::atomic_int refusals = 0;

private:
    class Server;

    void addTarget(const QString &target);

    QThread m_thread;
    quint16 m_port = 0;
    mutable QMutex m_mutex; // Protects m_targets
    QStringList m_targets;
};

#endif
