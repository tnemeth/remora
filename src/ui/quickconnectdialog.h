/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    quickconnectdialog.h
 *  \brief   Window to connect to a server that is not in the list.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_QUICKCONNECTDIALOG_H
#define REMORA_QUICKCONNECTDIALOG_H

#include <QDialog>
#include <QStringList>
#include <QUrl>

class KConfigGroup;
class QLineEdit;
class SecurityForm;


/**
 *  \brief Asks for the address of a server to connect to without adding a machine.
 */
class QuickConnectDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the dialog, with an empty address.
     *
     * @param protocols  URL schemes to accept
     * @param parent     owner of this dialog
     */
    explicit QuickConnectDialog(const QStringList &protocols, QWidget *parent = nullptr);

    /**
     *  \brief Reads an address of the form "protocol://[user@]server[:port]".
     *
     * @param address  text typed by the user
     * @return         the address, invalid if the text has another form
     */
    static QUrl parseAddress(const QString &address);

    /**
     *  \brief Explains why an address cannot be used.
     *
     * @param address    text typed by the user
     * @param protocols  URL schemes to accept
     * @return           the message for the user, empty if the address can be used
     */
    static QString problem(const QString &address, const QStringList &protocols);

    /**
     *  \brief Gives the address that the user entered.
     *
     * @return  the address, valid once the dialog is accepted
     */
    QUrl url() const;

    /**
     *  \brief Writes the security settings that the user chose.
     *
     * @param group  settings of the session
     */
    void saveSecurity(KConfigGroup &group) const;

    /**
     *  \brief Closes the dialog, or shows what is wrong in the address.
     */
    void accept() override;

private:
    const QStringList m_protocols;      /*!< URL schemes to accept. */
    QLineEdit *m_address = nullptr;     /*!< Address of the server. */
    SecurityForm *m_security = nullptr; /*!< Security settings.     */
};


#endif // REMORA_QUICKCONNECTDIALOG_H

