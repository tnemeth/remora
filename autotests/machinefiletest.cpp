/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinefiletest.cpp
 *  \brief   Tests of the files that contain servers.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "model/machinefile.h"


#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using MachineFile::Error;

Q_DECLARE_METATYPE(MachineFile::Error)

/*! First lines of a valid file. */
static constexpr char Header[] = "[Remora]\nFormat=1\n";


/**
 *  \brief Tests MachineFile with files in a temporary folder.
 */
class MachineFileTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    /**
     *  \brief Creates the temporary folder.
     */
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
    }


    /**
     *  \brief Checks that all the fields, the settings and the order are the same after writing
     *         and reading.
     */
    void readsWhatItWrites()
    {
        QList<MachineFile::Entry> entries;
        // More than nine, to check the order
        for (int i = 1; i <= 12; ++i) {
            MachineFile::Entry entry;
            entry.machine.name = QStringLiteral("Été = [%1]").arg(i);
            entry.machine.protocol = QStringLiteral("vnc");
            entry.machine.address = QStringLiteral("2001:db8::1");
            entries.append(entry);
        }
        entries[1].machine.group = QStringLiteral("Office");
        entries[1].machine.port = 5901;
        entries[1].machine.account = QStringLiteral("DOMAIN\\alice");
        entries[1].settings = {
            {QStringLiteral("shareMedia"), QStringLiteral("/srv/a $HOME folder")},
            {QStringLiteral("viewOnly"), QStringLiteral("true")},
        };
        QVERIFY(MachineFile::write(path(), entries));
        compare(entries);

        // Nothing is left of the previous file
        entries.resize(1);
        QVERIFY(MachineFile::write(path(), entries));
        compare(entries);
    }


    /**
     *  \brief Checks the result when the file cannot be written.
     */
    void reportsWriteErrors()
    {
        QVERIFY(!MachineFile::write(m_dir->filePath(QStringLiteral("missing/file.remora")), {}));
    }


    /**
     *  \brief Lists contents of files, with the expected error and the name of the wrong
     *         server.
     */
    void refusesInvalidFiles_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<Error>("error");
        QTest::addColumn<QString>("name");

        const QByteArray header(Header);
        const QByteArray valid = header + "[Servers][1]\nName=A\nProtocol=rdp\nHost=server\n";
        const QString none;
        QTest::newRow("valid") << valid << Error::None << none;
        QTest::newRow("empty") << QByteArray() << Error::UnknownFormat << none;
        QTest::newRow("other text") << QByteArray("Hello\n") << Error::UnknownFormat << none;
        QTest::newRow("newer") << QByteArray("[Remora]\nFormat=2\n") << Error::NewerFormat << none;
        QTest::newRow("no server") << header << Error::Empty << none;
        QTest::newRow("no name") << header + "[Servers][7]\nProtocol=rdp\nHost=server\n" << Error::InvalidMachine << QStringLiteral("7");
        QTest::newRow("protocol") << valid + "[Servers][2]\nName=B\nProtocol=ssh\nHost=server\n" << Error::InvalidMachine << QStringLiteral("B");
        QTest::newRow("host") << valid + "[Servers][2]\nName=B\nProtocol=rdp\nHost=server:3389\n" << Error::InvalidMachine << QStringLiteral("B");
        QTest::newRow("port") << valid + "Port=70000\n" << Error::InvalidMachine << QStringLiteral("A");
        QTest::newRow("port, text") << valid + "Port=abc\n" << Error::InvalidMachine << QStringLiteral("A");
        QTest::newRow("same name") << valid + "[Servers][2]\nName=a\nProtocol=rdp\nHost=other\n" << Error::DuplicateName << QStringLiteral("a");
        QTest::newRow("variable") << valid + "Account[$e]=$HOME\n" << Error::UnknownFormat << none;
        QTest::newRow("too large") << valid + QByteArray(1024 * 1024, '#') << Error::UnknownFormat << none;
    }


    /**
     *  \brief Checks that nothing is loaded from an invalid file.
     */
    void refusesInvalidFiles()
    {
        QFETCH(const QByteArray, text);
        QFETCH(const Error, error);
        QFETCH(const QString, name);
        writeText(text);
        const MachineFile::Content content = MachineFile::read(path());
        QCOMPARE(content.error, error);
        QCOMPARE(content.invalidName, name);
        QCOMPARE(content.entries.isEmpty(), error != Error::None);
    }


    /**
     *  \brief Checks the error for a missing file and for a folder.
     */
    void refusesWhatIsNotAFile()
    {
        QCOMPARE(MachineFile::read(path()).error, Error::Unreadable);
        QCOMPARE(MachineFile::read(m_dir->path()).error, Error::Unreadable);
    }


    /**
     *  \brief Checks that unknown settings and passwords are ignored.
     */
    void onlyReadsKnownSettings()
    {
        writeText(QByteArray(Header)
                  + "[Servers][1]\nName=A\nProtocol=RDP\nHost=server\nPassword=secret\n"
                    "[Servers][1][Settings]\nsound=2\nunknown=1\npassword=secret\n");
        const MachineFile::Content content = MachineFile::read(path());
        QCOMPARE(content.entries.size(), 1);
        QCOMPARE(content.entries.first().machine.protocol, QStringLiteral("rdp"));
        QCOMPARE(content.entries.first().settings, MachineFile::Settings({{QStringLiteral("sound"), QStringLiteral("2")}}));
    }


    /**
     *  \brief Checks that relative paths start from the folder of the file.
     */
    void findsRelativePaths()
    {
        writeText(QByteArray(Header)
                  + "[Servers][1]\nName=A\nProtocol=rdp\nHost=server\n"
                    "[Servers][1][Settings]\ncertificateAuthority=ca.pem\nclientCertificate=/etc/client.pem\nclientKey=\nshareMedia=../shared\n"
                    "[Servers][2]\nName=B\nProtocol=rdp\nHost=server\n"
                    "[Servers][2][Settings]\nshareMedia=DynamicDrives\n");
        const MachineFile::Content content = MachineFile::read(path());
        QCOMPARE(content.entries.size(), 2);
        const MachineFile::Settings settings = content.entries.first().settings;
        QCOMPARE(settings.value(QStringLiteral("certificateAuthority")), m_dir->filePath(QStringLiteral("ca.pem")));
        QCOMPARE(settings.value(QStringLiteral("clientCertificate")), QStringLiteral("/etc/client.pem"));
        QCOMPARE(settings.value(QStringLiteral("clientKey")), QString());
        QCOMPARE(content.entries.first().sharedFolder(), QDir::cleanPath(m_dir->filePath(QStringLiteral("../shared"))));
        QCOMPARE(content.entries.last().sharedFolder(), QStringLiteral("DynamicDrives"));
    }


private:
    /**
     *  \brief Gives the file of the current test.
     *
     * @return  the path of the file
     */
    QString path() const
    {
        return m_dir->filePath(QStringLiteral("test.remora"));
    }


    /**
     *  \brief Writes the file of the current test.
     *
     * @param text  content of the file
     */
    void writeText(const QByteArray &text) const
    {
        QFile file(path());
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(text), text.size());
    }


    /**
     *  \brief Checks the content of the file of the current test.
     *
     * @param expected  machines and settings that it must have
     */
    void compare(const QList<MachineFile::Entry> &expected) const
    {
        const MachineFile::Content content = MachineFile::read(path());
        QCOMPARE(content.error, Error::None);
        QCOMPARE(content.entries.size(), expected.size());
        for (qsizetype i = 0; i < expected.size(); ++i) {
            QCOMPARE(content.entries.at(i).machine, expected.at(i).machine);
            QCOMPARE(content.entries.at(i).settings, expected.at(i).settings);
        }
    }


    std::unique_ptr<QTemporaryDir> m_dir; /*!< Folder of the files, new for each test. */
};


QTEST_GUILESS_MAIN(MachineFileTest)

#include "machinefiletest.moc"

