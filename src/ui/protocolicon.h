/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    protocolicon.h
 *  \brief   Icon of each protocol.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_PROTOCOLICON_H
#define REMORA_PROTOCOLICON_H

#include <QIcon>

/**
 *  \brief Gives the icon of a protocol.
 *
 *      A screen with the first letter of the protocol, and a color for each protocol. Icon
 *      themes have nothing to tell them apart.
 *
 * @param protocol  URL scheme of the protocol
 * @return          the icon, sharp at any size
 */
QIcon protocolIcon(const QString &protocol);

#endif // REMORA_PROTOCOLICON_H

