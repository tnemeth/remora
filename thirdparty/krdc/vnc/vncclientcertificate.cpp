/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "vncclientcertificate.h"

#include <QFile>

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

#include <memory>

using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free_all)>;
using CertificatePtr = std::unique_ptr<X509, decltype(&X509_free)>;

static BioPtr openFile(const QString &fileName)
{
    return BioPtr(BIO_new_file(QFile::encodeName(fileName).constData(), "r"), BIO_free_all);
}

static CertificatePtr readCertificate(const QString &fileName)
{
    const BioPtr bio = openFile(fileName);
    return CertificatePtr(bio ? PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr) : nullptr, X509_free);
}

// Called by OpenSSL only for encrypted keys. Without it, OpenSSL would ask in the terminal.
static int refusePassphrase(char *, int, int, void *encrypted)
{
    *static_cast<bool *>(encrypted) = true;
    return -1;
}

static VncClientCertificate::Problem checkFiles(const QString &certificateFile, const QString &keyFile)
{
    using VncClientCertificate::Problem;

    const CertificatePtr certificate = readCertificate(certificateFile);
    if (!certificate) {
        return Problem::CertificateUnreadable;
    }

    bool encrypted = false;
    const BioPtr keyBio = openFile(keyFile);
    const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
        keyBio ? PEM_read_bio_PrivateKey(keyBio.get(), nullptr, refusePassphrase, &encrypted) : nullptr,
        EVP_PKEY_free);
    if (!key) {
        return encrypted ? Problem::KeyEncrypted : Problem::KeyUnreadable;
    }
    return X509_check_private_key(certificate.get(), key.get()) == 1 ? Problem::None : Problem::KeyMismatch;
}

VncClientCertificate::Problem VncClientCertificate::check(const QString &certificateFile, const QString &keyFile)
{
    const Problem problem = checkFiles(certificateFile, keyFile);
    ERR_clear_error();
    return problem;
}

bool VncClientCertificate::hasCertificate(const QString &fileName)
{
    const bool found = readCertificate(fileName) != nullptr;
    ERR_clear_error();
    return found;
}
