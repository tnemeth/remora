/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionbar.h"

#include <QAction>
#include <QEnterEvent>
#include <QHBoxLayout>
#include <QToolButton>

#include <chrono>

using namespace std::chrono_literals;

static constexpr QSize LineSize(80, 3);
// Not when the mouse only crosses the line, for example to reach the title bar
static constexpr auto UnfoldDelay = 150ms;

SessionBar::SessionBar(QWidget *area, const QList<QAction *> &actions)
    : QFrame(area)
    , m_buttons(new QWidget(this))
{
    setAutoFillBackground(true);
    setCursor(Qt::ArrowCursor); // The remote desktop can hide the pointer

    auto *buttonsLayout = new QHBoxLayout(m_buttons);
    buttonsLayout->setContentsMargins({});
    for (QAction *action : actions) {
        auto *button = new QToolButton(m_buttons);
        button->setObjectName(action->objectName());
        button->setDefaultAction(action);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus); // The keyboard stays with the remote desktop
        if (!action->isCheckable()) { // Otherwise, the new state must stay visible
            connect(button, &QToolButton::clicked, this, [this] {
                setUnfolded(false);
            });
        }
        buttonsLayout->addWidget(button);
    }

    m_unfoldTimer.setSingleShot(true);
    m_unfoldTimer.setInterval(UnfoldDelay);
    connect(&m_unfoldTimer, &QTimer::timeout, this, [this] {
        setUnfolded(true);
    });

    area->installEventFilter(this);
    setUnfolded(false);
}

bool SessionBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        place();
    }
    return QFrame::eventFilter(watched, event);
}

void SessionBar::enterEvent(QEnterEvent *event)
{
    QFrame::enterEvent(event);
    m_unfoldTimer.start();
}

void SessionBar::leaveEvent(QEvent *event)
{
    QFrame::leaveEvent(event);
    setUnfolded(false);
}

void SessionBar::setUnfolded(bool unfolded)
{
    m_unfoldTimer.stop();
    setFrameStyle(unfolded ? QFrame::StyledPanel : QFrame::NoFrame);
    // The line must stand out from the remote desktop
    setBackgroundRole(unfolded ? QPalette::Window : QPalette::Highlight);
    m_buttons->setVisible(unfolded);
    if (unfolded) {
        const int frame = frameWidth();
        sizeButtons();
        m_buttons->move(frame, frame);
        // Never narrower than the line, or the mouse could be out of the bar at once
        resize((m_buttons->size() + QSize(2 * frame, 2 * frame)).expandedTo(LineSize));
    } else {
        resize(LineSize);
    }
    place();
}

void SessionBar::sizeButtons()
{
    const auto buttons = m_buttons->findChildren<QToolButton *>();
    for (const Qt::ToolButtonStyle style : {Qt::ToolButtonTextBesideIcon, Qt::ToolButtonIconOnly}) {
        for (QToolButton *button : buttons) {
            button->setToolButtonStyle(style);
        }
        m_buttons->layout()->activate();
        m_buttons->adjustSize();
        if (m_buttons->width() + 2 * frameWidth() <= parentWidget()->width()) {
            return;
        }
    }
}

void SessionBar::place()
{
    move((parentWidget()->width() - width()) / 2, 0);
}
