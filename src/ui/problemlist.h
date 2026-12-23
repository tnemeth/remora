/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QWidget>

class KMessageWidget;

/** Shows what is wrong in a form. It keeps its room when empty, because a dialog does not grow with a text that wraps. */
class ProblemList : public QWidget
{
    Q_OBJECT

public:
    /** @p name is the object name of the message. */
    ProblemList(const QString &name, int lines, QWidget *parent = nullptr);

    void setProblems(const QStringList &errors, const QStringList &warnings = {});

private:
    KMessageWidget *m_message = nullptr;
};
