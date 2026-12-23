/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "machinedetails.h"

#include "model/machine.h"

#include <KLocalizedString>

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

static QLabel *createValue(QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    label->setWordWrap(true);
    return label;
}

MachineDetails::MachineDetails(const QList<QList<QAction *>> &actionGroups, QWidget *parent)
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

    auto *buttons = new QHBoxLayout;
    for (const QList<QAction *> &actions : actionGroups) {
        if (buttons->count() > 0) {
            auto *line = new QFrame(content);
            line->setFrameStyle(QFrame::VLine | QFrame::Sunken);
            buttons->addWidget(line);
        }
        for (QAction *action : actions) {
            auto *button = new QToolButton(content);
            button->setDefaultAction(action);
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            button->setAutoRaise(true);
            buttons->addWidget(button);
        }
    }
    buttons->addStretch();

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

    auto *layout = new QVBoxLayout(content);
    layout->addWidget(m_name);
    layout->addLayout(buttons);
    layout->addWidget(general);
    layout->addStretch();
    setWidget(content);
}

QSize MachineDetails::minimumSizeHint() const
{
    const int width = widget()->minimumSizeHint().width() + verticalScrollBar()->sizeHint().width();
    return {width, QScrollArea::minimumSizeHint().height()};
}

void MachineDetails::showMachine(const Machine &machine)
{
    m_name->setText(machine.name);
    m_protocol->setText(machine.protocol.toUpper());
    m_address->setText(machine.address);
    m_port->setText(QString::number(machine.port > 0 ? machine.port : Machine::defaultPort(machine.protocol)));
    m_account->setText(machine.account.isEmpty() ? i18nc("@info account of a machine", "Asked when connecting") : machine.account);
}
