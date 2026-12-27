/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_MACHINESTORE_H
#define REMORA_MACHINESTORE_H

#include "machine.h"
#include "machinefile.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QList>
#include <QObject>

#include <optional>


/**
 * The machines and their groups, in the order chosen by the user. Every change is
 * saved at once. Passwords are never stored here.
 *
 * A group exists as long as it has a machine.
 */
class MachineStore : public QObject
{
    Q_OBJECT

public:
    explicit MachineStore(KSharedConfig::Ptr config, QObject *parent = nullptr);

    /** The user's own file. */
    static KSharedConfig::Ptr defaultConfig();

    /** All the machines. Those of a same group are in order, but not always next to each other. */
    QList<Machine> machines() const;
    QList<Machine> machinesInGroup(const QString &group) const;
    /** Without the empty name, for the machines in no group. */
    QStringList groups() const;
    std::optional<Machine> machine(const QString &id) const;
    /** Ignores case. Several machines can have the same name if the file was changed by hand. */
    QList<Machine> machinesNamed(const QString &name) const;

    /** Adds a machine at the end of its group and returns its new id. */
    QString add(Machine machine, const MachineFile::Settings &settings = {});
    /** Replaces the machine with the same id. Returns false if there is none. */
    bool update(const Machine &machine);
    /** The same, and also replaces all the settings of the machine. */
    bool replace(const Machine &machine, const MachineFile::Settings &settings);
    /** Copies a machine and its settings, just after it. Returns the new id, empty if @p id is unknown. */
    QString duplicate(const QString &id, const QString &name);
    bool remove(const QString &id);
    /** Puts a machine at @p position among the other machines of @p group. */
    bool move(const QString &id, const QString &group, qsizetype position);
    /** Does nothing if @p name is empty. If it is the name of another group, both become one. */
    void renameGroup(const QString &group, const QString &name);

    /** The engine's settings for the sessions of a machine. The engine defines the keys. */
    KConfigGroup settings(const QString &id) const;

Q_SIGNALS:
    void changed();
    /** The last change is not on the disk. It may be lost when the application quits. */
    void saveFailed();

private:
    void load();
    void save();
    void writeMachine(const Machine &machine);
    void writeSettings(const QString &id, const MachineFile::Settings &settings);
    void updateGroups();
    KConfigGroup machineConfig(const QString &id) const;
    qsizetype indexOf(const QString &id) const;

    KSharedConfig::Ptr m_config;
    QList<Machine> m_machines;
    QStringList m_groups;
};


#endif // REMORA_MACHINESTORE_H

