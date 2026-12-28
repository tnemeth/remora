/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    zoommenu.h
 *  \brief   Menu of the size of the remote desktop in the window.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */


#ifndef REMORA_ZOOMMENU_H
#define REMORA_ZOOMMENU_H

#include <QMenu>
#include <QPointer>
#include <QTimer>

#include <optional>

class QAction;
class QLabel;
class QScrollArea;
class QSlider;
class RemoteView;


/**
 *  \brief Chooses how large the image of the remote desktop is, for the current session only.
 *
 *      The image has a fixed zoom, or follows the size of the window. The remote resolution
 *      never changes, and neither do the settings of the server.
 */
class ZoomMenu : public QMenu
{
    Q_OBJECT

public:
    static constexpr int Minimum = 25;  /*!< Smallest fixed zoom, in percent. */
    static constexpr int Maximum = 400; /*!< Largest fixed zoom, in percent.  */

    /*! How the image follows the size of the window. */
    enum class Fit {
        None,   /*!< Fixed zoom.                   */
        Window, /*!< The whole desktop is visible. */
        Width,  /*!< The image fills the width.    */
        Height, /*!< The image fills the height.   */
    };

    /*! What the user has chosen in this menu. */
    struct Choice {
        Fit fit;  /*!< Way to follow the window.  */
        int zoom; /*!< Without a fit, in percent. */
    };

    /**
     *  \brief Creates the menu, and applies a choice.
     *
     * @param view    remote desktop
     * @param area    scroll area with this view, and owner of the menu
     * @param choice  what to apply, or nothing for the settings of the server
     */
    ZoomMenu(RemoteView *view, QScrollArea *area, const std::optional<Choice> &choice);

    /**
     *  \brief Gives the current zoom, also while the image follows the window.
     *
     * @return  the zoom in percent, 100 for the actual size
     */
    int percent() const;

    /**
     *  \brief Gives the zoom used when the image does not follow the window.
     *
     * @return  the zoom, 1 for the actual size
     */
    qreal fixedZoom() const;

    /**
     *  \brief Gives what the user has chosen, to keep it after a reconnection.
     *
     * @return  the choice, or nothing while the settings of the server apply
     */
    std::optional<Choice> choice() const;

Q_SIGNALS:
    /**
     *  \brief Emitted when the current zoom changes.
     *
     * @param percent  new zoom, in percent
     */
    void percentChanged(int percent);

protected:
    /**
     *  \brief Follows the size of the window and the scale of the screen.
     *
     * @param watched  view or area
     * @param event    event to check
     * @return         whether the event stops here
     */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /**
     *  \brief Adds the slider and its value to the menu.
     */
    void addSlider();

    /**
     *  \brief Adds one of the ways to follow the window.
     *
     * @param fit   what the entry does
     * @param name  name of the object, for the tests
     * @param icon  name of the icon
     * @param text  text of the entry
     * @return      the entry
     */
    QAction *addFit(Fit fit, const QString &name, const QString &icon, const QString &text);

    /**
     *  \brief Reads the choice from the settings of the server.
     */
    void load();

    /**
     *  \brief Changes to a fixed zoom, chosen by the user.
     *
     * @param percent  new zoom, in percent
     */
    void setZoom(int percent);

    /**
     *  \brief Changes to a zoom that follows the window, chosen by the user.
     *
     * @param fit  how to follow it
     */
    void setFit(Fit fit);

    /**
     *  \brief Gives the choice to the view.
     */
    void apply();

    /**
     *  \brief Follows the size of the window, for the fits that the engine does not know.
     */
    void updateFit();

    /**
     *  \brief Computes the zoom that fills the width or the height of the area.
     *
     * @return  the zoom, 1 for the actual size
     */
    qreal fittingZoom() const;

    /**
     *  \brief Shows the current zoom and choice.
     */
    void refresh();

    QPointer<RemoteView> m_view;    /*!< Remote desktop, null after the session.                       */
    QScrollArea *const m_area;      /*!< Scroll area of the view.                                      */
    Fit m_fit = Fit::None;          /*!< Current way to follow the window.                             */
    int m_zoom = 100;               /*!< Without a fit, in percent.                                    */
    int m_shownPercent = 100;       /*!< Current zoom, in percent.                                     */
    bool m_isChosen = false;        /*!< Whether the user has chosen the zoom in this menu.            */
    QTimer m_updateTimer;           /*!< The sizes are only final once the current events are handled. */
    QSlider *m_slider = nullptr;    /*!< Changes the zoom.                                             */
    QLabel *m_value = nullptr;      /*!< Current zoom, next to the slider.                             */
    QAction *m_zoomIn = nullptr;    /*!< Next step.                                                    */
    QAction *m_zoomOut = nullptr;   /*!< Previous step.                                                */
    QAction *m_fitWindow = nullptr; /*!< Follows the whole window.                                     */
    QAction *m_fitWidth = nullptr;  /*!< Follows the width.                                            */
    QAction *m_fitHeight = nullptr; /*!< Follows the height.                                           */
};


#endif // REMORA_ZOOMMENU_H

