/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    questions.cpp
 *  \brief   Storage of the questions and warnings that the user turned off.
 *
 *           Each one is an entry in the configuration file of Remora. It is removed when the
 *           user restores it.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */

#include "questions.h"

#include "model/machine.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QStringList>

#include <utility>

using Questions::Question;
using Questions::Scope;
using Questions::Warning;


/**
 *  \brief Opens the list of the questions.
 *
 * @return  the group of the configuration file
 */
static KConfigGroup group()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("Questions"));
}


/**
 *  \brief Opens the list of the hidden warnings.
 *
 * @return  the group of the configuration file
 */
static KConfigGroup warningsGroup()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("HiddenWarnings"));
}


/**
 *  \brief Gives the entry of a question.
 *
 * @param question  question to look for
 * @return          the key in the configuration file
 */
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


/**
 *  \brief Gives the name of a warning in the configuration file.
 *
 * @param warning  warning to look for
 * @return         the start of its keys
 */
static QString name(Warning warning)
{
    return warning == Warning::NotSecure ? QStringLiteral("NotSecure") : QStringLiteral("ServerNotVerified");
}


/**
 *  \brief Gives the entry of a hidden warning.
 *
 * @param warning  warning to look for
 * @param url      address of the server
 * @param scope    whether the entry is for the server or for its protocol
 * @return         the key in the configuration file
 */
static QString key(Warning warning, const QUrl &url, Scope scope)
{
    return name(warning) + QLatin1Char(' ') + (scope == Scope::Server ? Machine::serverOf(url).toString() : url.scheme());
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


QList<Question> Questions::stoppedQuestions()
{
    QList<Question> stopped;
    for (const Question question : {Question::CloseSession, Question::Quit}) {
        if (!isAsked(question)) {
            stopped.append(question);
        }
    }
    return stopped;
}


QList<Questions::HiddenWarning> Questions::hiddenWarnings()
{
    QList<HiddenWarning> hidden;
    QStringList keys = warningsGroup().keyList();
    keys.sort();
    for (const Warning warning : {Warning::NotSecure, Warning::ServerNotVerified}) {
        const QString prefix = name(warning) + QLatin1Char(' ');
        for (const QString &entry : std::as_const(keys)) {
            if (!entry.startsWith(prefix)) {
                continue;
            }
            const QString place = entry.mid(prefix.size());
            if (place.contains(QLatin1String("://"))) {
                hidden.append({.warning = warning, .url = QUrl(place), .scope = Scope::Server});
            } else {
                QUrl protocol;
                protocol.setScheme(place);
                hidden.append({.warning = warning, .url = protocol, .scope = Scope::Protocol});
            }
        }
    }
    return hidden;
}


bool Questions::anyStopped()
{
    return !stoppedQuestions().isEmpty() || !hiddenWarnings().isEmpty();
}


void Questions::askAgain(Question question)
{
    KConfigGroup questions = group();
    questions.deleteEntry(key(question));
    questions.sync();
}


void Questions::showAgain(const HiddenWarning &warning)
{
    KConfigGroup hidden = warningsGroup();
    hidden.deleteEntry(key(warning.warning, warning.url, warning.scope));
    hidden.sync();
}

