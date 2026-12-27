/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_SERVERWATCH_H
#define REMORA_SERVERWATCH_H

#include <QObject>
#include <QTcpSocket>
#include <QTimer>


/**
 * Checks whether a server can be reached, until it is. This only opens a connection, then closes
 * it, so a lost session can start again as soon as the network or the server is back.
 */
class ServerWatch : public QObject
{
    Q_OBJECT

public:
    ServerWatch(const QString &host, quint16 port, QObject *parent = nullptr);

    void start();

Q_SIGNALS:
    /** Emitted once. The watch goes on. */
    void unreachable();
    /** The server answers after unreachable(). The watch is over, as when it answers at once. */
    void back();

private:
    void check();
    void handleFailure();
    void handleAnswer();

    const QString m_host;
    const quint16 m_port;
    QTcpSocket m_socket;
    QTimer m_timeout;
    QTimer m_pause; ///< Between two checks
    bool m_unreachable = false;
};


#endif // REMORA_SERVERWATCH_H

