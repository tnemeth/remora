/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    connectionhistorytest.cpp
 *  \brief   Tests of the history of the connections.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */

#include "model/connectionhistory.h"

#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace std::chrono_literals;
/*! Short name of the results of a connection. */
using Result = Connection::Result;


/**
 *  \brief Tests ConnectionHistory with a file in a temporary folder.
 */
class ConnectionHistoryTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    /**
     *  \brief Starts each test with an empty history.
     */
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        reopen();
    }


    /**
     *  \brief Checks that the sessions and the failed attempts are recorded, and read again
     *         from the file.
     */
    void recordsSessions()
    {
        QVERIFY(m_history->isEmpty());
        const QSignalSpy changed(m_history.get(), &ConnectionHistory::changed);
        const QDateTime before = QDateTime::currentDateTimeUtc().addSecs(-1); // Only whole seconds are kept
        m_history->start(m_machine);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(m_history->connections(m_machine).size(), 1);
        QCOMPARE(last().result, Result::InProgress);
        QVERIFY(last().start >= before && last().start <= QDateTime::currentDateTimeUtc());
        QVERIFY(!last().end.isValid());

        m_history->end(m_machine, QString());
        QCOMPARE(last().result, Result::EndedByUser);
        QVERIFY(last().end >= last().start);

        m_history->start(m_machine);
        const QString reason = QStringLiteral("Coupé, [par] \"le\" serveur=\\\n%1");
        m_history->end(m_machine, reason);
        m_history->fail(m_machine, before, QStringLiteral("Server not found"));

        reopen();
        QVERIFY(!m_history->isEmpty());
        const QList<Connection> connections = m_history->connections(m_machine);
        QCOMPARE(connections.size(), 3);
        QCOMPARE(connections.at(0).result, Result::Failed);
        QCOMPARE(connections.at(0).reason, QStringLiteral("Server not found"));
        QCOMPARE(connections.at(0).duration(), 0ms);
        QCOMPARE(connections.at(1).result, Result::Ended);
        QCOMPARE(connections.at(1).reason, reason);
        QCOMPARE(connections.at(2).result, Result::EndedByUser);
        QVERIFY(m_history->connections(QStringLiteral("other")).isEmpty());
    }


    /**
     *  \brief Checks that the changes of certificate are read again from the file, and that they
     *         leave the session in progress alone.
     */
    void recordsCertificateChanges()
    {
        const QString fingerprint = QStringLiteral("0a:1b:2c");
        m_history->start(m_machine);
        const QSignalSpy changed(m_history.get(), &ConnectionHistory::changed);
        const QList<Result> results{Result::CertificateAccepted, Result::CertificateRemembered, Result::CertificateRefused, Result::CertificateBlocked};
        for (const Result result : results) {
            m_history->addCertificateChange(m_machine, result, fingerprint, result == Result::CertificateRefused);
        }
        QCOMPARE(changed.count(), 4);
        m_history->end(m_machine, QString());

        reopen();
        const QList<Connection> connections = m_history->connections(m_machine);
        QCOMPARE(connections.size(), 5);
        for (int i = 0; i < 4; ++i) {
            const Connection &change = connections.at(3 - i); // The most recent first
            QCOMPARE(change.result, results.at(i));
            QVERIFY(change.isCertificateChange());
            QVERIFY(change.start.isValid());
            QVERIFY(!change.end.isValid());
            QCOMPARE(change.duration(), 0ms);
            QCOMPARE(change.fingerprint, fingerprint);
            QCOMPARE(change.gateway, change.result == Result::CertificateRefused);
        }
        QCOMPARE(connections.last().result, Result::EndedByUser);
        QVERIFY(!connections.last().isCertificateChange());
        QVERIFY(connections.last().fingerprint.isEmpty());
    }


    /**
     *  \brief Checks that a session without end has an unknown result after a restart.
     */
    void doesNotKnowTheEndAfterACrash()
    {
        m_history->start(m_machine);
        reopen();
        QCOMPARE(last().result, Result::Unknown);
        m_history->start(m_machine);
        QCOMPARE(last().result, Result::InProgress);
        QCOMPARE(m_history->connections(m_machine).at(1).result, Result::Unknown);
    }


    /**
     *  \brief Checks the duration, which is zero without a valid end.
     */
    void computesTheDuration()
    {
        const QDateTime start = QDateTime::fromString(QStringLiteral("2026-10-25T00:30:00Z"), Qt::ISODate);
        Connection connection{.start = start, .end = start.addSecs(5400), .result = Result::Ended, .reason = {}};
        QCOMPARE(connection.duration(), std::chrono::milliseconds(90min));
        connection.end = start.addSecs(-10);
        QCOMPARE(connection.duration(), 0ms);
        connection.end = {};
        QCOMPARE(connection.duration(), 0ms);
    }


    /**
     *  \brief Checks that each machine only keeps its last connections.
     */
    void keepsTheLastOnes()
    {
        const QDateTime start = QDateTime::currentDateTimeUtc();
        for (int i = 1; i <= ConnectionHistory::MaximumConnections + 5; ++i) {
            m_history->fail(m_machine, start, QString::number(i));
        }
        m_history->fail(QStringLiteral("other"), start, QStringLiteral("one"));
        for (int i = 0; i < 2; ++i) {
            const QList<Connection> connections = m_history->connections(m_machine);
            QCOMPARE(connections.size(), ConnectionHistory::MaximumConnections);
            QCOMPARE(connections.first().reason, QString::number(ConnectionHistory::MaximumConnections + 5));
            QCOMPARE(connections.last().reason, QStringLiteral("6"));
            QCOMPARE(m_history->connections(QStringLiteral("other")).size(), 1);
            reopen();
        }
    }


    /**
     *  \brief Checks that the old and invalid connections of the file are ignored.
     */
    void forgetsAfterOneYear()
    {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        m_history->fail(m_machine, now.addYears(-1).addDays(1), QStringLiteral("recent"));
        QCOMPARE(m_history->connections(m_machine).size(), 1);
        // Too old since the last time that Remora was used
        {
            KConfig file(configFile(), KConfig::SimpleConfig);
            file.group(m_machine).writeEntry("7", QStringList{now.addYears(-1).addDays(-1).toString(Qt::ISODate), QString(), QStringLiteral("user")});
            file.group(m_machine).writeEntry("8", QStringLiteral("not a connection"));
        }
        reopen();
        QCOMPARE(m_history->connections(m_machine).size(), 1);
        QCOMPARE(last().reason, QStringLiteral("recent"));
    }


    /**
     *  \brief Checks that nothing is left in the file after clearing, for one machine or for
     *         all.
     */
    void clears()
    {
        const QString other = QStringLiteral("other");
        for (const QString &machine : {m_machine, other}) {
            m_history->start(machine);
            m_history->end(machine, QStringLiteral("secret reason"));
        }
        m_history->start(m_machine);
        QVERIFY(m_history->clear(m_machine));
        m_history->end(m_machine, QString()); // Erased in the meantime
        QVERIFY(m_history->connections(m_machine).isEmpty());
        QCOMPARE(m_history->connections(other).size(), 1);
        QVERIFY(!m_history->isEmpty());

        QVERIFY(m_history->clearAll());
        QVERIFY(m_history->isEmpty());
        reopen();
        QVERIFY(m_history->isEmpty());
        QFile file(configFile());
        if (file.exists()) {
            QVERIFY(file.open(QFile::ReadOnly));
            QVERIFY(!file.readAll().contains("secret"));
        }
    }


    /**
     *  \brief Checks that the other users can neither read nor write the file.
     */
    void isOnlyForTheUser()
    {
        m_history->start(m_machine);
        const auto others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther | QFileDevice::WriteOther;
        QVERIFY(QFileInfo::exists(configFile()));
        QVERIFY(!(QFileInfo(configFile()).permissions() & others));
    }


private:
    /**
     *  \brief Gives the last connection of the machine.
     *
     * @return  the connection, or an empty one if there is none
     */
    Connection last() const
    {
        return m_history->connections(m_machine).value(0);
    }


    /**
     *  \brief Gives the file of the history.
     *
     * @return  the path of the file
     */
    QString configFile() const
    {
        return m_dir->filePath(QStringLiteral("history"));
    }


    /**
     *  \brief Reads the file again, as when the program starts.
     */
    void reopen()
    {
        m_history.reset(); // Releases the shared file
        m_history = std::make_unique<ConnectionHistory>(KSharedConfig::openConfig(configFile(), KConfig::SimpleConfig));
    }


    const QString m_machine = QStringLiteral("machine"); /*!< Id of the machine.                     */
    std::unique_ptr<QTemporaryDir> m_dir;                /*!< Folder of the file, new for each test. */
    std::unique_ptr<ConnectionHistory> m_history;        /*!< History to test.                       */
};


QTEST_GUILESS_MAIN(ConnectionHistoryTest)

#include "connectionhistorytest.moc"

