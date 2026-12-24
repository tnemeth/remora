/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QFrame>
#include <QList>
#include <QTimer>

class QAction;

/**
 * A bar over the top of a remote desktop. Only a thin line is visible: it unfolds when the mouse
 * stays over it, and folds again when the mouse leaves.
 */
class SessionBar : public QFrame
{
    Q_OBJECT

public:
    /**
     * Stays at the top of @p area, above its other children. Each of the @p actions has a button
     * with the same object name.
     */
    SessionBar(QWidget *area, const QList<QAction *> &actions);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void setUnfolded(bool unfolded);
    /** Without the texts if they do not fit in the area. */
    void sizeButtons();
    void place();

    QWidget *m_buttons = nullptr;
    QTimer m_unfoldTimer;
};
