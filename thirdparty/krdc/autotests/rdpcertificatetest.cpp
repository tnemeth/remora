/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "rdpcertificate.h"
#include "testcertificates.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <openssl/err.h>

using RdpCertificate::Problem;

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
