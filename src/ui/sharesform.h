/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sharesform.h
 *  \brief   Page of the server settings about the clipboard, files, sound and devices.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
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


/**
 *  \brief What this computer shares with the remote desktop.
 *
 *      The fields depend on the protocol.
 */
class SharesForm : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the page, with the fields of RDP.
     *
     * @param parent  owner of this widget
     */
    explicit SharesForm(QWidget *parent = nullptr);

    /**
     *  \brief Shows the fields of a protocol and hides the others.
     *
     * @param protocol  URL scheme of the protocol, see Machine::protocols()
     */
    void setProtocol(const QString &protocol);

    /**
     *  \brief Tells whether the connection uses an SSH tunnel.
     *
     *      An SSH tunnel has its own account, which then also gives access to the files.
     *
     * @param used  whether there is a tunnel
     */
    void setTunnelUsed(bool used);

    /**
     *  \brief Reads the settings of the engine.
     *
     * @param group  settings of a machine
     */
    void load(const KConfigGroup &group);

    /**
     *  \brief Writes the settings of the engine.
     *
     *      A setting at its default, or of the other protocol, is removed.
     *
     * @param group  settings of a machine
     */
    void save(KConfigGroup &group) const;

    /**
     *  \brief Describes the settings that have an effect.
     *
     * @return  the labels and values, in the order of the page
     */
    FormSummary::Lines summary() const;

private:
    /**
     *  \brief Tells which protocol the page is for.
     *
     * @return  whether it is RDP, otherwise it is VNC
     */
    bool isRdp() const;

    /**
     *  \brief Explains what the remote desktop can do with the shared folder.
     */
    void updateFolderHint();

    QString m_protocol;                    /*!< URL scheme of the current protocol.                 */
    QFormLayout *m_layout = nullptr;       /*!< Rows of the page.                                   */
    QCheckBox *m_clipboard = nullptr;      /*!< Whether to share the clipboard.                     */
    QCheckBox *m_selection = nullptr;      /*!< Whether to share the selected text.                 */
    QCheckBox *m_blockPasswords = nullptr; /*!< Whether to keep the passwords of password managers. */
    SharedFolderField *m_folder = nullptr; /*!< Shared folder, RDP only.                            */
    QLabel *m_folderHint = nullptr;        /*!< What the remote desktop can do with it, RDP only.   */
    QComboBox *m_sound = nullptr;          /*!< Where the sound is played, RDP only.                */
    QCheckBox *m_microphone = nullptr;     /*!< Whether to share the microphone, RDP only.          */
    QCheckBox *m_printers = nullptr;       /*!< Whether to share the printers, RDP only.            */
    QLineEdit *m_filesAccount = nullptr;   /*!< SSH account for the files, VNC only.                */
    QSpinBox *m_filesPort = nullptr;       /*!< SSH port for the files, VNC only.                   */
    bool m_tunnelUsed = false;             /*!< Whether the connection uses an SSH tunnel.          */
};


#endif // REMORA_SHARESFORM_H

