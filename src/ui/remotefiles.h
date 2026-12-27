/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_REMOTEFILES_H
#define REMORA_REMOTEFILES_H

#include <QUrl>

class KConfigGroup;
class QWidget;


/**
 * The files of a remote computer, for the protocols that cannot exchange any. The file manager
 * of the user reaches them with SFTP. It asks for the password or the key itself.
 */
namespace RemoteFiles
{
inline constexpr int DefaultPort = 22;

/** Whether the account must first be asked, then given to saveAccount(). An SSH tunnel has its own. */
bool needsAccount(const KConfigGroup &settings);

void saveAccount(KConfigGroup &settings, const QString &account, int port);

/** Where the files are. @p desktop is the address of the remote desktop. */
QUrl address(const QUrl &desktop, const KConfigGroup &settings);

/** Shows the files in the file manager. @p window gets the errors. */
void open(const QUrl &address, QWidget *window);
}


#endif // REMORA_REMOTEFILES_H

