/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "securityform.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QComboBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>

// Values of "serverVerification", the same in the RDP and VNC settings
static constexpr int AskIfUnknown = 0;
static constexpr int RefuseIfUnknown = 1;
static constexpr int ChosenAuthorityOnly = 2;

static void saveChoice(KConfigGroup &group, const char *key, const QVariant &choice)
{
    if (choice.isValid()) {
        group.writeEntry(key, choice);
    } else {
        group.deleteEntry(key);
    }
}

SecurityForm::SecurityForm(QWidget *parent)
    : QGroupBox(i18nc("@title:group", "Security"), parent)
{
    m_encryption = new QComboBox(this);
    m_encryption->setObjectName(QStringLiteral("encryption"));
    m_encryption->addItem(i18nc("@item:inlistbox", "Default: required for RDP, optional for VNC"));
    m_encryption->addItem(i18nc("@item:inlistbox encryption", "Required, with a certificate"), true);
    m_encryption->addItem(i18nc("@item:inlistbox encryption", "Optional"), false);

    m_verification = new QComboBox(this);
    m_verification->setObjectName(QStringLiteral("verification"));
    m_verification->addItem(i18nc("@item:inlistbox", "Default: ask for RDP, refuse for VNC"));
    m_verification->addItem(i18nc("@item:inlistbox unknown certificate", "Ask (RDP only)"), AskIfUnknown);
    m_verification->addItem(i18nc("@item:inlistbox unknown certificate", "Refuse"), RefuseIfUnknown);
    m_verification->addItem(i18nc("@item:inlistbox", "Only accept the authority below"), ChosenAuthorityOnly);

    m_authority = new QLineEdit(this);
    m_authority->setObjectName(QStringLiteral("authority"));
    m_authority->setPlaceholderText(i18nc("@info:placeholder", "Certificate file (PEM)"));
    auto *browseButton = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")), i18nc("@action:button", "Choose…"), this);
    auto *authorityRow = new QHBoxLayout;
    authorityRow->addWidget(m_authority);
    authorityRow->addWidget(browseButton);

    auto *layout = new QFormLayout(this);
    layout->addRow(i18nc("@label:listbox", "Encryption:"), m_encryption);
    layout->addRow(i18nc("@label:listbox", "Unknown certificate:"), m_verification);
    layout->addRow(i18nc("@label:textbox", "Authority:"), authorityRow);

    const auto updateAuthority = [this, browseButton] {
        const bool enabled = m_verification->currentData() == QVariant(ChosenAuthorityOnly);
        m_authority->setEnabled(enabled);
        browseButton->setEnabled(enabled);
    };
    connect(m_verification, &QComboBox::currentIndexChanged, this, updateAuthority);
    connect(browseButton, &QPushButton::clicked, this, &SecurityForm::chooseAuthority);
    updateAuthority();
}

void SecurityForm::save(KConfigGroup &group) const
{
    saveChoice(group, "requireEncryption", m_encryption->currentData());
    saveChoice(group, "serverVerification", m_verification->currentData());
    saveChoice(group, "certificateAuthority", m_authority->isEnabled() ? QVariant(m_authority->text().trimmed()) : QVariant());
}

void SecurityForm::chooseAuthority()
{
    const QString file = QFileDialog::getOpenFileName(this,
                                                      i18nc("@title:window", "Choose a Certificate Authority"),
                                                      m_authority->text(),
                                                      i18nc("@item:inlistbox file type", "Certificates (*.pem *.crt *.cer);;All files (*)"));
    if (!file.isEmpty()) {
        m_authority->setText(file);
    }
}
