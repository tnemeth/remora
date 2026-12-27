/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "savedpasswords.h"

#include <QStandardPaths>
#include <QTest>

#include <optional>


/** Checks the list of entries. Never uses the keychain. */
class SavedPasswordsTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        clear();
    }


    void cleanup()
    {
        clear();
    }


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


    void keepsSpecialCharacters()
    {
        const QString key = QStringLiteral("rdp://DOMAIN\\al,ice@server");
        SavedPasswords::add(key);
        QCOMPARE(SavedPasswords::keys(), QStringList{key});
    }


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

