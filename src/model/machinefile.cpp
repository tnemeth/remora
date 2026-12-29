/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinefile.cpp
 *  \brief   Reading and writing of the files that hold servers.
 *
 *           The files use the format of KConfig. They can come from someone else, so the
 *           reading refuses large files, options in the keys and invalid machines, and ignores
 *           the settings that Remora does not know.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "machinefile.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTemporaryDir>

#include <algorithm>
#include <utility>

/*! Version of the format that this program writes, and highest one that it reads. */
static constexpr int CurrentFormat = 1;
/*! Size of the largest file accepted, in bytes. */
static constexpr qint64 MaximumSize = 1024LL * 1024;
/*! Group with the version of the format. */
static constexpr char HeaderGroup[] = "Remora";
/*! Group that holds one group for each machine. */
static constexpr char ServersGroup[] = "Servers";
/*! Group with the settings, in the group of a machine. */
static constexpr char SettingsGroup[] = "Settings";
/*! Setting with the local folder shared with the machine. */
static constexpr char SharedFolderKey[] = "shareMedia";
/*! The value of the engine for the removable drives, in place of a folder. */
static constexpr char RemovableDrives[] = "DynamicDrives";


/**
 *  \brief Lists the settings that the pages of a machine can change.
 *
 * @return  the keys of the settings, in the engine
 */
static const QStringList &knownKeys()
{
    static const QStringList keys{
        // Display
        QStringLiteral("resolution"),
        QStringLiteral("width"),
        QStringLiteral("height"),
        QStringLiteral("scaleToSize"),
        QStringLiteral("windowedScale"),
        QStringLiteral("windowedFit"),
        QStringLiteral("zoomFactor"),
        QStringLiteral("resizeDesktop"),
        QStringLiteral("windowFitsDesktop"),
        QStringLiteral("colorDepth"),
        QStringLiteral("acceleration"),
        QStringLiteral("desktopScaleFactor"),
        QStringLiteral("desktopScaleFactorCustom"),
        QStringLiteral("quality"),
        // Keyboard and mouse
        QStringLiteral("keyboardLayout"),
        QStringLiteral("scroll_multiplier"),
        QStringLiteral("viewOnly"),
        // Shares
        QStringLiteral("clipboardSharing"),
        QStringLiteral("selectionSharing"),
        QStringLiteral("dont_copy_passwords"),
        QLatin1String(SharedFolderKey),
        QStringLiteral("sound"),
        QStringLiteral("microphone"),
        QStringLiteral("sharePrinters"),
        QStringLiteral("filesAccount"),
        QStringLiteral("filesPort"),
        // Security
        QStringLiteral("requireEncryption"),
        QStringLiteral("serverVerification"),
        QStringLiteral("certificateAuthority"),
        QStringLiteral("clientCertificate"),
        QStringLiteral("clientKey"),
        // Connection
        QStringLiteral("autoReconnect"),
        QStringLiteral("recordHistory"),
        QStringLiteral("consoleMode"),
        QStringLiteral("PreventSessionLock"),
        QStringLiteral("useGateway"),
        QStringLiteral("gatewayServer"),
        QStringLiteral("gatewayUsername"),
        QStringLiteral("gatewayDomain"),
        QStringLiteral("gatewayTransportType"),
        QStringLiteral("useProxy"),
        QStringLiteral("proxyHost"),
        QStringLiteral("proxyUsername"),
        QStringLiteral("proxyProtocol"),
        QStringLiteral("compressLevel"),
        QStringLiteral("enableJpeg"),
        QStringLiteral("jpegQuality"),
        QStringLiteral("use_ssh_tunnel"),
        QStringLiteral("ssh_tunnel_user_name"),
        QStringLiteral("ssh_tunnel_port"),
        QStringLiteral("use_ssh_tunnel_loopback"),
    };
    return keys;
}


/**
 *  \brief Tells whether a setting is turned off.
 *
 *      Reads the value as KConfig does.
 *
 * @param value  text of the setting
 * @return       whether KConfig reads it as false
 */
static bool isFalse(const QString &value)
{
    static const QStringList words{QStringLiteral("false"), QStringLiteral("no"), QStringLiteral("off"), QStringLiteral("0")};
    return words.contains(value.trimmed(), Qt::CaseInsensitive);
}


/**
 *  \brief Tells whether a setting holds the path of a file or folder.
 *
 * @param key    key of the setting
 * @param value  text of the setting
 * @return       whether the value is a path, false if it is empty or stands for the removable
 *               drives
 */
static bool isPath(const QString &key, const QString &value)
{
    if (value.isEmpty()) {
        return false;
    }
    if (key == QLatin1String(SharedFolderKey)) {
        return value != QLatin1String(RemovableDrives);
    }
    return key == QLatin1String("certificateAuthority") || key == QLatin1String("clientCertificate") || key == QLatin1String("clientKey");
}


/**
 *  \brief Tells whether a key has an option, as in "Host[$e]".
 *
 *      KConfig would then replace variables with values from the user's environment, which must
 *      not go to the server of someone else.
 *
 * @param text  content of the file
 * @return      whether at least one key has an option
 */
static bool hasKeyOptions(const QByteArray &text)
{
    const QList<QByteArray> lines = text.split('\n');
    return std::any_of(lines.begin(), lines.end(), [](const QByteArray &line) {
        const QByteArray trimmed = line.trimmed();
        return !trimmed.startsWith('#') && trimmed.left(trimmed.indexOf('=')).contains("[$");
    });
}


/**
 *  \brief Makes the result of a reading that failed.
 *
 * @param error  what is wrong
 * @param name   machine that has the error, if any
 * @return       a result without machines
 */
static MachineFile::Content failure(MachineFile::Error error, const QString &name = QString())
{
    return {.entries = {}, .error = error, .invalidName = name};
}


