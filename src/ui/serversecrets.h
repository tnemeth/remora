/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_SERVERSECRETS_H
#define REMORA_SERVERSECRETS_H

#include "model/machine.h"

#include <QStringList>
#include <QUrl>


/** What Remora keeps to connect to the servers: saved passwords and remembered certificates. */
namespace ServerSecrets
{
struct Password {
    QUrl server; ///< As Machine::serverOf(). Invalid if the key is not understood
    QString account; ///< With its domain, as DOMAIN\\user. Can be empty
    QString text; ///< For the user, without the server
};
/** Reads a key of SavedPasswords. */
Password readPassword(const QString &key);

/** Keys of SavedPasswords and files of RememberedCertificates. */
struct Entries {
    QStringList passwords;
    QStringList certificates;
};
/**
 * The entries that become useless without this machine, when only the @p others remain.
 *
 * If one of them has the same server, the certificate is still useful, and so are the passwords
 * of the other accounts. If it also has the same account, everything is still useful.
 */
Entries usedOnlyBy(const Machine &machine, const QList<Machine> &others, const Entries &all);
}


#endif // REMORA_SERVERSECRETS_H

