/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_MACHINEMODEL_H
#define REMORA_MACHINEMODEL_H

#include "remoteconnection.h"

#include <QHash>
#include <QStandardItemModel>

class MachineStore;
struct Machine;


/** The machines as a tree: those without group first, then each group with its machines. */
class MachineModel : public QStandardItemModel
{
    Q_OBJECT

public:
    enum Role {
        IdRole = Qt::UserRole + 1, ///< Empty for a group
        GroupRole, ///< Name of the group, or of the group of the machine
        SearchRole, ///< All the text that a search looks at
        StatusRole, ///< RemoteConnection::RemoteStatus as an int, not set for a group
    };

    explicit MachineModel(MachineStore *store, QObject *parent = nullptr);

    QModelIndex indexOf(const QString &id) const;
    void setStatus(const QString &id, RemoteConnection::RemoteStatus status);

    Qt::DropActions supportedDropActions() const override;
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;
    /** Moves the machine a bit later. Always returns false, or the view would remove the dragged row. */
    bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) override;

Q_SIGNALS:
    void aboutToRebuild();
    void rebuilt();

private:
    void rebuild();
    QStandardItem *createItem(const Machine &machine) const;
    void updateStatus(QStandardItem *item, const Machine &machine) const;

    MachineStore *const m_store;
    QHash<QString, RemoteConnection::RemoteStatus> m_statuses;
};


#endif // REMORA_MACHINEMODEL_H

