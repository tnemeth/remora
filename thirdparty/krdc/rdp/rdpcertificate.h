/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef RDPCERTIFICATE_H
#define RDPCERTIFICATE_H

#include <QByteArray>
#include <QString>

/** Checks a server certificate against one certificate authority, ignoring those of the system. */
namespace RdpCertificate
{
enum class Problem {
    None,
    AuthorityUnreadable, ///< The authority file is missing or has no certificate
    UntrustedIssuer, ///< Not issued by the authority
    WrongName, ///< Issued for another name or address
    Expired,
    NotYetValid,
    Other,
};

struct Result {
    Problem problem = Problem::Other;
    QString details; ///< What OpenSSL says about it, not translated
};

/**
 * @param pem the server's certificate, then any intermediate ones
 * @param host the name or IP address the user connects to
 * @param authorityFile PEM file with the authority, or with the server's own certificate if it is self-signed
 */
Result verify(const QByteArray &pem, const QString &host, const QString &authorityFile);
}

#endif
