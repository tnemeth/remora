/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinestore.h
 *  \brief   List of the machines and groups of the user, saved on the disk.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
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
 *  \brief The machines and their groups, in the order chosen by the user.
 *
 *      Every change is saved at once. Passwords are never stored here.
 *
 *      A group exists as long as it has a machine.
 */
class MachineStore : public QObject
{
    Q_OBJECT

public:
    /**
     *  \brief Loads the machines from a file.
     *
     * @param config  file of the machines, see defaultConfig()
     * @param parent  owner of this object
     */
    explicit MachineStore(KSharedConfig::Ptr config, QObject *parent = nullptr);

    /**
     *  \brief Gives the user's own file.
     *
     * @return  the file used by the application, unlike those of the tests
     */
    static KSharedConfig::Ptr defaultConfig();

    /**
     *  \brief Lists all the machines.
     *
     * @return  the machines, those of a same group in order but not always next to each other
     */
    QList<Machine> machines() const;

    /**
     *  \brief Lists the machines of a group.
     *
     * @param group  name of the group, or an empty text for the machines in no group
     * @return       the machines, in the order chosen by the user
     */
    QList<Machine> machinesInGroup(const QString &group) const;

    /**
     *  \brief Lists the groups.
     *
     * @return  the names, in the order of the list, without the empty name of the machines in
     *          no group
     */
    QStringList groups() const;

    /**
     *  \brief Finds a machine from its id.
     *
     * @param id  id of the machine
     * @return    the machine, or nothing if the id is unknown
     */
    std::optional<Machine> machine(const QString &id) const;

    /**
     *  \brief Finds machines from their name, ignoring case.
     *
     *      Several machines can have the same name if the file was changed by hand.
     *
     * @param name  name to look for
     * @return      the machines that have this name
     */
    QList<Machine> machinesNamed(const QString &name) const;

    /**
     *  \brief Adds a machine at the end of its group.
     *
     * @param machine   machine to add, its id is ignored
     * @param settings  settings of its sessions
     * @return          the new id of the machine
     */
    QString add(Machine machine, const MachineFile::Settings &settings = {});

    /**
     *  \brief Replaces the machine with the same id, but not its settings.
     *
     *      A machine that changes of group goes to the end of the new one.
     *
     * @param machine  new content of the machine
     * @retval true    the machine is replaced
     * @retval false   no machine has this id
     */
    bool update(const Machine &machine);

    /**
     *  \brief Replaces the machine with the same id, and all its settings.
     *
     * @param machine   new content of the machine
     * @param settings  new settings, the others are deleted
     * @retval true     the machine is replaced
     * @retval false    no machine has this id
     */
    bool replace(const Machine &machine, const MachineFile::Settings &settings);

    /**
     *  \brief Copies a machine and its settings, just after it.
     *
     * @param id    id of the machine to copy
     * @param name  name of the copy
     * @return      the id of the copy, or an empty text if the machine is unknown
     */
    QString duplicate(const QString &id, const QString &name);

    /**
     *  \brief Removes a machine and its settings.
     *
     * @param id      id of the machine
     * @retval true   the machine is removed
     * @retval false  no machine has this id
     */
    bool remove(const QString &id);

    /**
     *  \brief Moves a machine in the list, or to another group.
     *
     * @param id        id of the machine
     * @param group     new group, or an empty text for none
     * @param position  position among the other machines of the group, from zero
     * @retval true     the machine is moved
     * @retval false    no machine has this id
     */
    bool move(const QString &id, const QString &group, qsizetype position);

    /**
     *  \brief Renames a group.
     *
     *      Does nothing if the new name is empty. If it is the name of another group, both
     *      become one.
     *
     * @param group  current name
     * @param name   new name
     */
    void renameGroup(const QString &group, const QString &name);

    /**
     *  \brief Gives the engine's settings for the sessions of a machine.
     *
     *      The engine defines the keys.
     *
     * @param id  id of the machine
     * @return    the group with the settings
     */
    KConfigGroup settings(const QString &id) const;

Q_SIGNALS:
    /**
     *  \brief Emitted after each change of the machines or groups.
     */
    void changed();

    /**
     *  \brief Emitted when the last change is not on the disk.
     *
     *      It may be lost when the application quits.
     */
    void saveFailed();

private:
    /**
     *  \brief Reads the machines and the groups from the file.
     */
    void load();

    /**
     *  \brief Writes the order of the machines and groups, then the file.
     *
     *      Emits changed(), and saveFailed() if the file cannot be written.
     */
    void save();

    /**
     *  \brief Writes a machine in memory, without its settings.
     *
     * @param machine  machine to write
     */
    void writeMachine(const Machine &machine);

    /**
     *  \brief Writes settings in memory, next to those that exist.
     *
     * @param id        id of the machine
     * @param settings  settings to write
     */
    void writeSettings(const QString &id, const MachineFile::Settings &settings);

    /**
     *  \brief Removes the groups without machines, and adds the new ones at the end.
     */
    void updateGroups();

    /**
     *  \brief Gives the part of the file about a machine.
     *
     * @param id  id of the machine
     * @return    the group of the machine
     */
    KConfigGroup machineConfig(const QString &id) const;

    /**
     *  \brief Finds the place of a machine in the list.
     *
     * @param id  id of the machine
     * @return    the index in m_machines, or -1 if the id is unknown
     */
    qsizetype indexOf(const QString &id) const;

    KSharedConfig::Ptr m_config; /*!< File of the machines.                         */
    QList<Machine> m_machines;   /*!< All the machines, in order inside each group. */
    QStringList m_groups;        /*!< Names of the groups, in order.                */
};


#endif // REMORA_MACHINESTORE_H

