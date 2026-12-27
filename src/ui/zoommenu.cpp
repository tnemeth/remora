/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    zoommenu.cpp
 *  \brief   Computation of the zoom, and its settings in the engine.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */

#include "zoommenu.h"

#include "hostsettings.h"
#include "remoteview.h"

#include <KLocalizedString>

#include <QActionGroup>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QWidgetAction>

#include <algorithm>
#include <array>

/*! Zoom of the actual size, in percent. */
static constexpr int ActualSize = 100;

/*! Zooms used by Zoom In and Zoom Out, in percent.
 *
 *      The first and last ones are the limits of the slider.
 */
static constexpr std::array Steps{25, 50, 75, 100, 125, 150, 175, 200, 250, 300, 350, 400};

/*! Gap that is not worth a zoom, in pixels.
 *
 *      Servers round the size they are asked for. Filling such a small gap would only blur the
 *      image.
 */
static constexpr qreal RoundedSize = 4;


/**
 *  \brief Writes a zoom for the user.
 *
 * @param percent  zoom, in percent
 * @return         the text
 */
static QString percentText(int percent)
{
    return i18nc("@info zoom, %1 is a number", "%1 %", percent);
}


ZoomMenu::ZoomMenu(RemoteView *view, QScrollArea *area)
    : QMenu(area)
    , m_view(view)
    , m_area(area)
{
    setObjectName(QStringLiteral("zoomMenu"));
    addSlider();
    m_zoomIn = addAction(QIcon::fromTheme(QStringLiteral("zoom-in")), i18nc("@action:inmenu", "Zoom In"), this, [this] {
        const auto step = std::upper_bound(Steps.begin(), Steps.end(), percent());
        setZoom(step == Steps.end() ? Steps.back() : *step);
        save();
    });
    m_zoomIn->setObjectName(QStringLiteral("zoomIn"));
    m_zoomOut = addAction(QIcon::fromTheme(QStringLiteral("zoom-out")), i18nc("@action:inmenu", "Zoom Out"), this, [this] {
        const auto step = std::lower_bound(Steps.begin(), Steps.end(), percent());
        setZoom(step == Steps.begin() ? Steps.front() : *(step - 1));
        save();
    });
    m_zoomOut->setObjectName(QStringLiteral("zoomOut"));
    QAction *actualSize = addAction(QIcon::fromTheme(QStringLiteral("zoom-original")), i18nc("@action:inmenu zoom", "Actual Size"), this, [this] {
        setZoom(ActualSize);
        save();
    });
    actualSize->setObjectName(QStringLiteral("zoomActualSize"));

    addSeparator();
    m_fitWindow = addFit(Fit::Window, QStringLiteral("fitToWindow"), QStringLiteral("zoom-fit-best"), i18nc("@action:inmenu zoom", "Fit to Window"));
    m_fitWidth = addFit(Fit::Width, QStringLiteral("fitToWidth"), QStringLiteral("zoom-fit-width"), i18nc("@action:inmenu zoom", "Fit to Width"));
    m_fitHeight = addFit(Fit::Height, QStringLiteral("fitToHeight"), QStringLiteral("zoom-fit-height"), i18nc("@action:inmenu zoom", "Fit to Height"));
    auto *fits = new QActionGroup(this);
    fits->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional); // None with a fixed zoom
    for (QAction *fit : {m_fitWindow, m_fitWidth, m_fitHeight}) {
        fits->addAction(fit);
    }

    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(0);
    connect(&m_updateTimer, &QTimer::timeout, this, [this] {
        updateFit();
        refresh();
    });
    connect(view->connection(), &RemoteConnection::framebufferResized, &m_updateTimer, qOverload<>(&QTimer::start));

    load();
    apply();
    view->installEventFilter(this);
    area->installEventFilter(this);
}


int ZoomMenu::percent() const
{
    return m_shownPercent;
}


void ZoomMenu::addSlider()
{
    auto *row = new QWidget(this);
    row->setAttribute(Qt::WA_NoMousePropagation); // A click beside the slider would close the menu
    m_slider = new QSlider(Qt::Horizontal, row);
    m_slider->setObjectName(QStringLiteral("zoomSlider"));
    m_slider->setAccessibleName(i18nc("@label:slider accessible name", "Zoom in percent"));
    m_slider->setRange(Steps.front(), Steps.back());
    m_slider->setSingleStep(5);
    m_slider->setPageStep(25);
    m_slider->setValue(ActualSize);
    m_slider->setMinimumWidth(180);
    m_value = new QLabel(percentText(ActualSize), row);
    m_value->setObjectName(QStringLiteral("zoomValue"));
    m_value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_value->setMinimumWidth(m_value->fontMetrics().horizontalAdvance(percentText(Steps.back()))); // The slider must not move

    auto *layout = new QHBoxLayout(row);
    layout->addWidget(m_slider, 1);
    layout->addWidget(m_value);
    auto *action = new QWidgetAction(this);
    action->setDefaultWidget(row);
    addAction(action);
    addSeparator();

    connect(m_slider, &QSlider::valueChanged, this, [this](int value) {
        setZoom(value);
        m_unsaved = true; // Not written for each step of the slider
    });
    connect(this, &QMenu::aboutToHide, this, [this] {
        if (m_unsaved) {
            save();
        }
    });
}


