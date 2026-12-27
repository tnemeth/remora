/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef LOSTCONNECTION_H
#define LOSTCONNECTION_H

#include "krdccore_export.h"

/**
 * How a connection notices that the network is cut. Long enough to survive a short cut, such as a
 * weak Wi-Fi signal, and short enough to connect again soon after a longer one.
 */
namespace LostConnection
{
/** Without anything from the server for this long, ask whether it is still there. */
inline constexpr int IdleSeconds = 10;
inline constexpr int ProbeIntervalSeconds = 5;
inline constexpr int Probes = 4;
/** The connection is lost when the server has not answered for this long. */
inline constexpr int TimeoutSeconds = IdleSeconds + Probes * ProbeIntervalSeconds;

/** Makes the system close @p socket, a TCP connection, when it is lost. */
KRDCCORE_EXPORT void detect(int socket);
}

#endif
