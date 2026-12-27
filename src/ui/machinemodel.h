/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinemodel.h
 *  \brief   Data of the list of servers, for the view of the main window.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_MACHINEMODEL_H
#define REMORA_MACHINEMODEL_H

#include "remoteconnection.h"

#include <QHash>
#include <QStandardItemModel>

class MachineStore;
struct Machine;


/**
 *  \brief The machines as a tree: those without group first, then each group with its machines.
 */
class MachineModel : public QStandardItemModel
{
    Q_OBJECT

public:
    /*! Data of a line, besides its text and its icon. */
    enum Role {
        IdRole = Qt::UserRole + 1, /*!< Id of the machine, empty for a group.                          */
        GroupRole,                 /*!< Name of the group, or of the group of the machine.             */
        SearchRole,                /*!< All the text that a search looks at.                           */
        StatusRole,                /*!< RemoteConnection::RemoteStatus as an int, not set for a group. */
    };

    /**
     *  \brief Creates the model, which follows the changes of the machines.
     *
     * @param store   machines to show, which must live longer than this object
     * @param parent  owner of this object
     */
    explicit MachineModel(MachineStore *store, QObject *parent = nullptr);

    /**
     *  \brief Finds the line of a machine.
     *
     * @param id  id of the machine
     * @return    the index of the line, invalid if the machine is unknown
     */
    QModelIndex indexOf(const QString &id) const;

    /**
     *  \brief Changes the state shown for a machine.
     *
     * @param id      id of the machine
     * @param status  state of its session
     */
    void setStatus(const QString &id, RemoteConnection::RemoteStatus status);

    /**
     *  \brief Tells what a drag and drop can do.
     *
     * @return  only the move
     */
    Qt::DropActions supportedDropActions() const override;

    /**
     *  \brief Tells what can be dropped on the list.
     *
     * @return  only the machines of the list
     */
    QStringList mimeTypes() const override;

    /**
     *  \brief Describes the machine that is dragged.
     *
     * @param indexes  selected lines, only the first one is used
     * @return         the data with the id of the machine, or a null pointer without selection
     */
    QMimeData *mimeData(const QModelIndexList &indexes) const override;

    /**
     *  \brief Moves the dragged machine, a bit later.
     *
     * @param data    data from mimeData()
     * @param action  what the drop asks for
     * @param row     line below the drop, or -1 on the parent itself
     * @param column  not used
     * @param parent  group that receives the machine, invalid for no group
     * @return        always false, or the view would remove the dragged row
     */
    bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) override;

Q_SIGNALS:
    /**
     *  \brief Emitted before all the lines are replaced.
     */
    void aboutToRebuild();

    /**
     *  \brief Emitted after all the lines are replaced.
     */
    void rebuilt();

private:
    /**
     *  \brief Replaces all the lines.
     */
    void rebuild();

    /**
     *  \brief Creates the line of a machine.
     *
     * @param machine  machine to show
     * @return         the line
     */
    QStandardItem *createItem(const Machine &machine) const;

    /**
     *  \brief Updates the icon and the texts about the state of a machine.
     *
     * @param item     line of the machine
     * @param machine  machine of this line
     */
    void updateStatus(QStandardItem *item, const Machine &machine) const;

    MachineStore *const m_store;                               /*!< Machines.                                */
    QHash<QString, RemoteConnection::RemoteStatus> m_statuses; /*!< State of the sessions, by id of machine. */
};


#endif // REMORA_MACHINEMODEL_H

