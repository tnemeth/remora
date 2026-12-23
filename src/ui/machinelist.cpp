/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "machinelist.h"

#include "machinemodel.h"

#include <KLocalizedString>

#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSortFilterProxyModel>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

MachineList::MachineList(MachineModel *model, QWidget *parent)
    : QWidget(parent)
    , m_model(model)
    , m_proxy(new QSortFilterProxyModel(this))
    , m_search(new QLineEdit(this))
    , m_view(new QTreeView(this))
    , m_buttons(new QHBoxLayout)
{
    m_search->setPlaceholderText(i18nc("@info:placeholder", "Search…"));
    m_search->setClearButtonEnabled(true);

    m_proxy->setFilterRole(MachineModel::SearchRole);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_proxy->setRecursiveFilteringEnabled(true);
    m_proxy->setAutoAcceptChildRows(true); // A matching group shows all its machines
    m_proxy->setSourceModel(m_model);

    m_view->setModel(m_proxy);
    m_view->header()->hide();
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setDragDropMode(QAbstractItemView::InternalMove);
    m_view->setAccessibleName(i18nc("@label accessible name of the list", "Machines"));
    m_view->installEventFilter(this);
    m_view->expandAll();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->addWidget(m_search);
    layout->addWidget(m_view);
    layout->addLayout(m_buttons);
    m_buttons->addStretch();

    connect(m_search, &QLineEdit::textChanged, this, &MachineList::search);
    connect(m_model, &MachineModel::aboutToRebuild, this, &MachineList::saveState);
    connect(m_model, &MachineModel::rebuilt, this, &MachineList::restoreState);
    connect(m_view->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
        if (!m_rebuilding) {
            Q_EMIT currentChanged();
        }
    });
    // Not QTreeView::activated: Plasma can send it on a single click
    connect(m_view, &QTreeView::doubleClicked, this, [this](const QModelIndex &index) {
        if (!index.data(MachineModel::IdRole).toString().isEmpty()) {
            Q_EMIT activated();
        }
    });
    connect(m_view, &QTreeView::customContextMenuRequested, this, [this](const QPoint &position) {
        const QModelIndex index = m_view->indexAt(position);
        m_view->setCurrentIndex(index);
        if (index.isValid()) {
            Q_EMIT menuRequested(m_view->viewport()->mapToGlobal(position));
        }
    });
}

void MachineList::addButton(QAction *action, Qt::ToolButtonStyle style)
{
    auto *button = new QToolButton(this);
    button->setDefaultAction(action);
    button->setToolButtonStyle(style);
    button->setAutoRaise(true);
    m_buttons->insertWidget(m_buttons->count() - 1, button); // Before the stretch
}

QString MachineList::currentId() const
{
    return currentIndex().data(MachineModel::IdRole).toString();
}

QString MachineList::currentGroup() const
{
    return currentIndex().data(MachineModel::GroupRole).toString();
}

void MachineList::select(const QString &id)
{
    QModelIndex index = m_proxy->mapFromSource(m_model->indexOf(id));
    if (!index.isValid() && !id.isEmpty() && !m_search->text().isEmpty()) {
        m_search->clear(); // The search hides it
        index = m_proxy->mapFromSource(m_model->indexOf(id));
    }
    m_view->setCurrentIndex(index);
}

void MachineList::selectFirst()
{
    QModelIndex index = m_proxy->index(0, 0);
    while (index.isValid() && index.data(MachineModel::IdRole).toString().isEmpty()) {
        index = m_proxy->index(0, 0, index);
    }
    m_view->setCurrentIndex(index);
}

bool MachineList::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_view && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if ((key == Qt::Key_Return || key == Qt::Key_Enter) && !currentId().isEmpty()) {
            Q_EMIT activated();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void MachineList::saveState()
{
    m_rebuilding = true;
    m_savedId = currentId();
    if (!m_search->text().isEmpty()) {
        return; // A search shows all the groups expanded: keep the list from before it
    }
    m_collapsedGroups.clear();
    for (int row = 0; row < m_proxy->rowCount(); ++row) {
        const QModelIndex index = m_proxy->index(row, 0);
        if (m_proxy->hasChildren(index) && !m_view->isExpanded(index)) {
            m_collapsedGroups.append(index.data(MachineModel::GroupRole).toString());
        }
    }
}

void MachineList::restoreState()
{
    m_view->expandAll();
    if (m_search->text().isEmpty()) {
        for (int row = 0; row < m_proxy->rowCount(); ++row) {
            const QModelIndex index = m_proxy->index(row, 0);
            if (m_proxy->hasChildren(index) && m_collapsedGroups.contains(index.data(MachineModel::GroupRole).toString())) {
                m_view->collapse(index);
            }
        }
    }
    m_view->setCurrentIndex(m_proxy->mapFromSource(m_model->indexOf(m_savedId)));
    m_rebuilding = false;
    Q_EMIT currentChanged();
}

void MachineList::search(const QString &text)
{
    m_proxy->setFilterFixedString(text);
    m_view->expandAll();
    // Hidden machines would make the place of a drop unclear
    m_view->setDragDropMode(text.isEmpty() ? QAbstractItemView::InternalMove : QAbstractItemView::NoDragDrop);
}

QModelIndex MachineList::currentIndex() const
{
    return m_view->currentIndex();
}
