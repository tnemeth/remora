/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_SESSIONBAR_H
#define REMORA_SESSIONBAR_H

#include <QList>
#include <QTimer>
#include <QWidget>

class QAction;
class QLabel;


/**
 * A bar over the top of a remote desktop. Only a thin translucent line is visible: it unfolds
 * when the mouse stays over it, and folds again when the mouse leaves. In full screen, it also
 * shows the title of the window, and can be pinned to stay unfolded.
 */
class SessionBar : public QWidget
{
    Q_OBJECT

public:
    /**
     * Stays at the top of @p area, above its other children, and keeps it wide enough for all the
     * buttons. Each of the @p actions has a button with the same object name, shown while the
     * action is visible. The button of an action with a menu opens it.
     */
    SessionBar(QWidget *area, const QList<QAction *> &actions);

    /** The bar starts folded, unless it was pinned in the last full screen. */
    void setFullScreen(bool fullScreen);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void addButton(QAction *action);
    bool isUnfolded() const;
    bool isMenuOpen() const;
    void setUnfolded(bool unfolded);
    /** Unless it is pinned. */
    void fold();
    /** Waits while the mouse is over the bar, or while a menu is open. */
    void foldWithoutMouse();
    /** From the position of the pointer: a menu can hide the enter and leave events. */
    bool isUnderMouse() const;
    /** Follows the content of the bar and the size of the area. */
    void arrange();
    /** Leaves room for all the buttons, without their texts. */
    void limitArea();
    /** Without the texts if they do not fit in the area. */
    void sizeButtons();

    QWidget *m_buttons = nullptr;
    QAction *m_pin = nullptr;
    QLabel *m_title = nullptr;
    bool m_fullScreen = false;
    QTimer m_unfoldTimer;
    QTimer m_foldTimer; ///< In full screen, or after a menu
};


#endif // REMORA_SESSIONBAR_H

