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
};

QTEST_MAIN(ManagerWindowTest)

#include "managerwindowtest.moc"
