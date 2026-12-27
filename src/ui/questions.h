/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_QUESTIONS_H
#define REMORA_QUESTIONS_H

#include <QList>
#include <QUrl>


/**
 * The questions that the user can turn off with "Do not ask again", and the warnings about the
 * security of a session, with "Do not show again".
 *
 * Not the ones of KMessageBox: without a plugin of KDE, it forgets them when the program exits.
 */
namespace Questions
{
enum class Question {
    CloseSession, ///< Before closing the window of a connected session
    Quit, ///< Before quitting with connected sessions
};


bool isAsked(Question question);
void stopAsking(Question question);

enum class Warning {
    NotSecure, ///< The session is not encrypted
    ServerNotVerified, ///< It is, but nothing proves the identity of the server
};


enum class Scope {
    Server, ///< Same protocol, host and port. See Machine::serverOf()
    Protocol, ///< All the servers with the same protocol
};


bool isShown(Warning warning, const QUrl &url);
/** Hides only this warning: the other one is still shown for the same servers. */
void stopShowing(Warning warning, const QUrl &url, Scope scope);

struct HiddenWarning {
    Warning warning;
    QUrl url; ///< The server, or only its protocol
    Scope scope;

    bool operator==(const HiddenWarning &other) const = default;
};


/** What the user turned off. */
QList<Question> stoppedQuestions();
QList<HiddenWarning> hiddenWarnings();
bool anyStopped();

void askAgain(Question question);
void showAgain(const HiddenWarning &warning);
}


#endif // REMORA_QUESTIONS_H

