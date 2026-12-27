/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    inputform.cpp
 *  \brief   Fields of the page about the keyboard and the mouse, and their settings in the
 *           engine.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "inputform.h"

#include "rdpkeyboard.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QSpinBox>

// The limits of the VNC plugin, which the window cannot link to
static constexpr int DefaultWheelSpeed = 1;   /*!< Normal speed of the wheel.  */
static constexpr int MaximumWheelSpeed = 128; /*!< Highest speed of the wheel. */


InputForm::InputForm(QWidget *parent)
    : QWidget(parent)
{
    m_keyboardLayout = new QComboBox(this);
    m_keyboardLayout->setObjectName(QStringLiteral("keyboardLayout"));
    m_keyboardLayout->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_keyboardLayout->setToolTip(i18nc("@info:tooltip", "The keyboard layout that the remote desktop uses to read the keys you press."));
    RdpKeyboard::fillComboBox(m_keyboardLayout);
    RdpKeyboard::setCurrentLayout(m_keyboardLayout, RdpKeyboard::AutoLayout);

    m_wheelSpeed = new QSpinBox(this);
    m_wheelSpeed->setObjectName(QStringLiteral("wheelSpeed"));
    m_wheelSpeed->setRange(DefaultWheelSpeed, MaximumWheelSpeed);
    m_wheelSpeed->setSuffix(i18nc("@item:valuesuffix the wheel is this many times faster", " ×"));
    m_wheelSpeed->setToolTip(i18nc("@info:tooltip", "Increase it if the mouse wheel scrolls too slowly in the remote desktop."));

    m_viewOnly = new QCheckBox(i18nc("@option:check", "View only"), this);
    m_viewOnly->setObjectName(QStringLiteral("viewOnly"));
    m_viewOnly->setToolTip(i18nc("@info:tooltip", "The remote desktop gets neither the keyboard nor the mouse. The clipboard is not shared either."));

    m_layout = new QFormLayout(this);
    m_layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    m_layout->addRow(i18nc("@label:listbox", "Keyboard layout:"), m_keyboardLayout);
    m_layout->addRow(i18nc("@label:spinbox", "Mouse wheel speed:"), m_wheelSpeed);
    m_layout->addRow(QString(), m_viewOnly);

    setProtocol(QStringLiteral("rdp"));
}


void InputForm::setProtocol(const QString &protocol)
{
    m_protocol = protocol;
    m_layout->setRowVisible(m_keyboardLayout, isRdp());
    m_layout->setRowVisible(m_wheelSpeed, !isRdp());
}


void InputForm::load(const KConfigGroup &group)
{
    RdpKeyboard::setCurrentLayout(m_keyboardLayout, group.readEntry("keyboardLayout", RdpKeyboard::AutoLayout));
    m_wheelSpeed->setValue(group.readEntry("scroll_multiplier", DefaultWheelSpeed));
    m_viewOnly->setChecked(group.readEntry("viewOnly", false));
}


void InputForm::save(KConfigGroup &group) const
{
    for (const char *key : {"keyboardLayout", "scroll_multiplier", "viewOnly"}) {
        group.deleteEntry(key);
    }

    if (m_viewOnly->isChecked()) {
        group.writeEntry("viewOnly", true);
    }
    if (isRdp()) {
        if (const int layout = RdpKeyboard::currentLayout(m_keyboardLayout); layout != RdpKeyboard::AutoLayout) {
            group.writeEntry("keyboardLayout", layout);
        }
    } else if (m_wheelSpeed->value() != DefaultWheelSpeed) {
        group.writeEntry("scroll_multiplier", m_wheelSpeed->value());
    }
}


FormSummary::Lines InputForm::summary() const
{
    using FormSummary::line;
    return {
        isRdp() ? line(m_keyboardLayout, m_keyboardLayout->currentText()) : line(m_wheelSpeed, m_wheelSpeed->text()),
        line(m_viewOnly),
    };
}


bool InputForm::isRdp() const
{
    return m_protocol == QLatin1String("rdp");
}

