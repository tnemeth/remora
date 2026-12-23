/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "rdpcertificate.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509v3.h>

#include <memory>

using RdpCertificate::Problem;

static constexpr long Day = 24 * 60 * 60;

struct Certificate {
    std::shared_ptr<EVP_PKEY> key;
    std::shared_ptr<X509> x509;

    QByteArray pem() const
    {
        const std::unique_ptr<BIO, int (*)(BIO *)> bio(BIO_new(BIO_s_mem()), BIO_free);
        PEM_write_bio_X509(bio.get(), x509.get());
        char *data = nullptr;
        const long size = BIO_get_mem_data(bio.get(), &data);
        return QByteArray(data, qsizetype(size));
    }
};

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

enum class KeyIds {
    No,
    Yes, ///< Identify the keys of the certificate and of its issuer, as real authorities do
};

/** Without an issuer, the certificate is self-signed. @p names is a subjectAltName, or null for an authority. */
static Certificate
createCertificate(const char *commonName, const char *names, const Certificate *issuer, long from = -Day, long to = Day, KeyIds keyIds = KeyIds::No)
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

class RdpCertificateTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void verify_data();
    void verify();

private:
    QString write(const QString &name, const QByteArray &content);

    QTemporaryDir m_dir;
};

QString RdpCertificateTest::write(const QString &name, const QByteArray &content)
{
    QFile file(m_dir.filePath(name));
    if (!file.open(QFile::WriteOnly) || file.write(content) != content.size()) {
        qFatal("Cannot write %s", qPrintable(file.fileName()));
    }
    return file.fileName();
}

void RdpCertificateTest::verify_data()
{
    QTest::addColumn<QByteArray>("pem");
    QTest::addColumn<QString>("host");
    QTest::addColumn<QString>("authority");
    QTest::addColumn<Problem>("problem");

    static constexpr char Names[] = "DNS:server.test,IP:192.0.2.1,IP:2001:db8::1";
    const QString host = QStringLiteral("server.test");

    const Certificate root = createCertificate("Root", nullptr, nullptr);
    const Certificate intermediate = createCertificate("Intermediate", nullptr, &root);
    const Certificate stranger = createCertificate("Root", nullptr, nullptr); // Same name, other key
    const Certificate other = createCertificate("Other root", nullptr, nullptr);
    const Certificate oldRoot = createCertificate("Renewed root", nullptr, nullptr, -Day, Day, KeyIds::Yes);
    const Certificate newRoot = createCertificate("Renewed root", nullptr, nullptr, -Day, Day, KeyIds::Yes);
    const Certificate renewed = createCertificate("server", Names, &newRoot, -Day, Day, KeyIds::Yes);
    const Certificate server = createCertificate("server", Names, &root);
    const Certificate indirect = createCertificate("server", Names, &intermediate);
    const Certificate selfSigned = createCertificate("server", Names, nullptr);
    const Certificate expired = createCertificate("server", Names, &root, -2 * Day, -Day);
    const Certificate future = createCertificate("server", Names, &root, Day, 2 * Day);

    const QString rootFile = write(QStringLiteral("root.pem"), root.pem());
    const QString intermediateFile = write(QStringLiteral("intermediate.pem"), intermediate.pem());
    const QString strangerFile = write(QStringLiteral("stranger.pem"), stranger.pem());
    const QString selfSignedFile = write(QStringLiteral("selfsigned.pem"), selfSigned.pem());
    const QString twoFile = write(QStringLiteral("two.pem"), other.pem() + root.pem());
    const QString renewedFile = write(QStringLiteral("renewed.pem"), oldRoot.pem() + newRoot.pem());
    const QString textFile = write(QStringLiteral("text.pem"), "not a certificate\n");

    QTest::newRow("valid") << server.pem() << host << rootFile << Problem::None;
    QTest::newRow("second authority of the file") << server.pem() << host << twoFile << Problem::None;
    // Both have the same name, so only the key identifiers tell which one issued the certificate
    QTest::newRow("renewed authority next to the old one") << renewed.pem() << host << renewedFile << Problem::None;
    QTest::newRow("IPv4 address") << server.pem() << QStringLiteral("192.0.2.1") << rootFile << Problem::None;
    QTest::newRow("IPv6 address") << server.pem() << QStringLiteral("2001:db8::1") << rootFile << Problem::None;
    QTest::newRow("intermediate sent by the server") << QByteArray(indirect.pem() + intermediate.pem()) << host << rootFile << Problem::None;
    QTest::newRow("intermediate missing") << indirect.pem() << host << rootFile << Problem::UntrustedIssuer;
    QTest::newRow("intermediate as authority") << indirect.pem() << host << intermediateFile << Problem::None;
    QTest::newRow("self-signed") << selfSigned.pem() << host << selfSignedFile << Problem::None;

    QTest::newRow("unknown self-signed") << selfSigned.pem() << host << rootFile << Problem::UntrustedIssuer;
    QTest::newRow("wrong name") << server.pem() << QStringLiteral("other.test") << rootFile << Problem::WrongName;
    QTest::newRow("wrong address") << server.pem() << QStringLiteral("192.0.2.2") << rootFile << Problem::WrongName;
    QTest::newRow("self-signed, wrong name") << selfSigned.pem() << QStringLiteral("other.test") << selfSignedFile << Problem::WrongName;
    QTest::newRow("expired") << expired.pem() << host << rootFile << Problem::Expired;
    QTest::newRow("not yet valid") << future.pem() << host << rootFile << Problem::NotYetValid;
    QTest::newRow("no authority") << server.pem() << host << QString() << Problem::AuthorityUnreadable;
    QTest::newRow("missing authority file") << server.pem() << host << m_dir.filePath(QStringLiteral("missing.pem")) << Problem::AuthorityUnreadable;
    QTest::newRow("no certificate in the authority file") << server.pem() << host << textFile << Problem::AuthorityUnreadable;
    QTest::newRow("no host") << server.pem() << QString() << rootFile << Problem::Other;
    QTest::newRow("unreadable certificate") << QByteArray("nonsense") << host << rootFile << Problem::Other;
    QTest::newRow("authority with the same name") << server.pem() << host << strangerFile << Problem::UntrustedIssuer;
}

void RdpCertificateTest::verify()
{
    QFETCH(QByteArray, pem);
    QFETCH(QString, host);
    QFETCH(QString, authority);
    QFETCH(Problem, problem);

    const RdpCertificate::Result result = RdpCertificate::verify(pem, host, authority);

    QVERIFY2(result.problem == problem, qPrintable(QStringLiteral("%1: %2").arg(int(result.problem)).arg(result.details)));
    QCOMPARE(result.details.isEmpty(), problem == Problem::None || authority.isEmpty());
    QCOMPARE(ERR_peek_error(), 0UL); // FreeRDP would take it for its own
}

QTEST_GUILESS_MAIN(RdpCertificateTest)

#include "rdpcertificatetest.moc"
