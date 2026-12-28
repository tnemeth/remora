/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    displayform.h
 *  \brief   Page of the server settings about the display: size, scaling, quality and colors.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_DISPLAYFORM_H
#define REMORA_DISPLAYFORM_H

#include "formsummary.h"

#include <QSizeF>
#include <QWidget>

class KConfigGroup;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QRadioButton;
class QScreen;
class QSlider;
class QSpinBox;


/**
 *  \brief Size, scaling and colors of the remote desktop.
 *
 *      The fields depend on the protocol.
 */
class DisplayForm : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the page, with the fields of RDP.
     *
     * @param parent  owner of this widget
     */
    explicit DisplayForm(QWidget *parent = nullptr);

    /**
     *  \brief Shows the fields of a protocol and hides the others.
     *
     *      To call before load(): the protocols give different meanings to the same key.
     *
     * @param protocol  URL scheme of the protocol, see Machine::protocols()
     */
    void setProtocol(const QString &protocol);

    /**
     *  \brief Reads the settings of the engine.
     *
     * @param group  settings of a machine
     */
    void load(const KConfigGroup &group);

    /**
     *  \brief Writes the settings of the engine.
     *
     *      A setting at its default, or of the other protocol, is removed.
     *
     * @param group  settings of a machine
     */
    void save(KConfigGroup &group) const;

    /**
     *  \brief Describes the settings that have an effect.
     *
     * @return  the labels and values, in the order of the page
     */
    FormSummary::Lines summary() const;

    /**
     *  \brief Tells whether the window must take the size of the remote desktop.
     *
     * @param protocol  URL scheme of the protocol
     * @param group     settings of a machine
     * @return          whether the user chose it, and the desktop does not follow the window
     */
    static bool fitsDesktop(const QString &protocol, const KConfigGroup &group);

    /**
     *  \brief Gives the size of the remote desktop, if it is known before connecting.
     *
     * @param protocol  URL scheme of the protocol
     * @param group     settings of a machine
     * @param screen    screen that will show the desktop
     * @return          the size on this screen without zoom, empty if only the server knows it
     */
    static QSizeF chosenSize(const QString &protocol, const KConfigGroup &group, const QScreen *screen);

private:
    /**
     *  \brief Creates an empty list of choices.
     *
     * @param name  name of the object, for the tests
     * @return      the list
     */
    QComboBox *createChoice(const QString &name);

    /**
     *  \brief Creates a field for a number.
     *
     * @param name     name of the object, for the tests
     * @param minimum  lowest value
     * @param maximum  highest value
     * @param label    name of the field for the screen readers
     * @return         the field
     */
    QSpinBox *createNumber(const QString &name, int minimum, int maximum, const QString &label);

    /**
     *  \brief Creates a field for the zoom.
     *
     * @param name  name of the object, for the tests
     * @return      the field
     */
    QSpinBox *createPercent(const QString &name);

    /**
     *  \brief Adds a choice of zoom, below the others.
     *
     * @param text     text of the choice
     * @param choice   value of the choice
     * @param percent  field shown next to it, if any
     * @return         the button
     */
    QRadioButton *addZoom(const QString &text, int choice, QSpinBox *percent = nullptr);

    /**
     *  \brief Creates a slider from 0 to 9, with its value next to it.
     *
     * @param name     name of the object, for the tests
     * @param value    initial value
     * @param label    name of the slider for the screen readers
     * @param toolTip  explanation of the values
     * @return         the slider, whose parent is the row of the form
     */
    QSlider *createLevel(const QString &name, int value, const QString &label, const QString &toolTip);

    /**
     *  \brief Tells which protocol the page is for.
     *
     * @return  whether it is RDP, otherwise it is VNC
     */
    bool isRdp() const;

    /**
     *  \brief Tells whether the user sets the compression by hand.
     *
     * @return  whether the fields of the compression are used, for VNC
     */
    bool isCustomQuality() const;

    /**
     *  \brief Turns off the fields that have no effect with the other choices.
     */
    void updateFields();

    /**
     *  \brief Reads the zoom.
     *
     * @param group  settings of a machine
     */
    void loadZoom(const KConfigGroup &group);

    /**
     *  \brief Writes the zoom, unless it is the default of the protocol.
     *
     * @param group  settings of a machine
     */
    void saveZoom(KConfigGroup &group) const;

    /*! Zoom chosen for a protocol. */
    struct ZoomChoice {
        int choice = 0;    /*!< Value of the button, a fixed zoom by default. */
        int percent = 100; /*!< Fixed zoom, in percent.                       */
    };

    QString m_protocol = QStringLiteral("rdp"); /*!< URL scheme of the current protocol.              */
    QFormLayout *m_layout = nullptr;            /*!< Rows of the page.                                */
    QWidget *m_zoomRow = nullptr;               /*!< Row with all the fields of the zoom.             */
    QButtonGroup *m_zoom = nullptr;             /*!< Fixed zoom, or which size follows the other one. */
    QSpinBox *m_zoomPercent = nullptr;          /*!< Fixed zoom, in percent.                          */
    QSpinBox *m_fittedZoomPercent = nullptr;    /*!< Same zoom, next to the choice of the window.     */
    ZoomChoice m_otherZoom;                     /*!< Zoom for the protocol that is not shown.         */

    // RDP only
    QComboBox *m_resolution = nullptr;        /*!< Size of the remote desktop.                */
    QWidget *m_customSize = nullptr;          /*!< Row with the width and the height.         */
    QSpinBox *m_width = nullptr;              /*!< Custom width, in pixels.                   */
    QSpinBox *m_height = nullptr;             /*!< Custom height, in pixels.                  */
    QComboBox *m_rdpColors = nullptr;         /*!< Color depth.                               */
    QWidget *m_desktopScaleRow = nullptr;     /*!< Row with both fields of the desktop scale. */
    QComboBox *m_desktopScale = nullptr;      /*!< Size of the texts and windows.             */
    QSpinBox *m_customDesktopScale = nullptr; /*!< Custom scale, in percent.                  */

    // VNC only
    QComboBox *m_quality = nullptr;          /*!< Quality of the image.                                  */
    QSlider *m_compressionLevel = nullptr;   /*!< Compression of the custom quality, from 0 to 9.        */
    QCheckBox *m_jpeg = nullptr;             /*!< Whether the custom quality allows JPEG.                */
    QSlider *m_jpegQuality = nullptr;        /*!< JPEG quality of the custom quality, from 0 to 9.       */
    QComboBox *m_vncColors = nullptr;        /*!< Color depth.                                           */
};


#endif // REMORA_DISPLAYFORM_H

