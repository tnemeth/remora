/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_FILESACCOUNTDIALOG_H
#define REMORA_FILESACCOUNTDIALOG_H

#include <QDialog>

class QLineEdit;
class QSpinBox;


/** Asks which SSH account gives access to the files of a server. */
class FilesAccountDialog : public QDialog
{
    Q_OBJECT

public:
    /** @p host is the server, and @p account the one to suggest. */
    FilesAccountDialog(const QString &host, const QString &account, QWidget *parent = nullptr);

    /** Never empty once accepted. */
    QString account() const;
    int port() const;

private:
    QLineEdit *m_account = nullptr;
    QSpinBox *m_port = nullptr;
};


#endif // REMORA_FILESACCOUNTDIALOG_H

