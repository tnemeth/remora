/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    serversecrets.h
 *  \brief   Link between the servers and what is kept to connect to them.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_SERVERSECRETS_H
#define REMORA_SERVERSECRETS_H

#include "model/machine.h"

#include <QStringList>
#include <QUrl>


/**
 *  \brief What Remora keeps to connect to the servers: saved passwords and remembered
 *         certificates.
 */
namespace ServerSecrets
{
/**
 *  \brief Meaning of a saved password. The password itself is not read.
 */
struct Password {
    QUrl server;                 /*!< As Machine::serverOf(). Invalid if the key is not understood. */
    QString account;             /*!< With its domain, as DOMAIN\\user. Can be empty.               */
    QString text;                /*!< For the user, without the server.                             */
    bool forAllAccounts = false; /*!< Whether all the accounts of the server use it.                */
};


/**
 *  \brief Reads a key of SavedPasswords.
 *
 * @param key  key of the password
 * @return     the server and the account of this password
 */
Password readPassword(const QString &key);

/**
 *  \brief Keys of SavedPasswords and files of RememberedCertificates.
 */
struct Entries {
    QStringList passwords;    /*!< Keys of the passwords.     */
    QStringList certificates; /*!< Files of the certificates. */
};


/**
 *  \brief Finds the entries that become useless without a machine, when only the others remain.
 *
 *      If one of them has the same server, the certificate is still useful, and so are the
 *      passphrase of the client key and the passwords of the proxy and of the other accounts. If it
 *      also has the same account, everything is still useful.
 *
 * @param machine  machine to remove
 * @param others   machines that remain
 * @param all      all the entries that exist
 * @return         the entries that can be forgotten
 */
Entries usedOnlyBy(const Machine &machine, const QList<Machine> &others, const Entries &all);
}


#endif // REMORA_SERVERSECRETS_H

