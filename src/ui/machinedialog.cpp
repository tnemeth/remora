/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "machinedialog.h"

#include <KLocalizedString>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpressionValidator>

MachineDialog::MachineDialog(const Machine &machine, const QStringList &groups, QWidget *parent)
    : KPageDialog(parent)
    , m_id(machine.id)
{
    setWindowTitle(machine.name.isEmpty() ? i18nc("@title:window", "New Machine") : i18nc("@title:window %1 is a machine", "%1 – Settings", machine.name));
    setFaceType(KPageDialog::Auto); // A list of pages, once there are several
    setStandardButtons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    KPageWidgetItem *general = addPage(createGeneralPage(groups), i18nc("@title:tab", "General"));
    general->setIcon(QIcon::fromTheme(QStringLiteral("computer")));

    m_name->setText(machine.name);
    m_group->setCurrentText(machine.group);
    if (const int index = m_protocol->findData(machine.protocol); index >= 0) {
        m_protocol->setCurrentIndex(index);
    }
    m_address->setText(machine.address);
    if (machine.port != 0) {
        m_port->setText(QString::number(machine.port));
    }
    m_account->setText(machine.account);

    connect(m_name, &QLineEdit::textChanged, this, &MachineDialog::updateProblems);
    connect(m_address, &QLineEdit::textChanged, this, &MachineDialog::updateProblems);
    connect(m_port, &QLineEdit::textChanged, this, &MachineDialog::updateProblems);
    connect(m_protocol, &QComboBox::currentIndexChanged, this, &MachineDialog::updateDefaultPort);
    updateDefaultPort();
    updateProblems();
    m_name->setFocus();
}

Machine MachineDialog::machine() const
{
    return Machine{
        .id = m_id,
        .name = m_name->text().trimmed(),
        .group = m_group->currentText().trimmed(),
        .protocol = m_protocol->currentData().toString(),
        .address = m_address->text().trimmed(),
        // Empty for the default port
        .port = m_port->text().toInt(),
        .account = m_account->text().trimmed(),
    };
}

QWidget *MachineDialog::createGeneralPage(const QStringList &groups)
{
    auto *page = new QWidget(this);

    m_name = new QLineEdit(page);
    m_name->setObjectName(QStringLiteral("name"));

    m_group = new QComboBox(page);
    m_group->setObjectName(QStringLiteral("group"));
    m_group->setEditable(true);
    m_group->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_group->addItem(QString());
    m_group->addItems(groups);
    m_group->lineEdit()->setPlaceholderText(i18nc("@info:placeholder", "None, or the name of a group"));

    m_protocol = new QComboBox(page);
    m_protocol->setObjectName(QStringLiteral("protocol"));
    const QStringList protocols = Machine::protocols();
    for (const QString &protocol : protocols) {
        m_protocol->addItem(protocol.toUpper(), protocol);
    }

    m_address = new QLineEdit(page);
    m_address->setObjectName(QStringLiteral("address"));
    m_address->setPlaceholderText(i18nc("@info:placeholder", "Server name or IP address"));

    m_port = new QLineEdit(page);
    m_port->setObjectName(QStringLiteral("port"));
    m_port->setClearButtonEnabled(true);
    m_port->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[1-9][0-9]{0,4}")), m_port));

    m_account = new QLineEdit(page);
    m_account->setObjectName(QStringLiteral("account"));
    m_account->setPlaceholderText(i18nc("@info:placeholder", "Asked when connecting"));

    m_problems = new QLabel(page);
    m_problems->setObjectName(QStringLiteral("problems"));
    m_problems->setWordWrap(true);

    auto *layout = new QFormLayout(page);
    // Some styles keep the fields at their minimum width
    layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    layout->addRow(i18nc("@label:textbox", "Name:"), m_name);
    layout->addRow(i18nc("@label:listbox", "Group:"), m_group);
    layout->addRow(i18nc("@label:listbox", "Protocol:"), m_protocol);
    layout->addRow(i18nc("@label:textbox", "Address:"), m_address);
    layout->addRow(i18nc("@label:textbox", "Port:"), m_port);
    layout->addRow(i18nc("@label:textbox", "Account:"), m_account);
    layout->addRow(m_problems);
    return page;
}

void MachineDialog::updateProblems()
{
    const Machine::Problems problems = machine().problems();
    QStringList messages;
    // A field that was never filled is not a mistake yet
    if (problems.testFlag(Machine::NameMissing) && m_name->isModified()) {
        messages.append(i18nc("@info", "Give this machine a name."));
    }
    if (problems.testFlag(Machine::AddressInvalid) && m_address->isModified()) {
        messages.append(m_address->text().trimmed().isEmpty()
                            ? i18nc("@info", "Enter the address of the server.")
                            : i18nc("@info", "The address must only be a server name or an IP address. The port and the account have their own fields."));
    }
    if (problems.testFlag(Machine::PortInvalid)) {
        messages.append(i18nc("@info", "The port must be between 1 and 65535."));
    }
    m_problems->setText(messages.join(QLatin1Char('\n')));
    button(QDialogButtonBox::Ok)->setEnabled(!problems);
}

void MachineDialog::updateDefaultPort()
{
    const int port = Machine::defaultPort(m_protocol->currentData().toString());
    m_port->setPlaceholderText(i18nc("@info:placeholder %1 is a port number", "Default (%1)", QString::number(port)));
}
