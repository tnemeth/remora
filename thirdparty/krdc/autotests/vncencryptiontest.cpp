/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "connectionerror.h"
#include "fakevencryptserver.h"
#include "remoteviewfactory.h"
#include "settings.h"
#include "testcertificates.h"

#include <KConfig>
#include <KConfigGroup>
#include <KMessageDialog>
#include <KPasswordDialog>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QDir>
#include <QFile>
#include <QPointer>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <chrono>
#include <memory>

using Server = FakeVeNCryptServer;

// Only reached when something is broken, so long enough for a busy machine
static constexpr std::chrono::seconds Timeout{30};

// Values of VncHostSettings::ServerVerification
static constexpr int AskIfUnknown = 0;
static constexpr int RefuseIfUnknown = 1;
static constexpr int ChosenAuthorityOnly = 2;

static QString rememberedFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QLatin1String("/vnc/server");
}

static QStringList rememberedFiles()
{
    return QDir(rememberedFolder()).entryList(QDir::Files);
}

using Answer = RemoteConnection::CertificateChange::Answer;

static QList<RemoteConnection::CertificateChange> changesOf(const QSignalSpy &spy)
{
    QList<RemoteConnection::CertificateChange> changes;
    for (const QVariantList &arguments : spy) {
        changes.append(arguments.first().value<RemoteConnection::CertificateChange>());
    }
    return changes;
}

class VncEncryptionTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();

    void connectEncrypted_data();
    void connectEncrypted();
    void refuseServerCertificate_data();
    void refuseServerCertificate();
    void askAboutCertificate_data();
    void askAboutCertificate();
    void rememberCertificate_data();
    void rememberCertificate();
    void refuseChangedCertificate();
    void changedCertificate_data();
    void changedCertificate();
    void replaceChangedCertificate();
    void refuseCertificateOfTheSameAuthority();
    void requireEncryption_data();
    void requireEncryption();
    void encryptionIsOptional_data();
    void encryptionIsOptional();
    void confirmReadableLogin_data();
    void confirmReadableLogin();
    void clientCertificate_data();
    void clientCertificate();
    void clientKeyPassphrase();
    void clientKeyPassphraseCanceled();

private:
    QString write(const QString &name, const QByteArray &content);
    void createView(const Server::Options &options);
    void createViewForCertificate(const QString &certificate);
    void useCertificate(const QString &name);
    void useEncryptedClientKey(const QString &key);
    KMessageDialog *waitForQuestion();
    KPasswordDialog *waitForPassphraseQuestion();
    void closeView();
    bool connectView();
    ConnectionError failToConnect();
    KConfigGroup group();

    RemoteViewFactory *m_factory = nullptr;
    KConfig m_config{QString(), KConfig::SimpleConfig}; // In memory
    QTemporaryDir m_dir;
    std::unique_ptr<Server> m_server;
    std::unique_ptr<RemoteView> m_view;
};

QString VncEncryptionTest::write(const QString &name, const QByteArray &content)
{
    QFile file(m_dir.filePath(name));
    if (!file.open(QFile::WriteOnly) || file.write(content) != content.size()) {
        qFatal("Cannot write %s", qPrintable(file.fileName()));
    }
    return file.fileName();
}

KConfigGroup VncEncryptionTest::group()
{
    return m_config.group(QStringLiteral("host"));
}

