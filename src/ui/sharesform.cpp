/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sharesform.cpp
 *  \brief   Fields of the page about the shares, and their settings in the engine.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "sharesform.h"

#include "remotefiles.h"
#include "sharedfolderdialog.h"
#include "sharedfolderfield.h"
#include "wrappedtext.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>

#include <algorithm>
#include <initializer_list>

// "sound", as the RDP plugin reads it. The window cannot link to the plugin.
static constexpr int SoundHere = 0;  /*!< On this computer, the default. */
static constexpr int SoundThere = 1; /*!< On the remote computer.        */
static constexpr int NoSound = 2;    /*!< Nowhere.                       */


SharesForm::SharesForm(QWidget *parent)
    : QWidget(parent)
{
    m_clipboard = new QCheckBox(i18nc("@option:check", "Share the clipboard"), this);
    m_clipboard->setObjectName(QStringLiteral("clipboard"));
    m_clipboard->setChecked(true);
    m_clipboard->setToolTip(i18nc("@info:tooltip", "What you copy on one side can be pasted on the other. View only sessions never share it."));

    m_selection = new QCheckBox(i18nc("@option:check", "Also share the selected text (middle button)"), this);
    m_selection->setObjectName(QStringLiteral("selection"));
    m_selection->setToolTip(i18nc("@info:tooltip",
                                  "Selecting text on this computer replaces the clipboard of the remote desktop. "
                                  "What the remote desktop copies can be pasted here with the middle button."));

    m_blockPasswords = new QCheckBox(i18nc("@option:check", "Except passwords from password managers"), this);
    m_blockPasswords->setObjectName(QStringLiteral("blockPasswords"));
    m_blockPasswords->setToolTip(i18nc("@info:tooltip", "Only works with the password managers that mark what they copy, such as KeePassXC."));

    m_folder = new SharedFolderField(this);
    m_folder->setObjectName(QStringLiteral("sharedFolder"));
    m_folder->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    // A long path must not widen the window
    m_folder->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_folder->setMinimumContentsLength(25);
    m_folderHint = new QLabel(this);
    m_folderHint->setObjectName(QStringLiteral("folderHint"));
    m_folderHint->setWordWrap(true);
    // The whole width of the form: by default, a text with word wrap stays narrow and has more lines
    QSizePolicy policy = m_folderHint->sizePolicy();
    policy.setHorizontalPolicy(QSizePolicy::Expanding);
    m_folderHint->setSizePolicy(policy);
    keepOnlyItsLines(m_folderHint);

    m_sound = new QComboBox(this);
    m_sound->setObjectName(QStringLiteral("sound"));
    m_sound->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_sound->addItem(i18nc("@item:inlistbox sound", "On this computer"), SoundHere);
    m_sound->addItem(i18nc("@item:inlistbox sound", "On the remote computer"), SoundThere);
    m_sound->addItem(i18nc("@item:inlistbox sound", "None"), NoSound);
    m_sound->setToolTip(i18nc("@info:tooltip", "Where the sound of the remote desktop is played."));
    m_microphone = new QCheckBox(i18nc("@option:check", "Let the remote desktop use the microphone"), this);
    m_microphone->setObjectName(QStringLiteral("microphone"));
    m_microphone->setToolTip(i18nc("@info:tooltip", "The programs of the remote desktop can then listen to you, for example for a call."));
    m_printers = new QCheckBox(i18nc("@option:check", "Let the remote desktop use the printers"), this);
    m_printers->setObjectName(QStringLiteral("printers"));
    m_printers->setToolTip(i18nc("@info:tooltip", "The remote desktop sees all the printers of this computer and can print on them, if the server allows it."));

    m_filesAccount = new QLineEdit(this);
    m_filesAccount->setObjectName(QStringLiteral("filesAccount"));
    m_filesAccount->setPlaceholderText(i18nc("@info:placeholder", "Asked the first time"));
    m_filesPort = new QSpinBox(this);
    m_filesPort->setObjectName(QStringLiteral("filesPort"));
    m_filesPort->setRange(1, 65535);
    m_filesPort->setValue(RemoteFiles::DefaultPort);
    for (QWidget *field : {static_cast<QWidget *>(m_filesAccount), static_cast<QWidget *>(m_filesPort)}) {
        field->setToolTip(i18nc("@info:tooltip",
                                "The “Open Files” button of a session opens the files of the server with SSH. "
                                "With an SSH tunnel, it uses the account and the port of the tunnel."));
    }

    m_layout = new QFormLayout(this);
    m_layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    m_layout->addRow(i18nc("@label", "Clipboard:"), m_clipboard);
    m_layout->addRow(QString(), m_selection);
    m_layout->addRow(QString(), m_blockPasswords);
    m_layout->addRow(i18nc("@label:listbox", "Shared folder:"), m_folder);
    m_layout->addRow(QString(), m_folderHint);
    m_layout->addRow(i18nc("@label:listbox", "Sound:"), m_sound);
    m_layout->addRow(QString(), m_microphone);
    m_layout->addRow(i18nc("@label", "Printers:"), m_printers);
    m_layout->addRow(i18nc("@label:textbox", "SSH account for files:"), m_filesAccount);
    m_layout->addRow(i18nc("@label:spinbox", "SSH port for files:"), m_filesPort);

    connect(m_folder, &SharedFolderField::folderChanged, this, &SharesForm::updateFolderHint);
    updateFolderHint();

    m_selection->setEnabled(m_clipboard->isChecked());
    connect(m_clipboard, &QCheckBox::toggled, m_selection, &QWidget::setEnabled);
    m_blockPasswords->setEnabled(m_clipboard->isChecked());
    connect(m_clipboard, &QCheckBox::toggled, m_blockPasswords, &QWidget::setEnabled);
    setProtocol(QStringLiteral("rdp"));
}


