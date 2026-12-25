/*
    SPDX-FileCopyrightText: 2026 Tony Murray <murraytony@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef RDPREMOVABLEDRIVES_H
#define RDPREMOVABLEDRIVES_H

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>

#include <Solid/Device>

#include <freerdp/client/rdpdr.h>

/**
 * Shares a folder or the removable drives of this computer with an RDP session. The folder can
 * change during the session, and drives that are mounted during the session are included.
 *
 * FreeRDP checks for new drives every second on a thread of its own, and on its own takes every
 * mount below /media, /mnt and the like, network shares included. This replaces that check:
 * Solid tells which mounts are on removable drives, and FreeRDP's thread announces the ones that
 * came and went.
 */
class RdpRemovableDrives : public QObject
{
    Q_OBJECT

public:
    /** Starts following the removable drives. Must run on the GUI thread, like all of Solid. */
    explicit RdpRemovableDrives(QObject *parent = nullptr);

    /** Shares @p folder instead of the previous one, see SharedFolderField. Must run on the GUI thread. */
    void setFolder(const QString &folder);

    /** Makes the drive redirection channel of a new connection ask this object for drives. */
    void attach(RdpdrClientContext *context);

private:
    void update();
    static UINT hotplug(RdpdrClientContext *context, RdpdrHotplugEventType type);
    UINT announceChanges(RdpdrClientContext *context, bool firstCheck);

    QString m_folder;

    // Solid only reports the mounting of a device while a handle to it exists.
    QList<Solid::Device> m_devices;

    // The paths to share: the folder, or where the removable drives are mounted.
    QMutex m_mountedMutex;
    QStringList m_mounted;

    // Paths shared with the session, and their device ids. FreeRDP checks for drives once when
    // connecting and then on its own thread, so the checks are kept apart.
    QMutex m_sharedMutex;
    QHash<QString, uint32_t> m_shared;
};

#endif
