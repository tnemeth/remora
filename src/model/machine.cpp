/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machine.cpp
 *  \brief   Protocols, checks and addresses of the machines.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "machine.h"


QStringList Machine::protocols()
{
    return {QStringLiteral("rdp"), QStringLiteral("vnc")};
}


int Machine::defaultPort(const QString &protocol)
{
    if (protocol == QLatin1String("rdp")) {
        return 3389;
    }
    if (protocol == QLatin1String("vnc")) {
        return 5900;
    }
    return 0;
}


QUrl Machine::serverOf(const QUrl &url)
{
    const int usualPort = defaultPort(url.scheme());
    if (usualPort == 0 || url.host().isEmpty()) {
        return {};
    }
    int port = url.port(usualPort);
    if (port == 0) {
        port = usualPort;
    } else if (url.scheme() == QLatin1String("vnc") && port < 100) {
        port += usualPort; // The engine reads it as a display number
    }
    QUrl server;
    server.setScheme(url.scheme());
    server.setHost(url.host());
    server.setPort(port);
    return server;
}


Machine::Problems Machine::problems() const
{
    Problems problems;
    problems.setFlag(NameMissing, name.trimmed().isEmpty());
    problems.setFlag(ProtocolUnknown, !protocols().contains(protocol));
    problems.setFlag(AddressInvalid, url().host().isEmpty());
    problems.setFlag(PortInvalid, port < 0 || port > 65535);
    return problems;
}


QUrl Machine::url() const
{
    QUrl url;
    // Refuses anything that is not only a host. Also accepts IPv6 without brackets.
    url.setHost(address.trimmed());
    if (url.host().isEmpty()) {
        return {};
    }
    url.setScheme(protocol);
    if (port > 0 && port <= 65535) {
        url.setPort(port);
    }
    if (!account.isEmpty()) {
        url.setUserName(account);
    }
    return url;
}

