/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sessionbar.cpp
 *  \brief   Drawing and movements of the bar over a remote desktop.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "sessionbar.h"

#include <KLocalizedString>

#include <QAction>
#include <QCursor>
#include <QEnterEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QToolButton>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

/*! Smallest width of the line, in pixels.
 *
 *      The line takes a quarter of the area, to be easy to reach, but is not wider than the
 *      unfolded bar.
 */
static constexpr int MinimumLineWidth = 120;
/*! Height of the line, in pixels. */
static constexpr int LineHeight = 5;
/*! Radius of the bottom corners, in pixels. */
static constexpr int CornerRadius = 5;
/*! Space around the buttons, in pixels. */
static constexpr int Padding = 4;

/*! Opacity of the line, from 0 to 1.
 *
 *      Shows the remote desktop through the line, which must still stand out from it.
 */
static constexpr float LineOpacity = 0.6f;
/*! Largest width of the title, in pixels. */
static constexpr int MaximumTitleWidth = 300;

/*! Time over the line before the bar unfolds.
 *
 *      The bar must not unfold when the mouse only crosses the line, for example to reach the
 *      title bar.
 */
static constexpr auto UnfoldDelay = 150ms;
/*! Time out of the bar before it folds. */
static constexpr auto FoldDelay = 800ms;


SessionBar::SessionBar(QWidget *area, const QList<QAction *> &actions)
    : QWidget(area)
    , m_buttons(new QWidget(this))
{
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
    m_foldTimer.setInterval(FoldDelay);
    connect(&m_foldTimer, &QTimer::timeout, this, &SessionBar::foldWithoutMouse);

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
    connect(action, &QAction::changed, this, [this] {
        if (isUnfolded()) {
            arrange(); // The text can be longer
        }
    });
    if (QMenu *menu = action->menu()) {
        button->setPopupMode(QToolButton::InstantPopup);
        connect(menu, &QMenu::aboutToHide, this, [this] {
            if (isUnderMouse()) {
                m_foldTimer.start(); // No event may tell when the mouse leaves
            } else {
                fold();
            }
        });
    } else if (!action->isCheckable()) { // Otherwise, the new state must stay visible
        connect(button, &QToolButton::clicked, this, &SessionBar::fold);
    }
    m_buttons->layout()->addWidget(button);
}


void SessionBar::setFullScreen(bool fullScreen)
{
    m_fullScreen = fullScreen;
    m_pin->setVisible(fullScreen);
    m_title->setVisible(fullScreen);
    limitArea();
    setUnfolded(fullScreen && m_pin->isChecked());
}


void SessionBar::setIconsOnly(bool iconsOnly)
{
    m_iconsOnly = iconsOnly;
    arrange();
}


bool SessionBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        arrange();
    }
    return QWidget::eventFilter(watched, event);
}


void SessionBar::enterEvent(QEnterEvent *event)
{
    QWidget::enterEvent(event);
    m_foldTimer.stop();
    m_mouseLeft = false;
    if (!isUnfolded()) {
        m_unfoldTimer.start();
    }
}


void SessionBar::leaveEvent(QEvent *event)
{
    QWidget::leaveEvent(event);
    m_unfoldTimer.stop();
    if (!isUnfolded() || isMenuOpen()) {
        return;
    }
    m_mouseLeft = true;
    m_foldTimer.start();
}


void SessionBar::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    limitArea(); // The sizes of the buttons are only final now
    arrange();
}


void SessionBar::paintEvent(QPaintEvent *)
{
    const bool unfolded = isUnfolded();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QColor color = palette().color(unfolded ? QPalette::Window : QPalette::Highlight);
    if (unfolded) {
        painter.setPen(palette().color(QPalette::Mid));
    } else {
        color.setAlphaF(LineOpacity);
        painter.setPen(Qt::NoPen);
    }
    painter.setBrush(color);
    // Only the bottom corners are round: the top ones are out of the widget
    const qreal margin = unfolded ? 0.5 : 0; // Half of the outline
    painter.drawRoundedRect(QRectF(rect()).adjusted(margin, -2 * CornerRadius, -margin, -margin), CornerRadius, CornerRadius);
}


bool SessionBar::isUnfolded() const
{
    return !m_buttons->isHidden();
}


bool SessionBar::isMenuOpen() const
{
    const auto buttons = m_buttons->findChildren<QToolButton *>();
    return std::any_of(buttons.begin(), buttons.end(), [](const QToolButton *button) {
        // Not the menu of the button, which has none of its own
        const QMenu *menu = button->defaultAction()->menu();
        return menu && menu->isVisible();
    });
}


bool SessionBar::isUnderMouse() const
{
    return rect().contains(mapFromGlobal(QCursor::pos()));
}


void SessionBar::fold()
{
    if (!m_fullScreen || !m_pin->isChecked()) {
        setUnfolded(false);
    }
}


void SessionBar::foldWithoutMouse()
{
    if (isMenuOpen()) {
        return; // Until the menu closes
    }
    // With Wayland, the position of the mouse is the last one inside the window
    if (!m_mouseLeft && isUnderMouse()) {
        m_foldTimer.start();
    } else {
        fold();
    }
}


void SessionBar::setUnfolded(bool unfolded)
{
    m_unfoldTimer.stop();
    m_foldTimer.stop();
    m_buttons->setVisible(unfolded);
    arrange();
    update();
}


void SessionBar::arrange()
{
    m_title->setText(m_title->fontMetrics().elidedText(window()->windowTitle(), Qt::ElideRight, MaximumTitleWidth));
    sizeButtons();
    const QSize unfolded = m_buttons->size() + QSize(2 * Padding, 2 * Padding);
    if (isUnfolded()) {
        resize(unfolded);
        m_buttons->move(Padding, Padding);
    } else {
        // Never wider than the unfolded bar, or the mouse could be out of it at once
        resize(qMin(unfolded.width(), qMax(MinimumLineWidth, parentWidget()->width() / 4)), LineHeight);
    }
    move((parentWidget()->width() - width()) / 2, 0);
}


void SessionBar::limitArea()
{
    if (m_fullScreen) {
        return; // The screen sets the size
    }
    const auto buttons = m_buttons->findChildren<QToolButton *>();
    for (QToolButton *button : buttons) {
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    }
    parentWidget()->setMinimumWidth(m_buttons->layout()->sizeHint().width() + 2 * Padding);
}


void SessionBar::sizeButtons()
{
    const auto buttons = m_buttons->findChildren<QToolButton *>();
    for (const Qt::ToolButtonStyle style : {Qt::ToolButtonTextBesideIcon, Qt::ToolButtonIconOnly}) {
        if (m_iconsOnly && style != Qt::ToolButtonIconOnly) {
            continue;
        }
        for (QToolButton *button : buttons) {
            button->setToolButtonStyle(style);
        }
        m_buttons->layout()->activate();
        m_buttons->adjustSize();
        if (m_buttons->width() + 2 * Padding <= parentWidget()->width()) {
            return;
        }
    }
}