QString MachineFile::Entry::sharedFolder() const
{
    return settings.value(QLatin1String(SharedFolderKey));
}


/**
 *  \brief Tells whether a machine turns on an option of RDP that is off by default.
 *
 * @param entry  machine and its settings
 * @param key    key of the option
 * @return       whether the option is on, always false with VNC
 */
static bool turnsOn(const MachineFile::Entry &entry, const QString &key)
{
    const QString value = entry.settings.value(key);
    return entry.machine.protocol == QLatin1String("rdp") && !value.isEmpty() && !isFalse(value);
}


bool MachineFile::Entry::sharesMicrophone() const
{
    return turnsOn(*this, QStringLiteral("microphone"));
}


bool MachineFile::Entry::sharesPrinters() const
{
    return turnsOn(*this, QStringLiteral("sharePrinters"));
}


bool MachineFile::Entry::lowersEncryption() const
{
    // VNC does not require it by default
    return machine.protocol == QLatin1String("rdp") && isFalse(settings.value(QStringLiteral("requireEncryption")));
}


MachineFile::Settings MachineFile::knownSettings(const KConfigGroup &group)
{
    Settings settings;
    for (const QString &key : knownKeys()) {
        if (group.hasKey(key)) {
            settings.insert(key, group.readEntry(key, QString()));
        }
    }
    return settings;
}


MachineFile::Content MachineFile::read(const QString &path)
{
    const QFileInfo info(path);
    QFile file(info.absoluteFilePath());
    if (!info.isFile() || !file.open(QIODevice::ReadOnly)) {
        return failure(Error::Unreadable);
    }
    const QByteArray text = file.read(MaximumSize + 1);
    if (file.error() != QFileDevice::NoError) {
        return failure(Error::Unreadable);
    }
    if (text.size() > MaximumSize || hasKeyOptions(text)) {
        return failure(Error::UnknownFormat);
    }

    const KConfig config(info.absoluteFilePath(), KConfig::SimpleConfig);
    const int format = config.group(QLatin1String(HeaderGroup)).readEntry("Format", 0);
    if (format < 1) {
        return failure(Error::UnknownFormat);
    }
    if (format > CurrentFormat) {
        return failure(Error::NewerFormat);
    }

    const KConfigGroup servers = config.group(QLatin1String(ServersGroup));
    QStringList sections = servers.groupList();
    // By number: 10 comes after 9
    std::sort(sections.begin(), sections.end(), [](const QString &a, const QString &b) {
        return std::pair(a.toInt(), a) < std::pair(b.toInt(), b);
    });
    if (sections.isEmpty()) {
        return failure(Error::Empty);
    }

    Content content;
    QStringList names;
    for (const QString &section : std::as_const(sections)) {
        const KConfigGroup group = servers.group(section);
        Entry entry;
        entry.machine.name = group.readEntry("Name", QString()).trimmed();
        entry.machine.group = group.readEntry("Group", QString()).trimmed();
        entry.machine.protocol = group.readEntry("Protocol", QString()).trimmed().toLower();
        entry.machine.address = group.readEntry("Host", QString()).trimmed();
        entry.machine.account = group.readEntry("Account", QString()).trimmed();
        bool isNumber = true;
        if (const QString port = group.readEntry("Port", QString()).trimmed(); !port.isEmpty()) {
            entry.machine.port = port.toInt(&isNumber);
        }
        const QString &name = entry.machine.name;
        if (!isNumber || entry.machine.problems()) {
            return failure(Error::InvalidMachine, name.isEmpty() ? section : name);
        }
        if (names.contains(name, Qt::CaseInsensitive)) {
            return failure(Error::DuplicateName, name);
        }
        names.append(name);

        entry.settings = knownSettings(group.group(QLatin1String(SettingsGroup)));
        for (auto it = entry.settings.begin(); it != entry.settings.end(); ++it) {
            if (isPath(it.key(), it.value())) {
                it.value() = QDir::cleanPath(info.absoluteDir().absoluteFilePath(it.value()));
            }
        }
        content.entries.append(entry);
    }
    return content;
}


bool MachineFile::write(const QString &path, const QList<Entry> &entries)
{
    // KConfig would keep the machines of a file that exists: only give it a new one
    const QTemporaryDir directory;
    if (!directory.isValid()) {
        return false;
    }
    const QString temporaryPath = directory.filePath(QStringLiteral("servers"));
    {
        KConfig config(temporaryPath, KConfig::SimpleConfig);
        config.group(QLatin1String(HeaderGroup)).writeEntry("Format", CurrentFormat);
        KConfigGroup servers = config.group(QLatin1String(ServersGroup));
        int number = 0;
        for (const Entry &entry : entries) {
            KConfigGroup group = servers.group(QString::number(++number));
            group.writeEntry("Name", entry.machine.name);
            group.writeEntry("Protocol", entry.machine.protocol);
            group.writeEntry("Host", entry.machine.address);
            // Without what is not set, to be easier to read
            if (!entry.machine.group.isEmpty()) {
                group.writeEntry("Group", entry.machine.group);
            }
            if (entry.machine.port != 0) {
                group.writeEntry("Port", entry.machine.port);
            }
            if (!entry.machine.account.isEmpty()) {
                group.writeEntry("Account", entry.machine.account);
            }
            KConfigGroup settings = group.group(QLatin1String(SettingsGroup));
            for (auto it = entry.settings.cbegin(); it != entry.settings.cend(); ++it) {
                settings.writeEntry(it.key(), it.value());
            }
        }
        if (!config.sync()) {
            return false;
        }
    }

    QFile temporary(temporaryPath);
    if (!temporary.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray text = temporary.readAll();
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text) == text.size() && file.commit();
}

