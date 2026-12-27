/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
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
 * Lists the saved passwords and the remembered certificates by server, to choose which ones to forget.
 * Only gives the choice: it deletes nothing.
 */
class ForgetDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     * @p passwords are keys of SavedPasswords, @p certificates files of RememberedCertificates.
     * The names of the @p machines are shown next to their server.
     */
    ForgetDialog(const QStringList &passwords, const QStringList &certificates, const QList<Machine> &machines, QWidget *parent = nullptr);

    /** The keys of the checked passwords. */
    QStringList passwords() const;
    /** The files of the checked certificates. */
    QStringList certificates() const;

private:
    /** All the passwords and certificates, without the servers. */
    QList<QTreeWidgetItem *> entries() const;
    QStringList checkedEntries(int type) const;
    void updateState();

    QCheckBox *m_all = nullptr;
    QTreeWidget *m_tree = nullptr;
    QPushButton *m_forget = nullptr;
};


#endif // REMORA_FORGETDIALOG_H