void SharesForm::setProtocol(const QString &protocol)
{
    m_protocol = protocol;
    for (QWidget *field : std::initializer_list<QWidget *>{m_folder, m_folderHint, m_sound, m_microphone, m_printers}) {
        m_layout->setRowVisible(field, isRdp());
    }
    m_layout->setRowVisible(m_filesAccount, !isRdp());
    m_layout->setRowVisible(m_filesPort, !isRdp());
}


void SharesForm::updateFolderHint()
{
    changeText(m_folderHint, SharedFolderDialog::accessTo(m_folder->folder()));
}


void SharesForm::setTunnelUsed(bool used)
{
    m_tunnelUsed = used;
    m_filesAccount->setEnabled(!used);
    m_filesPort->setEnabled(!used);
}


void SharesForm::load(const KConfigGroup &group)
{
    m_clipboard->setChecked(group.readEntry("clipboardSharing", true));
    m_selection->setChecked(group.readEntry("selectionSharing", false));
    m_blockPasswords->setChecked(group.readEntry("dont_copy_passwords", false));
    m_folder->setFolder(group.readEntry("shareMedia", QString()));
    m_sound->setCurrentIndex(std::max(0, m_sound->findData(group.readEntry("sound", SoundHere))));
    m_microphone->setChecked(group.readEntry("microphone", false));
    m_printers->setChecked(group.readEntry("sharePrinters", false));
    m_filesAccount->setText(group.readEntry("filesAccount", QString()));
    m_filesPort->setValue(group.readEntry("filesPort", RemoteFiles::DefaultPort));
    setTunnelUsed(group.readEntry("use_ssh_tunnel", false));
}


void SharesForm::save(KConfigGroup &group) const
{
    for (const char *key : {"clipboardSharing",
                            "selectionSharing",
                            "dont_copy_passwords",
                            "shareMedia",
                            "sound",
                            "microphone",
                            "sharePrinters",
                            "filesAccount",
                            "filesPort"}) {
        group.deleteEntry(key);
    }

    if (!m_clipboard->isChecked()) {
        group.writeEntry("clipboardSharing", false);
    }
    if (m_selection->isChecked()) {
        group.writeEntry("selectionSharing", true);
    }
    // Kept without the clipboard, so that sharing it again does not send passwords
    if (m_blockPasswords->isChecked()) {
        group.writeEntry("dont_copy_passwords", true);
    }
    if (!isRdp()) {
        // Kept with a tunnel, to find them again without it
        if (const QString account = m_filesAccount->text().trimmed(); !account.isEmpty()) {
            group.writeEntry("filesAccount", account);
        }
        if (m_filesPort->value() != RemoteFiles::DefaultPort) {
            group.writeEntry("filesPort", m_filesPort->value());
        }
        return;
    }
    if (const QString folder = m_folder->folder(); !folder.isEmpty()) {
        group.writeEntry("shareMedia", folder);
    }
    if (const int sound = m_sound->currentData().toInt(); sound != SoundHere) {
        group.writeEntry("sound", sound);
    }
    if (m_microphone->isChecked()) {
        group.writeEntry("microphone", true);
    }
    if (m_printers->isChecked()) {
        group.writeEntry("sharePrinters", true);
    }
}


FormSummary::Lines SharesForm::summary() const
{
    using FormSummary::line;
    FormSummary::Lines lines{line(m_clipboard)};
    if (m_clipboard->isChecked()) {
        lines.append(line(m_selection, FormSummary::Level::Detail));
        lines.append(line(m_blockPasswords, FormSummary::Level::Detail));
    }
    if (isRdp()) {
        lines.append(line(m_folder, m_folder->currentText()));
        lines.append(line(m_sound, m_sound->currentText()));
        lines.append(line(m_microphone));
        lines.append(line(m_printers));
        return lines;
    }
    if (!m_tunnelUsed) {
        lines.append(line(m_filesAccount, FormSummary::text(m_filesAccount, m_filesAccount->placeholderText())));
        lines.append(line(m_filesPort, m_filesPort->text(), FormSummary::Level::Detail));
    }
    return lines;
}


bool SharesForm::isRdp() const
{
    return m_protocol == QLatin1String("rdp");
}

