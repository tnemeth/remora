/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

/**
 * The questions that the user can turn off with "Do not ask again".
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
/** Whether the user turned off at least one question. */
bool anyStopped();
/** Asks all the questions again. */
void restoreAll();
}
