/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef RDPPROXY_H
#define RDPPROXY_H

#include <freerdp/freerdp.h>
#include <freerdp/transport_io.h>

#include <functional>

/** Tells what a proxy answers to the login. FreeRDP only reports that the connection failed. */
namespace RdpProxy
{
enum class Answer {
    Accepted, ///< Or no login was needed
    LoginRefused, ///< The login is wrong or, with HTTP, missing
    NoCommonMethod, ///< With SOCKS, the proxy does not want any of the ways to log in that it was offered
};

/** Whether connections go through a proxy, from the settings or from the environment. */
bool isUsed(const rdpSettings *settings);

/**
 * Reads the first answer of the proxy as it goes through @p layer, which is a new connection to it.
 *
 * @param onAnswer called at most once, on the thread that reads from the connection, before FreeRDP
 *                 gets the answer. Not called for another answer, such as an unreachable server.
 */
void watch(rdpTransportLayer *layer, std::function<void(Answer)> onAnswer);
}

#endif
