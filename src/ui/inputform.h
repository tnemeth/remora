/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    inputform.h
 *  \brief   Page of the server settings about the keyboard and the mouse.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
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


/**
 *  \brief Keyboard and mouse of the remote desktop.
 *
 *      The fields depend on the protocol.
 */
class InputForm : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the page, with the fields of RDP.
     *
     * @param parent  owner of this widget
     */
    explicit InputForm(QWidget *parent = nullptr);

    /**
     *  \brief Shows the fields of a protocol and hides the others.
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
     *  \brief Tells which protocol the page is for.
     *
     * @return  whether it is RDP, otherwise it is VNC
     */
    bool isRdp() const;

    QString m_protocol;                    /*!< URL scheme of the current protocol.                 */
    QFormLayout *m_layout = nullptr;       /*!< Rows of the page.                                   */
    QCheckBox *m_viewOnly = nullptr;       /*!< Whether to send neither the keyboard nor the mouse. */
    QComboBox *m_keyboardLayout = nullptr; /*!< Keyboard layout, RDP only.                          */
    QSpinBox *m_wheelSpeed = nullptr;      /*!< Speed of the mouse wheel, VNC only.                 */
};


#endif // REMORA_INPUTFORM_H

