/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    restoredialog.h
 *  \brief   Choice of the questions and warnings to show again.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_RESTOREDIALOG_H
#define REMORA_RESTOREDIALOG_H

#include "model/machine.h"
#include "questions.h"

#include <QDialog>

class QListWidget;
class QPushButton;


/**
 *  \brief Lists the questions and warnings that the user turned off, to choose which ones to
 *         restore.
 *
 *      Only gives the choice: it restores nothing.
 */
class RestoreDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the dialog, with everything checked.
     *
     * @param questions  questions that the user turned off
     * @param warnings   warnings that the user turned off
     * @param machines   machines whose names are shown instead of the address of their server
     * @param parent     owner of this dialog
     */
    RestoreDialog(const QList<Questions::Question> &questions,
                  const QList<Questions::HiddenWarning> &warnings,
                  const QList<Machine> &machines,
                  QWidget *parent = nullptr);

    /**
     *  \brief Lists the questions to restore.
     *
     * @return  the checked questions
     */
    QList<Questions::Question> questions() const;

    /**
     *  \brief Lists the warnings to restore.
     *
     * @return  the checked warnings
     */
    QList<Questions::HiddenWarning> warnings() const;

private:
    /**
     *  \brief Tells whether a line is checked.
     *
     * @param row  number of the line, from zero
     * @return     whether the user wants to restore it
     */
    bool isChecked(qsizetype row) const;

    /**
     *  \brief Turns off the button when nothing is checked.
     */
    void updateState();

    const QList<Questions::Question> m_questions;     /*!< The first rows of the list. */
    const QList<Questions::HiddenWarning> m_warnings; /*!< The next ones.              */
    QListWidget *m_list = nullptr;                    /*!< Questions, then warnings.   */
    QPushButton *m_restore = nullptr;                 /*!< Accepts the dialog.         */
};


#endif // REMORA_RESTOREDIALOG_H

