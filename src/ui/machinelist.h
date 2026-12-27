/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinelist.h
 *  \brief   List of the servers in the main window, with the search and the buttons.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_MACHINELIST_H
#define REMORA_MACHINELIST_H

#include <QStringList>
#include <QWidget>

class MachineModel;
class QAction;
class QHBoxLayout;
class QLineEdit;
class QModelIndex;
class QSortFilterProxyModel;
class QTreeView;


/**
 *  \brief The tree of machines, with its search field above and its buttons below.
 */
class MachineList : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the list.
     *
     * @param model   machines to show
     * @param parent  owner of this widget
     */
    explicit MachineList(MachineModel *model, QWidget *parent = nullptr);

    /**
     *  \brief Adds a button below the list.
     *
     * @param action  what the button does
     * @param style   whether the button shows its text or its icon
     */
    void addButton(QAction *action, Qt::ToolButtonStyle style);

    /**
     *  \brief Gives the selected machine.
     *
     * @return  the id of the machine, empty if no machine is selected
     */
    QString currentId() const;

    /**
     *  \brief Gives the selected group, or the group of the selected machine.
     *
     * @return  the name of the group, empty if there is none
     */
    QString currentGroup() const;

    /**
     *  \brief Selects a machine. Clears the search if it hides this machine.
     *
     * @param id  id of the machine, or an empty text to select nothing
     */
    void select(const QString &id);

    /**
     *  \brief Selects the first machine of the list.
     */
    void selectFirst();

Q_SIGNALS:
    /**
     *  \brief Emitted when another line is selected, or when the list has changed.
     */
    void currentChanged();

    /**
     *  \brief Emitted on a double click or Enter on the current machine.
     */
    void activated();

    /**
     *  \brief Emitted when the user wants the menu of the current line.
     *
     * @param globalPosition  where to open the menu, on the screen
     */
    void menuRequested(const QPoint &globalPosition);

protected:
    /**
     *  \brief Handles the Enter key in the list.
     *
     * @param watched  object that receives the event
     * @param event    event to check
     * @return         whether the event stops here
     */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /**
     *  \brief Remembers the selection and the closed groups before the model is rebuilt.
     */
    void saveState();

    /**
     *  \brief Restores what saveState() remembered.
     */
    void restoreState();

    /**
     *  \brief Only shows the machines and groups that match a text.
     *
     * @param text  text to look for, or an empty text to show everything
     */
    void search(const QString &text);

    /**
     *  \brief Gives the selected line.
     *
     * @return  the index in m_proxy, invalid if nothing is selected
     */
    QModelIndex currentIndex() const;

    MachineModel *const m_model;              /*!< Machines.                       */
    QSortFilterProxyModel *m_proxy = nullptr; /*!< Machines that match the search. */
    QLineEdit *m_search = nullptr;            /*!< Text to look for.               */
    QTreeView *m_view = nullptr;              /*!< List on the screen.             */
    QHBoxLayout *m_buttons = nullptr;         /*!< Buttons below the list.         */

    // While the model is rebuilt
    bool m_rebuilding = false;     /*!< Whether the selection must not be reported. */
    QString m_savedId;             /*!< Selected machine.                           */
    QStringList m_collapsedGroups; /*!< Names of the closed groups.                 */
};


#endif // REMORA_MACHINELIST_H

