/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_MACHINE_H
#define REMORA_MACHINE_H

#include <QFlags>
#include <QString>
#include <QStringList>
#include <QUrl>

/** A remote machine. The settings of its sessions are apart, see MachineStore::settings(). */
struct Machine {
    enum Problem {
        NoProblem = 0,
        NameMissing = 1,
        ProtocolUnknown = 2,
        AddressInvalid = 4, ///< Missing, or more than a host name or an IP address
        PortInvalid = 8,
    };
    Q_DECLARE_FLAGS(Problems, Problem)

    /** The protocols that Remora supports, as URL schemes. */
    static QStringList protocols();
    /** The port used when none is set. Zero if @p protocol is unknown. */
    static int defaultPort(const QString &protocol);
    /** Only the protocol, host and port of an address, to compare servers. Invalid if one is missing or unknown. */
    static QUrl serverOf(const QUrl &url);

    /** What prevents from saving or using this machine. */
    Problems problems() const;

    /** The address for the engine, with the account. Invalid if the address is. */
    QUrl url() const;

    bool operator==(const Machine &other) const = default;

    QString id; ///< Set by MachineStore, never changes
    QString name;
    QString group; ///< Empty if the machine is in no group
    QString protocol;
    QString address; ///< Host name or IP address, without port
    int port = 0; ///< Zero for the default port
    QString account; ///< Empty to ask for it when connecting
};


Q_DECLARE_OPERATORS_FOR_FLAGS(Machine::Problems)

#endif // REMORA_MACHINE_H

