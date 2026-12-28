/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "vncservercertificate.h"

#include <KLocalizedString>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <gnutls/gnutls.h>
#include <gnutls/x509.h>

#include <arpa/inet.h>
#include <array>
#include <ctime>
#include <memory>
#include <type_traits>

using CertificatePtr = std::unique_ptr<std::remove_pointer_t<gnutls_x509_crt_t>, decltype(&gnutls_x509_crt_deinit)>;

static gnutls_datum_t datum(const QByteArray &bytes)
{
    // GnuTLS does not change it, despite the type
    return {reinterpret_cast<unsigned char *>(const_cast<char *>(bytes.constData())), static_cast<unsigned int>(bytes.size())};
}

// Takes what GnuTLS allocated
static QByteArray takeBytes(gnutls_datum_t &data)
{
    const QByteArray bytes(reinterpret_cast<const char *>(data.data), qsizetype(data.size));
    gnutls_free(data.data);
    data.data = nullptr;
    return bytes;
}

static CertificatePtr load(const QByteArray &der)
{
    gnutls_x509_crt_t certificate = nullptr;
    if (gnutls_x509_crt_init(&certificate) < 0) {
        return CertificatePtr(nullptr, gnutls_x509_crt_deinit);
    }
    CertificatePtr result(certificate, gnutls_x509_crt_deinit);
    const gnutls_datum_t data = datum(der);
    if (gnutls_x509_crt_import(certificate, &data, GNUTLS_X509_FMT_DER) < 0) {
        result.reset();
    }
    return result;
}

static bool isIssuedFor(const CertificatePtr &certificate, const QString &name)
{
    return !name.isEmpty() && gnutls_x509_crt_check_hostname(certificate.get(), name.toUtf8().constData()) != 0;
}

VncServerCertificate::Chain VncServerCertificate::received(void *tlsSession)
{
    if (!tlsSession) {
        return {};
    }
    unsigned int count = 0;
    const gnutls_datum_t *certificates = gnutls_certificate_get_peers(static_cast<gnutls_session_t>(tlsSession), &count);
    Chain chain;
    for (unsigned int i = 0; certificates && i < count; ++i) {
        chain.append(QByteArray(reinterpret_cast<const char *>(certificates[i].data), qsizetype(certificates[i].size)));
    }
    return chain;
}

QString VncServerCertificate::describe(const Chain &chain)
{
    const CertificatePtr certificate = load(chain.value(0));
    if (!certificate) {
        return {};
    }
    QString subject;
    QString issuer;
    gnutls_datum_t text = {nullptr, 0};
    if (gnutls_x509_crt_get_dn3(certificate.get(), &text, 0) >= 0) {
        subject = QString::fromUtf8(takeBytes(text));
    }
    if (gnutls_x509_crt_get_issuer_dn3(certificate.get(), &text, 0) >= 0) {
        issuer = QString::fromUtf8(takeBytes(text));
    }
    return i18nc("@label",
                 "Issued for: %1\nSubject: %2\nIssuer: %3\nFingerprint: %4\n",
                 issuedName(chain.first()),
                 subject,
                 issuer,
                 fingerprint(chain.first()));
}

QString VncServerCertificate::fingerprint(const QByteArray &certificate)
{
    return QString::fromLatin1(QCryptographicHash::hash(certificate, QCryptographicHash::Sha256).toHex(':'));
}

VncServerCertificate::Validity VncServerCertificate::validity(const QByteArray &certificate)
{
    const CertificatePtr loaded = load(certificate);
    const std::time_t now = std::time(nullptr);
    if (loaded && gnutls_x509_crt_get_expiration_time(loaded.get()) < now) {
        return Validity::Expired;
    }
    if (loaded && gnutls_x509_crt_get_activation_time(loaded.get()) > now) {
        return Validity::NotYetValid;
    }
    return Validity::Valid;
}

