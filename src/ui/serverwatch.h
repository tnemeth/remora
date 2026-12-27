/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    serverwatch.h
 *  \brief   Watch of a server that does not answer.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-27
 */


#ifndef REMORA_SERVERWATCH_H
#define REMORA_SERVERWATCH_H

#include <QObject>
#include <QTcpSocket>
#include <QTimer>


/**
 *  \brief Checks whether a server can be reached, until it is.
 *
 *      This only opens a connection, then closes it, so a lost session can start again as soon
 *      as the network or the server is back.
 */
class ServerWatch : public QObject
{
    Q_OBJECT

public:
    /**
     *  \brief Prepares the watch, without starting it.
     *
     * @param host    host name or IP address of the server
     * @param port    port of the remote desktop
     * @param parent  owner of this object
     */
    ServerWatch(const QString &host, quint16 port, QObject *parent = nullptr);

    /**
     *  \brief Starts the checks.
     */
    void start();

Q_SIGNALS:
    /**
     *  \brief Emitted once, when a first check fails. The watch goes on.
     */
    void unreachable();

    /**
     *  \brief Emitted when the server answers after unreachable().
     *
     *      The watch is over, as when the server answers at once.
     */
    void back();

private:
    /**
     *  \brief Tries to open a connection.
     */
    void check();

    /**
     *  \brief Plans the next check after a failed one.
     */
    void handleFailure();

    /**
     *  \brief Closes the connection and ends the watch.
     */
    void handleAnswer();

    const QString m_host;       /*!< Host name or IP address.        */
    const quint16 m_port;       /*!< Port of the remote desktop.     */
    QTcpSocket m_socket;        /*!< Connection used for the checks. */
    QTimer m_timeout;           /*!< Longest time of a check.        */
    QTimer m_pause;             /*!< Between two checks.             */
    bool m_unreachable = false; /*!< Whether a check has failed.     */
};


#endif // REMORA_SERVERWATCH_H

