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

#include <QWidget>

class KConfigGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QRadioButton;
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
     *  \brief Creates one of the choices for the size of a VNC desktop.
     *
     * @param name     name of the object, for the tests
     * @param text     text of the choice
     * @param toolTip  explanation of the choice
     * @return         the choice, not checked
     */
    QRadioButton *createSizeChoice(const QString &name, const QString &text, const QString &toolTip);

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
     *  \brief Reads the zoom chosen in a session.
     *
     * @param group  settings of a machine
     */
    void loadZoom(const KConfigGroup &group);

    /**
     *  \brief Writes the zoom chosen in a session, to keep it.
     *
     * @param group  settings of a machine
     */
    void saveZoom(KConfigGroup &group) const;

    QString m_protocol;              /*!< URL scheme of the current protocol.                                */
    QFormLayout *m_layout = nullptr; /*!< Rows of the page.                                                  */
    int m_zoom = 100;                /*!< Zoom chosen in a session, in percent.                              */
    int m_fit = 0;                   /*!< How this zoom follows the window, one of the "windowedFit" values. */

    // RDP only
    QComboBox *m_resolution = nullptr;        /*!< Size of the remote desktop.                */
    QWidget *m_customSize = nullptr;          /*!< Row with the width and the height.         */
    QSpinBox *m_width = nullptr;              /*!< Custom width, in pixels.                   */
    QSpinBox *m_height = nullptr;             /*!< Custom height, in pixels.                  */
    QCheckBox *m_scale = nullptr;             /*!< Whether to scale the image to the window.  */
    QComboBox *m_rdpColors = nullptr;         /*!< Color depth.                               */
    QWidget *m_desktopScaleRow = nullptr;     /*!< Row with both fields of the desktop scale. */
    QComboBox *m_desktopScale = nullptr;      /*!< Size of the texts and windows.             */
    QSpinBox *m_customDesktopScale = nullptr; /*!< Custom scale, in percent.                  */

    // VNC only
    QRadioButton *m_actualSize = nullptr;    /*!< One pixel of the desktop for each pixel of the window. */
    QRadioButton *m_sessionZoom = nullptr;   /*!< Zoom chosen in a session, only shown if there is one.  */
    QRadioButton *m_scaleImage = nullptr;    /*!< Image scaled to the window.                            */
    QRadioButton *m_resizeDesktop = nullptr; /*!< Desktop resized to the window.                         */
    QComboBox *m_quality = nullptr;          /*!< Quality of the image.                                  */
    QSlider *m_compressionLevel = nullptr;   /*!< Compression of the custom quality, from 0 to 9.        */
    QCheckBox *m_jpeg = nullptr;             /*!< Whether the custom quality allows JPEG.                */
    QSlider *m_jpegQuality = nullptr;        /*!< JPEG quality of the custom quality, from 0 to 9.       */
    QComboBox *m_vncColors = nullptr;        /*!< Color depth.                                           */
};


#endif // REMORA_DISPLAYFORM_H

