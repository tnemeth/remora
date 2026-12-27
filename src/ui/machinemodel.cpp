/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinemodel.cpp
 *  \brief   Lines of the list of servers, and drag and drop.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "machinemodel.h"

#include "model/machinestore.h"
#include "protocolicon.h"
#include "sessionwindow.h"

#include <KLocalizedString>

#include <QIcon>
#include <QMimeData>

#include <algorithm>


/**
 *  \brief Gives the type of the data for the drag and drop of a machine.
 *
 * @return  the MIME type, only known by Remora
 */
static QString machineMimeType()
{
    return QStringLiteral("application/x-remora-machine");
}


MachineModel::MachineModel(MachineStore *store, QObject *parent)
    : QStandardItemModel(parent)
    , m_store(store)
{
    connect(store, &MachineStore::changed, this, &MachineModel::rebuild);
    rebuild();
}


QModelIndex MachineModel::indexOf(const QString &id) const
{
    if (id.isEmpty()) {
        return {};
    }
    const QModelIndexList found = match(index(0, 0), IdRole, id, 1, Qt::MatchExactly | Qt::MatchRecursive);
    return found.isEmpty() ? QModelIndex() : found.first();
}


void MachineModel::setStatus(const QString &id, RemoteConnection::RemoteStatus status)
{
    m_statuses[id] = status;
    const auto machine = m_store->machine(id);
    if (QStandardItem *item = itemFromIndex(indexOf(id)); item && machine) {
        updateStatus(item, *machine);
    }
}


Qt::DropActions MachineModel::supportedDropActions() const
{
    return Qt::MoveAction;
}


QStringList MachineModel::mimeTypes() const
{
    return {machineMimeType()};
}


QMimeData *MachineModel::mimeData(const QModelIndexList &indexes) const
{
    if (indexes.isEmpty()) {
        return nullptr;
    }
    auto *data = new QMimeData;
    data->setData(machineMimeType(), indexes.first().data(IdRole).toString().toUtf8());
    return data;
}


bool MachineModel::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int /*column*/, const QModelIndex &parent)
{
    if (action != Qt::MoveAction || !data->hasFormat(machineMimeType())) {
        return false;
    }
    const QString id = QString::fromUtf8(data->data(machineMimeType()));
    // The top level has the machines without group, then the groups
    const QString group = parent.data(GroupRole).toString();
    const QList<Machine> machines = m_store->machinesInGroup(group);
    qsizetype position = row < 0 ? machines.size() : std::min<qsizetype>(row, machines.size());

    const auto dragged = std::find_if(machines.begin(), machines.end(), [&id](const Machine &machine) {
        return machine.id == id;
    });
    if (dragged != machines.end() && std::distance(machines.begin(), dragged) < position) {
        --position; // The rows below move up once it is taken away
    }

    // The view still uses its rows during the drop
    QMetaObject::invokeMethod(
        this,
        [this, id, group, position] {
            m_store->move(id, group, position);
        },
        Qt::QueuedConnection);
    return false;
}


void MachineModel::rebuild()
{
    Q_EMIT aboutToRebuild();
    clear();
    const QList<Machine> ungrouped = m_store->machinesInGroup(QString());
    for (const Machine &machine : ungrouped) {
        appendRow(createItem(machine));
    }
    const QStringList groups = m_store->groups();
    for (const QString &group : groups) {
        auto *groupItem = new QStandardItem(QIcon::fromTheme(QStringLiteral("folder")), group);
        groupItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
        groupItem->setData(group, GroupRole);
        groupItem->setData(group, SearchRole);
        const QList<Machine> machines = m_store->machinesInGroup(group);
        for (const Machine &machine : machines) {
            groupItem->appendRow(createItem(machine));
        }
        appendRow(groupItem);
    }
    Q_EMIT rebuilt();
}


QStandardItem *MachineModel::createItem(const Machine &machine) const
{
    auto *item = new QStandardItem(protocolIcon(machine.protocol), machine.name);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled | Qt::ItemNeverHasChildren);
    item->setData(machine.id, IdRole);
    item->setData(machine.group, GroupRole);
    item->setData(QStringList({machine.name, machine.address, machine.account}).join(QLatin1Char('\n')), SearchRole);
    updateStatus(item, machine);
    return item;
}


void MachineModel::updateStatus(QStandardItem *item, const Machine &machine) const
{
    const RemoteConnection::RemoteStatus status = m_statuses.value(machine.id, RemoteConnection::Disconnected);
    const QString statusText = SessionWindow::statusText(status);
    item->setData(int(status), StatusRole);
    // The list only shows icons
    item->setToolTip(QStringLiteral("<qt>%1<br/>%2<br/>%3</qt>")
                         .arg(machine.name.toHtmlEscaped(), machine.url().toDisplayString().toHtmlEscaped(), statusText.toHtmlEscaped()));
    item->setAccessibleText(i18nc("@info accessible text: name, protocol and status of a server", "%1, %2, %3", machine.name, machine.protocol.toUpper(), statusText));
}

