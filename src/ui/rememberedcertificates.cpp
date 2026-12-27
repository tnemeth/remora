/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    rememberedcertificates.cpp
 *  \brief   Access to the files with the accepted certificates.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "rememberedcertificates.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>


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


QUrl RememberedCertificates::server(const QString &file)
{
    // Named "host_port.pem", with the host encoded as in a URL
    const QString name = QFileInfo(file).completeBaseName();
    const qsizetype separator = name.lastIndexOf(QLatin1Char('_'));
    bool isPort = false;
    const int port = name.mid(separator + 1).toUShort(&isPort);
    if (separator <= 0 || !isPort) {
        return {};
    }
    QUrl url;
    url.setScheme(file.contains(QLatin1String("/vnc/server/")) ? QStringLiteral("vnc") : QStringLiteral("rdp"));
    url.setHost(QUrl::fromPercentEncoding(name.left(separator).toUtf8()));
    url.setPort(port);
    return url.host().isEmpty() ? QUrl() : url;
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

