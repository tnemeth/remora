/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef VNCCLIENTCERTIFICATE_H
#define VNCCLIENTCERTIFICATE_H

#include <QString>

/** Finds out why a client certificate cannot be used, which libvncclient does not tell. */
namespace VncClientCertificate
{
enum class Problem {
    None,
    CertificateUnreadable, ///< The file is missing or has no certificate
    KeyUnreadable, ///< The file is missing or has no private key
    KeyEncrypted, ///< The key is protected by a passphrase
    KeyMismatch, ///< The key is not the one of the certificate
};

/** Both are PEM files, and may be the same one. */
Problem check(const QString &certificateFile, const QString &keyFile);

/** Whether this PEM file has a certificate. GnuTLS accepts an authority file without any, then trusts nobody. */
bool hasCertificate(const QString &fileName);
}

#endif
