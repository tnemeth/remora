/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_SHARESFORM_H
#define REMORA_SHARESFORM_H

#include "formsummary.h"

#include <QWidget>

class KConfigGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QSpinBox;
class SharedFolderField;


/** What this computer shares with the remote desktop. The fields depend on the protocol. */
class SharesForm : public QWidget
{
    Q_OBJECT

public:
    explicit SharesForm(QWidget *parent = nullptr);

    void setProtocol(const QString &protocol);
    /** An SSH tunnel has its own account, which then also gives access to the files. */
    void setTunnelUsed(bool used);

    /** Reads the settings of the engine. */
    void load(const KConfigGroup &group);
    /** Writes them. A setting at its default, or of the other protocol, is removed. */
    void save(KConfigGroup &group) const;
    /** The settings that have an effect. */
    FormSummary::Lines summary() const;

private:
    bool isRdp() const;
    void updateFolderHint();

    QString m_protocol;
    QFormLayout *m_layout = nullptr;
    QCheckBox *m_clipboard = nullptr;
    QCheckBox *m_selection = nullptr;
    QCheckBox *m_blockPasswords = nullptr;
    SharedFolderField *m_folder = nullptr; // RDP only
    QLabel *m_folderHint = nullptr; // RDP only
    QComboBox *m_sound = nullptr; // RDP only
    QCheckBox *m_microphone = nullptr; // RDP only
    QCheckBox *m_printers = nullptr; // RDP only
    QLineEdit *m_filesAccount = nullptr; // VNC only
    QSpinBox *m_filesPort = nullptr; // VNC only
    bool m_tunnelUsed = false;
};


#endif // REMORA_SHARESFORM_H