void VncEncryptionTest::initTestCase()
{
    const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(VNC_PLUGIN_FILE)), this);
    QVERIFY2(result, qPrintable(result.errorText));
    m_factory = result.plugin;
    Settings::setWalletSupport(false); // Never use the keychain
    QStandardPaths::setTestModeEnabled(true); // For the remembered certificates

    static constexpr char Address[] = "IP:127.0.0.1";
    const auto writeWithKey = [this](const QString &name, const Certificate &certificate) {
        write(name, certificate.pem() + certificate.keyPem());
    };
    const Certificate systemRoot = createCertificate("System root", nullptr, nullptr);
    const Certificate root = createCertificate("Root", nullptr, nullptr);
    write(QStringLiteral("system-root.pem"), systemRoot.pem());
    write(QStringLiteral("root.pem"), root.pem());
    write(QStringLiteral("text.pem"), "not a certificate\n");
    writeWithKey(QStringLiteral("system-server.pem"), createCertificate("server", Address, &systemRoot));
    writeWithKey(QStringLiteral("server.pem"), createCertificate("server", Address, &root));
    writeWithKey(QStringLiteral("server-new.pem"), createCertificate("server", Address, &root));
    // With its authority, which the server sends too
    const Certificate chained = createCertificate("server", Address, &root);
    write(QStringLiteral("chain.pem"), chained.pem() + root.pem() + chained.keyPem());
    const Certificate chainedNew = createCertificate("server", Address, &root);
    write(QStringLiteral("chain-new.pem"), chainedNew.pem() + root.pem() + chainedNew.keyPem());
    writeWithKey(QStringLiteral("common-name.pem"), createCertificate("server.test", "email:admin@server.test", nullptr));
    writeWithKey(QStringLiteral("wildcard.pem"), createCertificate("server", "DNS:*.other.test", nullptr));
    writeWithKey(QStringLiteral("system-other-name.pem"), createCertificate("server", "DNS:other.test", &systemRoot));
    writeWithKey(QStringLiteral("other-name.pem"), createCertificate("server", "DNS:other.test,IP:192.0.2.1", &root));
    writeWithKey(QStringLiteral("expired.pem"), createCertificate("server", Address, &root, -2 * Day, -Day));
    writeWithKey(QStringLiteral("future.pem"), createCertificate("server", Address, &root, Day, 2 * Day));
    const Certificate selfSigned = createCertificate("server", Address, nullptr);
    writeWithKey(QStringLiteral("self-signed.pem"), selfSigned);
    write(QStringLiteral("self-signed-authority.pem"), selfSigned.pem());

    const Certificate client = createCertificate("client", "DNS:client.test", &root);
    write(QStringLiteral("client.pem"), client.pem());
    write(QStringLiteral("client-key.pem"), client.keyPem());
    write(QStringLiteral("client-key-encrypted.pem"), client.keyPem("passphrase"));
    write(QStringLiteral("client-key-other.pem"), root.keyPem());
    write(QStringLiteral("client-key-other-encrypted.pem"), root.keyPem("passphrase"));
    writeWithKey(QStringLiteral("client-both.pem"), client);
    writeWithKey(QStringLiteral("client-stranger.pem"), createCertificate("client", "DNS:client.test", &systemRoot));

    // Stands for the authorities of the system
    qputenv("SSL_CERT_FILE", QFile::encodeName(m_dir.filePath(QStringLiteral("system-root.pem"))));
}

void VncEncryptionTest::init()
{
    m_config.deleteGroup(QStringLiteral("host"));
    QDir(rememberedFolder()).removeRecursively();
}

void VncEncryptionTest::closeView()
{
    if (m_view) {
        m_view->connection()->startQuitting();
        m_view.reset();
    }
}

