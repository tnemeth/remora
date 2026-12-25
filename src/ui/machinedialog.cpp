/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "machinedialog.h"

#include "advancedform.h"
#include "displayform.h"
#include "inputform.h"
#include "problemlist.h"
#include "quickconnectdialog.h"
#include "securityform.h"
#include "sharesform.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpressionValidator>

#include <algorithm>

MachineDialog::MachineDialog(const Machine &machine, const QStringList &groups, const QStringList &takenNames, QWidget *parent)
    : KPageDialog(parent)
    , m_id(machine.id)
    , m_takenNames(takenNames)
{
    setWindowTitle(machine.name.isEmpty() ? i18nc("@title:window", "New Server") : i18nc("@title:window %1 is a server", "%1 – Settings", machine.name));
    setFaceType(KPageDialog::List);
    setStandardButtons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    KPageWidgetItem *general = addPage(createGeneralPage(groups), i18nc("@title:tab", "General"));
    general->setIcon(QIcon::fromTheme(QStringLiteral("computer")));
    m_display = new DisplayForm(this);
    KPageWidgetItem *display = addPage(m_display, i18nc("@title:tab", "Display"));
    display->setIcon(QIcon::fromTheme(QStringLiteral("video-display")));
    m_input = new InputForm(this);
    KPageWidgetItem *input = addPage(m_input, i18nc("@title:tab", "Keyboard and Mouse"));
    input->setIcon(QIcon::fromTheme(QStringLiteral("input-keyboard")));
    m_shares = new SharesForm(this);
    KPageWidgetItem *shares = addPage(m_shares, i18nc("@title:tab", "Shares"));
    shares->setIcon(QIcon::fromTheme(QStringLiteral("folder-network")));
    m_advanced = new AdvancedForm(this);
    KPageWidgetItem *advanced = addPage(m_advanced, i18nc("@title:tab", "Advanced"));
    advanced->setIcon(QIcon::fromTheme(QStringLiteral("configure")));
    connect(m_display, &DisplayForm::customQualityChanged, m_advanced, &AdvancedForm::setCustomQuality);
    connect(m_advanced, &AdvancedForm::tunnelChanged, m_shares, &SharesForm::setTunnelUsed);
    m_security = new SecurityForm(this);
    KPageWidgetItem *security = addPage(m_security, i18nc("@title:tab", "Security"));
    security->setIcon(QIcon::fromTheme(QStringLiteral("security-high")));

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

    connect(m_uri, &QLineEdit::textChanged, this, &MachineDialog::fillFromUri);
    connect(m_name, &QLineEdit::textChanged, this, &MachineDialog::updateProblems);
    connect(m_address, &QLineEdit::textChanged, this, &MachineDialog::updateProblems);
    connect(m_port, &QLineEdit::textChanged, this, &MachineDialog::updateProblems);
    connect(m_protocol, &QComboBox::currentIndexChanged, this, &MachineDialog::updateProtocol);
    updateProtocol();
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

void MachineDialog::loadSettings(const KConfigGroup &settings)
{
    m_display->load(settings);
    m_input->load(settings);
    m_shares->load(settings);
    m_advanced->load(settings);
    m_security->load(settings);
}

void MachineDialog::saveSettings(KConfigGroup &settings) const
{
    m_display->save(settings);
    m_input->save(settings);
    m_shares->save(settings);
    m_advanced->save(settings);
    m_security->save(settings);
}

QWidget *MachineDialog::createGeneralPage(const QStringList &groups)
{
    auto *page = new QWidget(this);

    m_uri = new QLineEdit(page);
    m_uri->setObjectName(QStringLiteral("uri"));
    m_uri->setPlaceholderText(i18nc("@info:placeholder", "protocol://[user@]server[:port]"));
    m_uri->setClearButtonEnabled(true);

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
    m_address->setPlaceholderText(i18nc("@info:placeholder", "Host name or IP address"));

    m_port = new QLineEdit(page);
    m_port->setObjectName(QStringLiteral("port"));
    m_port->setClearButtonEnabled(true);
    m_port->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[1-9][0-9]{0,4}")), m_port));

    m_account = new QLineEdit(page);
    m_account->setObjectName(QStringLiteral("account"));
    m_account->setPlaceholderText(i18nc("@info:placeholder", "Asked when connecting"));

    // Placeholders do not count in the width of a field
    int width = 0;
    for (const QLineEdit *field : {m_uri, m_group->lineEdit(), m_address, m_account}) {
        width = std::max(width, field->fontMetrics().horizontalAdvance(field->placeholderText()));
    }
    m_name->setMinimumWidth(width + 15 * m_name->fontMetrics().averageCharWidth());

    // Room for all the messages at once
    m_problems = new ProblemList(QStringLiteral("problems"), 9, page);

    auto *layout = new QFormLayout(page);
    // Some styles keep the fields at their minimum width
    layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    layout->addRow(i18nc("@label:textbox", "Fill from a URI:"), m_uri);
    layout->addRow(i18nc("@label:textbox", "Name:"), m_name);
    layout->addRow(i18nc("@label:listbox", "Group:"), m_group);
    layout->addRow(i18nc("@label:listbox", "Protocol:"), m_protocol);
    layout->addRow(i18nc("@label:textbox", "Host:"), m_address);
    layout->addRow(i18nc("@label:textbox", "Port:"), m_port);
    layout->addRow(i18nc("@label:textbox", "Account:"), m_account);
    layout->addRow(m_problems);
    return page;
}

void MachineDialog::fillFromUri()
{
    const QUrl url = QuickConnectDialog::parseAddress(m_uri->text());
    const int protocol = m_protocol->findData(url.scheme());
    if (url.isValid() && protocol >= 0) {
        m_protocol->setCurrentIndex(protocol);
        m_address->setText(url.host());
        m_port->setText(url.port() > 0 ? QString::number(url.port()) : QString());
        m_account->setText(url.userName());
    }
    updateProblems();
}

void MachineDialog::updateProblems()
{
    const Machine::Problems problems = machine().problems();
    QStringList messages;
    if (!m_uri->text().trimmed().isEmpty()) {
        const QUrl url = QuickConnectDialog::parseAddress(m_uri->text());
        if (!url.isValid() || !Machine::protocols().contains(url.scheme())) {
            // Only a hint: the fields below are what counts
            messages.append(i18nc("@info %1 is a list such as rdp, vnc",
                                  "The URI must have the form protocol://[user@]server[:port]. Supported protocols: %1",
                                  Machine::protocols().join(QLatin1String(", "))));
        }
    }
    // A field that was never filled is not a mistake yet
    if (problems.testFlag(Machine::NameMissing) && m_name->isModified()) {
        messages.append(i18nc("@info", "Give this server a name."));
    }
    const bool nameTaken = m_takenNames.contains(m_name->text().trimmed(), Qt::CaseInsensitive);
    if (nameTaken) {
        messages.append(i18nc("@info", "Another server already has this name."));
    }
    if (problems.testFlag(Machine::AddressInvalid) && m_address->isModified()) {
        messages.append(m_address->text().trimmed().isEmpty()
                            ? i18nc("@info", "Enter the host name or IP address of the server.")
                            : i18nc("@info", "The host must only be a name or an IP address. The port and the account have their own fields."));
    }
    if (problems.testFlag(Machine::PortInvalid)) {
        messages.append(i18nc("@info", "The port must be between 1 and 65535."));
    }
    m_problems->setProblems(messages);
    button(QDialogButtonBox::Ok)->setEnabled(!problems && !nameTaken);
}

void MachineDialog::updateProtocol()
{
    const QString protocol = m_protocol->currentData().toString();
    m_display->setProtocol(protocol);
    m_input->setProtocol(protocol);
    m_shares->setProtocol(protocol);
    m_advanced->setProtocol(protocol);
    m_security->setProtocol(protocol);
    const int port = Machine::defaultPort(protocol);
    m_port->setPlaceholderText(i18nc("@info:placeholder %1 is a port number", "Default (%1)", QString::number(port)));
}
