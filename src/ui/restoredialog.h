/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_RESTOREDIALOG_H
#define REMORA_RESTOREDIALOG_H

#include "model/machine.h"
#include "questions.h"

#include <QDialog>

class QListWidget;
class QPushButton;


/**
 * Lists the questions and warnings that the user turned off, to choose which ones to restore.
 * Only gives the choice: it restores nothing.
 */
class RestoreDialog : public QDialog
{
    Q_OBJECT

public:
    /** Shows the names of the @p machines instead of the address of their server. */
    RestoreDialog(const QList<Questions::Question> &questions,
                  const QList<Questions::HiddenWarning> &warnings,
                  const QList<Machine> &machines,
                  QWidget *parent = nullptr);

    /** The checked questions. */
    QList<Questions::Question> questions() const;
    /** The checked warnings. */
    QList<Questions::HiddenWarning> warnings() const;

private:
    bool isChecked(qsizetype row) const;
    void updateState();

    const QList<Questions::Question> m_questions; ///< The first rows of the list
    const QList<Questions::HiddenWarning> m_warnings; ///< The next ones
    QListWidget *m_list = nullptr;
    QPushButton *m_restore = nullptr;
};


#endif // REMORA_RESTOREDIALOG_H

