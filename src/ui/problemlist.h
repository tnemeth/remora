/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    problemlist.h
 *  \brief   Messages about the mistakes in a form.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */


#ifndef REMORA_PROBLEMLIST_H
#define REMORA_PROBLEMLIST_H

#include <QWidget>

class KMessageWidget;


/**
 *  \brief Shows what is wrong in a form.
 *
 *      It keeps its room when empty, because a dialog does not grow with a text that wraps.
 */
class ProblemList : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the list, empty.
     *
     * @param name    name of the object that shows the message, for the tests
     * @param lines   number of lines to keep free, or 0 to only take room when there is a
     *                message, next to a scroll area
     * @param parent  owner of this widget
     */
    ProblemList(const QString &name, int lines, QWidget *parent = nullptr);

    /**
     *  \brief Replaces the messages.
     *
     * @param errors    what the user must correct
     * @param warnings  what the user should know
     */
    void setProblems(const QStringList &errors, const QStringList &warnings = {});

private:
    KMessageWidget *m_message = nullptr; /*!< Shows all the messages at once. */
};


#endif // REMORA_PROBLEMLIST_H