void VncEncryptionTest::cleanup()
{
    closeView();
    if (m_server) {
        QVERIFY(QTest::qWaitFor(
            [this] {
                return !m_server->isServing();
            },
            Timeout));
        m_server.reset();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void VncEncryptionTest::createView(const Server::Options &options)
{
    m_server = std::make_unique<Server>(options);
    const QUrl url(QStringLiteral("vnc://user:password@127.0.0.1:%1").arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
}

void VncEncryptionTest::createViewForCertificate(const QString &certificate)
{
    write(QStringLiteral("current.pem"), {});
    useCertificate(certificate);
    createView({.veNCryptType = Server::X509Plain, .certificateFile = m_dir.filePath(QStringLiteral("current.pem"))});
}

// For the next connections to the same server, which reads its file each time
void VncEncryptionTest::useCertificate(const QString &name)
{
    QFile file(m_dir.filePath(name));
    if (!file.open(QFile::ReadOnly)) {
        qFatal("Cannot read %s", qPrintable(file.fileName()));
    }
    write(QStringLiteral("current.pem"), file.readAll());
}

// Starts the connection. Returns nullptr if it ends without any question.
KMessageDialog *VncEncryptionTest::waitForQuestion()
{
    const auto finished = [this] {
        return m_view->findChild<KMessageDialog *>() || m_view->connection()->status() == RemoteConnection::Connected || m_view->connection()->isQuitting();
    };
    if (!m_view->connection()->start() || !QTest::qWaitFor(finished, Timeout)) {
        return nullptr;
    }
    return m_view->findChild<KMessageDialog *>();
}

bool VncEncryptionTest::connectView()
{
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    const auto finished = [this] {
        return m_view->connection()->status() == RemoteConnection::Connected || m_view->connection()->isQuitting();
    };
    const bool ended = m_view->connection()->start() && QTest::qWaitFor(finished, Timeout);
    for (const QList<QVariant> &arguments : errors) {
        const auto error = arguments.first().value<ConnectionError>();
        qWarning() << error.title << error.message << error.details;
    }
    return ended && m_view->connection()->status() == RemoteConnection::Connected;
}

// Returns the error, which has an unknown stage if there was none
ConnectionError VncEncryptionTest::failToConnect()
{
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    const auto finished = [this] {
        return m_view->connection()->status() == RemoteConnection::Connected || m_view->connection()->isQuitting();
    };
    if (!m_view->connection()->start() || !QTest::qWaitFor(finished, Timeout) || errors.isEmpty()) {
        return {};
    }
    return errors.first().first().value<ConnectionError>();
}

void VncEncryptionTest::connectEncrypted_data()
{
    QTest::addColumn<Server::SecurityType>("type");
    QTest::addColumn<QString>("certificate");
    QTest::addColumn<QString>("authority");

    const QString server = QStringLiteral("server.pem");
    const QString root = QStringLiteral("root.pem");
    QTest::newRow("no password") << Server::X509None << server << root;
    QTest::newRow("password") << Server::X509Vnc << server << root;
    QTest::newRow("user name and password") << Server::X509Plain << server << root;
    QTest::newRow("authority of the system") << Server::X509Plain << QStringLiteral("system-server.pem") << QString();
    QTest::newRow("self-signed") << Server::X509Plain << QStringLiteral("self-signed.pem") << QStringLiteral("self-signed-authority.pem");
}

void VncEncryptionTest::connectEncrypted()
{
    QFETCH(Server::SecurityType, type);
    QFETCH(QString, certificate);
    QFETCH(QString, authority);

    group().writeEntry("requireEncryption", true);
    if (!authority.isEmpty()) {
        group().writeEntry("serverVerification", ChosenAuthorityOnly);
        group().writeEntry("certificateAuthority", m_dir.filePath(authority));
    }
    createView({.veNCryptType = type, .certificateFile = m_dir.filePath(certificate)});

    QVERIFY(connectView());
    QCOMPARE(m_view->connection()->encryption(), RemoteConnection::Encryption::Encrypted);

    const auto login = m_server->login();
    QCOMPARE(login.has_value(), type != Server::X509None);
    if (type == Server::X509Plain) {
        QCOMPARE(login->username, QByteArray("user"));
        QCOMPARE(login->password, QByteArray("password"));
    }
    QVERIFY(!m_view->findChild<KMessageDialog *>());
}

void VncEncryptionTest::refuseServerCertificate_data()
{
    QTest::addColumn<QString>("certificate");
    QTest::addColumn<int>("verification");
    QTest::addColumn<QString>("authority");
    QTest::addColumn<QString>("message");

    const QString root = QStringLiteral("root.pem");
    const QString unknown = QStringLiteral("trusted authority");
    QTest::newRow("unknown authority") << QStringLiteral("server.pem") << RefuseIfUnknown << QString() << unknown;
    QTest::newRow("unknown self-signed") << QStringLiteral("self-signed.pem") << RefuseIfUnknown << QString() << unknown;
    // The chosen authority replaces those of the system
    QTest::newRow("other than the chosen authority") << QStringLiteral("system-server.pem") << ChosenAuthorityOnly << root << unknown;
    // It only counts in its own mode
    QTest::newRow("authority not used") << QStringLiteral("server.pem") << RefuseIfUnknown << root << unknown;
    QTest::newRow("wrong name") << QStringLiteral("other-name.pem") << ChosenAuthorityOnly << root << QStringLiteral("another name");
    QTest::newRow("expired") << QStringLiteral("expired.pem") << ChosenAuthorityOnly << root << QStringLiteral("expired");
    // Without asking
    QTest::newRow("unknown and expired") << QStringLiteral("expired.pem") << AskIfUnknown << QString() << QStringLiteral("expired");
    QTest::newRow("unknown and not yet valid") << QStringLiteral("future.pem") << AskIfUnknown << QString() << QStringLiteral("not valid yet");
    QTest::newRow("not yet valid") << QStringLiteral("future.pem") << ChosenAuthorityOnly << root << QStringLiteral("not valid yet");
    const QString unusable = QStringLiteral("cannot be used");
    QTest::newRow("no authority") << QStringLiteral("server.pem") << ChosenAuthorityOnly << QString() << unusable;
    QTest::newRow("missing authority file") << QStringLiteral("server.pem") << ChosenAuthorityOnly << QStringLiteral("missing.pem") << unusable;
    QTest::newRow("no certificate in the authority file") << QStringLiteral("server.pem") << ChosenAuthorityOnly << QStringLiteral("text.pem") << unusable;
}

// Even when encryption is optional
void VncEncryptionTest::refuseServerCertificate()
{
    QFETCH(QString, certificate);
    QFETCH(int, verification);
    QFETCH(QString, authority);
    QFETCH(QString, message);

    group().writeEntry("serverVerification", verification);
    if (!authority.isEmpty()) {
        group().writeEntry("certificateAuthority", m_dir.filePath(authority));
    }
    createView({.veNCryptType = Server::X509Plain, .certificateFile = m_dir.filePath(certificate)});

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY2(error.message.contains(message), qPrintable(error.message + QLatin1String(" / ") + error.details));
    QVERIFY(!error.transient);
    QVERIFY(!m_server->login());
}

void VncEncryptionTest::askAboutCertificate_data()
{
    QTest::addColumn<QString>("certificate");
    QTest::addColumn<bool>("accept");

    QTest::newRow("unknown authority") << QStringLiteral("server.pem") << true;
    QTest::newRow("self-signed") << QStringLiteral("self-signed.pem") << true;
    QTest::newRow("with its authority") << QStringLiteral("chain.pem") << true;
    QTest::newRow("other name") << QStringLiteral("other-name.pem") << true;
    QTest::newRow("known authority, other name") << QStringLiteral("system-other-name.pem") << true;
    QTest::newRow("only a common name") << QStringLiteral("common-name.pem") << true;
    QTest::newRow("wildcard") << QStringLiteral("wildcard.pem") << true;
    QTest::newRow("cancel") << QStringLiteral("server.pem") << false;
}

void VncEncryptionTest::askAboutCertificate()
{
    QFETCH(QString, certificate);
    QFETCH(bool, accept);

    createViewForCertificate(certificate); // Asking is the default
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    const QSignalSpy changes(m_view->connection(), &RemoteConnection::certificateChanged);
    auto *dialog = waitForQuestion();
    QVERIFY(dialog);
    QVERIFY(!m_server->login());

    dialog->done(accept ? int(KMessageDialog::PrimaryAction) : int(QDialog::Rejected));

    if (accept) {
        QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
        QCOMPARE(m_view->connection()->encryption(), RemoteConnection::Encryption::Encrypted);
        QCOMPARE(m_server->login()->password, QByteArray("password"));
    } else {
        QVERIFY(m_view->connection()->isQuitting());
        QVERIFY(m_view->connection()->canceledByUser());
        QVERIFY(!m_server->login());
    }
    QCOMPARE(errors.size(), 0);
    QCOMPARE(changes.size(), 0); // It is the first one
    QVERIFY(rememberedFiles().isEmpty());
}

void VncEncryptionTest::rememberCertificate_data()
{
    QTest::addColumn<QString>("certificate");
    QTest::addColumn<int>("verification"); // Of the second connection
    QTest::addColumn<bool>("accepted");

    QTest::newRow("ask") << QStringLiteral("server.pem") << AskIfUnknown << true;
    QTest::newRow("refuse unknown ones") << QStringLiteral("server.pem") << RefuseIfUnknown << true;
    QTest::newRow("other name") << QStringLiteral("other-name.pem") << AskIfUnknown << true;
    QTest::newRow("with its authority") << QStringLiteral("chain.pem") << AskIfUnknown << true;
    QTest::newRow("chosen authority only") << QStringLiteral("server.pem") << ChosenAuthorityOnly << false;
}

void VncEncryptionTest::rememberCertificate()
{
    QFETCH(QString, certificate);
    QFETCH(int, verification);
    QFETCH(bool, accepted);

    createViewForCertificate(certificate);
    auto *dialog = waitForQuestion();
    QVERIFY(dialog);
    dialog->setDontAskAgainChecked(true);
    dialog->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    QCOMPARE(rememberedFiles(), QStringList{QStringLiteral("127.0.0.1_%1.pem").arg(m_server->serverPort())});

    const QUrl url = m_view->connection()->url();
    closeView();
    group().writeEntry("serverVerification", verification);
    group().writeEntry("certificateAuthority", m_dir.filePath(QStringLiteral("system-root.pem")));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    QVERIFY(!waitForQuestion());
    QCOMPARE(m_view->connection()->status() == RemoteConnection::Connected, accepted);
}

void VncEncryptionTest::refuseChangedCertificate()
{
    createViewForCertificate(QStringLiteral("server.pem"));
    auto *dialog = waitForQuestion();
    QVERIFY(dialog);
    dialog->setDontAskAgainChecked(true);
    dialog->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);

    const QUrl url = m_view->connection()->url();
    closeView();
    useCertificate(QStringLiteral("server-new.pem"));
    group().writeEntry("serverVerification", RefuseIfUnknown);
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    const QSignalSpy spy(m_view->connection(), &RemoteConnection::certificateChanged);
    const ConnectionError error = failToConnect();
    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY2(error.message.contains(QLatin1String("accepted before")), qPrintable(error.message));
    const auto changes = changesOf(spy);
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().answer, Answer::RefusedBySettings);
    QCOMPARE(changes.first().fingerprint, certificateFingerprint(m_dir.filePath(QStringLiteral("server-new.pem"))));
    closeView();

    // No question if an authority of the system issued the new one
    useCertificate(QStringLiteral("system-server.pem"));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    QVERIFY(!waitForQuestion());
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
}

void VncEncryptionTest::changedCertificate_data()
{
    QTest::addColumn<Answer>("answer");

    QTest::newRow("once") << Answer::AcceptedOnce;
    QTest::newRow("remember") << Answer::Remembered;
    QTest::newRow("refuse") << Answer::RefusedByUser;
}

void VncEncryptionTest::changedCertificate()
{
    QFETCH(Answer, answer);

    createViewForCertificate(QStringLiteral("server.pem"));
    auto *dialog = waitForQuestion();
    QVERIFY(dialog);
    dialog->setDontAskAgainChecked(true);
    dialog->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);

    const QUrl url = m_view->connection()->url();
    closeView();
    useCertificate(QStringLiteral("server-new.pem"));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    const QSignalSpy spy(m_view->connection(), &RemoteConnection::certificateChanged);
    dialog = waitForQuestion();
    QVERIFY(dialog);
    QCOMPARE(spy.size(), 0); // Not before the answer

    dialog->setDontAskAgainChecked(answer == Answer::Remembered);
    if (answer == Answer::RefusedByUser) {
        dialog->reject();
    } else {
        dialog->done(KMessageDialog::PrimaryAction);
        QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    }

    const auto changes = changesOf(spy);
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().answer, answer);
    QCOMPARE(changes.first().fingerprint, certificateFingerprint(m_dir.filePath(QStringLiteral("server-new.pem"))));
}

