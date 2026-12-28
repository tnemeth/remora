/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef TESTCERTIFICATES_H
#define TESTCERTIFICATES_H

#include <QByteArray>
#include <QString>

#include <openssl/evp.h>
#include <openssl/x509.h>

#include <memory>

static constexpr long Day = 24 * 60 * 60;

struct Certificate {
    std::shared_ptr<EVP_PKEY> key;
    std::shared_ptr<X509> x509;

    QByteArray pem() const;
    /** Encrypted unless @p passphrase is null. */
    QByteArray keyPem(const char *passphrase = nullptr) const;
};

enum class KeyIds {
    No,
    Yes, ///< Identify the keys of the certificate and of its issuer, as real authorities do
};

/**
 * Without an issuer, the certificate is self-signed. @p names is a subjectAltName, or null for an authority.
 * It is valid between @p from and @p to, in seconds from now.
 */
Certificate createCertificate(const char *commonName, const char *names, const Certificate *issuer, long from = -Day, long to = Day, KeyIds keyIds = KeyIds::No);

/** SHA-256 of the first certificate of a PEM file, in hexadecimal with colons. */
QString certificateFingerprint(const QString &fileName);

#endif
