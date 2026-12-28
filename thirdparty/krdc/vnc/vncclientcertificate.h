/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef VNCCLIENTCERTIFICATE_H
#define VNCCLIENTCERTIFICATE_H

#include <QByteArray>
#include <QString>

#include <memory>

/** Finds out why a client certificate cannot be used, which libvncclient does not tell. */
namespace VncClientCertificate
{
enum class Problem {
    None,
    CertificateUnreadable, ///< The file is missing or has no certificate
    KeyUnreadable, ///< The file is missing or has no private key
    KeyEncrypted, ///< The key is protected by a passphrase, which is not given or wrong
    KeyMismatch, ///< The key is not the one of the certificate
    NoMemoryFile, ///< The key without its passphrase could not be kept in memory
};

/** A file that only exists in memory, erased when this object is destroyed. */
class MemoryFile
{
public:
    MemoryFile();
    ~MemoryFile();
    Q_DISABLE_COPY_MOVE(MemoryFile)

    /** Negative if the file could not be created. */
    int descriptor() const;
    /** Opens the file, only in this process and as long as this object exists. */
    QString path() const;

private:
    int m_descriptor;
};

/** Both are PEM files, and may be the same one. */
Problem check(const QString &certificateFile, const QString &keyFile);

/**
 * Like check(), for a key protected by @p passphrase. Without any problem, @p clearKey becomes
 * a file with the key and no passphrase, for libvncclient, which cannot read a protected key.
 */
Problem decryptKey(const QString &certificateFile, const QString &keyFile, const QByteArray &passphrase, std::unique_ptr<MemoryFile> &clearKey);

/** Whether this PEM file has a certificate. GnuTLS accepts an authority file without any, then trusts nobody. */
bool hasCertificate(const QString &fileName);
}

#endif
