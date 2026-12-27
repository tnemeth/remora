/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "lostconnection.h"
#include "krdc_debug.h"

#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>

static void setOption(int socket, int level, int option, int value)
{
    if (setsockopt(socket, level, option, &value, sizeof(value)) < 0) {
        qCWarning(KRDC) << "Cannot set the socket option" << option << strerror(errno);
    }
}

void LostConnection::detect(int socket)
{
    setOption(socket, SOL_SOCKET, SO_KEEPALIVE, 1);
    setOption(socket, IPPROTO_TCP, TCP_KEEPIDLE, IdleSeconds);
    setOption(socket, IPPROTO_TCP, TCP_KEEPINTVL, ProbeIntervalSeconds);
    setOption(socket, IPPROTO_TCP, TCP_KEEPCNT, Probes);
#ifdef TCP_USER_TIMEOUT
    // The system sends no probe while data waits for an answer, and would then try for many minutes
    setOption(socket, IPPROTO_TCP, TCP_USER_TIMEOUT, TimeoutSeconds * 1000);
#endif
}
