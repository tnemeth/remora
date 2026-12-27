/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    serverwatch.cpp
 *  \brief   Repeated checks of a server.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-27
 */

#include "serverwatch.h"

#include <QNetworkProxy>

#include <chrono>

using namespace std::chrono_literals;

/*! Longest time of a check.
 *
 *      A longer wait would not help: the system sends its requests less and less often.
 */
static constexpr std::chrono::milliseconds CheckTimeout = 3s;
/*! Time between two checks. */
static constexpr std::chrono::milliseconds Pause = 1s;


ServerWatch::ServerWatch(const QString &host, quint16 port, QObject *parent)
    : QObject(parent)
    , m_host(host)
    , m_port(port)
{
    m_socket.setProxy(QNetworkProxy::NoProxy); // As the engine does
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(CheckTimeout);
    m_pause.setSingleShot(true);
    m_pause.setInterval(Pause);
    connect(&m_socket, &QTcpSocket::connected, this, &ServerWatch::handleAnswer);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, &ServerWatch::handleFailure);
    connect(&m_timeout, &QTimer::timeout, this, &ServerWatch::handleFailure);
    connect(&m_pause, &QTimer::timeout, this, &ServerWatch::check);
}


void ServerWatch::start()
{
    // Not from here, as a failure can be immediate
    QTimer::singleShot(0, this, &ServerWatch::check);
}


void ServerWatch::check()
{
    m_timeout.start();
    m_socket.connectToHost(m_host, m_port);
}


void ServerWatch::handleFailure()
{
    if (!m_timeout.isActive() && m_pause.isActive()) {
        return; // Already handled
    }
    m_timeout.stop();
    m_pause.start();
    m_socket.abort();
    if (!m_unreachable) {
        m_unreachable = true;
        Q_EMIT unreachable();
    }
}


void ServerWatch::handleAnswer()
{
    m_timeout.stop();
    // What it sends or how it closes the connection does not matter any more
    m_socket.disconnect(this);
    m_socket.disconnectFromHost();
    if (m_unreachable) {
        Q_EMIT back();
    }
}

