/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_MACHINEFILE_H
#define REMORA_MACHINEFILE_H

#include "machine.h"

#include <QList>
#include <QMap>
#include <QString>

class KConfigGroup;


/**
 * Files that hold machines and their settings, to copy them to another computer. They are
 * text files that can be written by hand, and never contain passwords.
 *
 * The machines of a file have no id.
 */
namespace MachineFile
{
/** The engine's settings for the sessions of a machine, as text. */
using Settings = QMap<QString, QString>;

struct Entry {
    Machine machine;
    Settings settings;

    /** The local folder shared with the machine, or empty. */
    QString sharedFolder() const;
    bool sharesMicrophone() const;
    bool sharesPrinters() const;
    /** Whether the settings give up the encryption that is required by default. */
    bool lowersEncryption() const;
};


enum class Error {
    None,
    Unreadable,
    UnknownFormat, ///< Not a file of Remora
    NewerFormat, ///< From a later version of Remora
    Empty,
    InvalidMachine,
    DuplicateName, ///< Also if only the case differs
};


struct Content {
    QList<Entry> entries; ///< Empty if there is an error
    Error error = Error::None;
    QString invalidName; ///< The machine that has the error, or the title of its section if it has no name
};


/** The settings of @p group that a file can hold. Leaves out what Remora does not know. */
Settings knownSettings(const KConfigGroup &group);

/** Relative paths in the file start from its folder. The result only has absolute ones. */
Content read(const QString &path);

/** Replaces the file if it exists. Returns false if it could not be written. */
bool write(const QString &path, const QList<Entry> &entries);
}


#endif // REMORA_MACHINEFILE_H