void VncEncryptionTest::replaceChangedCertificate()
{
    createViewForCertificate(QStringLiteral("server.pem"));
    const QUrl url = m_view->connection()->url();
    for (const char *title : {"Verify Certificate", "Certificate has Changed"}) {
        auto *dialog = waitForQuestion();
        QVERIFY(dialog);
        QVERIFY2(dialog->windowTitle().contains(QLatin1String(title)), qPrintable(dialog->windowTitle()));
        dialog->setDontAskAgainChecked(true);
        dialog->done(KMessageDialog::PrimaryAction);
        QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
        closeView();
        useCertificate(QStringLiteral("server-new.pem"));
        m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    }
    QVERIFY(!waitForQuestion());
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
}

// Accepting a certificate does not accept the others from the authority that came with it
void VncEncryptionTest::refuseCertificateOfTheSameAuthority()
{
    createViewForCertificate(QStringLiteral("chain.pem"));
    auto *dialog = waitForQuestion();
    QVERIFY(dialog);
    dialog->setDontAskAgainChecked(true);
    dialog->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);

    const QUrl url = m_view->connection()->url();
    closeView();
    // The login of the first connection must not count below
    QTRY_VERIFY_WITH_TIMEOUT(!m_server->isServing(), Timeout);
    m_server->forgetLogin();
    useCertificate(QStringLiteral("chain-new.pem"));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    QVERIFY(waitForQuestion());
    QVERIFY(!m_server->login());
}

