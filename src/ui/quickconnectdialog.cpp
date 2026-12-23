/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "quickconnectdialog.h"

#include "securityform.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KMessageBox>

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

QuickConnectDialog::QuickConnectDialog(const QStringList &protocols, QWidget *parent)
    : QDialog(parent)
    , m_protocols(protocols)
{
    setWindowTitle(i18nc("@title:window", "Quick Connection"));

    m_address = new QLineEdit(this);
    m_address->setPlaceholderText(i18nc("@info:placeholder", "protocol://[user@]server[:port]"));
    m_address->setClearButtonEnabled(true);
    m_address->setMinimumWidth(fontMetrics().averageCharWidth() * 50);
    m_security = new SecurityForm(this);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(i18nc("@action:button", "Connect"));
    buttons->button(QDialogButtonBox::Ok)->setIcon(QIcon::fromTheme(QStringLiteral("network-connect")));

    auto *layout = new QFormLayout(this);
    layout->addRow(i18nc("@label:textbox", "Address:"), m_address);
    layout->addRow(new QLabel(i18nc("@info %1 is a list such as rdp, vnc", "Supported protocols: %1", m_protocols.join(QLatin1String(", "))), this));
    layout->addRow(m_security);
    layout->addRow(buttons);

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
    if (!url().isValid()) {
        KMessageBox::error(this, i18nc("@info", "This address is not valid. Use the form protocol://[user@]server[:port], for example rdp://alice@192.168.1.10:3389."));
        return;
    }
    if (!m_protocols.contains(url().scheme())) {
        KMessageBox::error(this,
                           i18nc("@info",
                                 "Remora does not support the “%1” protocol. Supported protocols: %2",
                                 url().scheme(),
                                 m_protocols.join(QLatin1String(", "))));
        return;
    }
    QDialog::accept();
}
