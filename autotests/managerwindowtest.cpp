/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "ui/managerwindow.h"

#include <KAboutData>
#include <KActionCollection>
#include <KStandardAction>

#include <QMenuBar>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTest>

class ManagerWindowTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KAboutData::setApplicationData(KAboutData(QStringLiteral("remora"), QStringLiteral("Remora"), QStringLiteral("0")));
    }

    void opensWithMenus()
    {
        // The standard menus appear even when remoraui.rc is missing: only a warning tells
        QTest::failOnWarning(QRegularExpression(QStringLiteral("cannot find .rc file")));

        ManagerWindow window;
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QVERIFY(!window.menuBar()->actions().isEmpty());
        QVERIFY(window.actionCollection()->action(KStandardAction::name(KStandardAction::Quit)));
    }

    void parsesAddresses_data()
    {
        QTest::addColumn<QString>("address");
        QTest::addColumn<QString>("expected");
        QTest::newRow("server") << QStringLiteral("rdp://server") << QStringLiteral("rdp://server");
        QTest::newRow("spaces") << QStringLiteral(" vnc://server ") << QStringLiteral("vnc://server");
        QTest::newRow("capitals") << QStringLiteral("RDP://server") << QStringLiteral("rdp://server");
        QTest::newRow("user and port") << QStringLiteral("rdp://alice@server:13389") << QStringLiteral("rdp://alice@server:13389");
        QTest::newRow("IPv6") << QStringLiteral("rdp://[::1]:3389") << QStringLiteral("rdp://[::1]:3389");
        QTest::newRow("empty") << QString() << QString();
        QTest::newRow("no protocol") << QStringLiteral("server") << QString();
        QTest::newRow("no protocol, port") << QStringLiteral("server:3389") << QString();
        QTest::newRow("no protocol, user") << QStringLiteral("alice@server") << QString();
        QTest::newRow("no protocol, slashes") << QStringLiteral("//server") << QString();
        QTest::newRow("no server") << QStringLiteral("rdp://") << QString();
        QTest::newRow("bad port") << QStringLiteral("rdp://server:abc") << QString();
        QTest::newRow("path") << QStringLiteral("rdp://server/path") << QString();
    }

    void parsesAddresses()
    {
        QFETCH(const QString, address);
        QFETCH(const QString, expected);
        QCOMPARE(ManagerWindow::parseAddress(address), QUrl(expected));
    }
};

QTEST_MAIN(ManagerWindowTest)

#include "managerwindowtest.moc"
