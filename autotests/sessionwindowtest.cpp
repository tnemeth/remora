/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sessionwindowtest.cpp
 *  \brief   Tests of the window of a session, with a fake server.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "fakevencryptserver.h"
#include "fakevncserver.h"
#include "remoteviewfactory.h"
#include "settings.h"
#include "testcertificates.h"
#include "model/connectionhistory.h"
#include "model/machinestore.h"
#include "ui/disconnectedpage.h"
#include "ui/filesaccountdialog.h"
#include "ui/machinedialog.h"
#include "ui/managerwindow.h"
#include "ui/questions.h"
#include "ui/remotefiles.h"
#include "ui/restoredialog.h"
#include "ui/sessionbar.h"
#include "ui/sessionwindow.h"
#include "ui/sharedfolderdialog.h"
#include "ui/zoommenu.h"

#include <KAboutData>
#include <KActionCollection>
#include <KConfig>
#include <KConfigGroup>
#include <KMessageDialog>
#include <KMessageWidget>
#include <KPasswordDialog>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCursor>
#include <QDialogButtonBox>
#include <QDir>
#include <QEnterEvent>
#include <QFile>
#include <QFileDialog>
#include <QHostAddress>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <memory>

/*! Longest time to wait for a session, in milliseconds. */
static constexpr int Timeout = 20000;
/*! Setting that gives the window the size of the remote desktop. */
static const QString FitsDesktop = QStringLiteral("windowFitsDesktop");


/**
 *  \brief Opens VNC sessions to the fake server that comes with the KRDC tests.
 */
class SessionWindowTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    /**
     *  \brief Loads the VNC plugin.
     */
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KAboutData::setApplicationData(KAboutData(QStringLiteral("remora"), QStringLiteral("Remora"), QStringLiteral("0")));
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(VNC_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        m_factory = result.plugin;
        Settings::setWalletSupport(false); // Never use the keychain
    }


    /**
     *  \brief Starts each test with the default settings and all the questions.
     */
    void init()
    {
        restoreEverything();
        m_config.deleteGroup(QStringLiteral("host"));
        QCursor::setPos(QGuiApplication::primaryScreen()->geometry().bottomLeft()); // Away from the bars
    }


    /**
     *  \brief Checks that closing the window asks once, and that canceling changes nothing.
     */
    void asksBeforeClosing()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const QSignalSpy stopped(window, &SessionWindow::questionStopped);

        QVERIFY(!window->close());
        const QPointer<KMessageDialog> dialog = window->findChild<KMessageDialog *>();
        QVERIFY(dialog);
        QVERIFY(!window->close()); // Not a second question
        QCOMPARE(window->findChildren<KMessageDialog *>().size(), 1);
        dialog->setDontAskAgainChecked(true);
        dialog->reject();
        QTRY_VERIFY(!dialog);
        QVERIFY(window->isVisible());
        QVERIFY(server.hasClient());
        QVERIFY(!Questions::anyStopped()); // Canceling does not remember the check box

        window->close();
        auto *again = window->findChild<KMessageDialog *>();
        QVERIFY(again);
        again->done(KMessageDialog::PrimaryAction);
        QTRY_VERIFY(!window);
        QTRY_VERIFY_WITH_TIMEOUT(!server.hasClient(), Timeout);
        QVERIFY(!Questions::anyStopped());
        QCOMPARE(stopped.size(), 0);
    }


    /**
     *  \brief Checks that the question can be turned off.
     */
    void closesWithoutAskingAgain()
    {
        FakeVncServer server;
        QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const QSignalSpy stopped(window, &SessionWindow::questionStopped);
        window->close();
        auto *dialog = window->findChild<KMessageDialog *>();
        QVERIFY(dialog);
        dialog->setDontAskAgainChecked(true);
        dialog->done(KMessageDialog::PrimaryAction);
        QCOMPARE(stopped.size(), 1);
        QTRY_VERIFY(!window);
        QVERIFY(!Questions::isAsked(Questions::Question::CloseSession));
        QVERIFY(Questions::isAsked(Questions::Question::Quit)); // Another question

        window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QVERIFY(window->close());
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the question disappears when the session ends first.
     */
    void closesTheQuestionWithTheSession()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        window->close();
        const QPointer<KMessageDialog> dialog = window->findChild<KMessageDialog *>();
        QVERIFY(dialog);

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        QTRY_VERIFY(!dialog);
        verifyShowsError(window, QStringLiteral("Network connection interrupted"));
    }


    /**
     *  \brief Checks several connections in the same window.
     */
    void reconnects()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        for (int connection = 1; connection <= 3; ++connection) {
            QTRY_VERIFY_WITH_TIMEOUT(!window->view() || window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
            QVERIFY(window->view()); // Not ended by a late signal of the previous session
            QCOMPARE(server.connectionCount(), connection);
            Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
            QTRY_VERIFY(!window->view());
            auto *button = window->centralWidget()->findChild<QPushButton *>(QStringLiteral("reconnect"));
            QVERIFY(button);
            button->click();
            QVERIFY(window->view());
            QCOMPARE(window->view()->parentWidget()->width(), window->width()); // Known before connecting
        }
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the choice to reconnect automatically, the countdown and its buttons.
     */
    void reconnectsAutomatically()
    {
        KConfigGroup settings = m_config.group(QStringLiteral("host"));
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        loseSession(window);
        auto *box = pageWidget<QCheckBox>(window, "autoReconnect");
        QVERIFY(box->isVisibleTo(window));
        QVERIFY(!box->isChecked()); // The default
        QVERIFY(!pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));
        QCOMPARE(pageWidget<QPushButton>(window, "reconnect")->text(), QStringLiteral("Reconnect"));

        box->click();
        QVERIFY(settings.readEntry("autoReconnect", false));
        QVERIFY(pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));
        QCOMPARE(pageWidget<QLabel>(window, "countdown")->text(), QStringLiteral("Reconnecting in 5 seconds…"));
        QCOMPARE(pageWidget<QPushButton>(window, "reconnect")->text(), QStringLiteral("Reconnect Now"));
        box->click();
        QVERIFY(!settings.hasKey("autoReconnect"));
        QVERIFY(!pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));

        box->click();
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        QVERIFY(server.connectionCount() >= 2); // Remora also checks that the server answers

        // The session did not last: wait longer
        loseSession(window);
        QCOMPARE(pageWidget<QLabel>(window, "countdown")->text(), QStringLiteral("Reconnecting in 10 seconds…"));

        pageWidget<QPushButton>(window, "stopReconnecting")->click();
        QVERIFY(!pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));
        QVERIFY(settings.readEntry("autoReconnect", false)); // Only stopped for this time
        pageWidget<QPushButton>(window, "close")->click();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that a server that answers again ends the countdown.
     */
    void reconnectsAsSoonAsTheServerIsBack()
    {
        m_config.group(QStringLiteral("host")).writeEntry("autoReconnect", true);
        auto server = std::make_unique<FakeVncServer>();
        const quint16 port = server->serverPort();
        const QPointer<SessionWindow> window = openWindow(port);
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        server.reset();
        waitForPage(window);
        QTRY_VERIFY(pageWidget<QLabel>(window, "countdown")->text().startsWith(QStringLiteral("Waiting for the server")));
        QVERIFY(pageWidget<QPushButton>(window, "stopReconnecting")->isVisibleTo(window));

        server = std::make_unique<FakeVncServer>();
        server->close();
        QVERIFY(server->listen(QHostAddress::LocalHost, port));
        // Long before the end of the countdown
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the window does not reconnect once the user has stopped it.
     */
    void stopsWatchingTheServer()
    {
        m_config.group(QStringLiteral("host")).writeEntry("autoReconnect", true);
        auto server = std::make_unique<FakeVncServer>();
        const quint16 port = server->serverPort();
        const QPointer<SessionWindow> window = openWindow(port);
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        server.reset();
        waitForPage(window);
        QTRY_VERIFY(pageWidget<QLabel>(window, "countdown")->text().startsWith(QStringLiteral("Waiting for the server")));
        pageWidget<QPushButton>(window, "stopReconnecting")->click();
        QVERIFY(!pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));

        server = std::make_unique<FakeVncServer>();
        server->close();
        QVERIFY(server->listen(QHostAddress::LocalHost, port));
        QTest::qWait(2500); // Longer than between two checks
        QVERIFY(!window->view());
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the password is not asked again, unless the server refuses it.
     */
    void reconnectsWithTheTypedPassword()
    {
        KConfigGroup settings = m_config.group(QStringLiteral("host"));
        settings.writeEntry("autoReconnect", true);
        FakeVncServer server(FakeVncServer::Options{.password = QByteArrayLiteral("secret")});
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        typePassword(window, QStringLiteral("secret"));

        loseSession(window);
        window->reconnect();
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout); // Without asking

        // Forgotten once refused
        loseSession(window);
        server.loginAnswer = FakeVncServer::LoginAnswer::Reject;
        window->reconnect();
        QTRY_VERIFY_WITH_TIMEOUT(window->view()->findChild<KPasswordDialog *>(), Timeout);
        QVERIFY(window->view()->findChild<KPasswordDialog *>()->prompt().contains(QStringLiteral("refused")));
        window->view()->findChild<KPasswordDialog *>()->reject();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the password is asked again without the automatic reconnection.
     */
    void onlyKeepsThePasswordToReconnectAutomatically()
    {
        KConfigGroup settings = m_config.group(QStringLiteral("host"));
        FakeVncServer server(FakeVncServer::Options{.password = QByteArrayLiteral("secret")});
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        typePassword(window, QStringLiteral("secret"));
        loseSession(window);
        window->reconnect();
        typePassword(window, QStringLiteral("secret")); // Asked again

        // No longer kept once the user changes their mind
        settings.writeEntry("autoReconnect", true);
        loseSession(window);
        window->reconnect();
        typePassword(window, QStringLiteral("secret"));
        settings.deleteEntry("autoReconnect");
        loseSession(window);
        settings.writeEntry("autoReconnect", true);
        window->reconnect();
        typePassword(window, QStringLiteral("secret"));
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that a failed attempt is followed by another one, unless the user has
     *         stopped them.
     */
    void keepsTryingUntilItIsStopped()
    {
        m_config.group(QStringLiteral("host")).writeEntry("autoReconnect", true);
        auto server = std::make_unique<FakeVncServer>();
        const QPointer<SessionWindow> window = openWindow(server->serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        loseSession(window);
        server.reset();

        window->reconnect(); // Refused
        waitForPage(window);
        QVERIFY(pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));
        pageWidget<QPushButton>(window, "stopReconnecting")->click();
        window->reconnect();
        waitForPage(window);
        QVERIFY(!pageWidget<QLabel>(window, "countdown")->isVisibleTo(window)); // Still stopped
        QVERIFY(pageWidget<QCheckBox>(window, "autoReconnect")->isVisibleTo(window));
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the errors that never start the countdown.
     */
    void onlyReconnectsWhenItCanHelp()
    {
        m_config.group(QStringLiteral("host")).writeEntry("autoReconnect", true);
        auto server = std::make_unique<FakeVncServer>();
        QPointer<SessionWindow> window = openWindow(server->serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::Authentication));
        waitForPage(window);
        QVERIFY(!pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));
        QVERIFY(!pageWidget<QCheckBox>(window, "autoReconnect")->isVisibleTo(window));
        window->close();
        QTRY_VERIFY(!window);

        // There was no session to lose
        const quint16 port = server->serverPort();
        server.reset();
        window = openWindow(port);
        waitForPage(window);
        QVERIFY(!pageWidget<QLabel>(window, "countdown")->isVisibleTo(window));
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the first countdown is longer after what can be a logout.
     */
    void waitsAfterTheServerClosedTheSession()
    {
        m_config.group(QStringLiteral("host")).writeEntry("autoReconnect", true);
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded));
        waitForPage(window);
        QCOMPARE(pageWidget<QLabel>(window, "countdown")->text(), QStringLiteral("Reconnecting in 10 seconds…"));
        verifyShowsError(window, QStringLiteral("Closed by the server"));
    }


    /**
     *  \brief Checks that disconnecting never reconnects.
     */
    void disconnectsForGood()
    {
        m_config.group(QStringLiteral("host")).writeEntry("autoReconnect", true);
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        window->findChild<QAction *>(QStringLiteral("disconnect"))->trigger();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the details of an error, without the account or the password.
     */
    void copiesTheDetails()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = new SessionWindow(m_factory,
                                                                 QUrl(QStringLiteral("vnc://alice:secret@127.0.0.1:%1").arg(server.serverPort())),
                                                                 m_config.group(QStringLiteral("host")));
        window->open();
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost, QString(), QStringLiteral("errno 104")));
        waitForPage(window);
        QVERIFY(!pageWidget<QPlainTextEdit>(window, "details")->isVisibleTo(window));
        pageWidget<QPushButton>(window, "showDetails")->click();
        QVERIFY(pageWidget<QPlainTextEdit>(window, "details")->isVisibleTo(window));

        pageWidget<QPushButton>(window, "copyDetails")->click();
        const QString text = QApplication::clipboard()->text();
        QVERIFY2(text.contains(QStringLiteral("VNC 127.0.0.1:%1").arg(server.serverPort())), qPrintable(text));
        QVERIFY(text.contains(QStringLiteral("errno 104")));
        QVERIFY(text.contains(QStringLiteral("Check your network connection")));
        QVERIFY(!text.contains(QStringLiteral("alice")));
        QVERIFY(!text.contains(QStringLiteral("secret")));

        // Still shown after a new attempt
        pageWidget<QPushButton>(window, "reconnect")->click();
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        loseSession(window);
        QVERIFY(pageWidget<QPlainTextEdit>(window, "details")->isVisibleTo(window));
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the page tells about a new attempt that also failed.
     */
    void showsThatItTriedAgain()
    {
        quint16 port = 0;
        {
            const FakeVncServer server;
            port = server.serverPort();
        }
        const QPointer<SessionWindow> window = openWindow(port);
        waitForPage(window);
        QVERIFY(!pageWidget<QLabel>(window, "retried")->isVisibleTo(window)); // Only the first attempt

        window->reconnect();
        QVERIFY(window->view());
        QTRY_VERIFY_WITH_TIMEOUT(!window->view(), Timeout);
        const auto *retried = window->centralWidget()->findChild<QLabel *>(QStringLiteral("retried"));
        QVERIFY(retried);
        QTRY_VERIFY(retried->isVisible());
        verifyShowsError(window, QStringLiteral("Connection refused")); // Even if it was hidden for a moment
    }


    /**
     *  \brief Checks that the next session uses the address that the user has changed.
     */
    void reconnectsToTheNewAddress()
    {
        FakeVncServer first;
        FakeVncServer second;
        const QPointer<SessionWindow> window = openWindow(first.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        window->setNextUrl(QUrl(QStringLiteral("vnc://127.0.0.1:%1").arg(second.serverPort())));
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        QTRY_VERIFY(!window->view());

        window->reconnect();
        QTRY_VERIFY_WITH_TIMEOUT(!window->view() || window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        QVERIFY(window->view());
        QCOMPARE(first.connectionCount(), 1);
        QCOMPARE(second.connectionCount(), 1);
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the restart during a session, and after an error.
     */
    void restartsTheSession()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        for (int connection = 1; connection <= 3; ++connection) {
            QTRY_VERIFY_WITH_TIMEOUT(!window->view() || window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
            QVERIFY(window->view()); // Not ended by a late signal of the previous session
            QCOMPARE(server.connectionCount(), connection);
            QVERIFY(!window->isFullScreen());
            window->findChild<QAction *>(QStringLiteral("fullScreen"))->trigger();
            window->restart();
            QVERIFY(window->view());
        }
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);

        // Also from the page that explains an error
        loseSession(window);
        window->restart();
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the button of the settings that connects, and the history that follows.
     */
    void triesSettingsFromTheirDialog()
    {
        const QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("remora")));
        QVERIFY(QFile::link(QStringLiteral(VNC_PLUGIN_FILE), dir.filePath(QStringLiteral("remora/vncplugin.so"))));
        FakeVncServer server;
        const auto config = KSharedConfig::openConfig(dir.filePath(QStringLiteral("machines")), KConfig::SimpleConfig);
        QString id;
        {
            MachineStore store(config);
            Machine machine;
            machine.name = QStringLiteral("Server");
            machine.protocol = QStringLiteral("vnc");
            machine.address = QStringLiteral("127.0.0.1");
            machine.port = server.serverPort();
            id = store.add(machine);
        }
        QApplication::addLibraryPath(dir.path());
        ManagerWindow manager(config);
        QApplication::removeLibraryPath(dir.path());
        manager.present(id);
        manager.actionCollection()->action(QStringLiteral("configure_machine"))->trigger();
        const QPointer<MachineDialog> dialog = manager.findChild<MachineDialog *>();
        QVERIFY(dialog);
        auto *button = dialog->findChild<QPushButton *>(QStringLiteral("applyAndConnect"));
        auto *viewOnly = dialog->findChild<QCheckBox *>(QStringLiteral("viewOnly"));
        QVERIFY(button && viewOnly);
        QCOMPARE(button->text(), QStringLiteral("Connect"));

        button->click();
        QCOMPARE(sessionWindows().size(), 1);
        const QPointer<SessionWindow> window = sessionWindows().first();
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QCOMPARE(button->text(), QStringLiteral("Reconnect"));
        QVERIFY(!window->view()->connection()->viewOnly());

        viewOnly->setChecked(true);
        QTRY_COMPARE(button->text(), QStringLiteral("Apply and Reconnect"));
        button->click();
        QVERIFY(window->view()->connection()->viewOnly());
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        QCOMPARE(sessionWindows(), QList<SessionWindow *>{window});
        QCOMPARE(server.connectionCount(), 2);
        QVERIFY(dialog && dialog->isVisible());

        window->endSession();
        QTRY_VERIFY(!window);
        QCOMPARE(button->text(), QStringLiteral("Connect"));
        const QList<Connection> connections = manager.findChild<ConnectionHistory *>()->connections(id);
        QCOMPARE(connections.size(), 2);
        QCOMPARE(connections.first().result, Connection::Result::EndedByUser);

        // Only recorded if the user wants it
        dialog->findChild<QCheckBox *>(QStringLiteral("recordHistory"))->setChecked(false);
        QTRY_COMPARE(button->text(), QStringLiteral("Apply and Connect"));
        button->click();
        const QPointer<SessionWindow> unrecorded = sessionWindows().first();
        QTRY_COMPARE_WITH_TIMEOUT(unrecorded->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        unrecorded->endSession();
        QTRY_VERIFY(!unrecorded);
        QCOMPARE(manager.findChild<ConnectionHistory *>()->connections(id).size(), 2);
        dialog->reject();
        QTRY_VERIFY(!dialog);
    }


    /**
     *  \brief Checks the signals for the history, and their reasons.
     */
    void tellsWhenTheSessionStartsAndEnds()
    {
        auto server = std::make_unique<FakeVncServer>();
        const quint16 port = server->serverPort();
        const QPointer<SessionWindow> window = openWindow(port);
        const QSignalSpy started(window, &SessionWindow::sessionStarted);
        const QSignalSpy ended(window, &SessionWindow::sessionEnded);
        const QSignalSpy failed(window, &SessionWindow::connectionFailed);
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QCOMPARE(started.count(), 1);

        // The message of this error can have the account
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::Authentication, QStringLiteral("Not accepted: alice")));
        waitForPage(window);
        QCOMPARE(ended.count(), 1);
        QCOMPARE(ended.last().first().toString(), QStringLiteral("Authentication failed"));

        window->reconnect();
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        QCOMPARE(started.count(), 2);
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded, QStringLiteral("Idle for too long.")));
        waitForPage(window);
        QCOMPARE(ended.count(), 2);
        QCOMPARE(ended.last().first().toString(), QStringLiteral("Idle for too long."));

        window->reconnect();
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        window->restart(); // The user ends the session
        QCOMPARE(ended.count(), 3);
        QVERIFY(ended.last().first().toString().isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        QCOMPARE(started.count(), 4);
        loseSession(window);
        QCOMPARE(ended.count(), 4);
        QCOMPARE(failed.count(), 0);

        // Only the attempts of the user count
        server.reset();
        auto *page = qobject_cast<DisconnectedPage *>(window->centralWidget());
        QVERIFY(page);
        Q_EMIT page->waited();
        waitForPage(window);
        QCOMPARE(failed.count(), 0);
        const QDateTime before = QDateTime::currentDateTime();
        window->reconnect();
        waitForPage(window);
        QCOMPARE(failed.count(), 1);
        QVERIFY(failed.first().first().toDateTime() >= before);
        QCOMPARE(failed.first().last().toString(), QStringLiteral("Connection refused"));
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the reason given to the history after a logout.
     */
    void saysWhenTheServerClosesTheSession()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const QSignalSpy ended(window, &SessionWindow::sessionEnded);
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded));
        QTRY_VERIFY(!window);
        QCOMPARE(ended.count(), 1);
        QCOMPARE(ended.first().first().toString(), QStringLiteral("Closed by the server"));
    }


    /**
     *  \brief Checks the question about all the sessions, which can be turned off and restored.
     */
    void asksOnceBeforeQuitting()
    {
        // The manager looks for the plugins in a folder with this name
        const QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("remora")));
        QVERIFY(QFile::link(QStringLiteral(VNC_PLUGIN_FILE), dir.filePath(QStringLiteral("remora/vncplugin.so"))));
        QApplication::addLibraryPath(dir.path());
        FakeVncServer first;
        FakeVncServer second;
        ManagerWindow manager(KSharedConfig::openConfig(dir.filePath(QStringLiteral("machines")), KConfig::SimpleConfig));
        QApplication::removeLibraryPath(dir.path());
        manager.present();
        const QSignalSpy finished(&manager, &ManagerWindow::finished);
        QAction *quit = manager.actionCollection()->action(QStringLiteral("file_quit"));
        QAction *restore = manager.actionCollection()->action(QStringLiteral("restore_questions"));
        QVERIFY(quit);
        QVERIFY(restore);
        QVERIFY(!restore->isEnabled());

        for (const FakeVncServer *server : {&first, &second}) {
            manager.connectToServer(QStringLiteral("vnc://127.0.0.1:%1").arg(server->serverPort()));
        }
        const QList<SessionWindow *> windows = sessionWindows();
        QCOMPARE(windows.size(), 2);
        for (const SessionWindow *window : windows) {
            QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        }

        quit->trigger();
        const QPointer<KMessageDialog> dialog = manager.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        dialog->reject();
        QTRY_VERIFY(!dialog);
        QCOMPARE(sessionWindows().size(), 2);

        quit->trigger();
        auto *again = manager.findChild<KMessageDialog *>();
        QVERIFY(again);
        again->setDontAskAgainChecked(true);
        again->done(KMessageDialog::PrimaryAction);
        QTRY_VERIFY(!finished.isEmpty());
        QVERIFY(sessionWindows().isEmpty());

        QVERIFY(restore->isEnabled());
        restore->trigger();
        auto *restoreDialog = manager.findChild<RestoreDialog *>();
        QVERIFY(restoreDialog);
        restoreDialog->accept(); // Everything is checked in advance
        QVERIFY(!restore->isEnabled());
        QVERIFY(Questions::isAsked(Questions::Question::Quit));
    }


    /**
     *  \brief Checks that there is an image only during the session.
     */
    void takesScreenshotsWhileConnected()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QVERIFY(window->screenshot().isNull());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QTRY_VERIFY(!window->screenshot().isNull());

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        QTRY_VERIFY(!window->view());
        QVERIFY(window->screenshot().isNull());
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the error after a network problem.
     */
    void explainsALostConnection()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        verifyShowsError(window, QStringLiteral("Network connection interrupted"));
    }


    /**
     *  \brief Checks that the window closes when the server ends the session without a reason.
     */
    void closesAfterLoggingOut()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        // What the VNC view reports when the server closes the connection
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded));
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the reason given by the server is shown.
     */
    void explainsWhyTheServerEndedTheSession()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded, QStringLiteral("Idle for too long.")));
        verifyShowsError(window, QStringLiteral("Idle for too long."));
    }


    /**
     *  \brief Checks that the text of the server is not used as HTML.
     */
    void showsTheTextOfTheServerAsIs()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        const QString text = QStringLiteral("<a href=\"https://example.org\">Click</a> & log in");
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::SessionEnded, text));
        verifyShowsError(window, text);
    }


    /**
     *  \brief Checks that a message is shown as it is, cut if it is long, also in full screen.
     */
    void showsTheMessagesOfTheGateway()
    {
        FakeVncServer server; // Only its session matters, as the test speaks for the gateway
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        auto *message = window->findChild<KMessageWidget *>(QStringLiteral("gatewayMessage"));
        QVERIFY(message);
        QVERIFY(!message->isVisible());

        Q_EMIT window->view()->connection()->gatewayMessage(QStringLiteral("<b>Restart</b> at noon\nSave your work"));
        QVERIFY(message->isVisible());
        QCOMPARE(message->text(), QStringLiteral("<qt>Message from the gateway:<br>&lt;b&gt;Restart&lt;/b&gt; at noon<br>Save your work</qt>"));

        // A long one must leave some room for the remote desktop
        const QString end = QStringLiteral("\u2026</qt>");
        Q_EMIT window->view()->connection()->gatewayMessage(QStringLiteral("line\n").repeated(50));
        QCOMPARE(message->text().count(QStringLiteral("line")), 10);
        QVERIFY(message->text().endsWith(end));
        Q_EMIT window->view()->connection()->gatewayMessage(QStringLiteral("word ").repeated(1000));
        QVERIFY(message->text().size() < 1100);
        QVERIFY(message->text().endsWith(end));

        window->setWindowState(Qt::WindowFullScreen);
        QTRY_VERIFY(window->isFullScreen());
        QVERIFY(message->isVisible());

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        waitForPage(window);
        QTRY_VERIFY(!window->findChild<KMessageWidget *>(QStringLiteral("gatewayMessage")));
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the error when no server answers.
     */
    void explainsAFailedConnection()
    {
        quint16 port = 0;
        {
            const FakeVncServer server;
            port = server.serverPort();
        }
        verifyShowsError(openWindow(port), QStringLiteral("Connection refused"));
    }


    /**
     *  \brief Checks that an RDP session follows its scaling setting.
     */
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


    /**
     *  \brief Checks the change of the shared folder, and when it is remembered.
     */
    void choosesTheSharedFolder()
    {
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        KConfigGroup group = m_config.group(QStringLiteral("folder"));
        SessionWindow window(result.plugin, QUrl(QStringLiteral("rdp://127.0.0.1")), group); // Never connects
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        auto *action = window.findChild<QAction *>(QStringLiteral("sharedFolder"));
        QVERIFY(action);
        QVERIFY(action->isVisible());
        QVERIFY(!action->isEnabled());
        action->setEnabled(true); // As when connected

        const auto choose = [&window, action](const QString &folder, bool remember) {
            action->trigger();
            const QPointer<SharedFolderDialog> dialog = window.findChild<SharedFolderDialog *>();
            QVERIFY(dialog);
            dialog->findChild<QComboBox *>(QStringLiteral("sharedFolder"))->setProperty("folder", folder);
            dialog->findChild<QCheckBox *>(QStringLiteral("rememberFolder"))->setChecked(remember);
            dialog->accept();
            QCOMPARE(window.view()->connection()->sharedFolder(), folder);
            QTRY_VERIFY(!dialog);
        };
        const QTemporaryDir dir;
        choose(dir.path(), false);
        QVERIFY(!group.hasKey("shareMedia"));
        choose(dir.path(), true);
        QCOMPARE(group.readEntry("shareMedia"), dir.path());
        choose(QString(), false);
        QCOMPARE(group.readEntry("shareMedia"), dir.path());

        // The box tells whether the folder shown is the remembered one, until the user clicks on it
        choose(dir.path(), true);
        action->trigger();
        const QPointer<SharedFolderDialog> dialog = window.findChild<SharedFolderDialog *>();
        QVERIFY(dialog);
        auto *field = dialog->findChild<QComboBox *>(QStringLiteral("sharedFolder"));
        auto *box = dialog->findChild<QCheckBox *>(QStringLiteral("rememberFolder"));
        QVERIFY(box->isChecked());
        field->setProperty("folder", QString());
        QVERIFY(!box->isChecked());
        field->setProperty("folder", dir.path());
        QVERIFY(box->isChecked());
        box->click();
        field->setProperty("folder", QString());
        field->setProperty("folder", dir.path());
        QVERIFY(!box->isChecked());
        dialog->accept();
        QTRY_VERIFY(!dialog);
        QCOMPARE(window.view()->connection()->sharedFolder(), dir.path()); // Forgotten, but still shared
        QVERIFY(!group.hasKey("shareMedia"));

        choose(dir.path(), true);
        choose(QString(), true);
        QVERIFY(!group.hasKey("shareMedia"));

        const SessionWindow vnc(m_factory, QUrl(QStringLiteral("vnc://127.0.0.1")), m_config.group(QStringLiteral("host"))); // Never connects
        QVERIFY(!vnc.findChild<QAction *>(QStringLiteral("sharedFolder"))->isVisible());
    }


    /**
     *  \brief Checks the address of the files, with an account or a tunnel.
     */
    void findsTheFilesOfTheServer()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup settings = config.group(QStringLiteral("host"));
        const QUrl desktop(QStringLiteral("vnc://carol@server.example:5901"));
        QVERIFY(RemoteFiles::needsAccount(settings));
        RemoteFiles::saveAccount(settings, QStringLiteral("bob"), 22);
        QVERIFY(!RemoteFiles::needsAccount(settings));
        QVERIFY(!settings.hasKey("filesPort"));
        QCOMPARE(RemoteFiles::address(desktop, settings), QUrl(QStringLiteral("sftp://bob@server.example:22")));
        RemoteFiles::saveAccount(settings, QStringLiteral("bob"), 2222);
        QCOMPARE(RemoteFiles::address(desktop, settings), QUrl(QStringLiteral("sftp://bob@server.example:2222")));
        QCOMPARE(RemoteFiles::address(QUrl(QStringLiteral("vnc://[::1]:5901")), settings), QUrl(QStringLiteral("sftp://bob@[::1]:2222")));

        // An account cannot change the server
        RemoteFiles::saveAccount(settings, QStringLiteral("bob@other/"), 22);
        QCOMPARE(RemoteFiles::address(desktop, settings).host(), desktop.host());
        QCOMPARE(RemoteFiles::address(desktop, settings).userName(), QStringLiteral("bob@other/"));

        // The tunnel comes first, even without an account
        settings.writeEntry("use_ssh_tunnel", true);
        QVERIFY(!RemoteFiles::needsAccount(settings));
        QCOMPARE(RemoteFiles::address(desktop, settings), QUrl(QStringLiteral("sftp://server.example:22")));
        settings.writeEntry("ssh_tunnel_user_name", "alice");
        settings.writeEntry("ssh_tunnel_port", 2200);
        QCOMPARE(RemoteFiles::address(desktop, settings), QUrl(QStringLiteral("sftp://alice@server.example:2200")));
    }


    /**
     *  \brief Checks that the account is only asked the first time, and only for VNC.
     */
    void opensTheFilesOfTheServer()
    {
        KConfigGroup group = m_config.group(QStringLiteral("files"));
        SessionWindow window(m_factory, QUrl(QStringLiteral("vnc://carol@127.0.0.1:5901")), group); // Never connects
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        const QSignalSpy requested(&window, &SessionWindow::filesRequested);
        auto *action = window.findChild<QAction *>(QStringLiteral("files"));
        QVERIFY(action);
        QVERIFY(action->isVisible());
        QVERIFY(!action->isEnabled());
        action->setEnabled(true); // As when connected

        action->trigger();
        QPointer<FilesAccountDialog> dialog = window.findChild<FilesAccountDialog *>();
        QVERIFY(dialog);
        action->trigger();
        QCOMPARE(window.findChildren<FilesAccountDialog *>().size(), 1);
        dialog->reject();
        QTRY_VERIFY(!dialog);
        QCOMPARE(requested.size(), 0);
        QVERIFY(!group.hasKey("filesAccount"));

        action->trigger();
        dialog = window.findChild<FilesAccountDialog *>();
        QVERIFY(dialog);
        auto *account = dialog->findChild<QLineEdit *>(QStringLiteral("filesAccount"));
        const auto *ok = dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        QCOMPARE(account->text(), QStringLiteral("carol"));
        account->setText(QStringLiteral(" "));
        QVERIFY(!ok->isEnabled());
        account->setText(QStringLiteral("bob"));
        QVERIFY(ok->isEnabled());
        dialog->findChild<QSpinBox *>(QStringLiteral("filesPort"))->setValue(2222);
        dialog->accept();
        QTRY_VERIFY(!dialog);
        const QUrl expected(QStringLiteral("sftp://bob@127.0.0.1:2222"));
        QCOMPARE(requested.size(), 1);
        QCOMPARE(requested.at(0).at(0).toUrl(), expected);

        action->trigger(); // Not asked again
        QVERIFY(!window.findChild<FilesAccountDialog *>());
        QCOMPARE(requested.size(), 2);
        QCOMPARE(requested.at(1).at(0).toUrl(), expected);

        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        const SessionWindow rdp(result.plugin, QUrl(QStringLiteral("rdp://127.0.0.1")), m_config.group(QStringLiteral("rdp"))); // Never connects
        QVERIFY(!rdp.findChild<QAction *>(QStringLiteral("files"))->isVisible());
    }


    /**
     *  \brief Checks that a VNC session follows its scaling setting.
     */
    void followsTheScalingOfVnc()
    {
        for (const bool scale : {false, true}) {
            KConfigGroup group = m_config.group(QStringLiteral("scaling"));
            group.writeEntry("windowedScale", scale);
            const SessionWindow window(m_factory, QUrl(QStringLiteral("vnc://127.0.0.1")), group); // Never connects
            QCOMPARE(window.view()->scaling(), scale);
        }
    }


    /**
     *  \brief Checks the shape of the pointer, with and without the control of the remote
     *         desktop.
     */
    void showsThePointerWhenOnlyViewing()
    {
        for (const bool viewOnly : {false, true}) {
            m_config.group(QStringLiteral("host")).writeEntry("viewOnly", viewOnly);
            FakeVncServer server;
            const QPointer<SessionWindow> window = openWindow(server.serverPort());
            m_config.deleteGroup(QStringLiteral("host"));
            QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
            // The shape that the server sends, unless the pointer does nothing there. Until the mouse moves here,
            // the view can draw the pointer where the server has it, and hide the one of this computer.
            const auto hasShape = [&window, expected = viewOnly ? Qt::ArrowCursor : Qt::BitmapCursor] {
                QMouseEvent move(QEvent::MouseMove, QPointF(10, 10), QPointF(10, 10), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(window->view(), &move);
                return window->view()->cursor().shape() == expected;
            };
            QTRY_VERIFY_WITH_TIMEOUT(hasShape(), Timeout);
            window->endSession();
            QTRY_VERIFY(!window);
        }
    }


    /**
     *  \brief Checks the drawing, the size and the movements of the bar.
     */
    void unfoldsTheBar()
    {
        SessionWindow window(m_factory, QUrl(QStringLiteral("vnc://127.0.0.1")), m_config.group(QStringLiteral("host"))); // Never connects
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        const QSignalSpy requested(&window, &SessionWindow::managerRequested);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto *bar = window.findChild<SessionBar *>();
        QVERIFY(bar);
        auto *button = bar->findChild<QToolButton *>(QStringLiteral("showManager"));
        QVERIFY(button);
        QVERIFY(bar->isVisible());
        QVERIFY(!button->isVisible());
        const QSize folded = bar->size();
        QVERIFY2(folded.height() <= 6, qPrintable(QString::number(folded.height())));
        QCOMPARE(folded.width(), bar->parentWidget()->width() / 4);

        // The line is translucent: neither its own color, nor the one of what it covers
        const QImage image = bar->parentWidget()->grab().toImage();
        const QColor line = image.pixelColor(bar->geometry().center());
        QVERIFY(line != bar->palette().color(QPalette::Highlight));
        QVERIFY(line != image.pixelColor(bar->geometry().center() + QPoint(0, bar->height())));
        // Its bottom corners are round
        const QPoint corner = bar->geometry().bottomLeft();
        QCOMPARE(image.pixelColor(corner), image.pixelColor(corner + QPoint(0, 1)));

        const auto hover = [bar] {
            QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
            QApplication::sendEvent(bar, &enter);
        };
        QEvent leave(QEvent::Leave);
        hover();
        QApplication::sendEvent(bar, &leave); // Only crossed by the mouse
        QTest::qWait(500);
        QVERIFY(!button->isVisible());

        hover();
        QTRY_VERIFY(button->isVisible());
        QVERIFY(bar->height() > folded.height());
        QCOMPARE(bar->x(), (bar->parentWidget()->width() - bar->width()) / 2);
        QCOMPARE(bar->y(), 0);

        QApplication::sendEvent(bar, &leave);
        QVERIFY(button->isVisible()); // Not folded at once
        QTRY_VERIFY(!button->isVisible());
        QCOMPARE(bar->size(), folded);

        window.resize(700, 500);
        QTRY_COMPARE(bar->x(), (bar->parentWidget()->width() - bar->width()) / 2);
        QCOMPARE(bar->width(), bar->parentWidget()->width() / 4);

        hover();
        QTRY_VERIFY(button->isVisible());
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(requested.size(), 1);
        QVERIFY(!button->isVisible());
    }


    /**
     *  \brief Checks the buttons for the zoom, the screenshot and the end of the session.
     */
    void actsFromTheBar()
    {
        const KConfigGroup settings = m_config.group(QStringLiteral("host"));
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        const auto button = [&window](const char *name) {
            return window->findChild<SessionBar *>()->findChild<QToolButton *>(QLatin1String(name));
        };
        QVERIFY(!button("zoom")->isEnabled());
        QVERIFY(!button("sendKeys")->isEnabled());
        QVERIFY(!button("screenshot")->isEnabled());
        QVERIFY(button("disconnect")->isEnabled());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QVERIFY(button("sendKeys")->isEnabled());

        const QSize remoteSize(100, 100); // Of the fake server
        auto *fit = window->findChild<QAction *>(QStringLiteral("fitToWindow"));
        QVERIFY(button("zoom")->isEnabled());
        QVERIFY(!fit->isChecked());
        QTRY_COMPARE(window->view()->size(), remoteSize);
        fit->trigger();
        QVERIFY(!settings.hasKey("windowedScale")); // Only for this session
        QVERIFY(window->view()->scaling());
        QTRY_VERIFY(window->view()->width() > remoteSize.width());

        const QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("image.png"));
        button("screenshot")->click();
        auto *dialog = window->findChild<QFileDialog *>();
        QVERIFY(dialog);
        Q_EMIT dialog->fileSelected(path);
        delete dialog;
        QCOMPARE(QImage(path, "PNG").size(), remoteSize); // Not the size of the scaled view
        QVERIFY(!window->findChild<KMessageDialog *>());

        button("screenshot")->click();
        dialog = window->findChild<QFileDialog *>();
        QVERIFY(dialog);
        Q_EMIT dialog->fileSelected(dir.filePath(QStringLiteral("missing/image.png")));
        delete dialog;
        auto *error = window->findChild<KMessageDialog *>();
        QVERIFY(error);
        delete error;

        window->findChild<QAction *>(QStringLiteral("zoomActualSize"))->trigger();
        QVERIFY(!window->view()->scaling());
        QTRY_COMPARE(window->view()->size(), remoteSize);

        button("disconnect")->click(); // Without a question
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the button that asks for the whole image again, only with VNC.
     */
    void refreshesTheDesktop()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        auto *action = window->findChild<QAction *>(QStringLiteral("refresh"));
        QVERIFY(action->isVisible());
        QVERIFY(!action->isEnabled());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QVERIFY(action->isEnabled());

        server.paintWhite(QRect(40, 40, 20, 20), false);
        action->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(qGray(window->screenshot().toImage().pixel(50, 50)) > 200, Timeout); // JPEG changes the colors a bit

        // The usual key to refresh is for the remote desktop
        window->activateWindow();
        window->view()->setFocus();
        QTRY_VERIFY(window->view()->keyboardCaptured());
        server.keyboardEvents.clear();
        QKeyEvent press(QEvent::KeyPress, Qt::Key_F5, Qt::NoModifier, 71, 0xffc2, 0);
        QKeyEvent release(QEvent::KeyRelease, Qt::Key_F5, Qt::NoModifier, 71, 0xffc2, 0);
        QApplication::sendEvent(window->view(), &press);
        QApplication::sendEvent(window->view(), &release);
        const QStringList expected{QStringLiteral("sym 0xffc2 down"), QStringLiteral("sym 0xffc2 up")};
        QTRY_COMPARE_WITH_TIMEOUT(QStringList(server.keyboardEvents), expected, Timeout);
        window->endSession();
        QTRY_VERIFY(!window);

        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        const SessionWindow rdp(result.plugin, QUrl(QStringLiteral("rdp://127.0.0.1")), m_config.group(QStringLiteral("rdp"))); // Never connects
        QVERIFY(!rdp.findChild<QAction *>(QStringLiteral("refresh"))->isVisible());
    }


    /**
     *  \brief Checks the steps, the slider and the limits of the zoom, which never change the
     *         settings.
     */
    void changesTheZoom()
    {
        writeSettings({{QStringLiteral("zoomFactor"), 100}});
        const KConfigGroup settings = m_config.group(QStringLiteral("host"));
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QTRY_COMPARE(window->view()->size(), QSize(100, 100)); // Of the fake server
        const auto trigger = [&window](const char *name) {
            window->findChild<QAction *>(QLatin1String(name))->trigger();
        };
        const auto *button = window->findChild<SessionBar *>()->findChild<QToolButton *>(QStringLiteral("zoom"));
        auto *menu = window->findChild<ZoomMenu *>();
        auto *slider = window->findChild<QSlider *>(QStringLiteral("zoomSlider"));
        QVERIFY(button && menu && slider);
        QCOMPARE(button->defaultAction()->menu(), menu);
        QVERIFY(button->text().contains(QLatin1String("100")));

        trigger("zoomIn");
        QCOMPARE(window->view()->size(), QSize(125, 125));
        QVERIFY(button->text().contains(QLatin1String("125")));
        QCOMPARE(slider->value(), 125);
        trigger("zoomOut");
        trigger("zoomOut");
        QCOMPARE(window->view()->size(), QSize(75, 75));

        // Between two steps
        slider->setValue(110);
        QCOMPARE(window->view()->size(), QSize(110, 110));
        trigger("zoomOut");
        QCOMPARE(menu->percent(), 100);

        const auto *zoomIn = window->findChild<QAction *>(QStringLiteral("zoomIn"));
        const auto *zoomOut = window->findChild<QAction *>(QStringLiteral("zoomOut"));
        slider->setValue(400);
        QVERIFY(!zoomIn->isEnabled());
        slider->setValue(25);
        QVERIFY(zoomIn->isEnabled());
        QVERIFY(!zoomOut->isEnabled());
        window->endSession();
        QTRY_VERIFY(!window);
        QCOMPARE(settings.readEntry("zoomFactor", 0), 100);
        QVERIFY(!settings.hasKey("windowedScale"));
    }


    /**
     *  \brief Checks that the zoom chosen in a session stays after a reconnection, until the
     *         session starts again with new settings.
     */
    void keepsTheZoomWhenReconnecting()
    {
        writeSettings({{QStringLiteral("zoomFactor"), 150}});
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        const auto hasZoom = [&window](int percent) {
            return window->view() && window->view()->connection()->status() == RemoteConnection::Connected
                && window->view()->size() == QSize(percent, percent); // The fake server has 100 × 100 pixels
        };
        QTRY_VERIFY_WITH_TIMEOUT(hasZoom(150), Timeout);
        window->findChild<QAction *>(QStringLiteral("zoomIn"))->trigger();
        QVERIFY(hasZoom(175));
        loseSession(window);
        window->reconnect();
        QTRY_VERIFY_WITH_TIMEOUT(hasZoom(175), Timeout);

        window->restart();
        QTRY_VERIFY_WITH_TIMEOUT(hasZoom(150), Timeout);
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Lists the fits and sizes of windows.
     */
    void fitsOneSide_data()
    {
        QTest::addColumn<QString>("action");
        QTest::addColumn<QSize>("windowSize");
        QTest::addColumn<int>("fit");

        // The remote desktop is a square. The bar needs a wide window: without an icon theme, it keeps its texts.
        QTest::newRow("width, with a scroll bar") << QStringLiteral("fitToWidth") << QSize(1000, 600) << 1;
        QTest::newRow("width, with room below") << QStringLiteral("fitToWidth") << QSize(850, 1200) << 1;
        QTest::newRow("height, with room beside") << QStringLiteral("fitToHeight") << QSize(1000, 600) << 2;
        QTest::newRow("height, with a scroll bar") << QStringLiteral("fitToHeight") << QSize(850, 1200) << 2;
    }


    /**
     *  \brief Checks that the image fills the width or the height, from the menu or from the
     *         settings.
     */
    void fitsOneSide()
    {
        QFETCH(QString, action);
        QFETCH(QSize, windowSize);
        QFETCH(int, fit);
        const bool isWidth = fit == 1;
        const KConfigGroup settings = m_config.group(QStringLiteral("host"));
        FakeVncServer server;
        QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        // The side fills the room that is left, and only the other one can have a scroll bar
        const auto fills = [&window, isWidth] {
            const auto *area = window->findChild<QScrollArea *>();
            const QSize view = window->view()->size();
            const QSize room = area->viewport()->size();
            const auto *bar = isWidth ? area->horizontalScrollBar() : area->verticalScrollBar();
            const auto *otherBar = isWidth ? area->verticalScrollBar() : area->horizontalScrollBar();
            const bool larger = isWidth ? view.height() > room.height() : view.width() > room.width();
            return (isWidth ? view.width() == room.width() : view.height() == room.height()) && !bar->isVisible() && otherBar->isVisible() == larger;
        };
        window->findChild<QAction *>(action)->trigger();
        QTRY_VERIFY(fills());
        QVERIFY(!settings.hasKey("windowedFit")); // Only for this session
        QVERIFY(!window->view()->scaling());
        window->resize(windowSize);
        QTRY_COMPARE(window->size(), windowSize);
        QTRY_VERIFY(fills());
        window->endSession();
        QTRY_VERIFY(!window);

        writeSettings({{QStringLiteral("windowedFit"), fit}});
        window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QVERIFY(window->findChild<QAction *>(action)->isChecked());
        QTRY_VERIFY(window->view()->width() > 100);
        QTRY_VERIFY(fills());
        window->findChild<QAction *>(QStringLiteral("zoomActualSize"))->trigger();
        QCOMPARE(window->view()->size(), QSize(100, 100));
        QCOMPARE(settings.readEntry("windowedFit", 0), fit);
        QVERIFY(!window->findChild<QAction *>(action)->isChecked());
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that an RDP session follows its zoom, but does not change it.
     */
    void followsTheZoomOfRdp()
    {
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        KConfigGroup group = m_config.group(QStringLiteral("rdpZoom"));
        const QUrl url(QStringLiteral("rdp://127.0.0.1"));
        {
            const SessionWindow window(result.plugin, url, group); // Never connects
            QVERIFY(window.findChild<QAction *>(QStringLiteral("fitToWindow"))->isChecked()); // The default
            window.findChild<QSlider *>(QStringLiteral("zoomSlider"))->setValue(150);
            QVERIFY(!window.view()->scaling());
            QCOMPARE(window.view()->zoomFactor(), 1.5);
        }
        QVERIFY(!group.hasKey("zoomFactor"));
        QVERIFY(!group.hasKey("scaleToSize"));

        group.writeEntry("zoomFactor", 150);
        group.writeEntry("scaleToSize", false);
        const SessionWindow window(result.plugin, url, group);
        QVERIFY(!window.view()->scaling());
        QCOMPARE(window.view()->zoomFactor(), 1.5);
        window.findChild<QAction *>(QStringLiteral("fitToWindow"))->trigger();
        QVERIFY(window.view()->scaling());
        QVERIFY(!group.readEntry("scaleToSize", true));
        QCOMPARE(group.readEntry("zoomFactor", 0), 150);
    }


    /**
     *  \brief Lists remote desktops that the screen of the tests, 800 × 800, can show.
     */
    void takesTheSizeOfTheDesktop_data()
    {
        QTest::addColumn<QVariantMap>("settings");
        QTest::addColumn<QSize>("desktop");
        QTest::addColumn<QSize>("expected");

        const QSize desktop(700, 500);
        QTest::newRow("actual size") << QVariantMap{} << desktop << desktop;
        QTest::newRow("tiny desktop") << QVariantMap{} << QSize(100, 100) << QSize(320, 200);
        QTest::newRow("enlarged") << QVariantMap{{QStringLiteral("zoomFactor"), 150}} << QSize(460, 330) << QSize(690, 495);
        QTest::newRow("reduced") << QVariantMap{{QStringLiteral("zoomFactor"), 50}} << QSize(1400, 1000) << desktop;
        QTest::newRow("small once reduced") << QVariantMap{{QStringLiteral("zoomFactor"), 50}} << QSize(1280, 800) << QSize(640, 400);
    }


    /**
     *  \brief Checks that the window has the size of the remote desktop with its zoom, with and
     *         without the warning about the security.
     */
    void takesTheSizeOfTheDesktop()
    {
        QFETCH(QVariantMap, settings);
        QFETCH(QSize, desktop);
        QFETCH(QSize, expected);
        settings.insert(FitsDesktop, true);
        writeSettings(settings);
        FakeVncServer server;
        server.resizeDesktop(desktop.width(), desktop.height());
        const QPointer<SessionWindow> window = openWindowWithIcons(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const auto *area = window->findChild<QScrollArea *>();
        const auto *warning = window->findChild<KMessageWidget *>(QStringLiteral("securityWarning"));
        QVERIFY(warning->isVisible());
        const auto isFitted = [&] {
            // The bar and the status bar can need a wider window than a tiny desktop
            return area->size() == expected.expandedTo(QSize(window->minimumSizeHint().width(), 0));
        };
        QTRY_VERIFY2(isFitted(), qPrintable(QStringLiteral("%1 x %2").arg(area->width()).arg(area->height())));
        QTRY_VERIFY(!area->horizontalScrollBar()->isVisible() && !area->verticalScrollBar()->isVisible());
        QTest::qWait(300); // Longer than the delay after a change of the messages
        QVERIFY(isFitted());
        QVERIFY(warning->height() >= warning->heightForWidth(warning->width()));

        const int height = window->height();
        window->findChild<QAction *>(QStringLiteral("hideForServer"))->trigger();
        QTRY_VERIFY(!warning->isVisible());
        QTRY_VERIFY2(isFitted(), qPrintable(QStringLiteral("%1 x %2").arg(area->width()).arg(area->height())));
        QVERIFY(window->height() < height);
        QVERIFY(window->screen()->availableGeometry().contains(window->frameGeometry()));
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Lists remote desktops that are too large for the screen of the tests.
     */
    void staysOnTheScreen_data()
    {
        QTest::addColumn<QSize>("desktop");

        QTest::newRow("too wide") << QSize(1500, 500);
        QTest::newRow("too high") << QSize(650, 1500);
        QTest::newRow("too large") << QSize(1500, 1500);
    }


    /**
     *  \brief Checks that only the sides that are too large have a scroll bar, and that the
     *         window does not go beyond the screen.
     */
    void staysOnTheScreen()
    {
        QFETCH(QSize, desktop);
        writeSettings({{FitsDesktop, true}});
        FakeVncServer server;
        server.resizeDesktop(desktop.width(), desktop.height());
        const QPointer<SessionWindow> window = openWindowWithIcons(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const QRect available = window->screen()->availableGeometry();
        const bool tooWide = desktop.width() > available.width();
        const bool tooHigh = desktop.height() > available.height();
        const auto *area = window->findChild<QScrollArea *>();
        QTRY_COMPARE(window->view()->size(), desktop);
        QTRY_COMPARE(area->horizontalScrollBar()->isVisible(), tooWide);
        QTRY_COMPARE(area->verticalScrollBar()->isVisible(), tooHigh);
        QTRY_VERIFY(available.contains(window->frameGeometry()));

        // All the room is used, except for what the borders can take
        constexpr int Borders = 40;
        if (tooWide) {
            QVERIFY(window->width() >= available.width() - Borders);
        } else {
            QCOMPARE(area->viewport()->width(), desktop.width());
        }
        if (tooHigh) {
            QVERIFY(window->height() >= available.height() - Borders);
        } else {
            QCOMPARE(area->viewport()->height(), desktop.height());
        }
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the window follows the size chosen by the server, until the user
     *         chooses another size.
     */
    void followsTheServerUntilTheUserResizes()
    {
        writeSettings({{FitsDesktop, true}});
        FakeVncServer server;
        server.resizeDesktop(700, 500);
        const QPointer<SessionWindow> window = openWindowWithIcons(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const auto *area = window->findChild<QScrollArea *>();
        QTRY_COMPARE(area->size(), QSize(700, 500));
        server.resizeDesktop(660, 480);
        QTRY_COMPARE_WITH_TIMEOUT(area->size(), QSize(660, 480), Timeout);

        const QSize chosen(720, 600);
        window->resize(chosen);
        QTRY_COMPARE(window->size(), chosen);
        server.resizeDesktop(680, 500);
        const auto *resolution = window->statusBar()->findChild<QLabel *>(QStringLiteral("resolution"));
        QTRY_COMPARE_WITH_TIMEOUT(resolution->text(), QStringLiteral("680 × 500"), Timeout);
        QCOMPARE(window->size(), chosen);

        // Nor when a message disappears
        window->findChild<QAction *>(QStringLiteral("hideForServer"))->trigger();
        QTRY_VERIFY(!window->findChild<KMessageWidget *>(QStringLiteral("securityWarning"))->isVisible());
        QTest::qWait(300); // Longer than the delay after a change of the messages
        QCOMPARE(window->size(), chosen);
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Lists the zooms chosen in a session.
     */
    void leavesTheWindowAloneAfterAZoom_data()
    {
        QTest::addColumn<QString>("action");

        QTest::newRow("fixed zoom") << QStringLiteral("zoomIn");
        QTest::newRow("fit") << QStringLiteral("fitToWidth");
    }


    /**
     *  \brief Checks that a zoom chosen in the session only changes the image, and only for
     *         this session.
     */
    void leavesTheWindowAloneAfterAZoom()
    {
        QFETCH(QString, action);
        writeSettings({{FitsDesktop, true}});
        FakeVncServer server;
        server.resizeDesktop(700, 500);
        const QPointer<SessionWindow> window = openWindowWithIcons(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const auto *area = window->findChild<QScrollArea *>();
        QTRY_COMPARE(area->size(), QSize(700, 500));
        QTest::qWait(300); // Longer than the delay after a change of the messages
        const QSize fitted = window->size();

        window->findChild<QAction *>(action)->trigger();
        server.resizeDesktop(660, 480);
        const auto *resolution = window->statusBar()->findChild<QLabel *>(QStringLiteral("resolution"));
        QTRY_COMPARE_WITH_TIMEOUT(resolution->text(), QStringLiteral("660 × 480"), Timeout);
        QTest::qWait(300);
        QCOMPARE(window->size(), fitted);
        window->endSession();
        QTRY_VERIFY(!window);
        const KConfigGroup settings = m_config.group(QStringLiteral("host"));
        QVERIFY(settings.readEntry(FitsDesktop, false));
        QVERIFY(!settings.hasKey("zoomFactor"));
        QVERIFY(!settings.hasKey("windowedFit"));
    }


    /**
     *  \brief Lists the choices of zoom that leave the window alone.
     */
    void keepsItsOwnSize_data()
    {
        QTest::addColumn<QVariantMap>("settings");

        QTest::newRow("default") << QVariantMap{};
        QTest::newRow("zoom") << QVariantMap{{QStringLiteral("zoomFactor"), 150}};
        QTest::newRow("image scaled") << QVariantMap{{QStringLiteral("windowedScale"), true}};
        QTest::newRow("image fitted") << QVariantMap{{QStringLiteral("windowedFit"), 1}};
        QTest::newRow("desktop resized") << QVariantMap{{QStringLiteral("resizeDesktop"), true}};
    }


    /**
     *  \brief Checks that the window only changes its size when asked for.
     */
    void keepsItsOwnSize()
    {
        QFETCH(QVariantMap, settings);
        writeSettings(settings);
        FakeVncServer server;
        server.resizeDesktop(700, 500);
        const QPointer<SessionWindow> window = openWindowWithIcons(server.serverPort());
        const QSize first = window->size();
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QTRY_VERIFY(!window->view()->actualSize().isEmpty());
        QCOMPARE(window->size(), first);
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that a maximized window stays so.
     */
    void staysMaximized()
    {
        writeSettings({{FitsDesktop, true}});
        FakeVncServer server;
        server.resizeDesktop(700, 500);
        const QPointer<SessionWindow> window = openWindowWithIcons(server.serverPort());
        window->setWindowState(Qt::WindowMaximized);
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QVERIFY(window->isMaximized());
        QTRY_VERIFY(window->width() > 750); // More than the remote desktop
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that a resolution chosen for RDP gives the size of the window before the
     *         connection.
     */
    void knowsTheSizeOfRdpInAdvance()
    {
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(RDP_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        quint16 port = 0;
        {
            const FakeVncServer server;
            port = server.serverPort(); // Nothing will answer there
        }
        const QUrl url(QStringLiteral("rdp://alice@127.0.0.1:%1").arg(port));
        const auto sizeAtFirst = [&] {
            const QPointer<SessionWindow> window = openWindowWithIcons(result.plugin, url);
            const QSize size = window->findChild<QScrollArea *>()->size();
            waitForPage(window);
            window->close();
            return size;
        };
        writeSettings({{QStringLiteral("resolution"), 5}, {QStringLiteral("width"), 460}, {QStringLiteral("height"), 340}});
        QCOMPARE(sizeAtFirst().width(), 1024); // Not asked for

        writeSettings({
            {FitsDesktop, true},
            {QStringLiteral("resolution"), 5},
            {QStringLiteral("width"), 460},
            {QStringLiteral("height"), 340},
            {QStringLiteral("scaleToSize"), false},
            {QStringLiteral("zoomFactor"), 150},
        });
        QCOMPARE(sizeAtFirst(), QSize(690, 510));

        // Without a resolution, the remote desktop follows the window
        m_config.deleteGroup(QStringLiteral("host"));
        writeSettings({{FitsDesktop, true}, {QStringLiteral("scaleToSize"), false}});
        QCOMPARE(sizeAtFirst().width(), 1024);
    }


    /**
     *  \brief Lists the entries of the menu, with the keys that the server must receive.
     */
    void sendsKeys_data()
    {
        QTest::addColumn<QString>("action");
        QTest::addColumn<QStringList>("expected");

        const QStringList ctrlAlt{QStringLiteral("sym 0xffe3 down"), QStringLiteral("sym 0xffe9 down")};
        const QStringList ctrlAltUp{QStringLiteral("sym 0xffe9 up"), QStringLiteral("sym 0xffe3 up")};
        const auto key = [](const QString &symbol) {
            return QStringList{QStringLiteral("sym %1 down").arg(symbol), QStringLiteral("sym %1 up").arg(symbol)};
        };
        QTest::newRow("Ctrl+Alt+Del") << QStringLiteral("ctrlAltDel") << ctrlAlt + key(QStringLiteral("0xffff")) + ctrlAltUp;
        QTest::newRow("Meta") << QStringLiteral("meta") << key(QStringLiteral("0xffeb"));
        QTest::newRow("Print Screen") << QStringLiteral("printScreen") << key(QStringLiteral("0xff61"));
        QTest::newRow("first terminal") << QStringLiteral("terminal1") << ctrlAlt + key(QStringLiteral("0xffbe")) + ctrlAltUp;
        QTest::newRow("last terminal") << QStringLiteral("terminal12") << ctrlAlt + key(QStringLiteral("0xffc9")) + ctrlAltUp;
    }


    /**
     *  \brief Checks the keys sent from the menu.
     */
    void sendsKeys()
    {
        QFETCH(QString, action);
        QFETCH(QStringList, expected);
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        server.keyboardEvents.clear();
        auto *item = window->findChild<QAction *>(action);
        QVERIFY(item);
        item->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(server.keyboardEvents.size(), expected.size(), Timeout);
        QCOMPARE(QStringList(server.keyboardEvents), expected);
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the typing of the clipboard, its report and how to stop it.
     */
    void typesTheClipboard()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        auto *menu = window->findChild<QMenu *>(QStringLiteral("keysMenu"));
        const auto *type = window->findChild<QAction *>(QStringLiteral("typeClipboard"));
        auto *stop = window->findChild<QAction *>(QStringLiteral("stopTyping"));
        QVERIFY(menu && type && stop);

        QApplication::clipboard()->clear();
        Q_EMIT menu->aboutToShow();
        QVERIFY(type->isVisible());
        QVERIFY(!type->isEnabled());
        QVERIFY(!stop->isVisible());

        // Windows line ends count as one Enter
        QApplication::clipboard()->setText(QStringLiteral("a\r\nb"));
        Q_EMIT menu->aboutToShow();
        QVERIFY(type->isEnabled());
        server.keyboardEvents.clear();
        const QSignalSpy finished(window->view()->connection(), &RemoteConnection::typingFinished);
        window->findChild<QAction *>(QStringLiteral("typeClipboard"))->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, Timeout);
        QTRY_COMPARE_WITH_TIMEOUT(server.keyboardEvents.size(), 6, Timeout);
        QCOMPARE(server.keyboardEvents.at(2), QStringLiteral("sym 0xff0d down"));
        QVERIFY(!window->findChild<KMessageDialog *>()); // Nothing to report

        QApplication::clipboard()->setText(QStringLiteral("a\x01\x02"));
        window->findChild<QAction *>(QStringLiteral("typeClipboard"))->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, Timeout);
        auto *dialog = window->findChild<KMessageDialog *>();
        QVERIFY(dialog);
        delete dialog;

        QApplication::clipboard()->setText(QString(5000, QLatin1Char('a')));
        window->findChild<QAction *>(QStringLiteral("typeClipboard"))->trigger();
        Q_EMIT menu->aboutToShow();
        QVERIFY(!type->isVisible());
        QVERIFY(stop->isVisible());
        stop->trigger();
        QCOMPARE(finished.size(), 3);
        QVERIFY(!window->view()->connection()->isTyping());
        QVERIFY(!window->findChild<KMessageDialog *>());
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the menu of the keys is turned off without the control of the remote
     *         desktop.
     */
    void sendsNoKeysWhenOnlyViewing()
    {
        m_config.group(QStringLiteral("host")).writeEntry("viewOnly", true);
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QVERIFY(!window->findChild<QAction *>(QStringLiteral("sendKeys"))->isEnabled());
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the bar stays unfolded while its menu is open, or the mouse over it.
     */
    void keepsTheBarUnderItsMenu()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        auto *bar = window->findChild<SessionBar *>();
        const auto *button = bar->findChild<QToolButton *>(QStringLiteral("sendKeys"));
        QMenu *menu = button->defaultAction()->menu();
        QVERIFY(menu);
        QCOMPARE(button->popupMode(), QToolButton::InstantPopup);

        QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
        QApplication::sendEvent(bar, &enter);
        QTRY_VERIFY(button->isVisible());
        menu->popup(button->mapToGlobal(QPoint(0, button->height())));
        QTRY_VERIFY(menu->isVisible());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(bar, &leave);
        QVERIFY(button->isVisible());
        menu->close();
        QVERIFY(!button->isVisible());

        // Closed by a click on its button: the mouse is still over the bar
        QApplication::sendEvent(bar, &enter);
        QTRY_VERIFY(button->isVisible());
        menu->popup(button->mapToGlobal(QPoint(0, button->height())));
        QTRY_VERIFY(menu->isVisible());
        QCursor::setPos(button->mapToGlobal(button->rect().center()));
        menu->close();
        QTest::qWait(2000); // Longer than the delay before folding
        QVERIFY(button->isVisible());
        QCursor::setPos(window->mapToGlobal(window->rect().bottomLeft()));
        QTRY_VERIFY(!button->isVisible());
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that a mouse at an edge scrolls a large desktop, only in full screen.
     */
    void scrollsAtTheEdges()
    {
        QCursor::setPos(QGuiApplication::primaryScreen()->geometry().center()); // Away from the edges
        FakeVncServer server({.desktopSize = QSize(2000, 1500)});
        const QPointer<SessionWindow> window = openWindowWithIcons(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const auto *area = window->findChild<QScrollArea *>();
        QScrollBar *horizontal = area->horizontalScrollBar();
        QScrollBar *vertical = area->verticalScrollBar();
        const auto moveMouse = [area](QWidget *widget, const QPoint &position, Qt::MouseButtons buttons = Qt::NoButton) {
            const QPointF place = area->mapToGlobal(QPointF(position));
            QMouseEvent move(QEvent::MouseMove, widget->mapFromGlobal(place), place, Qt::NoButton, buttons, Qt::NoModifier);
            QApplication::sendEvent(widget, &move);
        };
        constexpr int Pause = 600; // Longer than the delay before scrolling
        QEvent leave(QEvent::Leave);

        QTRY_VERIFY(horizontal->maximum() > 0);
        horizontal->setValue(horizontal->maximum());
        moveMouse(window->view(), QPoint(2, area->height() / 2));
        QTest::qWait(Pause);
        QCOMPARE(horizontal->value(), horizontal->maximum()); // Not in a window

        window->findChild<QAction *>(QStringLiteral("fullScreen"))->trigger();
        QTRY_COMPARE(area->size(), window->screen()->size());
        QTRY_VERIFY(horizontal->maximum() > 0 && vertical->maximum() > 0);
        const QPoint left(2, area->height() / 2);
        const QPoint right(area->width() - 1, area->height() / 2);
        horizontal->setValue(horizontal->maximum());
        vertical->setValue(vertical->maximum());

        moveMouse(window->view(), left);
        QApplication::sendEvent(window->view(), &leave); // Only crossed by the mouse
        QTest::qWait(Pause);
        QCOMPARE(horizontal->value(), horizontal->maximum());

        // The mouse does not move, but the remote pointer does
        moveMouse(window->view(), left);
        QTRY_COMPARE_WITH_TIMEOUT(horizontal->value(), 0, Timeout);
        QCOMPARE(vertical->value(), vertical->maximum()); // Only the other side
        const FakeVncServer::PointerEvent expected{0, left.x(), left.y() + vertical->maximum()};
        QTRY_VERIFY_WITH_TIMEOUT(!server.pointerEvents.isEmpty() && server.pointerEvents.constLast() == expected, Timeout);

        // A scroll bar is there, which the user can also move
        moveMouse(vertical, right, Qt::LeftButton);
        QTest::qWait(Pause);
        QCOMPARE(horizontal->value(), 0);
        moveMouse(vertical, right);
        QTRY_COMPARE_WITH_TIMEOUT(horizontal->value(), horizontal->maximum(), Timeout);

        // At the top, the bar of the session has its own use
        moveMouse(window->findChild<SessionBar *>(), QPoint(area->width() / 2, 1));
        QTest::qWait(Pause);
        QCOMPARE(vertical->value(), vertical->maximum());
        window->view()->connection()->setViewOnly(true);
        moveMouse(window->view(), QPoint(area->width() / 8, 1));
        QTRY_COMPARE_WITH_TIMEOUT(vertical->value(), 0, Timeout);

        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the full screen: bar, pin, shortcuts, status bar and warning.
     */
    void entersFullScreen()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        auto *bar = window->findChild<SessionBar *>();
        const auto button = [bar](const char *name) {
            return bar->findChild<QToolButton *>(QLatin1String(name));
        };
        const auto *warning = window->findChild<KMessageWidget *>();
        QVERIFY(warning->isVisible());
        QEvent leave(QEvent::Leave);
        QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));

        QApplication::sendEvent(bar, &enter);
        QTRY_VERIFY(button("fullScreen")->isVisible());
        QVERIFY(!button("pin")->isVisible());
        QVERIFY(!button("minimize")->isVisible());
        QVERIFY(button("showStatusBar")->isVisible());

        button("fullScreen")->click();
        QVERIFY(window->isFullScreen());
        QVERIFY(!window->statusBar()->isVisible());
        QVERIFY(!warning->isVisible());
        QVERIFY(!button("pin")->isVisible()); // Folded, until the mouse comes
        QApplication::sendEvent(bar, &enter);
        QTRY_VERIFY(button("pin")->isVisible());
        QVERIFY(button("minimize")->isVisible());
        QVERIFY(!button("showStatusBar")->isVisible());
        QCOMPARE(bar->findChild<QLabel *>(QStringLiteral("title"))->text(), window->windowTitle());
        window->setStatusBarShown(true);
        QVERIFY(!window->statusBar()->isVisible());

        QApplication::sendEvent(bar, &leave);
        QVERIFY(button("pin")->isVisible()); // Not folded at once
        QTRY_VERIFY(!button("pin")->isVisible());

        QApplication::sendEvent(bar, &enter);
        QTRY_VERIFY(button("pin")->isVisible());
        button("pin")->click();
        QApplication::sendEvent(bar, &leave);
        QTest::qWait(2000); // Longer than the delay before folding
        QVERIFY(button("pin")->isVisible());

        // Even while the keyboard is captured
        window->activateWindow();
        window->view()->setFocus();
        QTRY_VERIFY(window->view()->keyboardCaptured());
        QTest::keyClick(window->view(), Qt::Key_Return, Qt::ControlModifier | Qt::AltModifier);
        QTRY_VERIFY(!window->isFullScreen());
        QVERIFY(window->statusBar()->isVisible());
        QVERIFY(warning->isVisible());
        QVERIFY(!button("fullScreen")->isVisible()); // The pin is only for full screen
        QTest::keyClick(window->view(), Qt::Key_Enter, Qt::ControlModifier | Qt::AltModifier | Qt::KeypadModifier);
        QTRY_VERIFY(window->isFullScreen());
        QVERIFY(button("pin")->isVisible()); // Still pinned

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        QTRY_VERIFY(!window->view());
        QVERIFY(!window->isFullScreen());
        QVERIFY(window->statusBar()->isVisible());
        window->reconnect();
        QTRY_VERIFY_WITH_TIMEOUT(!window->view() || window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        QVERIFY(window->view());
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks who has the keyboard after the host key, and after a change of window.
     */
    void capturesTheKeyboardAgain()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        window->activateWindow();
        QTRY_VERIFY(window->view()->keyboardCaptured());

        // The host key gives the keyboard back, as long as the window stays active
        Q_EMIT window->view()->keyboardReleaseRequested();
        QVERIFY(!window->view()->keyboardCaptured());

        QWidget other;
        other.show();
        other.activateWindow();
        QTRY_VERIFY(other.isActiveWindow());
        QVERIFY(!window->view()->keyboardCaptured());

        window->activateWindow();
        QTRY_VERIFY(window->view()->keyboardCaptured());

        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks the texts of the status bar.
     */
    void showsTheStateOfTheSession()
    {
        FakeVncServer server;
        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        const auto label = [&window](const char *name) {
            return window->statusBar()->findChild<QLabel *>(QLatin1String(name));
        };
        QCOMPARE(label("protocol")->text(), QStringLiteral("VNC"));
        QCOMPARE(label("server")->text(), QStringLiteral("127.0.0.1:%1").arg(server.serverPort()));
        QVERIFY(!label("resolution")->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        QCOMPARE(label("status")->text(), QStringLiteral("Connected"));
        QVERIFY(label("resolution")->isVisible());
        QCOMPARE(label("resolution")->text(), QStringLiteral("100 × 100"));

        Q_EMIT window->view()->keyboardCapturedChanged(true);
        QVERIFY(label("keyboard")->isVisible());
        Q_EMIT window->view()->keyboardCapturedChanged(false);
        QVERIFY(!label("keyboard")->isVisible());

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        QTRY_VERIFY(!window->view());
        QCOMPARE(label("status")->text(), QStringLiteral("Disconnected"));
        QVERIFY(!label("resolution")->isVisible());
        window->close();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the buttons only show their icons in a narrow window, or if the user
     *         chose it.
     */
    void hidesTheTextsOfANarrowBar()
    {
        SessionWindow window(m_factory, QUrl(QStringLiteral("vnc://127.0.0.1")), m_config.group(QStringLiteral("host"))); // Never connects
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        window.statusBar()->hide(); // It would keep the window wider
        auto *bar = window.findChild<SessionBar *>();
        const auto *button = bar->findChild<QToolButton *>(QStringLiteral("screenshot"));
        // The tests can run without an icon theme. Qt always shows the text of a button without icon.
        QPixmap icon(16, 16);
        icon.fill(Qt::black);
        const auto buttons = bar->findChildren<QToolButton *>();
        for (const QToolButton *each : buttons) {
            each->defaultAction()->setIcon(icon);
        }
        window.show();
        for (const int width : {1500, 300}) {
            window.resize(width, 400);
            QTRY_COMPARE(bar->parentWidget()->width(), width);
            QEvent leave(QEvent::Leave);
            QApplication::sendEvent(bar, &leave);
            QTRY_COMPARE(bar->width(), width == 300 ? 120 : width / 4); // 120 is the minimum of the line
            QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
            QApplication::sendEvent(bar, &enter);
            QTRY_VERIFY(button->isVisible());
            QCOMPARE(button->toolButtonStyle(), width == 300 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
            QVERIFY(bar->width() <= width);
        }

        // Nor in a wide one, if the user chose it
        window.resize(1500, 400);
        QTRY_COMPARE(bar->parentWidget()->width(), 1500);
        QTRY_COMPARE(button->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
        window.setBarIconsOnly(true);
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonIconOnly);
        // Without empty room beside the icons, 4 pixels on each side
        const auto *buttonsArea = button->parentWidget();
        const int iconsWidth = bar->width();
        QCOMPARE(buttonsArea->x(), 4);
        QCOMPARE(iconsWidth, buttonsArea->width() + 8);
        QCOMPARE(buttonsArea->width(), buttonsArea->sizeHint().width());
        // The line is not wider, or the mouse could be out of the bar as soon as it unfolds
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(bar, &leave);
        QTRY_VERIFY(!button->isVisible());
        QVERIFY(bar->width() <= iconsWidth);
        QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
        QApplication::sendEvent(bar, &enter);
        QTRY_VERIFY(button->isVisible());
        QCOMPARE(bar->width(), iconsWidth);
        window.setBarIconsOnly(false);
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);

        // The window cannot become too narrow for the buttons
        window.resize(50, 400);
        QTRY_VERIFY(bar->parentWidget()->width() < 300);
        QVERIFY(button->isVisible());
        QVERIFY(bar->x() >= 0);
        QVERIFY(bar->width() <= bar->parentWidget()->width());
    }


    /**
     *  \brief Checks that a session does not need the main window, and that both share the
     *         choice of the status bar. The one of the icons also applies to the open sessions.
     */
    void keepsTheManagerHidden()
    {
        // The manager looks for the plugins in a folder with this name
        const QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("remora")));
        QVERIFY(QFile::link(QStringLiteral(VNC_PLUGIN_FILE), dir.filePath(QStringLiteral("remora/vncplugin.so"))));
        QApplication::addLibraryPath(dir.path());

        FakeVncServer server;
        ManagerWindow manager(KSharedConfig::openConfig(dir.filePath(QStringLiteral("machines")), KConfig::SimpleConfig));
        QApplication::removeLibraryPath(dir.path());
        const QSignalSpy finished(&manager, &ManagerWindow::finished);
        const QString address = QStringLiteral("vnc://127.0.0.1:%1").arg(server.serverPort());
        manager.connectToServer(address);
        QVERIFY(!manager.isVisible());
        QCOMPARE(sessionWindows().size(), 1);
        const QPointer<SessionWindow> window = sessionWindows().first();
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        QAction *showStatusBars = manager.actionCollection()->action(QStringLiteral("show_session_status_bars"));
        QVERIFY(showStatusBars);
        QVERIFY(window->statusBar()->isVisible());
        showStatusBars->trigger();
        QVERIFY(!window->statusBar()->isVisible());
        auto *button = window->findChild<SessionBar *>()->findChild<QToolButton *>(QStringLiteral("showStatusBar"));
        QVERIFY(button);
        QVERIFY(!button->isChecked());
        button->click(); // The same choice, from the session
        QVERIFY(window->statusBar()->isVisible());
        QVERIFY(showStatusBars->isChecked());
        button->click();
        QVERIFY(!window->statusBar()->isVisible());
        QVERIFY(!showStatusBars->isChecked());
        showStatusBars->trigger();
        QVERIFY(window->statusBar()->isVisible());
        QVERIFY(button->isChecked());

        QAction *iconsOnly = manager.actionCollection()->action(QStringLiteral("session_bar_icons_only"));
        QVERIFY(iconsOnly);
        QVERIFY(!iconsOnly->isChecked());
        window->resize(1500, 400);
        QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
        QApplication::sendEvent(window->findChild<SessionBar *>(), &enter);
        QTRY_COMPARE(button->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
        iconsOnly->trigger();
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonIconOnly);
        iconsOnly->trigger();
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);

        manager.connectToServer(address); // Only shows the session again
        QCOMPARE(sessionWindows(), QList<SessionWindow *>{window});
        QVERIFY(!manager.isVisible());

        Q_EMIT window->managerRequested();
        QVERIFY(manager.isVisible());
        manager.close();
        QCoreApplication::processEvents();
        QVERIFY(!manager.isVisible());
        QVERIFY(window);
        QCOMPARE(finished.size(), 0); // There is still a session

        window->endSession();
        QTRY_VERIFY(!window);
        QTRY_COMPARE(finished.size(), 1);
    }


    /**
     *  \brief Checks that a server can only be deleted once its session is over.
     */
    void doesNotDeleteAConnectedServer()
    {
        const QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("remora")));
        QVERIFY(QFile::link(QStringLiteral(VNC_PLUGIN_FILE), dir.filePath(QStringLiteral("remora/vncplugin.so"))));
        QApplication::addLibraryPath(dir.path());

        FakeVncServer server;
        ManagerWindow manager(KSharedConfig::openConfig(dir.filePath(QStringLiteral("machines")), KConfig::SimpleConfig));
        QApplication::removeLibraryPath(dir.path());
        auto *store = manager.findChild<MachineStore *>();
        const QString name = QStringLiteral("Test");
        store->add(Machine{
            .id = {},
            .name = name,
            .group = {},
            .protocol = QStringLiteral("vnc"),
            .address = QStringLiteral("127.0.0.1"),
            .port = server.serverPort(),
            .account = {},
        });
        manager.connectToServer(name);
        QCOMPARE(sessionWindows().size(), 1);
        const QPointer<SessionWindow> window = sessionWindows().first();
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        QVERIFY(!manager.deleteServer(name).isEmpty());
        QCOMPARE(store->machines().size(), 1);

        window->endSession();
        QTRY_VERIFY(!window);
        QCOMPARE(manager.deleteServer(name), QString());
        QVERIFY(store->machines().isEmpty());
    }


    /**
     *  \brief Checks the list of the questions and warnings turned off, and the restoration of
     *         some of them.
     */
    void choosesWhatToRestore()
    {
        using Questions::Scope;
        using Questions::Warning;
        const QUrl named(QStringLiteral("vnc://alice@srv1"));
        Questions::stopAsking(Questions::Question::CloseSession);
        Questions::stopAsking(Questions::Question::Quit);
        Questions::stopShowing(Warning::NotSecure, named, Scope::Server);
        Questions::stopShowing(Warning::NotSecure, QUrl(QStringLiteral("rdp://[::1]:13389")), Scope::Server);
        Questions::stopShowing(Warning::ServerNotVerified, named, Scope::Protocol);
        Machine machine;
        machine.name = QStringLiteral("Office");
        machine.protocol = QStringLiteral("vnc");
        machine.address = QStringLiteral("srv1");

        RestoreDialog dialog(Questions::stoppedQuestions(), Questions::hiddenWarnings(), {machine});
        auto *list = dialog.findChild<QListWidget *>();
        const auto *restore = dialog.findChild<QPushButton *>(QStringLiteral("restore"));
        QVERIFY(list);
        QVERIFY(restore);
        QStringList shown;
        for (int row = 0; row < list->count(); ++row) {
            shown.append(list->item(row)->text());
        }
        QCOMPARE(shown,
                 QStringList({
                     QStringLiteral("Confirm before closing a session"),
                     QStringLiteral("Confirm before quitting"),
                     QStringLiteral("Session not secure: [::1]:13389 (RDP)"),
                     QStringLiteral("Session not secure: Office"),
                     QStringLiteral("Server not verified: all VNC servers"),
                 }));
        QCOMPARE(dialog.questions(), Questions::stoppedQuestions());
        QCOMPARE(dialog.warnings(), Questions::hiddenWarnings());
        QVERIFY(restore->isEnabled());

        for (int row = 0; row < list->count(); ++row) {
            list->item(row)->setCheckState(Qt::Unchecked);
        }
        QVERIFY(!restore->isEnabled());
        list->item(1)->setCheckState(Qt::Checked);
        list->item(3)->setCheckState(Qt::Checked);
        QVERIFY(restore->isEnabled());
        QCOMPARE(dialog.questions(), QList<Questions::Question>{Questions::Question::Quit});
        QCOMPARE(dialog.warnings().size(), 1);
        Questions::showAgain(dialog.warnings().first());
        QVERIFY(Questions::isShown(Warning::NotSecure, named));
        QVERIFY(!Questions::isShown(Warning::ServerNotVerified, named)); // The rest stays hidden
        QCOMPARE(Questions::hiddenWarnings().size(), 2);
    }


    /**
     *  \brief Lists the choices to hide a warning.
     */
    void hidesSecurityWarnings_data()
    {
        QTest::addColumn<QString>("choice");
        QTest::addColumn<bool>("shownForOthers");

        QTest::newRow("this server") << QStringLiteral("hideForServer") << true;
        QTest::newRow("all VNC servers") << QStringLiteral("hideForProtocol") << false;
    }


    /**
     *  \brief Checks for which servers the warning is hidden.
     */
    void hidesSecurityWarnings()
    {
        QFETCH(QString, choice);
        QFETCH(bool, shownForOthers);

        FakeVncServer server;
        FakeVncServer other;
        const auto isWarned = [this](const FakeVncServer &to) {
            SessionWindow *window = openWindow(to.serverPort());
            const bool connected = QTest::qWaitFor(
                [window] {
                    return window->view() && window->view()->connection()->status() == RemoteConnection::Connected;
                },
                Timeout);
            const bool warned = window->findChild<KMessageWidget *>()->isVisible();
            window->endSession();
            return connected && warned;
        };

        const QPointer<SessionWindow> window = openWindow(server.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        const QSignalSpy stopped(window, &SessionWindow::questionStopped);
        const auto *widget = window->findChild<KMessageWidget *>();
        QVERIFY(widget->isVisible());
        const auto buttons = widget->findChildren<QToolButton *>();
        QCOMPARE(buttons.size(), 2);
        QTRY_VERIFY(buttons.first()->isVisible() && buttons.last()->isVisible());
        QTRY_COMPARE(buttons.first()->height(), buttons.last()->height());
        window->findChild<QAction *>(QStringLiteral("hideWarning"))->trigger();
        auto *menu = window->findChild<QMenu *>(QStringLiteral("hideWarningMenu"));
        QVERIFY(menu);
        QTRY_VERIFY(menu->isVisible());
        menu->close();
        QVERIFY(!Questions::anyStopped()); // Nothing was chosen

        window->findChild<QAction *>(choice)->trigger();
        QCOMPARE(stopped.size(), 1);
        QTRY_VERIFY(!widget->isVisible());
        window->endSession();
        QTRY_VERIFY(!window);

        QVERIFY(!isWarned(server));
        QCOMPARE(isWarned(other), shownForOthers);
        const QUrl url(QStringLiteral("vnc://127.0.0.1:%1").arg(server.serverPort()));
        QVERIFY(!Questions::isShown(Questions::Warning::NotSecure, url));
        QVERIFY(Questions::isShown(Questions::Warning::ServerNotVerified, url));
        QVERIFY(Questions::isShown(Questions::Warning::NotSecure, QUrl(QStringLiteral("rdp://127.0.0.1"))));

        QVERIFY(Questions::anyStopped());
        restoreEverything();
        QVERIFY(!Questions::anyStopped());
        QVERIFY(isWarned(server));
    }


    /**
     *  \brief Lists the kinds of encryption, with the expected warning.
     */
    void warnsAboutSecurity_data()
    {
        QTest::addColumn<FakeVeNCryptServer::SecurityType>("type");
        QTest::addColumn<QString>("warning"); // Empty if there is none

        QTest::newRow("not encrypted") << FakeVeNCryptServer::NoAuth << QStringLiteral("not secure");
        QTest::newRow("no certificate") << FakeVeNCryptServer::TlsNone << QStringLiteral("right server");
        QTest::newRow("certificate") << FakeVeNCryptServer::X509None << QString();
    }


    /**
     *  \brief Checks the warning for each kind of encryption.
     */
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
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);

        const auto *widget = window->findChild<KMessageWidget *>();
        QVERIFY(widget);
        QCOMPARE(widget->isVisible(), !warning.isEmpty());
        QVERIFY2(widget->text().contains(warning), qPrintable(widget->text()));
        window->endSession();
        QTRY_VERIFY(!window);
    }


    /**
     *  \brief Checks that the history has the changes of certificate, with the answer, but not
     *         the first certificate, and nothing if it is turned off.
     */
    void recordsTheChangesOfCertificate()
    {
        const QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("remora")));
        QVERIFY(QFile::link(QStringLiteral(VNC_PLUGIN_FILE), dir.filePath(QStringLiteral("remora/vncplugin.so"))));
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/vnc/server")).removeRecursively();
        const QString certificateFile = dir.filePath(QStringLiteral("server.pem"));
        const auto renewCertificate = [&certificateFile] {
            const Certificate certificate = createCertificate("server", "IP:127.0.0.1", nullptr);
            QFile file(certificateFile);
            return file.open(QFile::WriteOnly) && file.write(certificate.pem() + certificate.keyPem()) > 0;
        };
        QVERIFY(renewCertificate());
        // Stands for the authorities of the system
        QFile authority(dir.filePath(QStringLiteral("authority.pem")));
        QVERIFY(authority.open(QFile::WriteOnly));
        authority.write(createCertificate("Authority", nullptr, nullptr).pem());
        authority.close();
        qputenv("SSL_CERT_FILE", QFile::encodeName(authority.fileName()));
        const auto restoreAuthorities = qScopeGuard([] {
            qunsetenv("SSL_CERT_FILE");
        });
        FakeVeNCryptServer server({.certificateFile = certificateFile});
        const auto config = KSharedConfig::openConfig(dir.filePath(QStringLiteral("machines")), KConfig::SimpleConfig);
        QString id;
        {
            MachineStore store(config);
            Machine machine;
            machine.name = QStringLiteral("Server");
            machine.protocol = QStringLiteral("vnc");
            machine.address = QStringLiteral("127.0.0.1");
            machine.port = server.serverPort();
            id = store.add(machine);
        }
        QApplication::addLibraryPath(dir.path());
        ManagerWindow manager(config);
        QApplication::removeLibraryPath(dir.path());
        manager.present(id);
        const auto *history = manager.findChild<ConnectionHistory *>();
        QVERIFY(history);

        QPointer<SessionWindow> window;
        QPointer<KMessageDialog> question;
        const auto connectToServer = [&] {
            manager.actionCollection()->action(QStringLiteral("connect_machine"))->trigger();
            QCOMPARE(sessionWindows().size(), 1);
            window = sessionWindows().first();
            QTRY_VERIFY_WITH_TIMEOUT(window->view()->findChild<KMessageDialog *>(), Timeout);
            question = window->view()->findChild<KMessageDialog *>();
        };
        const auto endSession = [&] {
            window->endSession();
            QTRY_VERIFY(!window);
            QTRY_VERIFY_WITH_TIMEOUT(!server.isServing(), Timeout);
        };

        connectToServer();
        QVERIFY(question);
        question->setDontAskAgainChecked(true);
        question->done(KMessageDialog::PrimaryAction);
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        endSession();
        QVERIFY(!window);
        QCOMPARE(history->connections(id).size(), 1); // Only the session

        // Closing the window is a refusal too
        QVERIFY(renewCertificate());
        connectToServer();
        QVERIFY(question);
        endSession();
        QVERIFY(!window);
        QList<Connection> connections = history->connections(id);
        QCOMPARE(connections.size(), 2);
        QCOMPARE(connections.first().result, Connection::Result::CertificateRefused);
        QCOMPARE(connections.first().fingerprint, certificateFingerprint(certificateFile));
        QVERIFY(!connections.first().gateway);

        connectToServer();
        QVERIFY(question);
        question->done(KMessageDialog::PrimaryAction);
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
        endSession();
        QVERIFY(!window);
        connections = history->connections(id);
        QCOMPARE(connections.size(), 4);
        QCOMPARE(connections.at(0).result, Connection::Result::EndedByUser);
        QCOMPARE(connections.at(1).result, Connection::Result::CertificateAccepted);

        manager.findChild<MachineStore *>()->settings(id).writeEntry("recordHistory", false);
        connectToServer();
        QVERIFY(question);
        question->reject();
        QTRY_VERIFY(!window);
        QCOMPARE(history->connections(id).size(), 4);
    }


private:
    /**
     *  \brief Brings back all the questions and warnings.
     */
    static void restoreEverything()
    {
        const auto questions = Questions::stoppedQuestions();
        for (const Questions::Question question : questions) {
            Questions::askAgain(question);
        }
        const auto warnings = Questions::hiddenWarnings();
        for (const Questions::HiddenWarning &warning : warnings) {
            Questions::showAgain(warning);
        }
    }


    /**
     *  \brief Lists the windows of the sessions.
     *
     * @return  the windows, in any order
     */
    static QList<SessionWindow *> sessionWindows()
    {
        QList<SessionWindow *> windows;
        const QWidgetList all = QApplication::topLevelWidgets();
        for (QWidget *widget : all) {
            if (auto *window = qobject_cast<SessionWindow *>(widget)) {
                windows.append(window);
            }
        }
        return windows;
    }


    /**
     *  \brief Opens a VNC session on this computer.
     *
     * @param port  port of the server
     * @return      the window, which deletes itself once closed
     */
    SessionWindow *openWindow(quint16 port)
    {
        const QUrl url(QStringLiteral("vnc://127.0.0.1:%1").arg(port));
        auto *window = new SessionWindow(m_factory, url, m_config.group(QStringLiteral("host")));
        window->open();
        return window;
    }


    /**
     *  \brief Opens a VNC session in a window that can be narrow.
     *
     * @param port  port of the server
     * @return      the window, which deletes itself once closed
     */
    SessionWindow *openWindowWithIcons(quint16 port)
    {
        return openWindowWithIcons(m_factory, QUrl(QStringLiteral("vnc://127.0.0.1:%1").arg(port)));
    }


    /**
     *  \brief Opens a session in a window that can be narrow.
     *
     *      The tests can run without an icon theme. The buttons of the bar would keep their
     *      texts, and make the window too wide for the screen of the tests.
     *
     * @param factory  plugin of the protocol
     * @param url      address of the server
     * @return         the window, which deletes itself once closed
     */
    SessionWindow *openWindowWithIcons(RemoteViewFactory *factory, const QUrl &url)
    {
        auto *window = new SessionWindow(factory, url, m_config.group(QStringLiteral("host")));
        QPixmap icon(16, 16);
        icon.fill(Qt::black);
        auto *bar = window->findChild<SessionBar *>();
        const auto buttons = bar->findChildren<QToolButton *>();
        for (const QToolButton *button : buttons) {
            button->defaultAction()->setIcon(icon);
        }
        bar->setFullScreen(false); // Computes the smallest width again, without the texts
        window->open();
        return window;
    }


    /**
     *  \brief Writes settings of the server of the tests.
     *
     * @param settings  keys and values
     */
    void writeSettings(const QVariantMap &settings)
    {
        KConfigGroup group = m_config.group(QStringLiteral("host"));
        for (auto setting = settings.begin(); setting != settings.end(); ++setting) {
            group.writeEntry(setting.key(), setting.value());
        }
    }


    /**
     *  \brief Waits for the question about the password, then for the session.
     *
     * @param window    window of the session
     * @param password  password to type
     */
    static void typePassword(const QPointer<SessionWindow> &window, const QString &password)
    {
        QTRY_VERIFY_WITH_TIMEOUT(window->view()->findChild<KPasswordDialog *>(), Timeout);
        auto *dialog = window->view()->findChild<KPasswordDialog *>();
        dialog->setPassword(password);
        dialog->accept();
        QTRY_COMPARE_WITH_TIMEOUT(window->view()->connection()->status(), RemoteConnection::Connected, Timeout);
    }


    /**
     *  \brief Ends the session as when the network is cut.
     *
     * @param window  window of the session
     */
    static void loseSession(const QPointer<SessionWindow> &window)
    {
        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        waitForPage(window);
    }


    /**
     *  \brief Waits for the page that replaces the remote desktop. Qt shows it a little after
     *         the end of the session.
     *
     * @param window  window of the session
     */
    static void waitForPage(const QPointer<SessionWindow> &window)
    {
        QTRY_VERIFY_WITH_TIMEOUT(window && !window->view() && window->centralWidget()->isVisible(), Timeout);
    }


    /**
     *  \brief Finds a widget of the page that replaces the remote desktop.
     *
     * @tparam T      class of the widget
     * @param window  window of the session
     * @param name    name of the widget
     * @return        the widget, or a null pointer if there is none
     */
    template<typename T>
    static T *pageWidget(const QPointer<SessionWindow> &window, const char *name)
    {
        return window->centralWidget()->findChild<T *>(QLatin1String(name));
    }


    /**
     *  \brief Checks the error shown after the session, then closes the window.
     *
     * @param window  window of the session
     * @param reason  text of the error
     */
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


    RemoteViewFactory *m_factory = nullptr;             /*!< VNC plugin.                         */
    KConfig m_config{QString(), KConfig::SimpleConfig}; /*!< Settings of the servers, in memory. */
};


QTEST_MAIN(SessionWindowTest)

#include "sessionwindowtest.moc"

