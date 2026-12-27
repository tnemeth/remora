/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "fakerdpserver.h"
#include "remoteviewfactory.h"

#include <KConfig>
#include <KConfigGroup>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QThreadPool>
#include <QWidget>

#include <chrono>
#include <memory>

// Only reached when something is broken, so long enough for a busy machine
static constexpr std::chrono::seconds Timeout{30};

// Same layout as in cups/cups.h, which building Remora does not need
struct cups_dest_t {
    char *name;
    char *instance;
    int is_default;
    int num_options;
    void *options;
};

// FreeRDP calls these functions instead of those of CUPS, which have the same names: the test must
// not depend on the printers of this computer.
extern "C" Q_DECL_EXPORT int cupsGetDests(cups_dest_t **printers)
{
    static char office[] = "Office";
    static char attic[] = "Attic";
    static cups_dest_t all[] = {{office, nullptr, 1, 0, nullptr}, {attic, nullptr, 0, 0, nullptr}};
    *printers = all;
    return 2;
}

extern "C" Q_DECL_EXPORT void cupsFreeDests(int, cups_dest_t *)
{
}

/** Changes the folder that an RDP session shares while it is connected. Also shares printers. */
class RdpSharedFolderTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void sharesAFolderChosenLater();
    void changesTheFolderOfTheSettings();
    void sharesThePrinters();
    void cleanup();

private:
    void connectSharing(const QString &folder);
    bool waitForDrives(const QStringList &names) const;

    const QTemporaryDir m_dir;
    RemoteViewFactory *m_factory = nullptr;
    KConfig m_config{QString(), KConfig::SimpleConfig};
    std::unique_ptr<QWidget> m_parent;
    std::unique_ptr<FakeRdpServer> m_server;
    std::unique_ptr<RemoteView> m_view;
};

void RdpSharedFolderTest::initTestCase()
{
    const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
    QVERIFY2(result, qPrintable(result.errorText));
    m_factory = result.plugin;
    for (const char *name : {"first", "second"}) { // Short, as the protocol cuts the names
        QVERIFY(QDir(m_dir.path()).mkdir(QLatin1String(name)));
    }
}

void RdpSharedFolderTest::cleanup()
{
    if (m_view) {
        m_view->connection()->startQuitting();
    }
    m_server.reset();
    QThreadPool::globalInstance()->waitForDone();
    m_view.reset();
    m_parent.reset();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    m_config.deleteGroup(QStringLiteral("host"));
}

void RdpSharedFolderTest::connectSharing(const QString &folder)
{
    m_parent = std::make_unique<QWidget>();
    m_parent->resize(800, 600);
    KConfigGroup group = m_config.group(QStringLiteral("host"));
    group.writeEntry("sound", 2); // Disabled, as it can also open the channel for drives
    group.writeEntry("securityNLA", false);
    if (!folder.isEmpty()) {
        group.writeEntry("shareMedia", folder);
    }

    m_server = std::make_unique<FakeRdpServer>();
    m_server->enableDrives = true;
    const QUrl url(QStringLiteral("rdp://user:password@localhost:%1").arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group), m_parent.get()));
    QVERIFY(m_view->connection()->supportsFolderSharing());
    QCOMPARE(m_view->connection()->sharedFolder(), folder);
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
}

bool RdpSharedFolderTest::waitForDrives(const QStringList &names) const
{
    return QTest::qWaitFor(
        [this, &names] {
            return m_server->clientDrives.values() == names;
        },
        Timeout);
}

void RdpSharedFolderTest::sharesAFolderChosenLater()
{
    connectSharing(QString());
    if (QTest::currentTestFailed()) {
        return;
    }
    QTest::qWait(2500); // FreeRDP checks for drives every second
    QVERIFY(m_server->clientDrives.isEmpty());

    m_view->connection()->setSharedFolder(m_dir.filePath(QStringLiteral("first")));
    QVERIFY(waitForDrives({QStringLiteral("first")}));
    m_view->connection()->setSharedFolder(m_dir.filePath(QStringLiteral("second")));
    QVERIFY(waitForDrives({QStringLiteral("second")}));
    m_view->connection()->setSharedFolder(QString());
    QVERIFY(waitForDrives({}));

    // Only for the session
    QVERIFY(!m_config.group(QStringLiteral("host")).hasKey("shareMedia"));
}

void RdpSharedFolderTest::changesTheFolderOfTheSettings()
{
    connectSharing(m_dir.filePath(QStringLiteral("first")));
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(waitForDrives({QStringLiteral("first")}));

    m_view->connection()->setSharedFolder(m_dir.filePath(QStringLiteral("missing")));
    QVERIFY(waitForDrives({}));
    m_view->connection()->setSharedFolder(m_dir.filePath(QStringLiteral("second")));
    QVERIFY(waitForDrives({QStringLiteral("second")}));
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
    QVERIFY(m_server->clientPrinters.isEmpty()); // Only if the user has chosen it
}

void RdpSharedFolderTest::sharesThePrinters()
{
    m_config.group(QStringLiteral("host")).writeEntry("sharePrinters", true);
    connectSharing(QString());
    if (QTest::currentTestFailed()) {
        return;
    }
    QTRY_COMPARE_WITH_TIMEOUT(m_server->clientPrinters.size(), 2, Timeout);
    m_server->clientPrinters.sort();
    QCOMPARE(m_server->clientPrinters, QStringList({QStringLiteral("Attic"), QStringLiteral("Office")}));
    QVERIFY(m_server->clientDrives.isEmpty());
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
}

int main(int argc, char *argv[])
{
    // FreeRDP finds the user's files without QStandardPaths, so test mode is not enough
    QTemporaryDir home;
    for (const char *variable : {"HOME", "XDG_CONFIG_HOME", "XDG_CONFIG_DIRS", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"}) {
        qputenv(variable, QFile::encodeName(home.path()));
    }
    qputenv("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    qputenv("no_proxy", "*");
    qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    RdpSharedFolderTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "rdpsharedfoldertest.moc"