void VncEncryptionTest::requireEncryption_data()
{
    QTest::addColumn<Server::SecurityType>("securityType");
    QTest::addColumn<Server::SecurityType>("veNCryptType");
    QTest::addColumn<bool>("oldProtocol");
    QTest::addColumn<QString>("message");

    const QString notOffered = QStringLiteral("does not offer");
    const QString anonymous = QStringLiteral("without a certificate");
    QTest::newRow("no password") << Server::NoAuth << Server::NoAuth << false << notOffered;
    QTest::newRow("password") << Server::VncAuth << Server::NoAuth << false << notOffered;
    QTest::newRow("no password, old protocol") << Server::NoAuth << Server::NoAuth << true << notOffered;
    QTest::newRow("password, old protocol") << Server::VncAuth << Server::NoAuth << true << notOffered;
    QTest::newRow("VeNCrypt, no password") << Server::VeNCrypt << Server::NoAuth << false << notOffered;
    QTest::newRow("VeNCrypt, password") << Server::VeNCrypt << Server::VncAuth << false << notOffered;
    QTest::newRow("VeNCrypt, user name and password") << Server::VeNCrypt << Server::Plain << false << notOffered;
    QTest::newRow("no certificate, no password") << Server::VeNCrypt << Server::TlsNone << false << anonymous;
    QTest::newRow("no certificate, password") << Server::VeNCrypt << Server::TlsVnc << false << anonymous;
    QTest::newRow("no certificate, user name and password") << Server::VeNCrypt << Server::TlsPlain << false << anonymous;
}

