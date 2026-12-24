/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionbar.h"

#include <KLocalizedString>

#include <QAction>
#include <QEnterEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>

#include <chrono>

using namespace std::chrono_literals;

static constexpr QSize LineSize(80, 3);
// Easier to reach without looking for it
static constexpr QSize FullScreenLineSize(200, 3);
static constexpr int MaximumTitleWidth = 300;
// Not when the mouse only crosses the line, for example to reach the title bar
static constexpr auto UnfoldDelay = 150ms;
static constexpr auto FoldDelay = 800ms;
static constexpr auto FirstFoldDelay = 3s;

SessionBar::SessionBar(QWidget *area, const QList<QAction *> &actions)
    : QFrame(area)
    , m_buttons(new QWidget(this))
{
    setAutoFillBackground(true);
    setCursor(Qt::ArrowCursor); // The remote desktop can hide the pointer

    auto *buttonsLayout = new QHBoxLayout(m_buttons);
    buttonsLayout->setContentsMargins({});
    m_pin = new QAction(QIcon::fromTheme(QStringLiteral("window-pin")), i18nc("@action:button keep a bar visible", "Pin"), this);
    m_pin->setObjectName(QStringLiteral("pin"));
    m_pin->setToolTip(i18nc("@info:tooltip", "Keep this bar visible in full screen"));
    m_pin->setCheckable(true);
    m_pin->setVisible(false);
    addButton(m_pin);
    m_title = new QLabel(m_buttons);
    m_title->setObjectName(QStringLiteral("title"));
    m_title->setTextFormat(Qt::PlainText);
    m_title->setContentsMargins(6, 0, 6, 0);
    m_title->hide();
    buttonsLayout->addWidget(m_title);
    for (QAction *action : actions) {
        addButton(action);
    }

    m_unfoldTimer.setSingleShot(true);
    m_unfoldTimer.setInterval(UnfoldDelay);
    connect(&m_unfoldTimer, &QTimer::timeout, this, [this] {
        setUnfolded(true);
    });
    m_foldTimer.setSingleShot(true);
    connect(&m_foldTimer, &QTimer::timeout, this, [this] {
        if (!underMouse()) { // Otherwise, it folds after the mouse leaves
            fold();
        }
    });

    area->installEventFilter(this);
    setUnfolded(false);
}

void SessionBar::addButton(QAction *action)
{
    auto *button = new QToolButton(m_buttons);
    button->setObjectName(action->objectName());
    button->setDefaultAction(action);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus); // The keyboard stays with the remote desktop
    button->setVisible(action->isVisible());
    connect(action, &QAction::visibleChanged, button, [action, button] {
        button->setVisible(action->isVisible());
    });
    if (!action->isCheckable()) { // Otherwise, the new state must stay visible
        connect(button, &QToolButton::clicked, this, [this] {
            // The timer is active if the button has just entered full screen
            if (!m_foldTimer.isActive()) {
                fold();
            }
        });
    }
    m_buttons->layout()->addWidget(button);
}

void SessionBar::setFullScreen(bool fullScreen)
{
    m_fullScreen = fullScreen;
    m_pin->setVisible(fullScreen);
    m_title->setVisible(fullScreen);
    setUnfolded(fullScreen);
    if (fullScreen) {
        m_foldTimer.start(FirstFoldDelay);
    }
}

bool SessionBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        arrange();
    }
    return QFrame::eventFilter(watched, event);
}

void SessionBar::enterEvent(QEnterEvent *event)
{
    QFrame::enterEvent(event);
    m_foldTimer.stop();
    if (!isUnfolded()) {
        m_unfoldTimer.start();
    }
}

void SessionBar::leaveEvent(QEvent *event)
{
    QFrame::leaveEvent(event);
    m_unfoldTimer.stop();
    if (!isUnfolded()) {
        return;
    }
    if (m_fullScreen) {
        m_foldTimer.start(FoldDelay);
    } else {
        setUnfolded(false);
    }
}

bool SessionBar::isUnfolded() const
{
    return !m_buttons->isHidden();
}

void SessionBar::fold()
{
    if (!m_fullScreen || !m_pin->isChecked()) {
        setUnfolded(false);
    }
}

void SessionBar::setUnfolded(bool unfolded)
{
    m_unfoldTimer.stop();
    m_foldTimer.stop();
    setFrameStyle(unfolded ? QFrame::StyledPanel : QFrame::NoFrame);
    // The line must stand out from the remote desktop
    setBackgroundRole(unfolded ? QPalette::Window : QPalette::Highlight);
    m_buttons->setVisible(unfolded);
    arrange();
}

void SessionBar::arrange()
{
    const QSize line = m_fullScreen ? FullScreenLineSize : LineSize;
    if (isUnfolded()) {
        const int frame = frameWidth();
        m_title->setText(m_title->fontMetrics().elidedText(window()->windowTitle(), Qt::ElideRight, MaximumTitleWidth));
        sizeButtons();
        m_buttons->move(frame, frame);
        // Never narrower than the line, or the mouse could be out of the bar at once
        resize((m_buttons->size() + QSize(2 * frame, 2 * frame)).expandedTo(line));
    } else {
        resize(line);
    }
    move((parentWidget()->width() - width()) / 2, 0);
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
