/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QFrame>
#include <QTimer>

/**
 * A bar over the top of a remote desktop. Only a thin line is visible: it unfolds when the mouse
 * stays over it, and folds again when the mouse leaves.
 */
class SessionBar : public QFrame
{
    Q_OBJECT

public:
    /** Stays at the top of @p area, above its other children. */
    explicit SessionBar(QWidget *area);

Q_SIGNALS:
    void managerRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void setUnfolded(bool unfolded);
    void place();

    QWidget *m_buttons = nullptr;
    QTimer m_unfoldTimer;
};
