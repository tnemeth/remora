/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "vncclientcertificate.h"

#include <QFile>

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

#include <algorithm>
#include <cstring>

#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free_all)>;
using CertificatePtr = std::unique_ptr<X509, decltype(&X509_free)>;
using KeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;

static BioPtr openFile(const QString &fileName)
{
    return BioPtr(BIO_new_file(QFile::encodeName(fileName).constData(), "r"), BIO_free_all);
}

static CertificatePtr readCertificate(const QString &fileName)
{
    const BioPtr bio = openFile(fileName);
    return CertificatePtr(bio ? PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr) : nullptr, X509_free);
}

struct PassphraseRequest {
    const QByteArray &passphrase;
    bool encrypted = false;
};

// Called by OpenSSL only for encrypted keys. Without it, OpenSSL would ask in the terminal.
static int givePassphrase(char *buffer, int size, int, void *data)
{
    auto *request = static_cast<PassphraseRequest *>(data);
    request->encrypted = true;
    if (request->passphrase.isEmpty() || request->passphrase.size() > size) {
        return -1;
    }
    std::memcpy(buffer, request->passphrase.constData(), static_cast<std::size_t>(request->passphrase.size()));
    return static_cast<int>(request->passphrase.size());
}

// Sets key unless there is a problem
static VncClientCertificate::Problem readFiles(const QString &certificateFile, const QString &keyFile, const QByteArray &passphrase, KeyPtr &key)
{
    using VncClientCertificate::Problem;

    const CertificatePtr certificate = readCertificate(certificateFile);
    if (!certificate) {
        return Problem::CertificateUnreadable;
    }

    PassphraseRequest request{passphrase};
    const BioPtr keyBio = openFile(keyFile);
    KeyPtr found(keyBio ? PEM_read_bio_PrivateKey(keyBio.get(), nullptr, givePassphrase, &request) : nullptr, EVP_PKEY_free);
    if (!found) {
        return request.encrypted ? Problem::KeyEncrypted : Problem::KeyUnreadable;
    }
    if (X509_check_private_key(certificate.get(), found.get()) != 1) {
        return Problem::KeyMismatch;
    }
    key = std::move(found);
    return Problem::None;
}

static bool writeClearKey(EVP_PKEY *key, const VncClientCertificate::MemoryFile &file)
{
    const BioPtr bio(file.descriptor() >= 0 ? BIO_new_fd(file.descriptor(), BIO_NOCLOSE) : nullptr, BIO_free_all);
    return bio && PEM_write_bio_PrivateKey(bio.get(), key, nullptr, nullptr, 0, nullptr, nullptr) == 1;
}

VncClientCertificate::MemoryFile::MemoryFile()
    : m_descriptor(memfd_create("client-key", MFD_CLOEXEC))
{
    if (m_descriptor >= 0) {
        fchmod(m_descriptor, S_IRUSR | S_IWUSR);
    }
}

VncClientCertificate::MemoryFile::~MemoryFile()
{
    if (m_descriptor < 0) {
        return;
    }
    static constexpr char zeros[1024] = {};
    struct stat status = {};
    fstat(m_descriptor, &status);
    for (off_t offset = 0; offset < status.st_size;) {
        const ssize_t written = pwrite(m_descriptor, zeros, std::min<std::size_t>(sizeof(zeros), status.st_size - offset), offset);
        if (written <= 0) {
            break;
        }
        offset += written;
    }
    close(m_descriptor);
}

int VncClientCertificate::MemoryFile::descriptor() const
{
    return m_descriptor;
}

QString VncClientCertificate::MemoryFile::path() const
{
    return QStringLiteral("/proc/self/fd/%1").arg(m_descriptor);
}

VncClientCertificate::Problem VncClientCertificate::check(const QString &certificateFile, const QString &keyFile)
{
    KeyPtr key(nullptr, EVP_PKEY_free);
    const Problem problem = readFiles(certificateFile, keyFile, {}, key);
    ERR_clear_error();
    return problem;
}

VncClientCertificate::Problem
VncClientCertificate::decryptKey(const QString &certificateFile, const QString &keyFile, const QByteArray &passphrase, std::unique_ptr<MemoryFile> &clearKey)
{
    KeyPtr key(nullptr, EVP_PKEY_free);
    Problem problem = readFiles(certificateFile, keyFile, passphrase, key);
    if (problem == Problem::None) {
        auto file = std::make_unique<MemoryFile>();
        if (writeClearKey(key.get(), *file)) {
            clearKey = std::move(file);
        } else {
            problem = Problem::NoMemoryFile;
        }
    }
    ERR_clear_error();
    return problem;
}

bool VncClientCertificate::hasCertificate(const QString &fileName)
{
    const bool found = readCertificate(fileName) != nullptr;
    ERR_clear_error();
    return found;
}
