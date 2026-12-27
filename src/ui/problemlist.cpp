/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    problemlist.cpp
 *  \brief   Display of the messages about the mistakes in a form.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "problemlist.h"

#include "wrappedtext.h"

#include <KMessageWidget>

#include <QIcon>
#include <QVBoxLayout>


ProblemList::ProblemList(const QString &name, int lines, QWidget *parent)
    : QWidget(parent)
{
    m_message = new KMessageWidget(this);
    m_message->setObjectName(name);
    m_message->setCloseButtonVisible(false);
    m_message->setWordWrap(true);
    m_message->hide();
    if (lines > 0) {
        setMinimumHeight(lines * fontMetrics().lineSpacing());
    } else {
        keepAllLines(m_message);
    }

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->addWidget(m_message);
    layout->addStretch();
}


void ProblemList::setProblems(const QStringList &errors, const QStringList &warnings)
{
    QStringList messages = errors + warnings;
    if (messages.size() > 1) {
        for (QString &message : messages) {
            message.prepend(QStringLiteral("• "));
        }
    }
    m_message->setMessageType(errors.isEmpty() ? KMessageWidget::Warning : KMessageWidget::Error);
    m_message->setIcon(QIcon::fromTheme(errors.isEmpty() ? QStringLiteral("dialog-warning") : QStringLiteral("dialog-error")));
    m_message->setText(messages.join(QLatin1Char('\n')));
    m_message->setVisible(!messages.isEmpty());
}

