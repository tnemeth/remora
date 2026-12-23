/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "machinedetails.h"

#include "model/machine.h"

#include <KLocalizedString>

#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QVBoxLayout>

static QLabel *createValue(QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    label->setWordWrap(true);
    return label;
}

MachineDetails::MachineDetails(QWidget *parent)
    : QScrollArea(parent)
{
    setWidgetResizable(true);
    setFrameStyle(QFrame::NoFrame);

    auto *content = new QWidget(this);
    m_name = createValue(content);
    QFont font = m_name->font();
    font.setPointSizeF(font.pointSizeF() * 1.4);
    font.setBold(true);
    m_name->setFont(font);

    auto *general = new QGroupBox(i18nc("@title:group", "General"), content);
    m_protocol = createValue(general);
    m_address = createValue(general);
    m_port = createValue(general);
    m_account = createValue(general);
    auto *generalLayout = new QFormLayout(general);
    generalLayout->addRow(i18nc("@label", "Protocol:"), m_protocol);
    generalLayout->addRow(i18nc("@label", "Address:"), m_address);
    generalLayout->addRow(i18nc("@label", "Port:"), m_port);
    generalLayout->addRow(i18nc("@label", "Account:"), m_account);

    auto *preview = new QGroupBox(i18nc("@title:group", "Preview"), content);
    auto *noPreview = new QLabel(i18nc("@info", "No preview yet"), preview);
    noPreview->setAlignment(Qt::AlignCenter);
    noPreview->setEnabled(false);
    noPreview->setMinimumSize(200, 120);
    auto *previewLayout = new QVBoxLayout(preview);
    previewLayout->addWidget(noPreview);

    auto *layout = new QGridLayout(content);
    layout->addWidget(m_name, 0, 0, 1, 2);
    layout->addWidget(general, 1, 0);
    layout->addWidget(preview, 1, 1);
    layout->setColumnStretch(0, 1);
    layout->setRowStretch(2, 1);
    setWidget(content);
}

void MachineDetails::showMachine(const Machine &machine)
{
    m_name->setText(machine.name);
    m_protocol->setText(machine.protocol.toUpper());
    m_address->setText(machine.address);
    m_port->setText(QString::number(machine.port > 0 ? machine.port : Machine::defaultPort(machine.protocol)));
    m_account->setText(machine.account.isEmpty() ? i18nc("@info account of a machine", "Asked when connecting") : machine.account);
}
