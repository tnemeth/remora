/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    historydialog.h
 *  \brief   Window with the connection history of a server.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */


#ifndef REMORA_HISTORYDIALOG_H
#define REMORA_HISTORYDIALOG_H

#include <QDialog>

class ConnectionHistory;
class QPushButton;
class QTreeWidget;
struct Machine;


/**
 *  \brief Lists the connections of a machine and the changes of its certificate, the most
 *         recent first.
 *
 *      Follows the changes while it is open.
 */
class HistoryDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the window and fills the list.
     *
     * @param history    history to show, which must live longer than this dialog
     * @param machine    machine whose connections are shown
     * @param recording  whether new connections will be added, otherwise the window says so
     * @param parent     owner of this dialog
     */
    HistoryDialog(const ConnectionHistory *history, const Machine &machine, bool recording, QWidget *parent = nullptr);

    /**
     *  \brief Tells when the last session of a machine was, and how long it lasted.
     *
     *      Ignores the attempts that failed and the changes of certificate.
     *
     * @param history  history to read
     * @param machine  id of the machine
     * @return         a short text for the user
     */
    static QString lastConnection(const ConnectionHistory &history, const QString &machine);

Q_SIGNALS:
    /**
     *  \brief Emitted when the user wants to erase this list. Nothing is confirmed yet.
     */
    void clearRequested();

private:
    /**
     *  \brief Fills the list again from the history.
     */
    void refresh();

    const ConnectionHistory *const m_history; /*!< History shown.           */
    const QString m_machine;                  /*!< Id of the machine.       */
    QTreeWidget *m_list = nullptr;            /*!< List of the connections. */
    QPushButton *m_clear = nullptr;           /*!< Asks to erase the list.  */
};


#endif // REMORA_HISTORYDIALOG_H

