/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinefile.h
 *  \brief   Files that hold servers, to give them to someone or to another computer.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_MACHINEFILE_H
#define REMORA_MACHINEFILE_H

#include "machine.h"

#include <QList>
#include <QMap>
#include <QString>

class KConfigGroup;


/**
 *  \brief Files that hold machines and their settings, to copy them to another computer.
 *
 *      They are text files that can be written by hand, and never contain passwords.
 *
 *      The machines of a file have no id.
 */
namespace MachineFile
{
/*! The engine's settings for the sessions of a machine, as text. */
using Settings = QMap<QString, QString>;

/**
 *  \brief A machine of a file, with its settings.
 *
 *      The functions tell what loading the machine would share, to warn the user before
 *      connecting to a server set up by someone else.
 */
struct Entry {
    Machine machine;   /*!< The machine, without id.  */
    Settings settings; /*!< Settings of its sessions. */

    /**
     *  \brief Tells which local folder is shared with the machine.
     *
     * @return  the path of the folder, or an empty text if none is shared
     */
    QString sharedFolder() const;

    /**
     *  \brief Tells whether the machine can listen to the microphone.
     *
     * @return  whether the settings turn on the microphone, only possible with RDP
     */
    bool sharesMicrophone() const;

    /**
     *  \brief Tells whether the machine can use the local printers.
     *
     * @return  whether the settings turn on the printers, only possible with RDP
     */
    bool sharesPrinters() const;

    /**
     *  \brief Whether the settings give up the encryption that is required by default.
     *
     * @return  whether the encryption is turned off, always false with VNC, which does not
     *          require it by default
     */
    bool lowersEncryption() const;
};


/*! Why a file cannot be used. */
enum class Error {
    None,           /*!< The file is valid.                                */
    Unreadable,     /*!< The file is missing, or cannot be read.           */
    UnknownFormat,  /*!< Not a file of Remora.                             */
    NewerFormat,    /*!< From a later version of Remora.                   */
    Empty,          /*!< The file has no machine.                          */
    InvalidMachine, /*!< A machine has a problem, see Machine::problems(). */
    DuplicateName,  /*!< Also if only the case differs.                    */
};


/**
 *  \brief Result of the reading of a file.
 */
struct Content {
    QList<Entry> entries;      /*!< Empty if there is an error.                                                    */
    Error error = Error::None; /*!< Why the file cannot be used.                                                   */
    QString invalidName;       /*!< The machine that has the error, or the title of its section if it has no name. */
};


/**
 *  \brief Reads the settings that a file can hold.
 *
 *      Leaves out those that Remora does not know.
 *
 * @param group  group with the settings of a machine
 * @return       the settings found, by key
 */
Settings knownSettings(const KConfigGroup &group);

/**
 *  \brief Reads a file and checks all its machines.
 *
 *      Relative paths in the file start from its folder. The result only has absolute ones. A
 *      single invalid machine refuses the whole file.
 *
 * @param path  path of the file
 * @return      the machines, or the error
 */
Content read(const QString &path);

/**
 *  \brief Writes machines to a file, which is replaced if it exists.
 *
 * @param path     path of the file
 * @param entries  machines and settings to write
 * @retval true    the file is written
 * @retval false   the file could not be written, and is not changed
 */
bool write(const QString &path, const QList<Entry> &entries);
}


#endif // REMORA_MACHINEFILE_H

