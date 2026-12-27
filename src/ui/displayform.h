/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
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


/** Size, scaling and colors of the remote desktop. The fields depend on the protocol. */
class DisplayForm : public QWidget
{
    Q_OBJECT

public:
    explicit DisplayForm(QWidget *parent = nullptr);

    /** To call before load(): the protocols give different meanings to the same key. */
    void setProtocol(const QString &protocol);

    /** Reads the settings of the engine. */
    void load(const KConfigGroup &group);
    /** Writes them. A setting at its default, or of the other protocol, is removed. */
    void save(KConfigGroup &group) const;
    /** The settings that have an effect. */
    FormSummary::Lines summary() const;

private:
    QComboBox *createChoice(const QString &name);
    QSpinBox *createNumber(const QString &name, int minimum, int maximum, const QString &label);
    QRadioButton *createSizeChoice(const QString &name, const QString &text, const QString &toolTip);
    /** A slider from 0 to 9, with its value. Its parent is the row of the form. */
    QSlider *createLevel(const QString &name, int value, const QString &label, const QString &toolTip);
    bool isRdp() const;
    bool isCustomQuality() const;
    void updateFields();
    /** The zoom chosen in a session. */
    void loadZoom(const KConfigGroup &group);
    void saveZoom(KConfigGroup &group) const;

    QString m_protocol;
    QFormLayout *m_layout = nullptr;
    int m_zoom = 100; ///< In percent
    int m_fit = 0;

    // RDP only
    QComboBox *m_resolution = nullptr;
    QWidget *m_customSize = nullptr;
    QSpinBox *m_width = nullptr;
    QSpinBox *m_height = nullptr;
    QCheckBox *m_scale = nullptr;
    QComboBox *m_rdpColors = nullptr;
    QWidget *m_desktopScaleRow = nullptr;
    QComboBox *m_desktopScale = nullptr;
    QSpinBox *m_customDesktopScale = nullptr;

    // VNC only
    QRadioButton *m_actualSize = nullptr;
    QRadioButton *m_sessionZoom = nullptr; ///< Only shown when a session has left a zoom
    QRadioButton *m_scaleImage = nullptr;
    QRadioButton *m_resizeDesktop = nullptr;
    QComboBox *m_quality = nullptr;
    QSlider *m_compressionLevel = nullptr;
    QCheckBox *m_jpeg = nullptr;
    QSlider *m_jpegQuality = nullptr;
    QComboBox *m_vncColors = nullptr;
};


#endif // REMORA_DISPLAYFORM_H

