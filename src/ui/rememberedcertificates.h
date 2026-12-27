/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    rememberedcertificates.h
 *  \brief   List and deletion of the certificates that the user has accepted.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_REMEMBEREDCERTIFICATES_H
#define REMORA_REMEMBEREDCERTIFICATES_H

#include <QStringList>
#include <QUrl>


/**
 *  \brief The certificates of servers that the user has accepted for good.
 */
namespace RememberedCertificates
{
/**
 *  \brief Lists the files where FreeRDP and the VNC plugin keep the certificates.
 *
 * @return  the paths, one for each server and port
 */
QStringList files();

/**
 *  \brief Finds the server of a certificate.
 *
 * @param file  one of files()
 * @return      the server, as Machine::serverOf(), invalid if the file has another kind of name
 */
QUrl server(const QString &file);

/**
 *  \brief Deletes certificates.
 *
 * @param files  files to delete, from files()
 * @return       the files that could not be deleted
 */
QStringList forget(const QStringList &files);
}


#endif // REMORA_REMEMBEREDCERTIFICATES_H