void VncEncryptionTest::requireEncryption()
{
    QFETCH(Server::SecurityType, securityType);
    QFETCH(Server::SecurityType, veNCryptType);
    QFETCH(bool, oldProtocol);
    QFETCH(QString, message);

    group().writeEntry("requireEncryption", true);
    createView({.veNCryptType = veNCryptType, .securityType = securityType, .oldProtocol = oldProtocol});

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY2(error.message.contains(message), qPrintable(error.message + QLatin1String(" / ") + error.details));
    QVERIFY(!error.transient);
    QVERIFY(!m_server->login());
}

void VncEncryptionTest::encryptionIsOptional_data()
{
    QTest::addColumn<Server::SecurityType>("securityType");
    QTest::addColumn<Server::SecurityType>("veNCryptType");
    QTest::addColumn<bool>("oldProtocol");

    QTest::newRow("no password") << Server::NoAuth << Server::NoAuth << false;
    QTest::newRow("password") << Server::VncAuth << Server::NoAuth << false;
    QTest::newRow("password, old protocol") << Server::VncAuth << Server::NoAuth << true;
    QTest::newRow("no certificate, no password") << Server::VeNCrypt << Server::TlsNone << false;
    QTest::newRow("no certificate, user name and password") << Server::VeNCrypt << Server::TlsPlain << false;
}

void VncEncryptionTest::encryptionIsOptional()
{
    QFETCH(Server::SecurityType, securityType);
    QFETCH(Server::SecurityType, veNCryptType);
    QFETCH(bool, oldProtocol);

    createView({.veNCryptType = veNCryptType, .securityType = securityType, .oldProtocol = oldProtocol});

    QVERIFY(connectView());
    QVERIFY(!m_view->findChild<KMessageDialog *>());
    QCOMPARE(m_view->connection()->encryption(), securityType == Server::VeNCrypt ? RemoteConnection::Encryption::ServerNotVerified : RemoteConnection::Encryption::NotSecure);
}

