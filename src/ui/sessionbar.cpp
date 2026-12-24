/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionbar.h"

#include <KLocalizedString>

#include <QEnterEvent>
#include <QHBoxLayout>
#include <QToolButton>

#include <chrono>

using namespace std::chrono_literals;

static constexpr QSize LineSize(80, 3);
// Not when the mouse only crosses the line, for example to reach the title bar
static constexpr auto UnfoldDelay = 150ms;

SessionBar::SessionBar(QWidget *area)
    : QFrame(area)
    , m_buttons(new QWidget(this))
{
    setAutoFillBackground(true);
    setCursor(Qt::ArrowCursor); // The remote desktop can hide the pointer

    auto *managerButton = new QToolButton(m_buttons);
    managerButton->setObjectName(QStringLiteral("showManager"));
    managerButton->setIcon(QIcon::fromTheme(QStringLiteral("view-list-details")));
    managerButton->setText(i18nc("@action:button", "Show Servers"));
    managerButton->setToolTip(i18nc("@info:tooltip", "Open the main window of Remora"));
    managerButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    managerButton->setAutoRaise(true);
    managerButton->setFocusPolicy(Qt::NoFocus); // The keyboard stays with the remote desktop
    connect(managerButton, &QToolButton::clicked, this, [this] {
        setUnfolded(false);
        Q_EMIT managerRequested();
    });
    auto *buttonsLayout = new QHBoxLayout(m_buttons);
    buttonsLayout->setContentsMargins({});
    buttonsLayout->addWidget(managerButton);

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
        m_buttons->adjustSize();
        m_buttons->move(frame, frame);
        // Never narrower than the line, or the mouse could be out of the bar at once
        resize((m_buttons->size() + QSize(2 * frame, 2 * frame)).expandedTo(LineSize));
    } else {
        resize(LineSize);
    }
    place();
}

void SessionBar::place()
{
    move((parentWidget()->width() - width()) / 2, 0);
}
