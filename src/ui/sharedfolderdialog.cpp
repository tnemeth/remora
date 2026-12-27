/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sharedfolderdialog.cpp
 *  \brief   Content of the dialog that chooses the folder to share.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-25
 */

#include "sharedfolderdialog.h"

#include "sharedfolderfield.h"
#include "wrappedtext.h"

#include <KLocalizedString>

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>


SharedFolderDialog::SharedFolderDialog(const QString &folder, const QString &rememberedFolder, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(i18nc("@title:window", "Share Folder"));

    m_folder = new SharedFolderField(this);
    m_folder->setObjectName(QStringLiteral("sharedFolder"));
    m_folder->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    // A long path must not widen the window
    m_folder->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_folder->setMinimumContentsLength(25);
    m_folder->setFolder(folder);

    m_remember = new QCheckBox(i18nc("@option:check", "Remember for this server"), this);
    m_remember->setObjectName(QStringLiteral("rememberFolder"));
    m_remember->setToolTip(i18nc("@info:tooltip", "Otherwise, this choice only lasts until the end of the session."));
    // Tells whether the next sessions share the folder shown, until the user decides
    m_remember->setChecked(folder == rememberedFolder);
    const auto follow = connect(m_folder, &SharedFolderField::folderChanged, this, [this, rememberedFolder](const QString &chosen) {
        m_remember->setChecked(chosen == rememberedFolder);
    });
    connect(m_remember, &QCheckBox::clicked, this, [follow] {
        disconnect(follow);
    });

    auto *explanation = new QLabel(this);
    explanation->setObjectName(QStringLiteral("folderHint"));
    // Room for any choice
    for (const QString &choice : {QString(), SharedFolderField::RemovableDrives, QStringLiteral("/")}) {
        if (const QString text = accessTo(choice); text.size() > explanation->text().size()) {
            explanation->setText(text);
        }
    }
    connect(m_folder, &SharedFolderField::folderChanged, explanation, [explanation](const QString &chosen) {
        changeText(explanation, accessTo(chosen));
    });

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QFormLayout(this);
    layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    layout->addRow(i18nc("@label:listbox", "Shared folder:"), m_folder);
    layout->addRow(QString(), m_remember);
    layout->addRow(explanation);
    layout->addRow(buttons);
    fitToExplanation(this, explanation);
    explanation->setText(accessTo(folder));
}


QString SharedFolderDialog::accessTo(const QString &folder)
{
    if (folder.isEmpty()) {
        return i18nc("@info", "The remote desktop cannot see the files of this computer.");
    }
    if (folder == SharedFolderField::RemovableDrives) {
        return i18nc("@info", "The remote desktop can read and change the files of these drives.");
    }
    return i18nc("@info", "The remote desktop can read and change the files of this folder.");
}


QString SharedFolderDialog::folder() const
{
    return m_folder->folder();
}


bool SharedFolderDialog::isRemembered() const
{
    return m_remember->isChecked();
}

