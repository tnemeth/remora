/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "questions.h"

#include "model/machine.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QUrl>

#include <algorithm>

using Questions::Question;
using Questions::Scope;
using Questions::Warning;

static KConfigGroup group()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("Questions"));
}

static KConfigGroup warningsGroup()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("HiddenWarnings"));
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

static QString key(Warning warning, const QUrl &url, Scope scope)
{
    const QString name = warning == Warning::NotSecure ? QStringLiteral("NotSecure") : QStringLiteral("ServerNotVerified");
    return name + QLatin1Char(' ') + (scope == Scope::Server ? Machine::serverOf(url).toString() : url.scheme());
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

bool Questions::isShown(Warning warning, const QUrl &url)
{
    const KConfigGroup hidden = warningsGroup();
    return !hidden.readEntry(key(warning, url, Scope::Server), false) && !hidden.readEntry(key(warning, url, Scope::Protocol), false);
}

void Questions::stopShowing(Warning warning, const QUrl &url, Scope scope)
{
    KConfigGroup hidden = warningsGroup();
    hidden.writeEntry(key(warning, url, scope), true);
    hidden.sync();
}

bool Questions::anyStopped()
{
    const auto all = {Question::CloseSession, Question::Quit};
    return !std::all_of(all.begin(), all.end(), isAsked) || !warningsGroup().keyList().isEmpty();
}

void Questions::restoreAll()
{
    KConfigGroup questions = group();
    questions.deleteGroup();
    warningsGroup().deleteGroup();
    questions.sync();
}
