/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    remotefiles.h
 *  \brief   Access to the files of a server with the file manager.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-25
 */


#ifndef REMORA_REMOTEFILES_H
#define REMORA_REMOTEFILES_H

#include <QUrl>

class KConfigGroup;
class QWidget;


/**
 *  \brief The files of a remote computer, for the protocols that cannot exchange any.
 *
 *      The file manager of the user reaches them with SFTP. It asks for the password or the key
 *      itself.
 */
namespace RemoteFiles
{
/*! Usual port of the SSH servers. */
inline constexpr int DefaultPort = 22;

/**
 *  \brief Tells whether the account must first be asked, then given to saveAccount().
 *
 * @param settings  settings of the machine
 * @return          whether no account is known, always false with an SSH tunnel, which has its
 *                  own
 */
bool needsAccount(const KConfigGroup &settings);

/**
 *  \brief Remembers the SSH account of a server.
 *
 * @param settings  settings of the machine
 * @param account   account on the SSH server
 * @param port      port of the SSH server
 */
void saveAccount(KConfigGroup &settings, const QString &account, int port);

/**
 *  \brief Tells where the files are.
 *
 * @param desktop   address of the remote desktop
 * @param settings  settings of the machine
 * @return          the SFTP address
 */
QUrl address(const QUrl &desktop, const KConfigGroup &settings);

/**
 *  \brief Shows the files in the file manager.
 *
 * @param address  address of the files, see address()
 * @param window   window that shows the errors
 */
void open(const QUrl &address, QWidget *window);
}


#endif // REMORA_REMOTEFILES_H

