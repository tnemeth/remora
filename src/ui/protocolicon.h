/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QIcon>

/** A screen with the first letter of the protocol, and a color for each protocol. Icon themes have nothing to tell them apart. */
QIcon protocolIcon(const QString &protocol);
