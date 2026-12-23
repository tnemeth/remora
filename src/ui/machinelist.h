/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QStringList>
#include <QWidget>

class MachineModel;
class QLineEdit;
class QModelIndex;
class QSortFilterProxyModel;
class QTreeView;

/** The tree of machines, with its search field. */
class MachineList : public QWidget
{
    Q_OBJECT

public:
    explicit MachineList(MachineModel *model, QWidget *parent = nullptr);

    /** Empty if no machine is selected. */
    QString currentId() const;
    /** The selected group, or the group of the selected machine. */
    QString currentGroup() const;
    void select(const QString &id);
    void selectFirst();

Q_SIGNALS:
    void currentChanged();
    /** Double click or Enter on the current machine. */
    void activated();
    void menuRequested(const QPoint &globalPosition);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void saveState();
    void restoreState();
    void search(const QString &text);
    QModelIndex currentIndex() const;

    MachineModel *const m_model;
    QSortFilterProxyModel *m_proxy = nullptr;
    QLineEdit *m_search = nullptr;
    QTreeView *m_view = nullptr;

    // While the model is rebuilt
    bool m_rebuilding = false;
    QString m_savedId;
    QStringList m_collapsedGroups;
};
