/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QScrollArea>

struct Machine;
class QLabel;

/** Shows the main settings of a machine. */
class MachineDetails : public QScrollArea
{
    Q_OBJECT

public:
    explicit MachineDetails(QWidget *parent = nullptr);

    void showMachine(const Machine &machine);

private:
    QLabel *m_name = nullptr;
    QLabel *m_protocol = nullptr;
    QLabel *m_address = nullptr;
    QLabel *m_port = nullptr;
    QLabel *m_account = nullptr;
};
