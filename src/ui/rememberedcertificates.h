/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_REMEMBEREDCERTIFICATES_H
#define REMORA_REMEMBEREDCERTIFICATES_H

#include <QStringList>
#include <QUrl>


/** The certificates of servers that the user has accepted for good. */
namespace RememberedCertificates
{
/** The files where FreeRDP and the VNC plugin keep them, one for each server and port. */
QStringList files();
/** The server of one of these files, as Machine::serverOf(). Invalid if the file has another kind of name. */
QUrl server(const QString &file);
/** Returns the files that could not be deleted. */
QStringList forget(const QStringList &files);
}


#endif // REMORA_REMEMBEREDCERTIFICATES_H

