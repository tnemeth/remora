/*
    SPDX-FileCopyrightText: 2026 Tony Murray <murraytony@gmail.com>
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Certificates are checked for the server the user connects to, not for the local end of an SSH tunnel.

#include "connectionerror.h"
#include "fakerdpserver.h"
#include "fakesshserver.h"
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

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThreadPool>

#include <dlfcn.h>
#include <pwd.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <memory>

// As in sshtunneltest.cpp: libssh finds known_hosts with getpwuid_r(), so this keeps it in the test's own HOME.
extern "C" Q_DECL_EXPORT int getpwuid_r(uid_t uid, struct passwd *pwd, char *buf, size_t buflen, struct passwd **result)
{
    using GetPwUidR = int (*)(uid_t, struct passwd *, char *, size_t, struct passwd **);
    static const auto realGetPwUidR = reinterpret_cast<GetPwUidR>(dlsym(RTLD_NEXT, "getpwuid_r"));
    if (!realGetPwUidR) {
        return ENOENT;
    }
    const int rc = realGetPwUidR(uid, pwd, buf, buflen, result);
    if (rc == 0 && *result && uid == getuid()) {
        if (const char *home = std::getenv("HOME"); home && *home) {
            pwd->pw_dir = const_cast<char *>(home);
        }
    }
    return rc;
}

// Only reached when something is broken, so long enough for a busy machine
static constexpr std::chrono::seconds Timeout{30};

// "serverVerification", for RDP and VNC
static constexpr int ChosenAuthorityOnly = 2;

class TunnelCertificateTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();

    void rdpRemembersTheCertificate();
    void rdpChecksTheName();
    void vncRemembersTheCertificate();
    void vncChecksTheName_data();
    void vncChecksTheName();

private:
    QString writeCertificate(const QString &name, const Certificate &certificate);
    bool trustSshServer(const QString &host);
    bool start(RemoteViewFactory *factory, const QUrl &url);
    bool waitForEnd();

    RemoteViewFactory *m_rdp = nullptr;
    RemoteViewFactory *m_vnc = nullptr;
    KConfig m_config{QString(), KConfig::SimpleConfig}; // In memory
    KConfigGroup m_group = m_config.group(QStringLiteral("host"));
    QTemporaryDir m_dir;
    std::unique_ptr<FakeSshServer> m_ssh;
    std::unique_ptr<RemoteView> m_view;
};

static RemoteViewFactory *loadPlugin(const QString &file, QObject *parent)
{
    return KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(file), parent).plugin;
}

void TunnelCertificateTest::initTestCase()
{
    m_rdp = loadPlugin(QStringLiteral(RDP_PLUGIN_FILE), this);
    m_vnc = loadPlugin(QStringLiteral(VNC_PLUGIN_FILE), this);
    QVERIFY(m_rdp && m_vnc);
    Settings::setWalletSupport(false); // Never use the keychain
    writeCertificate(QStringLiteral("system-root.pem"), createCertificate("System root", nullptr, nullptr));
}

QString TunnelCertificateTest::writeCertificate(const QString &name, const Certificate &certificate)
{
    QFile file(m_dir.filePath(name));
    const QByteArray content = certificate.pem() + certificate.keyPem();
    if (!file.open(QFile::WriteOnly) || file.write(content) != content.size()) {
        qFatal("Cannot write %s", qPrintable(file.fileName()));
    }
    return file.fileName();
}

void TunnelCertificateTest::init()
{
    m_ssh = std::make_unique<FakeSshServer>();
    // Stands for the authorities of the system. FakeRdpServer replaces it with its own certificate.
    qputenv("SSL_CERT_FILE", QFile::encodeName(m_dir.filePath(QStringLiteral("system-root.pem"))));
    m_config.deleteGroup(QStringLiteral("host"));
    m_group.writeEntry("use_ssh_tunnel", true);
    m_group.writeEntry("use_ssh_tunnel_loopback", true);
    m_group.writeEntry("ssh_tunnel_port", int(m_ssh->port()));
    m_group.writeEntry("ssh_tunnel_user_name", "testuser");
    // For RDP
    m_group.writeEntry("resolution", 0); // Fixed size, whatever the screen
    m_group.writeEntry("sound", 2); // Disabled
    m_group.writeEntry("securityNLA", false);
    m_group.writeEntry("authPkgKerberos", false); // Would look for a domain controller
}

void TunnelCertificateTest::cleanup()
{
    if (m_view) {
        m_view->connection()->startQuitting();
    }
    QThreadPool::globalInstance()->waitForDone(); // RdpView stops the session there
    m_view.reset();
    m_ssh.reset();
    QDir(qEnvironmentVariable("HOME") + QLatin1String("/.ssh")).removeRecursively();
}

bool TunnelCertificateTest::trustSshServer(const QString &host)
{
    const QString folder = qEnvironmentVariable("HOME") + QLatin1String("/.ssh");
    QFile file(folder + QLatin1String("/known_hosts"));
    if (!QDir().mkpath(folder) || !file.open(QIODevice::WriteOnly)) {
        return false;
    }
    const QByteArray entry = m_ssh->knownHostsEntry(host);
    return file.write(entry) == entry.size();
}

// Opens the tunnel. The session then connects through it.
bool TunnelCertificateTest::start(RemoteViewFactory *factory, const QUrl &url)
{
    if (!trustSshServer(url.host())) {
        return false;
    }
    m_view.reset(factory->createView(factory->createConnection(url, m_group), nullptr));
    KPasswordDialog *dialog = nullptr;
    const auto asked = [this, &dialog] {
        dialog = m_view->findChild<KPasswordDialog *>();
        return dialog || m_view->connection()->isQuitting();
    };
    if (!m_view->connection()->start() || !QTest::qWaitFor(asked, Timeout) || !dialog) {
        return false;
    }
    dialog->setPassword(QStringLiteral("secret"));
    dialog->accept();
    return true;
}

// Until it is connected, asks about the certificate, or fails
bool TunnelCertificateTest::waitForEnd()
{
    return QTest::qWaitFor(
        [this] {
            return m_view->connection()->status() == RemoteConnection::Connected || m_view->findChild<KMessageDialog *>() || m_view->connection()->isQuitting();
        },
        Timeout);
}

// The local port of the tunnel changes each time, and must not make the certificate unknown again
void TunnelCertificateTest::rdpRemembersTheCertificate()
{
    FakeRdpServer server;
    // The certificate is for localhost only, so the user is asked
    const QUrl url(QStringLiteral("rdp://user:password@127.0.0.1:%1").arg(server.serverPort()));

    QVERIFY(start(m_rdp, url));
    QVERIFY(waitForEnd());
    auto *dialog = m_view->findChild<KMessageDialog *>();
    QVERIFY(dialog);
    dialog->setDontAskAgainChecked(true);
    dialog->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    m_view->connection()->startQuitting();
    QTRY_VERIFY_WITH_TIMEOUT(QThreadPool::globalInstance()->waitForDone(0), Timeout);

    QVERIFY(start(m_rdp, url));
    QVERIFY(waitForEnd());
    QVERIFY(!m_view->findChild<KMessageDialog *>());
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
    // Both went through the tunnel
    const FakeSshServer::ForwardTarget target{QStringLiteral("127.0.0.1"), server.serverPort()};
    QCOMPARE(m_ssh->forwardedTargets(), QList<FakeSshServer::ForwardTarget>({target, target}));

    m_view->connection()->startQuitting();
    QTRY_VERIFY_WITH_TIMEOUT(QThreadPool::globalInstance()->waitForDone(0), Timeout);
}

void TunnelCertificateTest::rdpChecksTheName()
{
    FakeRdpServer server;
    m_group.writeEntry("serverVerification", ChosenAuthorityOnly);
    m_group.writeEntry("certificateAuthority", server.certificateFile());

    QVERIFY(start(m_rdp, QUrl(QStringLiteral("rdp://user:password@localhost:%1").arg(server.serverPort()))));
    QVERIFY(waitForEnd());
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
    QCOMPARE(m_ssh->forwardedTargets().size(), 1);

    m_view->connection()->startQuitting();
    QTRY_VERIFY_WITH_TIMEOUT(QThreadPool::globalInstance()->waitForDone(0), Timeout);
}

void TunnelCertificateTest::vncRemembersTheCertificate()
{
    // Also for another name, as when the server only knows its own local address
    const QString file = writeCertificate(QStringLiteral("server.pem"), createCertificate("server", "DNS:other.test", nullptr));
    FakeVeNCryptServer server({.certificateFile = file});
    const QUrl url(QStringLiteral("vnc://localhost:%1").arg(server.serverPort()));

    QVERIFY(start(m_vnc, url));
    QVERIFY(waitForEnd());
    auto *dialog = m_view->findChild<KMessageDialog *>();
    QVERIFY(dialog);
    dialog->setDontAskAgainChecked(true);
    dialog->done(KMessageDialog::PrimaryAction);
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    m_view->connection()->startQuitting();
    QTRY_VERIFY_WITH_TIMEOUT(!server.isServing(), Timeout);

    QVERIFY(start(m_vnc, url));
    QVERIFY(waitForEnd());
    QVERIFY(!m_view->findChild<KMessageDialog *>());
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
    // Before the question, after it, then the second session
    const FakeSshServer::ForwardTarget target{QStringLiteral("127.0.0.1"), server.serverPort()};
    QCOMPARE(m_ssh->forwardedTargets(), QList<FakeSshServer::ForwardTarget>({target, target, target}));

    m_view->connection()->startQuitting();
    QTRY_VERIFY_WITH_TIMEOUT(!server.isServing(), Timeout);
}

void TunnelCertificateTest::vncChecksTheName_data()
{
    QTest::addColumn<QByteArray>("name");
    QTest::addColumn<bool>("accepted");

    QTest::newRow("name of the server") << QByteArray("DNS:localhost") << true;
    QTest::newRow("local end of the tunnel") << QByteArray("IP:127.0.0.1") << false;
}

void TunnelCertificateTest::vncChecksTheName()
{
    QFETCH(QByteArray, name);
    QFETCH(bool, accepted);

    const QString file = writeCertificate(QStringLiteral("server.pem"), createCertificate("server", name.constData(), nullptr));
    FakeVeNCryptServer server({.certificateFile = file});
    m_group.writeEntry("requireEncryption", true);
    m_group.writeEntry("serverVerification", ChosenAuthorityOnly);
    m_group.writeEntry("certificateAuthority", file);

    QVERIFY(start(m_vnc, QUrl(QStringLiteral("vnc://localhost:%1").arg(server.serverPort()))));
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    QVERIFY(waitForEnd());
    QCOMPARE(m_view->connection()->status() == RemoteConnection::Connected, accepted);
    QCOMPARE(m_ssh->forwardedTargets().size(), 1);
    if (!accepted) {
        QVERIFY(!errors.isEmpty());
        QVERIFY(errors.first().first().value<ConnectionError>().message.contains(QLatin1String("another name")));
    }

    m_view->connection()->startQuitting();
    QTRY_VERIFY_WITH_TIMEOUT(!server.isServing(), Timeout);
}

int main(int argc, char *argv[])
{
    // FreeRDP and libssh find the user's files without QStandardPaths, so test mode is not enough
    QTemporaryDir home;
    if (!home.isValid()) {
        qFatal("Cannot create temporary HOME directory");
    }
    for (const char *variable : {"HOME", "XDG_CONFIG_HOME", "XDG_CONFIG_DIRS", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"}) {
        qputenv(variable, QFile::encodeName(home.path()));
    }
    qputenv("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    qputenv("no_proxy", "*");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qunsetenv("SSH_AUTH_SOCK");

    QApplication app(argc, argv);
    TunnelCertificateTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tunnelcertificatetest.moc"
