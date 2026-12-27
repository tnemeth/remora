/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    quickconnectdialog.cpp
 *  \brief   Content of the window to connect to any server, and check of its address.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "quickconnectdialog.h"

#include "securityform.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KMessageBox>

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>


QuickConnectDialog::QuickConnectDialog(const QStringList &protocols, QWidget *parent)
    : QDialog(parent)
    , m_protocols(protocols)
{
    setWindowTitle(i18nc("@title:window", "Quick Connect"));

    m_address = new QLineEdit(this);
    m_address->setObjectName(QStringLiteral("quickAddress"));
    m_address->setPlaceholderText(i18nc("@info:placeholder", "protocol://[user@]server[:port]"));
    m_address->setClearButtonEnabled(true);
    m_address->setMinimumWidth(fontMetrics().averageCharWidth() * 50);
    auto *securityBox = new QGroupBox(i18nc("@title:group", "Security"), this);
    m_security = new SecurityForm(securityBox);
    auto *securityLayout = new QVBoxLayout(securityBox);
    securityLayout->setContentsMargins({});
    securityLayout->addWidget(m_security);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(i18nc("@action:button", "Connect"));
    buttons->button(QDialogButtonBox::Ok)->setIcon(QIcon::fromTheme(QStringLiteral("network-connect")));

    auto *layout = new QFormLayout(this);
    layout->addRow(i18nc("@label:textbox", "Address:"), m_address);
    layout->addRow(new QLabel(i18nc("@info %1 is a list such as rdp, vnc", "Supported protocols: %1", m_protocols.join(QLatin1String(", "))), this));
    layout->addRow(securityBox);
    layout->addRow(buttons);

    // The security settings depend on the protocol
    const auto updateSecurity = [this] {
        const bool known = m_protocols.contains(url().scheme());
        if (known) {
            m_security->setProtocol(url().scheme());
        }
        m_security->setEnabled(known);
    };
    connect(m_address, &QLineEdit::textChanged, this, updateSecurity);
    updateSecurity();
    connect(buttons, &QDialogButtonBox::accepted, this, &QuickConnectDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QuickConnectDialog::reject);
    m_address->setFocus();
}


QUrl QuickConnectDialog::parseAddress(const QString &address)
{
    const QUrl url(address.trimmed());
    const bool hasPath = !url.path().isEmpty() && url.path() != QLatin1String("/");
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty() || hasPath) {
        return {};
    }
    return url;
}


QString QuickConnectDialog::problem(const QString &address, const QStringList &protocols)
{
    const QUrl url = parseAddress(address);
    if (!url.isValid()) {
        return i18nc("@info", "This address is not valid. Use the form protocol://[user@]server[:port], for example rdp://alice@192.168.1.10:3389.");
    }
    if (!protocols.contains(url.scheme())) {
        return i18nc("@info",
                     "Remora does not support the “%1” protocol. Supported protocols: %2",
                     url.scheme(),
                     protocols.join(QLatin1String(", ")));
    }
    return {};
}


QUrl QuickConnectDialog::url() const
{
    return parseAddress(m_address->text());
}


void QuickConnectDialog::saveSecurity(KConfigGroup &group) const
{
    m_security->save(group);
}


void QuickConnectDialog::accept()
{
    const QString message = problem(m_address->text(), m_protocols);
    if (!message.isEmpty()) {
        KMessageBox::error(this, message);
        return;
    }
    QDialog::accept();
}