bool VncServerCertificate::isIssuedFor(const QByteArray &certificate, const QString &name)
{
    const CertificatePtr loaded = load(certificate);
    return loaded && ::isIssuedFor(loaded, name);
}

QString VncServerCertificate::issuedName(const QByteArray &certificate)
{
    const CertificatePtr loaded = load(certificate);
    if (!loaded) {
        return {};
    }

    std::array<char, 1024> buffer;
    for (unsigned int i = 0;; ++i) {
        size_t size = buffer.size();
        const int type = gnutls_x509_crt_get_subject_alt_name(loaded.get(), i, buffer.data(), &size, nullptr);
        if (type == GNUTLS_E_SHORT_MEMORY_BUFFER) {
            continue; // Too long for the name of a server
        }
        if (type < 0) {
            break;
        }
        QString name;
        if (type == GNUTLS_SAN_DNSNAME) {
            name = QString::fromUtf8(buffer.data(), qsizetype(size));
            if (name.startsWith(QLatin1String("*."))) {
                name.replace(0, 1, QStringLiteral("any"));
            }
        } else if (type == GNUTLS_SAN_IPADDRESS && (size == 4 || size == 16)) {
            std::array<char, INET6_ADDRSTRLEN> address;
            if (inet_ntop(size == 4 ? AF_INET : AF_INET6, buffer.data(), address.data(), address.size())) {
                name = QString::fromLatin1(address.data());
            }
        }
        if (::isIssuedFor(loaded, name)) {
            return name;
        }
    }

    // Old certificates only have this one
    size_t size = buffer.size();
    if (gnutls_x509_crt_get_dn_by_oid(loaded.get(), GNUTLS_OID_X520_COMMON_NAME, 0, 0, buffer.data(), &size) >= 0) {
        const QString name = QString::fromUtf8(buffer.data(), qsizetype(size));
        if (::isIssuedFor(loaded, name)) {
            return name;
        }
    }
    return {};
}

QByteArray VncServerCertificate::toPem(const Chain &chain)
{
    QByteArray pem;
    for (const QByteArray &der : chain) {
        const gnutls_datum_t data = datum(der);
        gnutls_datum_t text = {nullptr, 0};
        if (gnutls_pem_base64_encode2("CERTIFICATE", &data, &text) >= 0) {
            pem += takeBytes(text);
        }
    }
    return pem;
}

QString VncServerCertificate::rememberedFile(const QString &host, int port)
{
    // The same names as those of FreeRDP
    const QString name = QString::fromLatin1(QUrl::toPercentEncoding(host.toLower())) + QLatin1Char('_') + QString::number(port);
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QLatin1String("/vnc/server/") + name + QLatin1String(".pem");
}

VncServerCertificate::Chain VncServerCertificate::read(const QString &fileName)
{
    QFile file(fileName);
    if (!file.open(QFile::ReadOnly)) {
        return {};
    }
    const QByteArray pem = file.readAll();
    const gnutls_datum_t data = datum(pem);
    gnutls_x509_crt_t *certificates = nullptr;
    unsigned int count = 0;
    if (gnutls_x509_crt_list_import2(&certificates, &count, &data, GNUTLS_X509_FMT_PEM, 0) < 0) {
        return {};
    }
    Chain chain;
    for (unsigned int i = 0; i < count; ++i) {
        gnutls_datum_t der = {nullptr, 0};
        if (gnutls_x509_crt_export2(certificates[i], GNUTLS_X509_FMT_DER, &der) >= 0) {
            chain.append(takeBytes(der));
        }
        gnutls_x509_crt_deinit(certificates[i]);
    }
    gnutls_free(certificates);
    return chain;
}

bool VncServerCertificate::write(const QString &fileName, const Chain &chain)
{
    if (!QDir().mkpath(QFileInfo(fileName).path())) {
        return false;
    }
    QSaveFile file(fileName);
    return file.open(QFile::WriteOnly) && file.write(toPem(chain)) > 0 && file.commit();
}