void VncEncryptionTest::confirmReadableLogin_data()
{
    QTest::addColumn<bool>("accept");

    QTest::newRow("send") << true;
    QTest::newRow("cancel") << false;
}

void VncEncryptionTest::confirmReadableLogin()
{
    QFETCH(bool, accept);

    createView({.veNCryptType = Server::Plain});
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    QVERIFY(m_view->connection()->start());
    const auto finished = [this] {
        return m_view->findChild<KMessageDialog *>() || m_view->connection()->status() == RemoteConnection::Connected || m_view->connection()->isQuitting();
    };
    QVERIFY(QTest::qWaitFor(finished, Timeout));
    auto *dialog = m_view->findChild<KMessageDialog *>();
    QVERIFY(dialog);
    QVERIFY(!m_server->login());

    dialog->done(accept ? int(KMessageDialog::PrimaryAction) : int(QDialog::Rejected));

    if (accept) {
        QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
        QVERIFY(m_server->login());
        QCOMPARE(m_server->login()->password, QByteArray("password"));
    } else {
        QVERIFY(m_view->connection()->isQuitting());
        QVERIFY(m_view->connection()->canceledByUser()); // or the window offers to connect again
        QTRY_VERIFY_WITH_TIMEOUT(!m_server->isServing(), Timeout);
        QVERIFY(!m_server->login());
    }
    QCOMPARE(errors.size(), 0);
}

void VncEncryptionTest::clientCertificate_data()
{
    QTest::addColumn<QString>("certificate");
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("message"); // Empty if it connects

    const QString client = QStringLiteral("client.pem");
    QTest::newRow("two files") << client << QStringLiteral("client-key.pem") << QString();
    QTest::newRow("one file") << QStringLiteral("client-both.pem") << QString() << QString();
    const QString refused = QStringLiteral("could not be set up");
    QTest::newRow("none") << QString() << QString() << refused;
    QTest::newRow("from another authority") << QStringLiteral("client-stranger.pem") << QString() << refused;
    QTest::newRow("key of another certificate") << client << QStringLiteral("client-key-other.pem") << QStringLiteral("does not belong");
    QTest::newRow("missing key") << client << QString() << QStringLiteral("has no private key");
    QTest::newRow("missing certificate") << QString() << QStringLiteral("client-key.pem") << QStringLiteral("has no certificate");
    QTest::newRow("not a certificate") << QStringLiteral("text.pem") << QStringLiteral("client-key.pem") << QStringLiteral("has no certificate");
}

void VncEncryptionTest::clientCertificate()
{
    QFETCH(QString, certificate);
    QFETCH(QString, key);
    QFETCH(QString, message);

    group().writeEntry("requireEncryption", true);
    group().writeEntry("serverVerification", ChosenAuthorityOnly);
    group().writeEntry("certificateAuthority", m_dir.filePath(QStringLiteral("root.pem")));
    if (!certificate.isEmpty()) {
        group().writeEntry("clientCertificate", m_dir.filePath(certificate));
    }
    if (!key.isEmpty()) {
        group().writeEntry("clientKey", m_dir.filePath(key));
    }
    createView({
        .veNCryptType = Server::X509None,
        .certificateFile = m_dir.filePath(QStringLiteral("server.pem")),
        .clientAuthorityFile = m_dir.filePath(QStringLiteral("root.pem")),
    });

    if (message.isEmpty()) {
        QVERIFY(connectView());
        return;
    }
    const ConnectionError error = failToConnect();
    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY2(error.message.contains(message), qPrintable(error.message + QLatin1String(" / ") + error.details));
    QVERIFY(!error.transient);
}

