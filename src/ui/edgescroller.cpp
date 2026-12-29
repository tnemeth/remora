/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    edgescroller.cpp
 *  \brief   Position of the mouse and steps of the scrolling.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-29
 */

#include "edgescroller.h"

#include <QCoreApplication>
#include <QList>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

/*! Width of the edges, in pixels.
 *
 *      More than one, as the mouse does not stop at the edge next to another screen.
 */
static constexpr int EdgeSize = 6;
/*! Time at an edge before the first step.
 *
 *      The desktop must not move when the mouse only crosses the edge.
 */
static constexpr auto StartDelay = 250ms;
/*! Time between two steps. */
static constexpr auto StepInterval = 16ms;
/*! Length of a step, in pixels: about 1000 pixels each second. */
static constexpr int StepLength = 16;


/**
 *  \brief Tells which edge is under the mouse, on one axis.
 *
 *      While a button is held down, the mouse can be out of the area.
 *
 * @param position  position of the mouse in the area, in pixels
 * @param size      size of the area, in pixels
 * @retval -1       left or top edge
 * @retval 0        none
 * @retval 1        right or bottom edge
 */
static int edgeAt(int position, int size)
{
    if (position < EdgeSize) {
        return -1;
    }
    return position >= size - EdgeSize ? 1 : 0;
}


/**
 *  \brief Limits a step to what is left to see.
 *
 * @param bar   scroll bar
 * @param step  wanted change of its value, in pixels
 * @return      possible change of its value, in pixels
 */
static int limitedStep(const QScrollBar *bar, int step)
{
    return std::clamp(bar->value() + step, bar->minimum(), bar->maximum()) - bar->value();
}


EdgeScroller::EdgeScroller(QScrollArea *area)
    : QObject(area)
    , m_area(area)
{
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &EdgeScroller::scroll);
    // The scroll bars are at the edges too, and the area itself is between them, in the corner
    const QList<QWidget *> parts{area, area->viewport(), area->widget(), area->horizontalScrollBar(), area->verticalScrollBar()};
    for (QWidget *part : parts) {
        part->setMouseTracking(true);
        part->installEventFilter(this);
    }
}


void EdgeScroller::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!enabled) {
        m_timer.stop();
    }
}


bool EdgeScroller::eventFilter(QObject *watched, QEvent *event)
{
    if (m_enabled) {
        switch (event->type()) {
        case QEvent::Enter:
        case QEvent::MouseMove:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseButtonRelease:
            followMouse(watched, static_cast<const QSinglePointEvent *>(event));
            break;
        case QEvent::Leave:
        case QEvent::Hide:
            m_timer.stop();
            break;
        default:
            break;
        }
    }
    return QObject::eventFilter(watched, event);
}


void EdgeScroller::followMouse(const QObject *watched, const QSinglePointEvent *event)
{
    const QPoint position = m_area->mapFromGlobal(event->globalPosition()).toPoint();
    if (watched == m_area && m_area->childAt(position)) {
        return; // Passed on by a child, such as the bar of the session
    }
    m_position = event->globalPosition();
    m_buttons = event->buttons();
    m_modifiers = event->modifiers();
    m_isOverView = watched == m_area->widget();
    m_direction = QPoint(edgeAt(position.x(), m_area->width()), edgeAt(position.y(), m_area->height()));

    const bool usesScrollBar = !m_isOverView && m_buttons != Qt::NoButton;
    if (usesScrollBar || nextStep().isNull()) {
        m_timer.stop();
    } else if (!m_timer.isActive()) {
        m_timer.start(StartDelay);
    }
}


QPoint EdgeScroller::nextStep() const
{
    // The horizontal scroll bar is reversed with the languages written from right to left
    const int sign = m_area->isRightToLeft() ? -1 : 1;
    return {limitedStep(m_area->horizontalScrollBar(), sign * m_direction.x() * StepLength),
            limitedStep(m_area->verticalScrollBar(), m_direction.y() * StepLength)};
}


void EdgeScroller::scroll()
{
    const QPoint step = nextStep();
    if (step.isNull()) {
        m_timer.stop();
        return;
    }
    m_timer.setInterval(StepInterval);
    m_area->horizontalScrollBar()->setValue(m_area->horizontalScrollBar()->value() + step.x());
    m_area->verticalScrollBar()->setValue(m_area->verticalScrollBar()->value() + step.y());
    moveRemotePointer();
}


void EdgeScroller::moveRemotePointer()
{
    QWidget *view = m_area->widget();
    if (!view || !m_isOverView) {
        return;
    }
    QMouseEvent move(QEvent::MouseMove, view->mapFromGlobal(m_position), m_position, Qt::NoButton, m_buttons, m_modifiers);
    QCoreApplication::sendEvent(view, &move);
}

