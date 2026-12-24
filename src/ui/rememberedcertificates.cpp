/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "rememberedcertificates.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>

QStringList RememberedCertificates::files()
{
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QStringList result;
    // The RDP plugin gives "freerdp" to FreeRDP, which adds "server"
    for (const char *path : {"/freerdp/server", "/vnc/server"}) {
        const QDir folder(data + QLatin1String(path));
        const QStringList names = folder.entryList({QStringLiteral("*.pem")}, QDir::Files, QDir::Name);
        for (const QString &name : names) {
            result.append(folder.filePath(name));
        }
    }
    return result;
}

QString RememberedCertificates::serverName(const QString &file)
{
    // Named "host_port.pem", with the host encoded as in a URL
    const QString name = QFileInfo(file).completeBaseName();
    const qsizetype separator = name.lastIndexOf(QLatin1Char('_'));
    if (separator <= 0) {
        return name;
    }
    const QString host = QUrl::fromPercentEncoding(name.left(separator).toUtf8());
    const QString port = name.mid(separator + 1);
    const bool ipv6 = host.contains(QLatin1Char(':'));
    return (ipv6 ? QStringLiteral("[%1]:%2") : QStringLiteral("%1:%2")).arg(host, port);
}

QStringList RememberedCertificates::forget(const QStringList &files)
{
    QStringList failed;
    for (const QString &file : files) {
        // One that is already gone is forgotten too
        if (!QFile::remove(file) && QFileInfo::exists(file)) {
            failed.append(file);
        }
    }
    return failed;
}
