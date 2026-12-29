/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    edgescroller.h
 *  \brief   Scrolling of a remote desktop with the mouse at an edge of the screen.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-29
 */


#ifndef REMORA_EDGESCROLLER_H
#define REMORA_EDGESCROLLER_H

#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QTimer>

class QScrollArea;
class QSinglePointEvent;


/**
 *  \brief Scrolls an area while the mouse stays at one of its edges.
 *
 *      The area must already have its widget. What covers it, such as the bar of the session, does
 *      not scroll it.
 */
class EdgeScroller : public QObject
{
    Q_OBJECT

public:
    /**
     *  \brief Watches the mouse over an area, without scrolling until setEnabled().
     *
     * @param area  area to scroll, which owns this object
     */
    explicit EdgeScroller(QScrollArea *area);

    /**
     *  \brief Allows or stops the scrolling.
     *
     * @param enabled  whether the edges scroll the area
     */
    void setEnabled(bool enabled);

protected:
    /**
     *  \brief Follows the mouse, without holding back any event.
     *
     * @param watched  part of the area that gets the event
     * @param event    any event
     * @retval false   always
     */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /**
     *  \brief Starts or stops the scrolling, for a new position of the mouse.
     *
     * @param watched  part of the area under the mouse
     * @param event    event with the position and the buttons
     */
    void followMouse(const QObject *watched, const QSinglePointEvent *event);

    /**
     *  \brief Gives the next step of the scroll bars.
     *
     * @return  change of the value of each scroll bar, in pixels, 0 when there is nothing more
     *          to see on this side
     */
    QPoint nextStep() const;

    /**
     *  \brief Scrolls by one step, or stops at the end.
     */
    void scroll();

    /**
     *  \brief Tells the remote desktop what is now under the mouse, which did not move.
     */
    void moveRemotePointer();

    QScrollArea *m_area;                                /*!< Area to scroll.                                  */
    QTimer m_timer;                                     /*!< Before the first step, then between two steps.   */
    bool m_enabled = false;                             /*!< Whether the edges scroll the area.               */
    QPoint m_direction;                                 /*!< Edges under the mouse: -1, 0 or 1 for each side. */
    QPointF m_position;                                 /*!< Last position of the mouse, on the screen.       */
    Qt::MouseButtons m_buttons = Qt::NoButton;          /*!< Buttons held down at this position.              */
    Qt::KeyboardModifiers m_modifiers = Qt::NoModifier; /*!< Modifiers held down at this position.            */
    bool m_isOverView = false;                          /*!< Whether the mouse is over the remote desktop.    */
};


#endif // REMORA_EDGESCROLLER_H

