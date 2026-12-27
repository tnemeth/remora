/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    questions.h
 *  \brief   Questions and warnings that the user can turn off.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-24
 */


#ifndef REMORA_QUESTIONS_H
#define REMORA_QUESTIONS_H

#include <QList>
#include <QUrl>


/**
 *  \brief The questions that the user can turn off with "Do not ask again", and the warnings
 *         about the security of a session, with "Do not show again".
 *
 *      Not the ones of KMessageBox: without a plugin of KDE, it forgets them when the program
 *      exits.
 */
namespace Questions
{
/*! Questions with a box "Do not ask again". */
enum class Question {
    CloseSession, /*!< Before closing the window of a connected session. */
    Quit,         /*!< Before quitting with connected sessions.          */
};


/**
 *  \brief Tells whether a question must be asked.
 *
 * @param question  question to check
 * @return          false once the user has turned it off
 */
bool isAsked(Question question);

/**
 *  \brief Turns off a question.
 *
 * @param question  question to turn off
 */
void stopAsking(Question question);

/*! Warnings with a box "Do not show again". */
enum class Warning {
    NotSecure,         /*!< The session is not encrypted.                         */
    ServerNotVerified, /*!< It is, but nothing proves the identity of the server. */
};


/*! Servers for which a warning is turned off. */
enum class Scope {
    Server,   /*!< Same protocol, host and port. See Machine::serverOf(). */
    Protocol, /*!< All the servers with the same protocol.                */
};


/**
 *  \brief Tells whether a warning must be shown.
 *
 * @param warning  warning to check
 * @param url      address of the server
 * @return         false if the user has turned it off for this server or its protocol
 */
bool isShown(Warning warning, const QUrl &url);

/**
 *  \brief Turns off a warning.
 *
 *      Hides only this warning: the other one is still shown for the same servers.
 *
 * @param warning  warning to turn off
 * @param url      address of the server
 * @param scope    whether this is for the server or for its protocol
 */
void stopShowing(Warning warning, const QUrl &url, Scope scope);

/**
 *  \brief A warning that the user turned off.
 */
struct HiddenWarning {
    Warning warning; /*!< Which warning.                                    */
    QUrl url;        /*!< The server, or only its protocol.                 */
    Scope scope;     /*!< Whether it is for the server or for its protocol. */

    /**
     *  \brief Compares all the members.
     *
     * @param other  warning to compare with
     * @return       whether both are identical
     */
    bool operator==(const HiddenWarning &other) const = default;
};


/**
 *  \brief Lists the questions that the user turned off.
 *
 * @return  the questions
 */
QList<Question> stoppedQuestions();

/**
 *  \brief Lists the warnings that the user turned off.
 *
 * @return  the warnings, by kind then by server
 */
QList<HiddenWarning> hiddenWarnings();

/**
 *  \brief Tells whether there is something to restore.
 *
 * @return  whether at least one question or warning is turned off
 */
bool anyStopped();

/**
 *  \brief Restores a question.
 *
 * @param question  question to ask again
 */
void askAgain(Question question);

/**
 *  \brief Restores a warning.
 *
 * @param warning  warning to show again, as listed by hiddenWarnings()
 */
void showAgain(const HiddenWarning &warning);
}


#endif // REMORA_QUESTIONS_H

