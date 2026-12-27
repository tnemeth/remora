/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    filesaccountdialog.h
 *  \brief   Question asked before opening the files of a server for the first time.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-25
 */


#ifndef REMORA_FILESACCOUNTDIALOG_H
#define REMORA_FILESACCOUNTDIALOG_H

#include <QDialog>

class QLineEdit;
class QSpinBox;


/**
 *  \brief Asks which SSH account gives access to the files of a server.
 */
class FilesAccountDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the dialog, with the usual SSH port.
     *
     * @param host     host name or IP address of the server
     * @param account  account to suggest
     * @param parent   owner of this dialog
     */
    FilesAccountDialog(const QString &host, const QString &account, QWidget *parent = nullptr);

    /**
     *  \brief Gives the account that the user entered.
     *
     * @return  the account, never empty once the dialog is accepted
     */
    QString account() const;

    /**
     *  \brief Gives the port that the user entered.
     *
     * @return  the port of the SSH server
     */
    int port() const;

private:
    QLineEdit *m_account = nullptr; /*!< Field of the account. */
    QSpinBox *m_port = nullptr;     /*!< Field of the port.    */
};


#endif // REMORA_FILESACCOUNTDIALOG_H

