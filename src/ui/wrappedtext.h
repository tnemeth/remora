/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

class QDialog;
class QLabel;
class QWidget;

/**
 * Keeps all the lines of @p text visible: a QLabel or a KMessageWidget with word wrap.
 * By default, a window can become too small for them, because its layout only reserves the height of
 * one line. The other widgets then cover the text, or each other.
 */
void keepAllLines(QWidget *text);

/**
 * Opens @p dialog wide enough for the lines of @p explanation, up to a limit: a longer line wraps.
 * The user can still make the dialog smaller. Call it once the layout of the dialog is complete.
 */
void fitToExplanation(QDialog *dialog, QLabel *explanation);
