/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    wrappedtext.h
 *  \brief   Help for the windows with a text of several lines.
 *
 *           Qt does not always give these texts the room that they need, mostly in the
 *           languages with longer words.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */


#ifndef REMORA_WRAPPEDTEXT_H
#define REMORA_WRAPPEDTEXT_H

class QDialog;
class QLabel;
class QString;
class QWidget;

/**
 *  \brief Keeps all the lines of a text visible.
 *
 *      By default, a window can become too small for them, because its layout only reserves the
 *      height of one line. The other widgets then cover the text, or each other.
 *
 * @param text  a QLabel or a KMessageWidget with word wrap
 */
void keepAllLines(QWidget *text);

/**
 *  \brief Like keepAllLines(), without empty lines around the text.
 *
 *      By default, a form gives a label with word wrap the height that it would need if it was
 *      narrow.
 *
 * @param label  label with word wrap
 */
void keepOnlyItsLines(QLabel *label);

/**
 *  \brief Replaces a text that one of the functions above follows: its number of lines can
 *         change.
 *
 * @param label  label to change
 * @param text   new text
 */
void changeText(QLabel *label, const QString &text);

/**
 *  \brief Opens a dialog wide enough for the lines of its explanation, up to a limit: a longer
 *         line wraps.
 *
 *      The user can still make the dialog smaller. Call it once the layout of the dialog is
 *      complete.
 *
 * @param dialog       dialog to resize
 * @param explanation  text that sets the width
 */
void fitToExplanation(QDialog *dialog, QLabel *explanation);

#endif // REMORA_WRAPPEDTEXT_H

