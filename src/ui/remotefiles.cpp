/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    remotefiles.cpp
 *  \brief   Address of the files of a server, and start of the file manager.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-25
 */

#include "remotefiles.h"

#include <KApplicationTrader>
#include <KConfigGroup>
#include <KIO/ApplicationLauncherJob>
#include <KLocalizedString>
#include <KMessageDialog>
#include <KProtocolInfo>
#include <KStandardGuiItem>


/**
 *  \brief Tells whether the machine is reached through an SSH tunnel.
 *
 * @param settings  settings of the machine
 * @return          whether the tunnel is on
 */
static bool usesTunnel(const KConfigGroup &settings)
{
    return settings.readEntry("use_ssh_tunnel", false);
}


/**
 *  \brief Shows an error without blocking the program.
 *
 * @param text    message for the user
 * @param window  window that the message belongs to
 */
static void showError(const QString &text, QWidget *window)
{
    auto *error = new KMessageDialog(KMessageDialog::Error, text, window);
    error->setAttribute(Qt::WA_DeleteOnClose);
    error->setButtons(KStandardGuiItem::ok()); // There is none by default
    error->open();
}


bool RemoteFiles::needsAccount(const KConfigGroup &settings)
{
    return !usesTunnel(settings) && settings.readEntry("filesAccount", QString()).isEmpty();
}


void RemoteFiles::saveAccount(KConfigGroup &settings, const QString &account, int port)
{
    settings.writeEntry("filesAccount", account);
    if (port == DefaultPort) {
        settings.deleteEntry("filesPort"); // As the settings of the server do
    } else {
        settings.writeEntry("filesPort", port);
    }
    settings.sync();
}


QUrl RemoteFiles::address(const QUrl &desktop, const KConfigGroup &settings)
{
    const bool tunnel = usesTunnel(settings);
    QUrl url;
    url.setScheme(QStringLiteral("sftp"));
    url.setHost(desktop.host());
    // The tunnel can have no account. SSH then chooses it, in the same way for both.
    url.setUserName(settings.readEntry(tunnel ? "ssh_tunnel_user_name" : "filesAccount", QString()));
    url.setPort(settings.readEntry(tunnel ? "ssh_tunnel_port" : "filesPort", DefaultPort));
    return url;
}


void RemoteFiles::open(const QUrl &address, QWidget *window)
{
    if (!KProtocolInfo::isKnownProtocol(address.scheme())) {
        showError(xi18nc("@info", "This computer cannot open the files of a server. Install the package <resource>kio-extras</resource>."), window);
        return;
    }
    // Not the application that suits the address: finding it would connect to the server first
    const KService::Ptr fileManager = KApplicationTrader::preferredService(QStringLiteral("inode/directory"));
    if (!fileManager) {
        showError(i18nc("@info", "There is no file manager on this computer."), window);
        return;
    }
    auto *job = new KIO::ApplicationLauncherJob(fileManager);
    job->setUrls({address});
    QObject::connect(job, &KJob::result, window, [job, window] {
        if (job->error() && job->error() != KJob::KilledJobError) {
            showError(job->errorString(), window);
        }
    });
    job->start();
}

