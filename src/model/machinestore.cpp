/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinestore.cpp
 *  \brief   Reading, changes and writing of the list of machines.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "machinestore.h"

#include <QUuid>

#include <algorithm>
#include <utility>

/*! Group of the file with one group for each machine, and their order. */
static constexpr char MachinesGroup[] = "Machines";
/*! Group with the settings of the engine, in the group of a machine. */
static constexpr char SettingsGroup[] = "Settings";


/**
 *  \brief Makes the id of a new machine.
 *
 * @return  an id that no other machine has
 */
static QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}


/**
 *  \brief Removes the spaces around the texts typed by the user.
 *
 * @param machine  machine to change
 */
static void cleanUp(Machine &machine)
{
    machine.name = machine.name.trimmed();
    machine.group = machine.group.trimmed();
    machine.address = machine.address.trimmed();
    machine.account = machine.account.trimmed();
}


MachineStore::MachineStore(KSharedConfig::Ptr config, QObject *parent)
    : QObject(parent)
    , m_config(std::move(config))
{
    load();
}


KSharedConfig::Ptr MachineStore::defaultConfig()
{
    return KSharedConfig::openConfig(QStringLiteral("remoramachinesrc"), KConfig::SimpleConfig);
}


QList<Machine> MachineStore::machines() const
{
    return m_machines;
}


QList<Machine> MachineStore::machinesInGroup(const QString &group) const
{
    QList<Machine> machines;
    std::copy_if(m_machines.begin(), m_machines.end(), std::back_inserter(machines), [&group](const Machine &machine) {
        return machine.group == group;
    });
    return machines;
}


QStringList MachineStore::groups() const
{
    return m_groups;
}


std::optional<Machine> MachineStore::machine(const QString &id) const
{
    const qsizetype index = indexOf(id);
    return index < 0 ? std::nullopt : std::optional(m_machines.at(index));
}


QList<Machine> MachineStore::machinesNamed(const QString &name) const
{
    QList<Machine> machines;
    std::copy_if(m_machines.begin(), m_machines.end(), std::back_inserter(machines), [&name](const Machine &machine) {
        return machine.name.compare(name, Qt::CaseInsensitive) == 0;
    });
    return machines;
}


QString MachineStore::add(Machine machine, const MachineFile::Settings &settings)
{
    cleanUp(machine);
    machine.id = newId();
    m_machines.append(machine);
    writeSettings(machine.id, settings);
    writeMachine(machine);
    save();
    return machine.id;
}


bool MachineStore::update(const Machine &machine)
{
    const qsizetype index = indexOf(machine.id);
    if (index < 0) {
        return false;
    }
    Machine updated = machine;
    cleanUp(updated);
    if (updated.group == m_machines.at(index).group) {
        m_machines[index] = updated;
    } else {
        // At the end of its new group
        m_machines.removeAt(index);
        m_machines.append(updated);
    }
    writeMachine(updated);
    save();
    return true;
}


bool MachineStore::replace(const Machine &machine, const MachineFile::Settings &settings)
{
    if (indexOf(machine.id) < 0) {
        return false;
    }
    this->settings(machine.id).deleteGroup();
    writeSettings(machine.id, settings);
    return update(machine); // Also writes the settings to the disk
}


QString MachineStore::duplicate(const QString &id, const QString &name)
{
    const qsizetype index = indexOf(id);
    if (index < 0) {
        return {};
    }
    Machine copy = m_machines.at(index);
    copy.id = newId();
    copy.name = name;
    cleanUp(copy);
    m_machines.insert(index + 1, copy);

    KConfigGroup copiedSettings = settings(copy.id);
    settings(id).copyTo(&copiedSettings);
    writeMachine(copy);
    save();
    return copy.id;
}


bool MachineStore::remove(const QString &id)
{
    const qsizetype index = indexOf(id);
    if (index < 0) {
        return false;
    }
    m_machines.removeAt(index);
    machineConfig(id).deleteGroup();
    save();
    return true;
}


