/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinestoretest.cpp
 *  \brief   Tests of the machines and of the file that keeps them.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "model/machinestore.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>


/**
 *  \brief Tests Machine, and MachineStore with a file in a temporary folder.
 */
class MachineStoreTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    /**
     *  \brief Starts each test with an empty list.
     */
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        reopen();
    }


    /**
     *  \brief Lists addresses and ports, with the expected URL and problems.
     */
    void findsProblems_data()
    {
        QTest::addColumn<QString>("address");
        QTest::addColumn<int>("port");
        QTest::addColumn<QString>("url"); // Empty if the address is not valid
        QTest::addColumn<Machine::Problems>("problems");

        using Problems = Machine::Problems;
        QTest::newRow("name") << QStringLiteral("server") << 0 << QStringLiteral("rdp://alice@server") << Problems();
        QTest::newRow("spaces") << QStringLiteral(" server ") << 0 << QStringLiteral("rdp://alice@server") << Problems();
        QTest::newRow("port") << QStringLiteral("192.0.2.1") << 13389 << QStringLiteral("rdp://alice@192.0.2.1:13389") << Problems();
        QTest::newRow("IPv6") << QStringLiteral("2001:db8::1") << 3389 << QStringLiteral("rdp://alice@[2001:db8::1]:3389") << Problems();
        QTest::newRow("IPv6, brackets") << QStringLiteral("[2001:db8::1]") << 0 << QStringLiteral("rdp://alice@[2001:db8::1]") << Problems();
        QTest::newRow("empty") << QString() << 0 << QString() << Problems(Machine::AddressInvalid);
        QTest::newRow("with port") << QStringLiteral("server:3389") << 0 << QString() << Problems(Machine::AddressInvalid);
        QTest::newRow("with account") << QStringLiteral("bob@server") << 0 << QString() << Problems(Machine::AddressInvalid);
        QTest::newRow("with protocol") << QStringLiteral("rdp://server") << 0 << QString() << Problems(Machine::AddressInvalid);
        QTest::newRow("with path") << QStringLiteral("server/path") << 0 << QString() << Problems(Machine::AddressInvalid);
        QTest::newRow("space inside") << QStringLiteral("my server") << 0 << QString() << Problems(Machine::AddressInvalid);
        QTest::newRow("port too high") << QStringLiteral("server") << 65536 << QStringLiteral("rdp://alice@server") << Problems(Machine::PortInvalid);
        QTest::newRow("negative port") << QStringLiteral("server") << -1 << QStringLiteral("rdp://alice@server") << Problems(Machine::PortInvalid);
    }


    /**
     *  \brief Checks the problems and the URL of a machine.
     */
    void findsProblems()
    {
        QFETCH(const QString, address);
        QFETCH(const int, port);
        QFETCH(const QString, url);
        QFETCH(const Machine::Problems, problems);

        Machine machine = example(QStringLiteral("Server"));
        machine.address = address;
        machine.port = port;
        machine.account = QStringLiteral("alice");
        QCOMPARE(machine.problems(), problems);
        QCOMPARE(machine.url(), QUrl(url));
    }


    /**
     *  \brief Checks the problems of an empty machine, and that each protocol has a default
     *         port.
     */
    void findsMissingFields()
    {
        QCOMPARE(Machine().problems(), Machine::NameMissing | Machine::ProtocolUnknown | Machine::AddressInvalid);
        QVERIFY(!Machine().url().isValid());
        for (const QString &protocol : Machine::protocols()) {
            QVERIFY(Machine::defaultPort(protocol) > 0);
        }
    }


    /**
     *  \brief Checks that the account of a URL keeps its domain.
     */
    void keepsWindowsDomain()
    {
        Machine machine = example(QStringLiteral("Server"));
        machine.account = QStringLiteral("DOMAIN\\alice");
        QCOMPARE(machine.url().userName(), machine.account);
    }


    /**
     *  \brief Checks that the different addresses of a server give the same result.
     */
    void findsTheServerOfAnAddress()
    {
        const auto server = [](const char *address) {
            return Machine::serverOf(QUrl(QLatin1String(address))).toString();
        };
        QCOMPARE(server("rdp://alice@server"), QStringLiteral("rdp://server:3389"));
        QCOMPARE(server("rdp://SERVER:3390?domain=OFFICE"), QStringLiteral("rdp://server:3390"));
        QCOMPARE(server("vnc://[::1]"), QStringLiteral("vnc://[::1]:5900"));
        QCOMPARE(server("vnc://server:1"), QStringLiteral("vnc://server:5901")); // A display number
        QVERIFY(server("ftp://server").isEmpty());
        QVERIFY(server("server").isEmpty());
        QVERIFY(server("").isEmpty());
    }


    /**
     *  \brief Checks a list without machines.
     */
    void startsEmpty()
    {
        QVERIFY(m_store->machines().isEmpty());
        QVERIFY(m_store->groups().isEmpty());
        QVERIFY(!m_store->machine(QStringLiteral("unknown")));
    }


    /**
     *  \brief Checks that a machine and its settings are the same after a restart.
     */
    void savesMachines()
    {
        Machine machine{
            .id = {},
            .name = QStringLiteral("Comptabilité [1], =été"),
            .group = QStringLiteral("Bureau, 2e étage"),
            .protocol = QStringLiteral("vnc"),
            .address = QStringLiteral("192.0.2.10"),
            .port = 5901,
            .account = QStringLiteral("DOMAIN\\alice"),
        };
        machine.id = m_store->add(machine);
        QVERIFY(!machine.id.isEmpty());
        m_store->settings(machine.id).writeEntry("resolution", 3);

        reopen();
        QCOMPARE(m_store->machines(), QList{machine});
        QCOMPARE(m_store->groups(), QStringList{machine.group});
        QCOMPARE(m_store->settings(machine.id).readEntry("resolution", 0), 3);
    }


    /**
     *  \brief Checks that a change of the machine keeps its settings.
     */
    void updateKeepsSettings()
    {
        const QString id = m_store->add(example(QStringLiteral("Server")));
        m_store->settings(id).writeEntry("resolution", 3);

        Machine machine = *m_store->machine(id);
        machine.name = QStringLiteral(" New name ");
        machine.address = QStringLiteral("192.0.2.20");
        QSignalSpy changed(m_store.get(), &MachineStore::changed);
        QVERIFY(m_store->update(machine));
        QCOMPARE(changed.count(), 1);

        reopen();
        machine.name = QStringLiteral("New name");
        QCOMPARE(m_store->machines(), QList{machine});
        QCOMPARE(m_store->settings(id).readEntry("resolution", 0), 3);

        machine.id = QStringLiteral("unknown");
        QVERIFY(!m_store->update(machine));
    }


    /**
     *  \brief Checks that a copy follows its original, and has its own settings.
     */
    void duplicates()
    {
        const QString first = m_store->add(example(QStringLiteral("First"), QStringLiteral("Office")));
        m_store->add(example(QStringLiteral("Second"), QStringLiteral("Office")));
        m_store->settings(first).writeEntry("resolution", 3);

        const QString copy = m_store->duplicate(first, QStringLiteral("Copy"));
        QVERIFY(!copy.isEmpty());
        QVERIFY(copy != first);
        QCOMPARE(names(QStringLiteral("Office")), QStringList({QStringLiteral("First"), QStringLiteral("Copy"), QStringLiteral("Second")}));

        // The copy has its own settings
        QCOMPARE(m_store->settings(copy).readEntry("resolution", 0), 3);
        m_store->settings(copy).writeEntry("resolution", 5);
        QCOMPARE(m_store->settings(first).readEntry("resolution", 0), 3);

        QVERIFY(m_store->duplicate(QStringLiteral("unknown"), QStringLiteral("Copy")).isEmpty());
    }


    /**
     *  \brief Checks the search by name, ignoring case.
     */
    void findsByName()
    {
        const QString id = m_store->add(example(QStringLiteral("Office")));
        m_store->add(example(QStringLiteral("Office 2")));
        QCOMPARE(m_store->machinesNamed(QStringLiteral("office")).size(), 1);
        QCOMPARE(m_store->machinesNamed(QStringLiteral("office")).first().id, id);
        QVERIFY(m_store->machinesNamed(QString()).isEmpty());

        m_store->add(example(QStringLiteral("OFFICE")));
        QCOMPARE(m_store->machinesNamed(QStringLiteral("office")).size(), 2);
    }


    /**
     *  \brief Checks that nothing is left in the file about a deleted machine.
     */
    void removes()
    {
        const QString id = m_store->add(example(QStringLiteral("Secret name"), QStringLiteral("Office")));
        m_store->settings(id).writeEntry("gatewayServer", QStringLiteral("secret.example"));
        QVERIFY(m_store->remove(id));
        QVERIFY(!m_store->remove(id));
        QVERIFY(m_store->groups().isEmpty());

        reopen();
        QVERIFY(m_store->machines().isEmpty());
        QFile file(configFile());
        QVERIFY(file.open(QFile::ReadOnly));
        QVERIFY(!file.readAll().toLower().contains("secret"));
    }


    /**
     *  \brief Lists moves, with the expected machines of each group.
     */
    void moves_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("group");
        QTest::addColumn<int>("position");
        QTest::addColumn<QString>("office");
        QTest::addColumn<QString>("home");

        // From: Office A B C, Home D
        const QString office = QStringLiteral("Office");
        const QString home = QStringLiteral("Home");
        QTest::newRow("first") << QStringLiteral("C") << office << 0 << QStringLiteral("CAB") << QStringLiteral("D");
        QTest::newRow("middle") << QStringLiteral("A") << office << 1 << QStringLiteral("BAC") << QStringLiteral("D");
        QTest::newRow("last") << QStringLiteral("A") << office << 2 << QStringLiteral("BCA") << QStringLiteral("D");
        QTest::newRow("too far") << QStringLiteral("A") << office << 9 << QStringLiteral("BCA") << QStringLiteral("D");
        QTest::newRow("other group, first") << QStringLiteral("A") << home << 0 << QStringLiteral("BC") << QStringLiteral("AD");
        QTest::newRow("other group, last") << QStringLiteral("A") << home << 1 << QStringLiteral("BC") << QStringLiteral("DA");
        QTest::newRow("no group") << QStringLiteral("A") << QString() << 0 << QStringLiteral("BC") << QStringLiteral("D");
    }


    /**
     *  \brief Checks the order of the machines and groups after a move.
     */
    void moves()
    {
        QFETCH(const QString, name);
        QFETCH(const QString, group);
        QFETCH(const int, position);
        QFETCH(const QString, office);
        QFETCH(const QString, home);

        QHash<QString, QString> ids;
        for (const QString &added : {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")}) {
            ids[added] = m_store->add(example(added, QStringLiteral("Office")));
        }
        ids[QStringLiteral("D")] = m_store->add(example(QStringLiteral("D"), QStringLiteral("Home")));

        QVERIFY(m_store->move(ids.value(name), group, position));
        reopen();
        QCOMPARE(names(QStringLiteral("Office")).join(QString()), office);
        QCOMPARE(names(QStringLiteral("Home")).join(QString()), home);
        // Moving a machine does not change the order of the groups
        QCOMPARE(m_store->groups(), QStringList({QStringLiteral("Office"), QStringLiteral("Home")}));
    }


    /**
     *  \brief Checks the new name of a group, which can be the one of another group.
     */
    void renamesGroups()
    {
        m_store->add(example(QStringLiteral("A"), QStringLiteral("Office")));
        m_store->add(example(QStringLiteral("B"), QStringLiteral("Home")));

        m_store->renameGroup(QStringLiteral("Office"), QStringLiteral(" Work "));
        m_store->renameGroup(QStringLiteral("Work"), QString()); // Ignored
        reopen();
        QCOMPARE(m_store->groups(), QStringList({QStringLiteral("Work"), QStringLiteral("Home")}));

        m_store->renameGroup(QStringLiteral("Home"), QStringLiteral("Work"));
        reopen();
        QCOMPARE(m_store->groups(), QStringList{QStringLiteral("Work")});
        QCOMPARE(names(QStringLiteral("Work")), QStringList({QStringLiteral("A"), QStringLiteral("B")}));
    }


    /**
     *  \brief Checks that a replaced machine keeps its place, but not its settings.
     */
    void replacesAMachineAndItsSettings()
    {
        const QString id = m_store->add(example(QStringLiteral("A")), {{QStringLiteral("sound"), QStringLiteral("2")}});
        m_store->add(example(QStringLiteral("B")));
        QCOMPARE(m_store->settings(id).readEntry("sound", 0), 2);

        Machine machine = example(QStringLiteral("A"));
        machine.id = id;
        machine.port = 3390;
        QVERIFY(m_store->replace(machine, {{QStringLiteral("viewOnly"), QStringLiteral("true")}}));
        machine.id = QStringLiteral("unknown");
        QVERIFY(!m_store->replace(machine, {}));

        reopen();
        QCOMPARE(names(QString()), QStringList({QStringLiteral("A"), QStringLiteral("B")}));
        QCOMPARE(m_store->machine(id)->port, 3390);
        QCOMPARE(m_store->settings(id).keyList(), QStringList{QStringLiteral("viewOnly")});
    }


    /**
     *  \brief Checks that a machine is still shown when the saved order does not have it.
     */
    void keepsMachinesMissingFromTheOrder()
    {
        const QString first = m_store->add(example(QStringLiteral("A")));
        m_store->add(example(QStringLiteral("B")));
        // As if two Remora processes had saved their own list
        openConfig()->group(QStringLiteral("Machines")).writeEntry("Order", QStringList({first, QStringLiteral("removed")}));

        reopen();
        QCOMPARE(names(QString()), QStringList({QStringLiteral("A"), QStringLiteral("B")}));
    }


private:
    /**
     *  \brief Creates a machine.
     *
     * @param name   name of the machine
     * @param group  group of the machine, empty for none
     * @return       the machine, without id
     */
    static Machine example(const QString &name, const QString &group = QString())
    {
        Machine machine;
        machine.name = name;
        machine.group = group;
        machine.protocol = QStringLiteral("rdp");
        machine.address = QStringLiteral("192.0.2.1");
        return machine;
    }


    /**
     *  \brief Lists the machines of a group.
     *
     * @param group  name of the group, empty for the machines without group
     * @return       the names, in order
     */
    QStringList names(const QString &group) const
    {
        QStringList names;
        for (const Machine &machine : m_store->machinesInGroup(group)) {
            names.append(machine.name);
        }
        return names;
    }


    /**
     *  \brief Gives the file of the machines.
     *
     * @return  the path of the file
     */
    QString configFile() const
    {
        return m_dir->filePath(QStringLiteral("machines"));
    }


    /**
     *  \brief Opens the file of the machines.
     *
     * @return  the file
     */
    KSharedConfig::Ptr openConfig() const
    {
        return KSharedConfig::openConfig(configFile(), KConfig::SimpleConfig);
    }


    /**
     *  \brief Reads the file again, as after a restart.
     */
    void reopen()
    {
        m_store.reset(); // Also releases the shared configuration
        m_store = std::make_unique<MachineStore>(openConfig());
    }


    std::unique_ptr<QTemporaryDir> m_dir;  /*!< Folder of the file, new for each test. */
    std::unique_ptr<MachineStore> m_store; /*!< Machines to test.                      */
};


QTEST_GUILESS_MAIN(MachineStoreTest)

#include "machinestoretest.moc"

