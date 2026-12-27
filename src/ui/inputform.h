/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_INPUTFORM_H
#define REMORA_INPUTFORM_H

#include "formsummary.h"

#include <QWidget>

class KConfigGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QSpinBox;


/** Keyboard and mouse of the remote desktop. The fields depend on the protocol. */
class InputForm : public QWidget
{
    Q_OBJECT

public:
    explicit InputForm(QWidget *parent = nullptr);

    void setProtocol(const QString &protocol);

    /** Reads the settings of the engine. */
    void load(const KConfigGroup &group);
    /** Writes them. A setting at its default, or of the other protocol, is removed. */
    void save(KConfigGroup &group) const;
    /** The settings that have an effect. */
    FormSummary::Lines summary() const;

private:
    bool isRdp() const;

    QString m_protocol;
    QFormLayout *m_layout = nullptr;
    QCheckBox *m_viewOnly = nullptr;
    QComboBox *m_keyboardLayout = nullptr; // RDP only
    QSpinBox *m_wheelSpeed = nullptr; // VNC only
};


#endif // REMORA_INPUTFORM_H