bool MachineStore::move(const QString &id, const QString &group, qsizetype position)
{
    const qsizetype index = indexOf(id);
    if (index < 0) {
        return false;
    }
    Machine machine = m_machines.takeAt(index);
    machine.group = group.trimmed();

    // Before the machine that has this position now, or at the end
    qsizetype target = m_machines.size();
    qsizetype inGroup = 0;
    for (qsizetype i = 0; i < m_machines.size(); ++i) {
        if (m_machines.at(i).group == machine.group && inGroup++ == std::max<qsizetype>(position, 0)) {
            target = i;
            break;
        }
    }
    m_machines.insert(target, machine);
    writeMachine(machine);
    save();
    return true;
}


void MachineStore::renameGroup(const QString &group, const QString &name)
{
    const QString newName = name.trimmed();
    if (group.isEmpty() || newName.isEmpty() || newName == group || !m_groups.contains(group)) {
        return;
    }
    for (Machine &machine : m_machines) {
        if (machine.group == group) {
            machine.group = newName;
            writeMachine(machine);
        }
    }
    if (!m_groups.contains(newName)) {
        m_groups.replace(m_groups.indexOf(group), newName); // Keeps its place
    }
    save();
}


KConfigGroup MachineStore::settings(const QString &id) const
{
    return machineConfig(id).group(QLatin1String(SettingsGroup));
}


void MachineStore::load()
{
    const KConfigGroup machinesGroup = m_config->group(QLatin1String(MachinesGroup));
    QStringList ids = machinesGroup.readEntry("Order", QStringList());
    // Missing from the order if another Remora process added them
    ids += machinesGroup.groupList();
    ids.removeDuplicates();

    for (const QString &id : std::as_const(ids)) {
        const KConfigGroup group = machineConfig(id);
        if (!group.hasKey("Name")) {
            continue; // Removed by another process
        }
        m_machines.append(Machine{
            .id = id,
            .name = group.readEntry("Name", QString()),
            .group = group.readEntry("Group", QString()),
            .protocol = group.readEntry("Protocol", QString()),
            .address = group.readEntry("Address", QString()),
            .port = group.readEntry("Port", 0),
            .account = group.readEntry("Account", QString()),
        });
    }
    m_groups = machinesGroup.readEntry("GroupOrder", QStringList());
    updateGroups();
}


void MachineStore::save()
{
    updateGroups();

    QStringList ids;
    for (const Machine &machine : std::as_const(m_machines)) {
        ids.append(machine.id);
    }
    KConfigGroup group = m_config->group(QLatin1String(MachinesGroup));
    group.writeEntry("Order", ids);
    group.writeEntry("GroupOrder", m_groups);

    const bool saved = m_config->sync();
    Q_EMIT changed();
    if (!saved) {
        Q_EMIT saveFailed();
    }
}


void MachineStore::writeMachine(const Machine &machine)
{
    KConfigGroup group = machineConfig(machine.id);
    group.writeEntry("Name", machine.name);
    group.writeEntry("Group", machine.group);
    group.writeEntry("Protocol", machine.protocol);
    group.writeEntry("Address", machine.address);
    group.writeEntry("Port", machine.port);
    group.writeEntry("Account", machine.account);
}


void MachineStore::writeSettings(const QString &id, const MachineFile::Settings &settings)
{
    KConfigGroup group = this->settings(id);
    for (auto it = settings.cbegin(); it != settings.cend(); ++it) {
        group.writeEntry(it.key(), it.value());
    }
}


void MachineStore::updateGroups()
{
    QStringList used;
    for (const Machine &machine : std::as_const(m_machines)) {
        if (!machine.group.isEmpty() && !used.contains(machine.group)) {
            used.append(machine.group);
        }
    }
    m_groups.removeIf([&used](const QString &group) {
        return !used.contains(group);
    });
    m_groups += used; // New groups go last
    m_groups.removeDuplicates();
}


KConfigGroup MachineStore::machineConfig(const QString &id) const
{
    return m_config->group(QLatin1String(MachinesGroup)).group(id);
}


qsizetype MachineStore::indexOf(const QString &id) const
{
    const auto it = std::find_if(m_machines.begin(), m_machines.end(), [&id](const Machine &machine) {
        return machine.id == id;
    });
    return it == m_machines.end() ? -1 : std::distance(m_machines.begin(), it);
}

