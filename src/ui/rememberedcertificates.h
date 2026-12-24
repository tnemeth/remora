/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QStringList>

/** The certificates of RDP servers that the user has accepted for good. VNC never remembers any. */
namespace RememberedCertificates
{
/** The files where FreeRDP keeps them, one for each server and port. */
QStringList files();
/** The server and port of one of these files, to show to the user. */
QString serverName(const QString &file);
/** Returns the files that could not be deleted. */
QStringList forget(const QStringList &files);
}