// With a server that requires the certificate, and that the user has to accept
void VncEncryptionTest::useEncryptedClientKey(const QString &key)
{
    group().writeEntry("requireEncryption", true);
    group().writeEntry("clientCertificate", m_dir.filePath(QStringLiteral("client.pem")));
    group().writeEntry("clientKey", m_dir.filePath(key));
    createView({
        .veNCryptType = Server::X509None,
        .certificateFile = m_dir.filePath(QStringLiteral("server.pem")),
        .clientAuthorityFile = m_dir.filePath(QStringLiteral("root.pem")),
    });
}

// Returns nullptr if the connection ends without this question
KPasswordDialog *VncEncryptionTest::waitForPassphraseQuestion()
{
    KPasswordDialog *result = nullptr;
    const auto finished = [this, &result] {
        const auto dialogs = m_view->findChildren<KPasswordDialog *>();
        for (KPasswordDialog *dialog : dialogs) {
            if (dialog->isVisible()) { // Not one that was just answered
                result = dialog;
            }
        }
        return result || m_view->connection()->isQuitting();
    };
    return QTest::qWaitFor(finished, Timeout) ? result : nullptr;
}

void VncEncryptionTest::clientKeyPassphrase()
{
    useEncryptedClientKey(QStringLiteral("client-key-encrypted.pem"));
    const auto passwords = std::make_shared<RemoteConnection::KeptPasswords>();
    m_view->connection()->setKeptPasswords(passwords);
    const QSignalSpy requests(m_view->connection(), &RemoteConnection::loginRequested);

    QVERIFY(m_view->connection()->start());
    for (const char *passphrase : {"typo", "passphrase"}) {
        auto *dialog = waitForPassphraseQuestion();
        QVERIFY(dialog);
        QVERIFY(dialog->prompt().contains(QLatin1String("client-key-encrypted.pem")));
        QVERIFY(passwords->isEmpty());
        QVERIFY(dialog->password().isEmpty());
        const QPointer<KPasswordDialog> answered(dialog);
        dialog->setPassword(QLatin1String(passphrase));
        dialog->accept(); // Only closes it a bit later
        QTRY_VERIFY_WITH_TIMEOUT(!answered || !answered->isVisible(), Timeout);
    }

    // Connects again once the certificate is accepted, without asking for the passphrase again
    QTRY_VERIFY_WITH_TIMEOUT(m_view->findChild<KMessageDialog *>(), Timeout);
    auto *question = m_view->findChild<KMessageDialog *>();
    question->setDontAskAgainChecked(true);
    question->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    QCOMPARE(requests.size(), 2);
    QVERIFY(requests.at(0).first().value<RemoteConnection::LoginRequest>().error.isEmpty());
    QVERIFY(!requests.at(1).first().value<RemoteConnection::LoginRequest>().error.isEmpty());

    // The next session of the same window
    const QUrl url = m_view->connection()->url();
    closeView();
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    m_view->connection()->setKeptPasswords(passwords);
    const QSignalSpy otherRequests(m_view->connection(), &RemoteConnection::loginRequested);
    QVERIFY(m_view->connection()->start());
    QTRY_VERIFY_WITH_TIMEOUT(m_view->connection()->status() == RemoteConnection::Connected || !otherRequests.isEmpty(), Timeout);
    QCOMPARE(otherRequests.size(), 0);
    closeView();

    // The passphrase is right, but not the key
    group().writeEntry("clientKey", m_dir.filePath(QStringLiteral("client-key-other-encrypted.pem")));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group()), nullptr));
    m_view->connection()->setKeptPasswords(passwords);
    const ConnectionError error = failToConnect();
    QVERIFY2(error.message.contains(QLatin1String("does not belong")), qPrintable(error.message));
}

void VncEncryptionTest::clientKeyPassphraseCanceled()
{
    useEncryptedClientKey(QStringLiteral("client-key-encrypted.pem"));
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);

    QVERIFY(m_view->connection()->start());
    auto *dialog = waitForPassphraseQuestion();
    QVERIFY(dialog);
    dialog->reject();

    QVERIFY(m_view->connection()->isQuitting());
    QVERIFY(m_view->connection()->canceledByUser());
    QTRY_VERIFY_WITH_TIMEOUT(!m_server->isServing(), Timeout);
    QCOMPARE(errors.size(), 0);
}

QTEST_MAIN(VncEncryptionTest)

#include "vncencryptiontest.moc"
