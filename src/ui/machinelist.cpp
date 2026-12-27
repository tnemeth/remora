/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    machinelist.cpp
 *  \brief   Drawing of the list, search and selection.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "machinelist.h"

#include "machinemodel.h"

#include <KLocalizedString>

#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QSortFilterProxyModel>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>


/**
 *  \brief Gives the icon of the state of a session.
 *
 * @param status  one of RemoteConnection::RemoteStatus
 * @return        the icon
 */
static QIcon statusIcon(int status)
{
    switch (status) {
    case RemoteConnection::Connected:
        return QIcon::fromTheme(QStringLiteral("media-playback-start"));
    case RemoteConnection::Disconnected:
        return QIcon::fromTheme(QStringLiteral("media-playback-stop"));
    default: // Between the two
        return QIcon::fromTheme(QStringLiteral("view-refresh"));
    }
}


/**
 *  \brief Shows the status of a machine as an icon at the end of its line.
 */
class MachineDelegate : public QStyledItemDelegate
{
public:
    /*! Same constructor as the base class. */
    using QStyledItemDelegate::QStyledItemDelegate;


    /**
     *  \brief Draws a line of the list, with the status at its end.
     *
     * @param painter  where to draw
     * @param option   place and style of the line
     * @param index    line to draw
     */
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QVariant status = index.data(MachineModel::StatusRole);
        if (!status.isValid()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        QStyleOptionViewItem item = option;
        initStyleOption(&item, index);
        const QStyle *style = item.widget ? item.widget->style() : QApplication::style();
        const int size = iconSize(item);
        const QRect line = item.rect.adjusted(Margin, 0, -Margin, 0);
        const QRect icon = QStyle::alignedRect(item.direction, Qt::AlignRight | Qt::AlignVCenter, QSize(size, size), line);

        // The name must stop before the icon
        const QRect text = style->subElementRect(QStyle::SE_ItemViewItemText, &item, item.widget);
        const int width = item.direction == Qt::RightToLeft ? text.right() - icon.right() : icon.left() - text.left();
        item.text = item.fontMetrics.elidedText(item.text, item.textElideMode, width - 2 * Margin);
        style->drawControl(QStyle::CE_ItemViewItem, &item, painter, item.widget);
        statusIcon(status.toInt()).paint(painter, icon, Qt::AlignCenter, item.state.testFlag(QStyle::State_Selected) ? QIcon::Selected : QIcon::Normal);
    }


    /**
     *  \brief Gives the size of a line, with room for the status.
     *
     * @param option  style of the line
     * @param index   line to measure
     * @return        the size, in pixels
     */
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        if (index.data(MachineModel::StatusRole).isValid()) {
            size.rwidth() += iconSize(option) + 3 * Margin;
        }
        return size;
    }


private:
    static constexpr int Margin = 4; /*!< Space around the icon, in pixels. */


    /**
     *  \brief Gives the size of the status icon.
     *
     * @param option  style of the line
     * @return        the width and height, in pixels
     */
    static int iconSize(const QStyleOptionViewItem &option)
    {
        const QStyle *style = option.widget ? option.widget->style() : QApplication::style();
        return style->pixelMetric(QStyle::PM_SmallIconSize, &option, option.widget);
    }
};


MachineList::MachineList(MachineModel *model, QWidget *parent)
    : QWidget(parent)
    , m_model(model)
    , m_proxy(new QSortFilterProxyModel(this))
    , m_search(new QLineEdit(this))
    , m_view(new QTreeView(this))
    , m_buttons(new QHBoxLayout)
{
    m_search->setPlaceholderText(i18nc("@info:placeholder", "Search"));
    m_search->setClearButtonEnabled(true);

    m_proxy->setFilterRole(MachineModel::SearchRole);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_proxy->setRecursiveFilteringEnabled(true);
    m_proxy->setAutoAcceptChildRows(true); // A matching group shows all its machines
    m_proxy->setSourceModel(m_model);

    m_view->setModel(m_proxy);
    m_view->setItemDelegate(new MachineDelegate(m_view));
    m_view->header()->hide();
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setDragDropMode(QAbstractItemView::InternalMove);
    m_view->setAccessibleName(i18nc("@label accessible name of the list", "Servers"));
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

