/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    sharedfolderdialog.h
 *  \brief   Question about the folder to share during a session.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-25
 */


#ifndef REMORA_SHAREDFOLDERDIALOG_H
#define REMORA_SHAREDFOLDERDIALOG_H

#include <QDialog>

class QCheckBox;
class SharedFolderField;


/**
 *  \brief Chooses the folder that a connected session shares, or none.
 */
class SharedFolderDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the dialog. Both folders have the form of the engine's settings.
     *
     * @param folder            folder shared now, empty for none
     * @param rememberedFolder  folder that the next sessions of this server share
     * @param parent            owner of this dialog
     */
    SharedFolderDialog(const QString &folder, const QString &rememberedFolder, QWidget *parent = nullptr);

    /**
     *  \brief Explains what the remote desktop can do with a folder.
     *
     * @param folder  folder, in the form of the engine's settings
     * @return        a sentence for the user
     */
    static QString accessTo(const QString &folder);

    /**
     *  \brief Gives the folder that the user chose.
     *
     * @return  the folder in the form of the engine's settings, empty to share nothing
     */
    QString folder() const;

    /**
     *  \brief Tells whether the next sessions of this server must also share the folder.
     *
     * @return  whether to write the choice in the settings of the server
     */
    bool isRemembered() const;

private:
    SharedFolderField *m_folder = nullptr; /*!< Folder to share.        */
    QCheckBox *m_remember = nullptr;       /*!< Whether to remember it. */
};


#endif // REMORA_SHAREDFOLDERDIALOG_H

