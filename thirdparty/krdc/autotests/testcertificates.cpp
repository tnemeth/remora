/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "testcertificates.h"

#include <QCryptographicHash>
#include <QFile>

#include <openssl/pem.h>
#include <openssl/x509v3.h>

using MemoryBio = std::unique_ptr<BIO, decltype(&BIO_free)>;

static QByteArray content(const MemoryBio &bio)
{
    char *data = nullptr;
    const long size = BIO_get_mem_data(bio.get(), &data);
    return QByteArray(data, qsizetype(size));
}

QByteArray Certificate::pem() const
{
    const MemoryBio bio(BIO_new(BIO_s_mem()), BIO_free);
    PEM_write_bio_X509(bio.get(), x509.get());
    return content(bio);
}

QByteArray Certificate::keyPem(const char *passphrase) const
{
    const MemoryBio bio(BIO_new(BIO_s_mem()), BIO_free);
    const EVP_CIPHER *cipher = passphrase ? EVP_aes_256_cbc() : nullptr;
    if (PEM_write_bio_PKCS8PrivateKey(bio.get(), key.get(), cipher, nullptr, 0, nullptr, const_cast<char *>(passphrase)) != 1) {
        qFatal("Cannot write a private key");
    }
    return content(bio);
}

static void addExtension(X509 *certificate, int nid, const char *value, X509 *issuer = nullptr)
{
    X509V3_CTX context;
    X509V3_set_ctx(&context, issuer, certificate, nullptr, nullptr, 0);
    X509V3_set_ctx_nodb(&context);
    X509_EXTENSION *extension = X509V3_EXT_conf_nid(nullptr, &context, nid, value);
    if (!extension || X509_add_ext(certificate, extension, -1) != 1) {
        qFatal("Cannot add %s", value);
    }
    X509_EXTENSION_free(extension);
}

Certificate createCertificate(const char *commonName, const char *names, const Certificate *issuer, long from, long to, KeyIds keyIds)
{
    Certificate result{{EVP_RSA_gen(2048), EVP_PKEY_free}, {X509_new(), X509_free}};
    X509 *x509 = result.x509.get();
    static long serial = 0;
    X509_set_version(x509, X509_VERSION_3);
    ASN1_INTEGER_set(X509_get_serialNumber(x509), ++serial);
    X509_gmtime_adj(X509_getm_notBefore(x509), from);
    X509_gmtime_adj(X509_getm_notAfter(x509), to);
    X509_set_pubkey(x509, result.key.get());
    X509_NAME *name = X509_NAME_new();
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char *>(commonName), -1, -1, 0);
    X509_set_subject_name(x509, name);
    X509_set_issuer_name(x509, issuer ? X509_get_subject_name(issuer->x509.get()) : name);
    X509_NAME_free(name);
    if (names) {
        addExtension(x509, NID_subject_alt_name, names);
    } else {
        addExtension(x509, NID_basic_constraints, "critical,CA:TRUE");
        addExtension(x509, NID_key_usage, "critical,keyCertSign,cRLSign");
    }
    if (keyIds == KeyIds::Yes) {
        addExtension(x509, NID_subject_key_identifier, "hash");
        addExtension(x509, NID_authority_key_identifier, "keyid:always", issuer ? issuer->x509.get() : x509);
    }
    if (!X509_sign(x509, issuer ? issuer->key.get() : result.key.get(), EVP_sha256())) {
        qFatal("Cannot sign a certificate");
    }
    return result;
}

QString certificateFingerprint(const QString &fileName)
{
    QFile file(fileName);
    if (!file.open(QFile::ReadOnly)) {
        qFatal("Cannot read %s", qPrintable(fileName));
    }
    static constexpr QByteArrayView Begin("-----BEGIN CERTIFICATE-----");
    const QByteArray pem = file.readAll();
    const qsizetype start = pem.indexOf(Begin) + Begin.size();
    const qsizetype end = pem.indexOf("-----END CERTIFICATE-----", start);
    const QByteArray certificate = QByteArray::fromBase64(pem.mid(start, end - start));
    return QString::fromLatin1(QCryptographicHash::hash(certificate, QCryptographicHash::Sha256).toHex(':'));
}
