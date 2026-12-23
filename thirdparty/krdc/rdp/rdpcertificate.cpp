/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "rdpcertificate.h"

#include <QFile>
#include <QHostAddress>

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/x509_vfy.h>
#include <openssl/x509v3.h>

#include <memory>

namespace
{
template<auto Free>
struct Deleter {
    template<typename T>
    void operator()(T *pointer) const
    {
        Free(pointer);
    }
};

void freeCertificates(STACK_OF(X509) * certificates)
{
    sk_X509_pop_free(certificates, X509_free);
}

using BioPtr = std::unique_ptr<BIO, Deleter<BIO_free_all>>;
using CertificatePtr = std::unique_ptr<X509, Deleter<X509_free>>;
using CertificatesPtr = std::unique_ptr<STACK_OF(X509), Deleter<freeCertificates>>;
using StorePtr = std::unique_ptr<X509_STORE, Deleter<X509_STORE_free>>;
using ContextPtr = std::unique_ptr<X509_STORE_CTX, Deleter<X509_STORE_CTX_free>>;

// FreeRDP calls OpenSSL in the same thread, and would take an error left here for its own.
struct ErrorQueueGuard {
    ~ErrorQueueGuard()
    {
        ERR_clear_error();
    }
};

RdpCertificate::Problem problemFor(int error)
{
    using RdpCertificate::Problem;

    switch (error) {
    case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT:
    case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY:
    case X509_V_ERR_UNABLE_TO_VERIFY_LEAF_SIGNATURE:
    case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
    case X509_V_ERR_SELF_SIGNED_CERT_IN_CHAIN:
    case X509_V_ERR_CERT_SIGNATURE_FAILURE: // An authority with the right name but another key, such as one made again
        return Problem::UntrustedIssuer;
    case X509_V_ERR_HOSTNAME_MISMATCH:
    case X509_V_ERR_IP_ADDRESS_MISMATCH:
        return Problem::WrongName;
    case X509_V_ERR_CERT_HAS_EXPIRED:
        return Problem::Expired;
    case X509_V_ERR_CERT_NOT_YET_VALID:
        return Problem::NotYetValid;
    default:
        return Problem::Other;
    }
}

bool setExpectedHost(X509_VERIFY_PARAM *param, const QString &host)
{
    const QHostAddress address(host);
    if (address.isNull()) {
        const QByteArray name = host.toUtf8();
        X509_VERIFY_PARAM_set_hostflags(param, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
        // An empty name would turn the check off
        return !name.isEmpty() && X509_VERIFY_PARAM_set1_host(param, name.constData(), size_t(name.size())) == 1;
    }
    QHostAddress withoutScope = address;
    withoutScope.setScopeId(QString());
    return X509_VERIFY_PARAM_set1_ip_asc(param, withoutScope.toString().toLatin1().constData()) == 1;
}
}

RdpCertificate::Result RdpCertificate::verify(const QByteArray &pem, const QString &host, const QString &authorityFile)
{
    const ErrorQueueGuard errorQueueGuard;

    const StorePtr store(X509_STORE_new());
    if (!store) {
        return {Problem::Other, QStringLiteral("out of memory")};
    }
    if (authorityFile.isEmpty() || X509_STORE_load_file(store.get(), QFile::encodeName(authorityFile).constData()) != 1) {
        return {Problem::AuthorityUnreadable, authorityFile};
    }

    const BioPtr bio(BIO_new_mem_buf(pem.constData(), int(pem.size())));
    const CertificatePtr certificate(bio ? PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr) : nullptr);
    const CertificatesPtr intermediates(sk_X509_new_null());
    if (!certificate || !intermediates) {
        return {Problem::Other, QStringLiteral("unreadable server certificate")};
    }
    while (X509 *intermediate = PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr)) {
        if (sk_X509_push(intermediates.get(), intermediate) <= 0) {
            X509_free(intermediate);
            return {Problem::Other, QStringLiteral("out of memory")};
        }
    }

    const ContextPtr context(X509_STORE_CTX_new());
    if (!context || X509_STORE_CTX_init(context.get(), store.get(), certificate.get(), intermediates.get()) != 1
        || X509_STORE_CTX_set_default(context.get(), "ssl_server") != 1) {
        return {Problem::Other, QStringLiteral("cannot set up the verification")};
    }
    X509_VERIFY_PARAM *param = X509_STORE_CTX_get0_param(context.get());
    // The file may hold an intermediate authority, or the server's own certificate
    X509_VERIFY_PARAM_set_flags(param, X509_V_FLAG_PARTIAL_CHAIN);
    X509_VERIFY_PARAM_set_auth_level(param, 1); // As FreeRDP's default for TLS: no broken algorithms or tiny keys
    if (!setExpectedHost(param, host)) {
        return {Problem::Other, QStringLiteral("invalid host name")};
    }

    if (X509_verify_cert(context.get()) == 1) {
        return {Problem::None, QString()};
    }
    const int error = X509_STORE_CTX_get_error(context.get());
    return {problemFor(error), QString::fromUtf8(X509_verify_cert_error_string(error))};
}
