/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    filesaccountdialog.cpp
 *  \brief   Content of the dialog that asks for the SSH account of a server.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-25
 */

#include "filesaccountdialog.h"

#include "remotefiles.h"
#include "wrappedtext.h"

#include <KLocalizedString>

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>


FilesAccountDialog::FilesAccountDialog(const QString &host, const QString &account, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(i18nc("@title:window", "Open Files"));

    auto *explanation = new QLabel(xi18nc("@info",
                                          "Your file manager will connect to the SSH server of <resource>%1</resource>.<nl/>"
                                          "This account is remembered. You can change it in the settings of the server.",
                                          host),
                                   this);

    m_account = new QLineEdit(account, this);
    m_account->setObjectName(QStringLiteral("filesAccount"));
    m_account->selectAll();
    m_port = new QSpinBox(this);
    m_port->setObjectName(QStringLiteral("filesPort"));
    m_port->setRange(1, 65535);
    m_port->setValue(RemoteFiles::DefaultPort);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const auto checkAccount = [this, buttons] {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!this->account().isEmpty());
    };
    connect(m_account, &QLineEdit::textChanged, this, checkAccount);
    checkAccount();

    auto *layout = new QFormLayout(this);
    layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    layout->addRow(explanation);
    layout->addRow(i18nc("@label:textbox", "SSH account:"), m_account);
    layout->addRow(i18nc("@label:spinbox", "SSH port:"), m_port);
    layout->addRow(buttons);
    fitToExplanation(this, explanation);
}


QString FilesAccountDialog::account() const
{
    return m_account->text().trimmed();
}


int FilesAccountDialog::port() const
{
    return m_port->value();
}

