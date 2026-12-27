/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_HISTORYDIALOG_H
#define REMORA_HISTORYDIALOG_H

#include <QDialog>

class ConnectionHistory;
class QPushButton;
class QTreeWidget;
struct Machine;


/** Lists the connections of a machine, the most recent first. Follows the changes while it is open. */
class HistoryDialog : public QDialog
{
    Q_OBJECT

public:
    /** @p history must live longer than this dialog. @p recording is whether new connections will be added. */
    HistoryDialog(const ConnectionHistory *history, const Machine &machine, bool recording, QWidget *parent = nullptr);

    /** When the last session of a machine was, and how long it lasted. Ignores the attempts that failed. */
    static QString lastConnection(const ConnectionHistory &history, const QString &machine);

Q_SIGNALS:
    /** The user wants to erase this list. Nothing is confirmed yet. */
    void clearRequested();

private:
    void refresh();

    const ConnectionHistory *const m_history;
    const QString m_machine;
    QTreeWidget *m_list = nullptr;
    QPushButton *m_clear = nullptr;
};


#endif // REMORA_HISTORYDIALOG_H

