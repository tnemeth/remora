/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sessionbar.h
 *  \brief   Bar with the actions of a session, over the remote desktop.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_SESSIONBAR_H
#define REMORA_SESSIONBAR_H

#include <QList>
#include <QTimer>
#include <QWidget>

class QAction;
class QLabel;


/**
 *  \brief A bar over the top of a remote desktop.
 *
 *      Only a thin translucent line is visible: it unfolds when the mouse stays over it, and
 *      folds again when the mouse leaves. In full screen, it also shows the title of the
 *      window, and can be pinned to stay unfolded.
 */
class SessionBar : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the bar, folded.
     *
     *      Stays at the top of the area, above its other children, and keeps it wide enough for
     *      all the buttons. Each action has a button with the same object name, shown while the
     *      action is visible. The button of an action with a menu opens it.
     *
     * @param area     widget that shows the remote desktop, and owner of this widget
     * @param actions  actions of the session, in order
     */
    SessionBar(QWidget *area, const QList<QAction *> &actions);

    /**
     *  \brief Adapts the bar to the window.
     *
     *      The bar starts folded, unless it was pinned in the last full screen.
     *
     * @param fullScreen  whether the window is in full screen
     */
    void setFullScreen(bool fullScreen);

    /**
     *  \brief Chooses whether the buttons have texts.
     *
     * @param iconsOnly  whether to always hide the texts, otherwise only when they do not fit
     */
    void setIconsOnly(bool iconsOnly);

protected:
    /**
     *  \brief Follows the size of the area.
     *
     * @param watched  object that receives the event
     * @param event    event to check
     * @return         whether the event stops here
     */
    bool eventFilter(QObject *watched, QEvent *event) override;

    /**
     *  \brief Prepares to unfold the bar when the mouse comes over it.
     *
     * @param event  event of the mouse
     */
    void enterEvent(QEnterEvent *event) override;

    /**
     *  \brief Folds the bar a bit after the mouse has left it.
     *
     * @param event  event of the mouse
     */
    void leaveEvent(QEvent *event) override;

    /**
     *  \brief Places the bar when it appears.
     *
     * @param event  event of the window system
     */
    void showEvent(QShowEvent *event) override;

    /**
     *  \brief Draws the line, or the background of the buttons.
     *
     * @param event  not used, as the whole bar is drawn
     */
    void paintEvent(QPaintEvent *event) override;

private:
    /**
     *  \brief Adds the button of an action.
     *
     * @param action  action to show
     */
    void addButton(QAction *action);

    /**
     *  \brief Tells whether the buttons are visible.
     *
     * @return  whether the bar is unfolded
     */
    bool isUnfolded() const;

    /**
     *  \brief Tells whether a button has its menu open.
     *
     * @return  whether at least one menu is open
     */
    bool isMenuOpen() const;

    /**
     *  \brief Shows the buttons, or only the line.
     *
     * @param unfolded  whether to show the buttons
     */
    void setUnfolded(bool unfolded);

    /**
     *  \brief Folds the bar, unless it is pinned.
     */
    void fold();

    /**
     *  \brief Folds the bar, but waits while the mouse is over it, or while a menu is open.
     */
    void foldWithoutMouse();

    /**
     *  \brief Tells whether the mouse is over the bar.
     *
     *      Uses the position of the pointer: a menu can hide the enter and leave events.
     *
     * @return  whether the pointer is inside the bar
     */
    bool isUnderMouse() const;

    /**
     *  \brief Follows the content of the bar and the size of the area.
     */
    void arrange();

    /**
     *  \brief Leaves room for all the buttons, without their texts.
     */
    void limitArea();

    /**
     *  \brief Shows the buttons without their texts if the user chose it, or if they do not fit
     *         in the area.
     */
    void sizeButtons();

    QWidget *m_buttons = nullptr; /*!< Content of the unfolded bar.                          */
    QAction *m_pin = nullptr;     /*!< Keeps the bar unfolded in full screen.                */
    QLabel *m_title = nullptr;    /*!< Title of the window, in full screen.                  */
    bool m_fullScreen = false;    /*!< Whether the window is in full screen.                 */
    bool m_iconsOnly = false;     /*!< Whether the user wants no texts.                      */
    QTimer m_unfoldTimer;         /*!< Waits before unfolding.                               */
    QTimer m_foldTimer;           /*!< Waits before folding.                                 */
    bool m_mouseLeft = false;     /*!< Whether the mouse has left the bar, without a menu.   */
};


#endif // REMORA_SESSIONBAR_H

