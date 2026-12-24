/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "fakevencryptserver.h"
#include "fakevncserver.h"
#include "remoteviewfactory.h"
#include "settings.h"
#include "testcertificates.h"
#include "ui/sessionwindow.h"

#include <KConfig>
#include <KConfigGroup>
#include <KMessageWidget>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QFile>
#include <QPointer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

static constexpr int Timeout = 20000;

/** Opens VNC sessions to the fake server that comes with the KRDC tests. */
class SessionWindowTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(VNC_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        m_factory = result.plugin;
        Settings::setWalletSupport(false); // Never use the keychain
    }

    void closingEndsTheSession()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);
        QVERIFY(server.hasClient());

        window->close();
        QTRY_VERIFY(!window);
        QTRY_VERIFY_WITH_TIMEOUT(!server.hasClient(), Timeout);
    }

    void takesScreenshotsWhileConnected()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QVERIFY(window->screenshot().isNull());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);
        QTRY_VERIFY(!window->screenshot().isNull());

        Q_EMIT window->view()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        QTRY_VERIFY(!window->view());
        QVERIFY(window->screenshot().isNull());
        window->close();
        QTRY_VERIFY(!window);
    }

    void explainsALostConnection()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);

        Q_EMIT window->view()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        verifyShowsError(window, QStringLiteral("Network connection interrupted"));
    }

    void closesAfterLoggingOut()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);

        // What the VNC view reports when the server closes the connection
        Q_EMIT window->view()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded));
        QTRY_VERIFY(!window);
    }

    void explainsWhyTheServerEndedTheSession()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);

        Q_EMIT window->view()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded, QStringLiteral("Idle for too long.")));
        verifyShowsError(window, QStringLiteral("Idle for too long."));
    }

    void showsTheTextOfTheServerAsIs()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);

        const QString text = QStringLiteral("<a href=\"https://example.org\">Click</a> & log in");
        Q_EMIT window->view()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded, text));
        verifyShowsError(window, text);
    }

    void explainsAFailedConnection()
    {
        quint16 port = 0;
        {
            const FakeVncServer server;
            port = server.serverPort();
        }
        verifyShowsError(openWindow(port), QStringLiteral("Connection refused"));
    }

    void keepsTheScalingOfRdp()
    {
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        KConfigGroup group = m_config.group(QStringLiteral("rdp"));
        {
            const SessionWindow window(result.plugin, QUrl(QStringLiteral("rdp://127.0.0.1")), group); // Never connects
            QVERIFY(window.view()->scaling()); // The default
        }
        QVERIFY(group.readEntry("scaleToSize", true));

        group.writeEntry("scaleToSize", false);
        const SessionWindow window(result.plugin, QUrl(QStringLiteral("rdp://127.0.0.1")), group);
        QVERIFY(!window.view()->scaling());
    }

    void followsTheScalingOfVnc()
    {
        for (const bool scale : {false, true}) {
            KConfigGroup group = m_config.group(QStringLiteral("scaling"));
            group.writeEntry("windowedScale", scale);
            const SessionWindow window(m_factory, QUrl(QStringLiteral("vnc://127.0.0.1")), group); // Never connects
            QCOMPARE(window.view()->scaling(), scale);
        }
    }

    void showsThePointerWhenOnlyViewing()
    {
        for (const bool viewOnly : {false, true}) {
            m_config.group(QStringLiteral("host")).writeEntry("viewOnly", viewOnly);
            FakeVncServer server;
            const QPointer<SessionWindow> window = openWindow(server.serverPort());
            m_config.deleteGroup(QStringLiteral("host"));
            QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);
            QCOMPARE(window->view()->cursor().shape(), viewOnly ? Qt::ArrowCursor : Qt::BlankCursor);
            window->close();
            QTRY_VERIFY(!window);
        }
    }

    void warnsAboutSecurity_data()
    {
        QTest::addColumn<FakeVeNCryptServer::SecurityType>("type");
        QTest::addColumn<QString>("warning"); // Empty if there is none

        QTest::newRow("not encrypted") << FakeVeNCryptServer::NoAuth << QStringLiteral("not secure");
        QTest::newRow("no certificate") << FakeVeNCryptServer::TlsNone << QStringLiteral("right server");
        QTest::newRow("certificate") << FakeVeNCryptServer::X509None << QString();
    }

    void warnsAboutSecurity()
    {
        QFETCH(FakeVeNCryptServer::SecurityType, type);
        QFETCH(QString, warning);

        const QTemporaryDir dir;
        const Certificate certificate = createCertificate("server", "IP:127.0.0.1", nullptr);
        QFile file(dir.filePath(QStringLiteral("server.pem")));
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(certificate.pem() + certificate.keyPem());
        file.close();
        KConfigGroup group = m_config.group(QStringLiteral("host"));
        group.writeEntry("serverVerification", 2); // Chosen authority only
        group.writeEntry("certificateAuthority", file.fileName());

        FakeVeNCryptServer server({.veNCryptType = type, .certificateFile = file.fileName()});
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->status(), RemoteView::Connected, Timeout);

        const auto *widget = window->findChild<KMessageWidget *>();
        QVERIFY(widget);
        QCOMPARE(widget->isVisible(), !warning.isEmpty());
        QVERIFY2(widget->text().contains(warning), qPrintable(widget->text()));
        window->close();
        QTRY_VERIFY(!window);
    }

private:
    SessionWindow *openWindow(quint16 port)
    {
        const QUrl url(QStringLiteral("vnc://127.0.0.1:%1").arg(port));
        auto *window = new SessionWindow(m_factory, url, m_config.group(QStringLiteral("host")));
        window->open();
        return window;
    }

    static void verifyShowsError(const QPointer<SessionWindow> &window, const QString &reason)
    {
        QTRY_VERIFY_WITH_TIMEOUT(!window->view(), Timeout);
        const auto *message = window->centralWidget()->findChild<KMessageWidget *>();
        QVERIFY(message);
        QTRY_VERIFY(message->isVisible()); // Qt shows a new central widget a little later
        QCOMPARE(message->messageType(), KMessageWidget::Error);
        QCOMPARE(message->text(), QStringLiteral("<qt>%1</qt>").arg(reason.toHtmlEscaped()));
        window->close();
        QTRY_VERIFY(!window);
    }

    RemoteViewFactory *m_factory = nullptr;
    KConfig m_config{QString(), KConfig::SimpleConfig}; // In memory
};

QTEST_MAIN(SessionWindowTest)

#include "sessionwindowtest.moc"
