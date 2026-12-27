/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_WRAPPEDTEXT_H
#define REMORA_WRAPPEDTEXT_H

class QDialog;
class QLabel;
class QString;
class QWidget;

/**
 * Keeps all the lines of @p text visible: a QLabel or a KMessageWidget with word wrap.
 * By default, a window can become too small for them, because its layout only reserves the height of
 * one line. The other widgets then cover the text, or each other.
 */
void keepAllLines(QWidget *text);

/**
 * Like keepAllLines(), without empty lines around the text. By default, a form gives a label with
 * word wrap the height that it would need if it was narrow.
 */
void keepOnlyItsLines(QLabel *label);

/** Replaces the text of @p label, which one of the functions above follows: its number of lines can change. */
void changeText(QLabel *label, const QString &text);

/**
 * Opens @p dialog wide enough for the lines of @p explanation, up to a limit: a longer line wraps.
 * The user can still make the dialog smaller. Call it once the layout of the dialog is complete.
 */
void fitToExplanation(QDialog *dialog, QLabel *explanation);

#endif // REMORA_WRAPPEDTEXT_H

