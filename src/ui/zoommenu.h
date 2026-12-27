/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_ZOOMMENU_H
#define REMORA_ZOOMMENU_H

#include <QMenu>
#include <QPointer>
#include <QTimer>

class QAction;
class QLabel;
class QScrollArea;
class QSlider;
class RemoteView;


/**
 * Chooses how large the image of the remote desktop is, and remembers it for the server. The
 * image has a fixed zoom, or follows the size of the window. The remote resolution never changes.
 */
class ZoomMenu : public QMenu
{
    Q_OBJECT

public:
    /** Applies the choice remembered for the server of @p view, which is in @p area. */
    ZoomMenu(RemoteView *view, QScrollArea *area);

    /** The current zoom, also while the image follows the window. 100 is the actual size. */
    int percent() const;

Q_SIGNALS:
    void percentChanged(int percent);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    enum class Fit {
        None, ///< Fixed zoom
        Window,
        Width,
        Height,
    };

    void addSlider();
    QAction *addFit(Fit fit, const QString &name, const QString &icon, const QString &text);
    void load();
    /** Writes the choice in the settings of the server. */
    void save();
    void setZoom(int percent);
    void setFit(Fit fit);
    void apply();
    /** Follows the size of the window, for the fits that the engine does not know. */
    void updateFit();
    /** The zoom that fills the width or the height of the area. */
    qreal fittingZoom() const;
    /** Shows the current zoom and choice. */
    void refresh();

    QPointer<RemoteView> m_view;
    QScrollArea *const m_area;
    Fit m_fit = Fit::None;
    int m_zoom = 100; ///< Without a fit, in percent
    int m_shownPercent = 100;
    bool m_unsaved = false;
    QTimer m_updateTimer; ///< The sizes are only final once the current events are handled
    QSlider *m_slider = nullptr;
    QLabel *m_value = nullptr;
    QAction *m_zoomIn = nullptr;
    QAction *m_zoomOut = nullptr;
    QAction *m_fitWindow = nullptr;
    QAction *m_fitWidth = nullptr;
    QAction *m_fitHeight = nullptr;
};


#endif // REMORA_ZOOMMENU_H

