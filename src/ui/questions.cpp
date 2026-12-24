/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "questions.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <algorithm>

using Questions::Question;

static KConfigGroup group()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("Questions"));
}

static const char *key(Question question)
{
    switch (question) {
    case Question::CloseSession:
        return "CloseSession";
    case Question::Quit:
        return "Quit";
    }
    Q_UNREACHABLE_RETURN("");
}

bool Questions::isAsked(Question question)
{
    return group().readEntry(key(question), true);
}

void Questions::stopAsking(Question question)
{
    KConfigGroup questions = group();
    questions.writeEntry(key(question), false);
    questions.sync();
}

bool Questions::anyStopped()
{
    const auto all = {Question::CloseSession, Question::Quit};
    return !std::all_of(all.begin(), all.end(), isAsked);
}

void Questions::restoreAll()
{
    KConfigGroup questions = group();
    questions.deleteGroup();
    questions.sync();
}
