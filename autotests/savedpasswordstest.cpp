/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    savedpasswordstest.cpp
 *  \brief   Tests of the list of the saved passwords.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "savedpasswords.h"

#include <QStandardPaths>
#include <QTest>

#include <optional>


/**
 *  \brief Tests SavedPasswords. Only checks the list of entries, and never uses the keychain.
 */
class SavedPasswordsTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    /**
     *  \brief Uses the test folders instead of those of the user.
     */
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        clear();
    }


    /**
     *  \brief Empties the list after each test.
     */
    void cleanup()
    {
        clear();
    }


    /**
     *  \brief Checks that an entry added twice is only listed once.
     */
    void remembersEachEntryOnce()
    {
        const QString alice = QStringLiteral("rdp://alice@server:3389");
        const QString admin = QStringLiteral("rdp://admin@server:3389");
        SavedPasswords::add(alice);
        SavedPasswords::add(admin);
        SavedPasswords::add(alice);
        QCOMPARE(SavedPasswords::keys(), QStringList({alice, admin}));

        SavedPasswords::remove(alice);
        QCOMPARE(SavedPasswords::keys(), QStringList{admin});
    }


    /**
     *  \brief Checks an entry with a comma and a backslash.
     */
    void keepsSpecialCharacters()
    {
        const QString key = QStringLiteral("rdp://DOMAIN\\al,ice@server");
        SavedPasswords::add(key);
        QCOMPARE(SavedPasswords::keys(), QStringList{key});
    }


    /**
     *  \brief Checks that forgetting an empty list still gives a result, but not at once.
     */
    void finishesWithNothingToForget()
    {
        std::optional<SavedPasswords::Result> result;
        SavedPasswords::forgetAll(this, [&result](const SavedPasswords::Result &r) {
            result = r;
        });
        QVERIFY(!result);
        QTRY_VERIFY(result);
        QCOMPARE(result->forgotten, 0);
        QVERIFY(result->errors.isEmpty());
    }


private:
    /**
     *  \brief Empties the list.
     */
    static void clear()
    {
        const QStringList keys = SavedPasswords::keys();
        for (const QString &key : keys) {
            SavedPasswords::remove(key);
        }
    }
};


QTEST_GUILESS_MAIN(SavedPasswordsTest)

#include "savedpasswordstest.moc"

