/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_QUICKCONNECTDIALOG_H
#define REMORA_QUICKCONNECTDIALOG_H

#include <QDialog>
#include <QStringList>
#include <QUrl>

class KConfigGroup;
class QLineEdit;
class SecurityForm;


/** Asks for the address of a server to connect to without adding a machine. */
class QuickConnectDialog : public QDialog
{
    Q_OBJECT

public:
    /** @p protocols are the URL schemes to accept. */
    explicit QuickConnectDialog(const QStringList &protocols, QWidget *parent = nullptr);

    /** Reads "protocol://[user@]server[:port]". Returns an invalid URL on error. */
    static QUrl parseAddress(const QString &address);
    /** Why @p address cannot be used with these protocols. Empty if it can. */
    static QString problem(const QString &address, const QStringList &protocols);

    /** Valid once the dialog is accepted. */
    QUrl url() const;
    void saveSecurity(KConfigGroup &group) const;

    void accept() override;

private:
    const QStringList m_protocols;
    QLineEdit *m_address = nullptr;
    SecurityForm *m_security = nullptr;
};


#endif // REMORA_QUICKCONNECTDIALOG_H