QAction *ZoomMenu::addFit(Fit fit, const QString &name, const QString &icon, const QString &text)
{
    QAction *action = addAction(QIcon::fromTheme(icon), text, this, [this, fit] {
        setFit(fit);
        save();
    });
    action->setObjectName(name);
    action->setCheckable(true);
    return action;
}


void ZoomMenu::load()
{
    const HostSettings *settings = m_view->connection()->hostSettings();
    m_zoom = std::clamp(settings->zoomFactor(), Steps.front(), Steps.back());
    // The RDP view has its own setting, which it already follows
    if (m_view->scaling() || settings->windowedScale()) {
        m_fit = Fit::Window;
    } else if (settings->windowedFit() == HostSettings::Fit::Width) {
        m_fit = Fit::Width;
    } else if (settings->windowedFit() == HostSettings::Fit::Height) {
        m_fit = Fit::Height;
    }
}


void ZoomMenu::save()
{
    m_unsaved = false;
    if (!m_view) {
        return; // The session ended while the menu was open
    }
    HostSettings *settings = m_view->connection()->hostSettings();
    KConfigGroup group = settings->configGroup();
    if (m_view->connection()->url().scheme() == QLatin1String("vnc")) {
        settings->setWindowedScale(m_fit == Fit::Window); // The RDP view saves its own setting
    }
    if (m_fit == Fit::Width || m_fit == Fit::Height) {
        settings->setWindowedFit(m_fit == Fit::Width ? HostSettings::Fit::Width : HostSettings::Fit::Height);
    } else {
        group.deleteEntry("windowedFit");
    }
    if (m_fit == Fit::None && m_zoom != ActualSize) {
        settings->setZoomFactor(m_zoom);
    } else {
        group.deleteEntry("zoomFactor");
    }
    group.sync();
}


void ZoomMenu::setZoom(int percent)
{
    m_fit = Fit::None;
    m_zoom = percent;
    apply();
}


void ZoomMenu::setFit(Fit fit)
{
    m_fit = fit;
    apply();
}


void ZoomMenu::apply()
{
    if (!m_view) {
        return;
    }
    if (m_fit == Fit::Window) {
        if (!m_view->scaling()) { // Otherwise, the RDP view would write its setting for nothing
            m_view->enableScaling(true);
        }
    } else {
        m_view->setZoomFactor(m_fit == Fit::None ? m_zoom / 100.0 : fittingZoom());
        if (m_view->scaling()) {
            m_view->enableScaling(false);
        }
    }
    refresh();
}


void ZoomMenu::updateFit()
{
    if (!m_view || (m_fit != Fit::Width && m_fit != Fit::Height)) {
        return;
    }
    const qreal zoom = fittingZoom();
    if (!qFuzzyCompare(zoom, m_view->zoomFactor())) {
        m_view->setZoomFactor(zoom);
    }
}


qreal ZoomMenu::fittingZoom() const
{
    QSizeF desktop = m_view->actualSize();
    QSizeF room = m_area->size(); // It has no frame
    if (desktop.isEmpty() || room.isEmpty()) {
        return 1.0;
    }
    const QScrollBar *bar = m_area->verticalScrollBar();
    int barSize = bar->sizeHint().width();
    if (m_fit == Fit::Height) { // The same, turned by a quarter
        desktop.transpose();
        room.transpose();
        bar = m_area->horizontalScrollBar();
        barSize = bar->sizeHint().height();
    }
    const qreal gap = room.width() - desktop.width();
    if (gap >= 0 && gap < RoundedSize && desktop.height() <= room.height()) {
        return 1.0;
    }
    const qreal zoom = room.width() / desktop.width();
    if (qRound(desktop.height() * zoom) <= room.height()) {
        return zoom;
    }
    // The other side needs a scroll bar, which takes some room
    return std::max(1.0, room.width() - barSize) / desktop.width();
}


void ZoomMenu::refresh()
{
    if (!m_view) {
        return;
    }
    const int percent = qRound(m_view->currentZoom() * 100);
    {
        const QSignalBlocker blocker(m_slider); // A fit can be out of its range
        m_slider->setValue(percent);
    }
    m_value->setText(percentText(percent));
    m_zoomIn->setEnabled(percent < Steps.back());
    m_zoomOut->setEnabled(percent > Steps.front());
    m_fitWindow->setChecked(m_fit == Fit::Window);
    m_fitWidth->setChecked(m_fit == Fit::Width);
    m_fitHeight->setChecked(m_fit == Fit::Height);
    if (m_shownPercent != percent) {
        m_shownPercent = percent;
        Q_EMIT percentChanged(percent);
    }
}


bool ZoomMenu::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize && watched == m_area) {
        updateFit(); // At once, or scroll bars could blink
    }
    if (event->type() == QEvent::Resize || event->type() == QEvent::DevicePixelRatioChange) {
        m_updateTimer.start();
    }
    return QMenu::eventFilter(watched, event);
}

