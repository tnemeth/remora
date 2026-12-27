/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machine.h
 *  \brief   Description of a remote machine.
 *
 *           Machines are what the user sees as servers in the list. MachineStore keeps them,
 *           and the engine only receives their address.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_MACHINE_H
#define REMORA_MACHINE_H

#include <QFlags>
#include <QString>
#include <QStringList>
#include <QUrl>

/**
 *  \brief A remote machine.
 *
 *      The settings of its sessions are apart, see MachineStore::settings().
 */
struct Machine {
    /*! What can be wrong in a machine, as flags. */
    enum Problem {
        NoProblem = 0,       /*!< The machine can be used.                            */
        NameMissing = 1,     /*!< The name is empty.                                  */
        ProtocolUnknown = 2, /*!< Not one of protocols().                             */
        AddressInvalid = 4,  /*!< Missing, or more than a host name or an IP address. */
        PortInvalid = 8,     /*!< Not between 0 and 65535.                            */
    };
    Q_DECLARE_FLAGS(Problems, Problem)

    /**
     *  \brief Lists the protocols that Remora supports.
     *
     * @return  the protocols, as URL schemes
     */
    static QStringList protocols();

    /**
     *  \brief Gives the port used when none is set.
     *
     * @param protocol  URL scheme of the protocol
     * @return          the port, or zero if the protocol is unknown
     */
    static int defaultPort(const QString &protocol);

    /**
     *  \brief Reduces an address to its protocol, host and port, to compare servers.
     *
     *      For VNC, a port below 100 is a display number, as in the engine.
     *
     * @param url  complete address
     * @return     the reduced address, invalid if the protocol or the host is missing or
     *             unknown
     */
    static QUrl serverOf(const QUrl &url);

    /**
     *  \brief Checks what prevents from saving or using this machine.
     *
     * @return  the problems found, or NoProblem
     */
    Problems problems() const;

    /**
     *  \brief Builds the address for the engine, with the account.
     *
     * @return  the address, invalid if the host name or the IP address is
     */
    QUrl url() const;

    /**
     *  \brief Compares all the members, the id included.
     *
     * @param other  machine to compare with
     * @return       whether both machines are identical
     */
    bool operator==(const Machine &other) const = default;

    QString id;       /*!< Set by MachineStore, never changes.    */
    QString name;     /*!< Name shown in the list.                */
    QString group;    /*!< Empty if the machine is in no group.   */
    QString protocol; /*!< One of protocols().                    */
    QString address;  /*!< Host name or IP address, without port. */
    int port = 0;     /*!< Zero for the default port.             */
    QString account;  /*!< Empty to ask for it when connecting.   */
};


Q_DECLARE_OPERATORS_FOR_FLAGS(Machine::Problems)

#endif // REMORA_MACHINE_H

