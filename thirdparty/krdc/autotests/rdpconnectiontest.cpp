/*
    SPDX-FileCopyrightText: 2026 Tony Murray <murraytony@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "connectionerror.h"
#include "fakerdpgateway.h"
#include "fakerdpserver.h"
#include "remoteviewfactory.h"
#include "testcertificates.h"

#include <KConfig>
#include <KConfigGroup>
#include <KMessageDialog>
#include <KPasswordDialog>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QThreadPool>

#include <dlfcn.h>
#include <freerdp/error.h>
#include <freerdp/freerdp.h>
#include <winpr/crypto.h>

#include <chrono>
#include <memory>

// Only reached when something is broken, so long enough for a busy machine
static constexpr std::chrono::seconds Timeout{30};

// The server's certificate is for localhost only
static constexpr QLatin1String UntrustedHost("127.0.0.1");

// Values of RdpHostSettings::ServerVerification
static constexpr int RefuseIfUnknown = 1;
static constexpr int ChosenAuthorityOnly = 2;

// What the gateway says before the connection. Only changed while there is no session.
struct GatewayMessage {
    QString text; // No message if it is empty
    bool needsConsent = false;
};
static GatewayMessage s_gatewayMessage;

// The plugin calls this function instead of the one of FreeRDP, which has the same name. It stands in
// for a gateway, which would need a server of its own.
extern "C" Q_DECL_EXPORT BOOL freerdp_connect(freerdp *instance)
{
    if (!s_gatewayMessage.text.isEmpty()) {
        // The final null character counts in the length, which is in bytes
        const size_t length = size_t(s_gatewayMessage.text.size() + 1) * sizeof(WCHAR);
        const auto *text = reinterpret_cast<const WCHAR *>(s_gatewayMessage.text.utf16());
        const UINT32 type = s_gatewayMessage.needsConsent ? GATEWAY_MESSAGE_CONSENT : GATEWAY_MESSAGE_SERVICE;
        if (!instance->PresentGatewayMessage(instance, type, TRUE, s_gatewayMessage.needsConsent, length, text)) {
            return FALSE;
        }
    }
    using Connect = BOOL (*)(freerdp *);
    static const auto realConnect = reinterpret_cast<Connect>(dlsym(RTLD_NEXT, "freerdp_connect"));
    return realConnect && realConnect(instance);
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

class RdpConnectionTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();

    void quitDuringLogin();
    void refuseCertificate();
    void acceptCertificate_data();
    void acceptCertificate();
    void certificateBeforePassword_data();
    void certificateBeforePassword();
    void acceptedCertificatesAreNotShared();
    void refuseUnknownCertificate();
    void refuseChangedCertificate();
    void changedCertificate_data();
    void changedCertificate();
    void chosenAuthority();
    void chosenAuthorityOnly_data();
    void chosenAuthorityOnly();
    void refuseWithoutTls();
    void connectWithoutTls();
    void wrongPassword();
    void keepsTheTypedPassword();
    void forgetsTheRefusedPassword();
    void serverNotRunning();
    void gatewayTurnedOff();
    void invalidServerAddress_data();
    void invalidServerAddress();
    void acceptGatewayConsent();
    void declineGatewayConsent();
    void gatewayServiceMessage();
    void closedDuringSetup();
    void disconnectedByServer_data();
    void disconnectedByServer();
    void acceptGatewayMessage();
    void refuseGatewayMessage();
    void quitDuringGatewayMessage();
    void showGatewayMessage();

private:
    void createView(QLatin1String host = QLatin1String("localhost"));
    KMessageDialog *waitForCertificateDialog();
    bool waitForStopped();
    ConnectionError failToConnect();
    bool rememberCertificate();
    void setServerVerification(int value, const QString &authority = QString());
    void createGateway();
    QPlainTextEdit *waitForGatewayText();

    RemoteViewFactory *m_factory = nullptr;
    KConfig m_config{QString(), KConfig::SimpleConfig}; // In memory
    std::unique_ptr<FakeRdpServer> m_server;
    std::unique_ptr<FakeRdpGateway> m_gateway;
    std::unique_ptr<RemoteView> m_view;
    bool m_loggedIn = false;
};

void RdpConnectionTest::initTestCase()
{
    const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
    QVERIFY2(result, qPrintable(result.errorText));
    m_factory = result.plugin;
}

void RdpConnectionTest::init()
{
    m_server = std::make_unique<FakeRdpServer>();
    m_loggedIn = false;
    s_gatewayMessage = {};

    m_config.deleteGroup(QStringLiteral("host"));
    KConfigGroup group = m_config.group(QStringLiteral("host"));
    group.writeEntry("resolution", 0); // Fixed size, whatever the screen
    group.writeEntry("sound", 2); // Disabled
    group.writeEntry("securityNLA", false);
    group.writeEntry("authPkgKerberos", false); // Would look for a domain controller
}

void RdpConnectionTest::cleanup()
{
    if (m_view) {
        m_view->connection()->startQuitting();
    }
    m_gateway.reset();
    m_server.reset();
    QThreadPool::globalInstance()->waitForDone();
    m_view.reset();
}

void RdpConnectionTest::createView(QLatin1String host)
{
    const QUrl url(QStringLiteral("rdp://user:password@%1:%2").arg(host).arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
}

KMessageDialog *RdpConnectionTest::waitForCertificateDialog()
{
    const auto finished = [this] {
        return m_view->findChild<KMessageDialog *>() || m_view->connection()->status() == RemoteConnection::Connected;
    };
    return QTest::qWaitFor(finished, Timeout) ? m_view->findChild<KMessageDialog *>() : nullptr;
}

// RdpConnection stops the session in the global thread pool
bool RdpConnectionTest::waitForStopped()
{
    return QTest::qWaitFor(
        [] {
            return QThreadPool::globalInstance()->waitForDone(0);
        },
        Timeout);
}

// FreeRDP reconnects after some errors, which logged in again without a tab
void RdpConnectionTest::quitDuringLogin()
{
    const QSignalSpy connections(m_server.get(), &QTcpServer::newConnection);
    createView();
    m_server->onLogin = [this] {
        m_view->connection()->startQuitting();
    };
    QVERIFY(m_view->connection()->start());
    QTRY_VERIFY_WITH_TIMEOUT(m_view->connection()->isQuitting(), Timeout);

    // After the session has stopped, only a connection that waits to be accepted can be left.
    const auto finished = [&connections] {
        return connections.size() > 1 || QThreadPool::globalInstance()->waitForDone(0);
    };
    QVERIFY(QTest::qWaitFor(finished, Timeout));
    m_server->waitForNewConnection(0);
    QCOMPARE(connections.size(), 1);
}

void RdpConnectionTest::refuseCertificate()
{
    m_server->onLogin = [this] {
        m_loggedIn = true;
    };
    createView(UntrustedHost);
    QVERIFY(m_view->connection()->start());
    KMessageDialog *dialog = waitForCertificateDialog();
    QVERIFY(dialog);

    dialog->reject();

    QVERIFY(waitForStopped());
    QVERIFY(!m_loggedIn);
    QVERIFY(m_view->connection()->isQuitting());
    QVERIFY(m_view->connection()->canceledByUser()); // or the tab offers to connect again
}

void RdpConnectionTest::acceptCertificate_data()
{
    QTest::addColumn<bool>("remember");

    QTest::newRow("once") << false;
    QTest::newRow("remember") << true;
}

void RdpConnectionTest::acceptCertificate()
{
    QFETCH(bool, remember);

    createView(UntrustedHost);
    const QSignalSpy changes(m_view->connection(), &RemoteConnection::certificateChanged);
    QVERIFY(m_view->connection()->start());
    KMessageDialog *dialog = waitForCertificateDialog();
    QVERIFY(dialog);
    dialog->setDontAskAgainChecked(remember);
    dialog->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    m_view->connection()->startQuitting();
    QVERIFY(waitForStopped());
    QCOMPARE(changes.size(), 0); // It is the first one

    createView(UntrustedHost);
    QVERIFY(m_view->connection()->start());
    QCOMPARE(waitForCertificateDialog() == nullptr, remember);
}

void RdpConnectionTest::certificateBeforePassword_data()
{
    QTest::addColumn<bool>("logIn");

    QTest::newRow("log in") << true;
    QTest::newRow("cancel") << false;
}

// Without NLA, FreeRDP asks for the password first
void RdpConnectionTest::certificateBeforePassword()
{
    QFETCH(bool, logIn);

    m_server->onLogin = [this] {
        m_loggedIn = true;
    };
    const QUrl url(QStringLiteral("rdp://alice@%1:%2").arg(UntrustedHost).arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
    QVERIFY(m_view->connection()->start());
    const auto asked = [this] {
        return m_view->findChild<QDialog *>() != nullptr;
    };
    QVERIFY(QTest::qWaitFor(asked, Timeout));
    auto *certificate = m_view->findChild<KMessageDialog *>();
    QVERIFY(certificate);
    certificate->done(KMessageDialog::PrimaryAction);

    QTRY_VERIFY_WITH_TIMEOUT(m_view->findChild<KPasswordDialog *>(), Timeout);
    auto *login = m_view->findChild<KPasswordDialog *>();
    QCOMPARE(login->username(), QStringLiteral("alice"));
    if (!logIn) {
        login->reject();
        QVERIFY(waitForStopped());
        QVERIFY(m_view->connection()->canceledByUser());
        QVERIFY(!m_loggedIn);
        return;
    }
    login->setPassword(QStringLiteral("secret"));
    login->accept();
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    QCOMPARE(m_server->userName, QStringLiteral("alice"));
    QCOMPARE(m_server->password, QStringLiteral("secret"));
}

// Returns the error, which has an unknown stage if there was none
ConnectionError RdpConnectionTest::failToConnect()
{
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    const auto failed = [&errors] {
        return !errors.isEmpty();
    };
    if (!m_view->connection()->start() || !QTest::qWaitFor(failed, Timeout)) {
        return {};
    }
    return errors.first().first().value<ConnectionError>();
}

// Accepts the certificate for good, then disconnects
bool RdpConnectionTest::rememberCertificate()
{
    createView(UntrustedHost);
    if (!m_view->connection()->start()) {
        return false;
    }
    KMessageDialog *dialog = waitForCertificateDialog();
    if (!dialog) {
        return false;
    }
    dialog->setDontAskAgainChecked(true);
    dialog->done(KMessageDialog::PrimaryAction);
    const auto connected = [this] {
        return m_view->connection()->status() == RemoteConnection::Connected;
    };
    if (!QTest::qWaitFor(connected, Timeout)) {
        return false;
    }
    m_view->connection()->startQuitting();
    return waitForStopped();
}

void RdpConnectionTest::setServerVerification(int value, const QString &authority)
{
    KConfigGroup group = m_config.group(QStringLiteral("host"));
    group.writeEntry("serverVerification", value);
    group.writeEntry("certificateAuthority", authority);
}

// Those of FreeRDP's own folder count for KRDC and other applications too
void RdpConnectionTest::acceptedCertificatesAreNotShared()
{
    const QDir accepted(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QLatin1String("/freerdp/server"));
    const auto count = accepted.entryList(QDir::Files).size();

    QVERIFY(rememberCertificate());

    QCOMPARE(accepted.entryList(QDir::Files).size(), count + 1);
    QVERIFY(!QFileInfo::exists(qEnvironmentVariable("XDG_CONFIG_HOME") + QLatin1String("/freerdp/server")));
}

void RdpConnectionTest::refuseUnknownCertificate()
{
    m_server->onLogin = [this] {
        m_loggedIn = true;
    };
    setServerVerification(RefuseIfUnknown);
    createView(UntrustedHost);

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY(!error.transient);
    QVERIFY(!m_view->findChild<KMessageDialog *>());
    m_view->connection()->startQuitting();
    QVERIFY(waitForStopped());
    QVERIFY(!m_loggedIn);
}

void RdpConnectionTest::refuseChangedCertificate()
{
    QVERIFY(rememberCertificate());
    setServerVerification(RefuseIfUnknown);

    // Accepted before, so it is known
    createView(UntrustedHost);
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    m_view->connection()->startQuitting();
    QVERIFY(waitForStopped());

    m_server->renewCertificate();
    createView(UntrustedHost);
    const QSignalSpy spy(m_view->connection(), &RemoteConnection::certificateChanged);
    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY(!m_view->findChild<KMessageDialog *>());
    const auto changes = changesOf(spy);
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().answer, Answer::RefusedBySettings);
    QCOMPARE(changes.first().fingerprint, certificateFingerprint(m_server->certificateFile()));
    QVERIFY(!changes.first().gateway);
}

void RdpConnectionTest::changedCertificate_data()
{
    QTest::addColumn<Answer>("answer");

    QTest::newRow("once") << Answer::AcceptedOnce;
    QTest::newRow("remember") << Answer::Remembered;
    QTest::newRow("refuse") << Answer::RefusedByUser;
}

void RdpConnectionTest::changedCertificate()
{
    QFETCH(Answer, answer);

    QVERIFY(rememberCertificate());
    m_server->renewCertificate();
    createView(UntrustedHost);
    const QSignalSpy spy(m_view->connection(), &RemoteConnection::certificateChanged);
    QVERIFY(m_view->connection()->start());
    KMessageDialog *dialog = waitForCertificateDialog();
    QVERIFY(dialog);
    QCOMPARE(spy.size(), 0); // Not before the answer

    dialog->setDontAskAgainChecked(answer == Answer::Remembered);
    if (answer == Answer::RefusedByUser) {
        dialog->reject();
    } else {
        dialog->done(KMessageDialog::PrimaryAction);
        QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    }
    m_view->connection()->startQuitting();
    QVERIFY(waitForStopped());

    const auto changes = changesOf(spy);
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().answer, answer);
    QCOMPARE(changes.first().fingerprint, certificateFingerprint(m_server->certificateFile()));
    QVERIFY(!changes.first().gateway);
}

void RdpConnectionTest::chosenAuthority()
{
    setServerVerification(ChosenAuthorityOnly, m_server->certificateFile());
    createView();
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    QCOMPARE(m_view->connection()->encryption(), RemoteConnection::Encryption::Encrypted);
}

void RdpConnectionTest::chosenAuthorityOnly_data()
{
    QTest::addColumn<bool>("otherAuthority");
    QTest::addColumn<bool>("rightName");

    // OpenSSL trusts the certificate for localhost, and the user accepts it for the other address
    QTest::newRow("trusted by the system") << true << true;
    QTest::newRow("accepted before") << true << false;
    QTest::newRow("wrong name") << false << false;
}

void RdpConnectionTest::chosenAuthorityOnly()
{
    QFETCH(bool, otherAuthority);
    QFETCH(bool, rightName);

    QVERIFY(rememberCertificate());
    QTemporaryDir dir;
    QString authority = m_server->certificateFile();
    if (otherAuthority) {
        const QString serverCertificate = dir.filePath(QStringLiteral("server.pem"));
        authority = dir.filePath(QStringLiteral("authority.pem"));
        QVERIFY(QFile::copy(m_server->certificateFile(), serverCertificate));
        m_server->renewCertificate();
        QVERIFY(QFile::copy(m_server->certificateFile(), authority));
        // Back to the first certificate, which this authority has not issued
        QVERIFY(QFile::remove(m_server->certificateFile()));
        QVERIFY(QFile::copy(serverCertificate, m_server->certificateFile()));
    }
    setServerVerification(ChosenAuthorityOnly, authority);
    createView(rightName ? QLatin1String("localhost") : UntrustedHost);

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY(!error.transient);
    QVERIFY(!m_view->findChild<KMessageDialog *>());
}

void RdpConnectionTest::refuseWithoutTls()
{
    m_server->withoutTls = true;
    m_server->onLogin = [this] {
        m_loggedIn = true;
    };
    createView();

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Security);
    QVERIFY(!error.transient);
    m_view->connection()->startQuitting();
    QVERIFY(waitForStopped());
    QVERIFY(!m_loggedIn);
}

void RdpConnectionTest::connectWithoutTls()
{
    m_server->withoutTls = true;
    m_config.group(QStringLiteral("host")).writeEntry("requireEncryption", false);
    createView();
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    QCOMPARE(m_view->connection()->encryption(), RemoteConnection::Encryption::NotSecure);
}

// Repeating a wrong password by reconnecting automatically could lock the account
void RdpConnectionTest::wrongPassword()
{
    BYTE hash[WINPR_MD4_DIGEST_LENGTH];
    if (!winpr_Digest(WINPR_MD_MD4, "", 0, hash, sizeof(hash))) {
        QSKIP("Network Level Authentication needs MD4, which this OpenSSL does not have");
    }

    m_server->rejectLogins = true;
    m_config.group(QStringLiteral("host")).writeEntry("securityNLA", true);
    createView();

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Authentication);
    QVERIFY(!error.transient);
}

void RdpConnectionTest::keepsTheTypedPassword()
{
    const auto passwords = std::make_shared<RemoteConnection::KeptPasswords>();
    QUrl url(QStringLiteral("rdp://alice@localhost:%1").arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
    m_view->connection()->setKeptPasswords(passwords);
    QVERIFY(m_view->connection()->start());
    QTRY_VERIFY_WITH_TIMEOUT(m_view->findChild<KPasswordDialog *>(), Timeout);
    auto *login = m_view->findChild<KPasswordDialog *>();
    login->setUsername(QStringLiteral("bob")); // The next view gets this account in its address
    login->setPassword(QStringLiteral("secret"));
    login->accept();
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    QCOMPARE(passwords->values(), QStringList{QStringLiteral("secret")});

    url = m_view->connection()->url();
    m_view->connection()->startQuitting();
    QVERIFY(waitForStopped());
    m_server->password.clear();
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
    m_view->connection()->setKeptPasswords(passwords);
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout); // Without asking
    QCOMPARE(m_server->userName, QStringLiteral("bob"));
    QCOMPARE(m_server->password, QStringLiteral("secret"));
}

void RdpConnectionTest::forgetsTheRefusedPassword()
{
    BYTE hash[WINPR_MD4_DIGEST_LENGTH];
    if (!winpr_Digest(WINPR_MD_MD4, "", 0, hash, sizeof(hash))) {
        QSKIP("Network Level Authentication needs MD4, which this OpenSSL does not have");
    }

    m_server->rejectLogins = true;
    m_config.group(QStringLiteral("host")).writeEntry("securityNLA", true);
    const QUrl url(QStringLiteral("rdp://alice@localhost:%1").arg(m_server->serverPort()));
    const auto passwords = std::make_shared<RemoteConnection::KeptPasswords>();
    passwords->insert(url.toDisplayString(QUrl::StripTrailingSlash), QStringLiteral("old"));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
    m_view->connection()->setKeptPasswords(passwords);
    QVERIFY(m_view->connection()->start());
    QTRY_VERIFY_WITH_TIMEOUT(m_view->findChild<KPasswordDialog *>(), Timeout);
    QVERIFY(passwords->isEmpty());
    QVERIFY(!m_view->findChild<KPasswordDialog *>()->keepPassword()); // It was never saved
}

void RdpConnectionTest::serverNotRunning()
{
    createView();
    m_server->close();

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Network);
    QVERIFY(error.transient);
}

// Its address stays saved, but advice about it only misleads
void RdpConnectionTest::gatewayTurnedOff()
{
    const QString gateway = QStringLiteral("gateway.invalid");
    KConfigGroup group = m_config.group(QStringLiteral("host"));
    group.writeEntry("useGateway", false);
    group.writeEntry("gatewayServer", gateway);
    createView();
    m_server->close();

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Network);
    QVERIFY(!error.steps.join(QLatin1Char('\n')).contains(gateway));
}

void RdpConnectionTest::invalidServerAddress_data()
{
    QTest::addColumn<QString>("option");
    QTest::addColumn<QString>("addressKey");
    QTest::addColumn<QString>("address");

    for (const QString &address : {QStringLiteral("server:99999"), QString()}) {
        const char *problem = address.isEmpty() ? "missing" : "invalid";
        QTest::addRow("gateway, %s", problem) << QStringLiteral("useGateway") << QStringLiteral("gatewayServer") << address;
        QTest::addRow("proxy, %s", problem) << QStringLiteral("useProxy") << QStringLiteral("proxyHost") << address;
    }
}

// Connecting directly instead would send the login around the gateway or proxy
void RdpConnectionTest::invalidServerAddress()
{
    QFETCH(const QString, option);
    QFETCH(const QString, addressKey);
    QFETCH(const QString, address);
    KConfigGroup group = m_config.group(QStringLiteral("host"));
    group.writeEntry(option, true);
    group.writeEntry(addressKey, address);
    const QSignalSpy connections(m_server.get(), &QTcpServer::newConnection);
    createView();

    const ConnectionError error = failToConnect();

    QVERIFY(!error.message.isEmpty());
    QVERIFY(error.message.contains(address));
    QVERIFY(connections.isEmpty());
}

void RdpConnectionTest::createGateway()
{
    m_gateway = std::make_unique<FakeRdpGateway>();
    KConfigGroup group = m_config.group(QStringLiteral("host"));
    group.writeEntry("useGateway", true);
    group.writeEntry("gatewayServer", QStringLiteral("localhost:%1").arg(m_gateway->serverPort()));
}

QPlainTextEdit *RdpConnectionTest::waitForGatewayText()
{
    const auto shown = [this] {
        return m_view->findChild<QPlainTextEdit *>() != nullptr;
    };
    return QTest::qWaitFor(shown, Timeout) ? m_view->findChild<QPlainTextEdit *>() : nullptr;
}

void RdpConnectionTest::acceptGatewayConsent()
{
    createGateway();
    m_gateway->consentMessage = QStringLiteral("Only for <b>staff</b> & guests");
    createView();
    QVERIFY(m_view->connection()->start());
    const QPlainTextEdit *text = waitForGatewayText();
    QVERIFY(text);
    QCOMPARE(text->toPlainText(), m_gateway->consentMessage);
    QVERIFY(!m_gateway->consented);

    qobject_cast<QDialog *>(text->window())->accept();

    QTRY_VERIFY_WITH_TIMEOUT(m_gateway->consented, Timeout);
}

void RdpConnectionTest::declineGatewayConsent()
{
    createGateway();
    m_gateway->consentMessage = QStringLiteral("Only for staff");
    createView();
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    QVERIFY(m_view->connection()->start());
    const QPlainTextEdit *text = waitForGatewayText();
    QVERIFY(text);

    qobject_cast<QDialog *>(text->window())->reject();

    QVERIFY(waitForStopped());
    QVERIFY(!m_gateway->consented);
    QVERIFY(m_view->connection()->canceledByUser());
    QVERIFY(errors.isEmpty());
}

// Refusing the message, or waiting for the user to read it, would stop the connection
void RdpConnectionTest::gatewayServiceMessage()
{
    createGateway();
    createView();
    QVERIFY(m_view->connection()->start());

    const auto finished = [this] {
        return m_gateway->answeredAfterMessage || m_view->connection()->status() == RemoteConnection::Disconnected;
    };
    QVERIFY(QTest::qWaitFor(finished, Timeout));
    QVERIFY(m_gateway->answeredAfterMessage);
}

void RdpConnectionTest::closedDuringSetup()
{
    connect(m_server.get(), &QTcpServer::newConnection, this, [this] {
        m_server->disconnectClient();
    });
    createView();

    const ConnectionError error = failToConnect();

    QCOMPARE(error.stage, ConnectionError::Stage::Session);
    QVERIFY(error.transient);
}

void RdpConnectionTest::disconnectedByServer_data()
{
    QTest::addColumn<quint32>("errorInfo");
    QTest::addColumn<bool>("isError");
    QTest::addColumn<ConnectionError::Stage>("stage");
    QTest::addColumn<bool>("reconnects");

    // Reconnecting would take the session back from the other user
    QTest::newRow("taken over by another user") << quint32(ERRINFO_DISCONNECTED_BY_OTHER_CONNECTION) << true << ConnectionError::Stage::SessionEnded << false;
    QTest::newRow("user signed out") << quint32(ERRINFO_LOGOFF_BY_USER) << false << ConnectionError::Stage::Unknown << false;
    QTest::newRow("connection lost") << quint32(ERRINFO_SUCCESS) << true << ConnectionError::Stage::ConnectionLost << true;
}

void RdpConnectionTest::disconnectedByServer()
{
    QFETCH(quint32, errorInfo);
    QFETCH(bool, isError);
    QFETCH(ConnectionError::Stage, stage);
    QFETCH(bool, reconnects);

    createView();
    QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    const QSignalSpy disconnected(m_view->connection(), &RemoteConnection::disconnected);
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);

    m_server->disconnectClient(errorInfo);

    QTRY_COMPARE_WITH_TIMEOUT(disconnected.size(), 1, Timeout);
    QCOMPARE(errors.size(), isError ? 1 : 0);
    QCOMPARE(m_view->connection()->canceledByUser(), !isError);
    if (isError) {
        const auto error = errors.first().first().value<ConnectionError>();
        QCOMPARE(error.stage, stage);
        QCOMPARE(error.transient, reconnects);
    }
}

void RdpConnectionTest::acceptGatewayMessage()
{
    const auto answers = std::make_shared<RemoteConnection::KeptPasswords>();
    const auto connectAgain = [this, &answers] {
        if (m_view) {
            m_view->connection()->startQuitting();
            if (!waitForStopped()) {
                return false;
            }
        }
        createView();
        m_view->connection()->setKeptPasswords(answers);
        return m_view->connection()->start();
    };
    const auto answered = [this] {
        return m_view->findChild<QDialog *>() || m_view->connection()->status() == RemoteConnection::Connected;
    };

    s_gatewayMessage = {.text = QStringLiteral("<b>Rules</b>\r\nWork only"), .needsConsent = true};
    QVERIFY(connectAgain());
    QVERIFY(QTest::qWaitFor(answered, Timeout));
    auto *dialog = m_view->findChild<QDialog *>();
    QVERIFY(dialog);
    QCOMPARE(dialog->findChild<QPlainTextEdit *>()->toPlainText(), QStringLiteral("<b>Rules</b>\nWork only"));
    const auto buttons = dialog->findChild<QDialogButtonBox *>()->buttons();
    for (QAbstractButton *button : buttons) {
        const bool accepts = dialog->findChild<QDialogButtonBox *>()->buttonRole(button) == QDialogButtonBox::AcceptRole;
        QCOMPARE(qobject_cast<QPushButton *>(button)->isDefault(), !accepts); // Pressing Enter is no consent
    }
    dialog->accept();
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);

    // To reconnect without the user
    QVERIFY(connectAgain());
    QVERIFY(QTest::qWaitFor(answered, Timeout));
    QVERIFY(!m_view->findChild<QDialog *>());

    m_view->connection()->startQuitting();
    QVERIFY(waitForStopped());
    s_gatewayMessage.text = QStringLiteral("Other rules");
    QVERIFY(connectAgain());
    QVERIFY(QTest::qWaitFor(answered, Timeout));
    QVERIFY(m_view->findChild<QDialog *>());
}

void RdpConnectionTest::refuseGatewayMessage()
{
    m_server->onLogin = [this] {
        m_loggedIn = true;
    };
    s_gatewayMessage = {.text = QStringLiteral("Rules"), .needsConsent = true};
    createView();
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    QVERIFY(m_view->connection()->start());
    QTRY_VERIFY_WITH_TIMEOUT(m_view->findChild<QDialog *>(), Timeout);

    m_view->findChild<QDialog *>()->reject();

    QVERIFY(waitForStopped());
    QVERIFY(m_view->connection()->canceledByUser());
    QVERIFY(errors.isEmpty());
    QVERIFY(!m_loggedIn);
}

// The session waits for the answer
void RdpConnectionTest::quitDuringGatewayMessage()
{
    s_gatewayMessage = {.text = QStringLiteral("Rules"), .needsConsent = true};
    createView();
    QVERIFY(m_view->connection()->start());
    QTRY_VERIFY_WITH_TIMEOUT(m_view->findChild<QDialog *>(), Timeout);

    m_view->connection()->startQuitting();

    QVERIFY(waitForStopped());
    QTRY_VERIFY(!m_view->findChild<QDialog *>());
}

void RdpConnectionTest::showGatewayMessage()
{
    s_gatewayMessage = {.text = QStringLiteral("Restart at noon"), .needsConsent = false};
    createView();
    const QSignalSpy messages(m_view->connection(), &RemoteConnection::gatewayMessage);
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout); // Without waiting for the user
    QCOMPARE(messages.size(), 1);
    QCOMPARE(messages.first().first().toString(), QStringLiteral("Restart at noon"));
    QVERIFY(!m_view->findChild<QDialog *>());
}

int main(int argc, char *argv[])
{
    // FreeRDP finds the user's files without QStandardPaths, so test mode is not enough
    QTemporaryDir home;
    for (const char *variable : {"HOME", "XDG_CONFIG_HOME", "XDG_CONFIG_DIRS", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"}) {
        qputenv(variable, QFile::encodeName(home.path()));
    }
    qputenv("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    qputenv("KRB5_CONFIG", "/dev/null"); // The gateway login would look for the default realm's server
    qputenv("no_proxy", "*");
    qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    RdpConnectionTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "rdpconnectiontest.moc"
