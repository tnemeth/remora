/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "formsummary.h"

#include <QWidget>

#include <optional>

class KConfigGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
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

Q_SIGNALS:
    /** The settings of the custom quality are in another form. */
    void customQualityChanged(bool custom);

private:
    QComboBox *createChoice(const QString &name);
    QSpinBox *createNumber(const QString &name, int minimum, int maximum, const QString &label);
    bool isRdp() const;
    void updateFields();

    QString m_protocol;
    // Empty until the user chooses: then the default of the protocol applies
    std::optional<bool> m_scaleChoice;

    QFormLayout *m_layout = nullptr;
    QCheckBox *m_scale = nullptr;

    // RDP only
    QComboBox *m_resolution = nullptr;
    QWidget *m_customSize = nullptr;
    QSpinBox *m_width = nullptr;
    QSpinBox *m_height = nullptr;
    QComboBox *m_rdpColors = nullptr;
    QWidget *m_desktopScaleRow = nullptr;
    QComboBox *m_desktopScale = nullptr;
    QSpinBox *m_customDesktopScale = nullptr;

    // VNC only
    QCheckBox *m_resizeDesktop = nullptr;
    QComboBox *m_quality = nullptr;
    QComboBox *m_vncColors = nullptr;
};
