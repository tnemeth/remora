/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    forgetdialog.h
 *  \brief   Choice of the saved passwords and remembered certificates to forget.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_FORGETDIALOG_H
#define REMORA_FORGETDIALOG_H

#include "model/machine.h"

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;


/**
 *  \brief Lists the saved passwords and the remembered certificates by server, to choose which
 *         ones to forget.
 *
 *      Only gives the choice: it deletes nothing.
 */
class ForgetDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the dialog, with nothing checked.
     *
     * @param passwords     keys of SavedPasswords
     * @param certificates  files of RememberedCertificates
     * @param machines      machines whose names are shown next to their server
     * @param parent        owner of this dialog
     */
    ForgetDialog(const QStringList &passwords, const QStringList &certificates, const QList<Machine> &machines, QWidget *parent = nullptr);

    /**
     *  \brief Lists the passwords to forget.
     *
     * @return  the keys of the checked passwords
     */
    QStringList passwords() const;

    /**
     *  \brief Lists the certificates to forget.
     *
     * @return  the files of the checked certificates
     */
    QStringList certificates() const;

private:
    /**
     *  \brief Lists all the passwords and certificates, without the servers.
     *
     * @return  the rows of the list
     */
    QList<QTreeWidgetItem *> entries() const;

    /**
     *  \brief Lists what the user has checked.
     *
     * @param type  kind of the rows to list, password or certificate
     * @return      the keys or the files of these rows
     */
    QStringList checkedEntries(int type) const;

    /**
     *  \brief Updates the button and the "Select all" box after a change in the list.
     */
    void updateState();

    QCheckBox *m_all = nullptr;      /*!< Checks or unchecks the whole list.                    */
    QTreeWidget *m_tree = nullptr;   /*!< Servers, with their passwords and certificates below. */
    QPushButton *m_forget = nullptr; /*!< Accepts the dialog.                                   */
};


#endif // REMORA_FORGETDIALOG_H

