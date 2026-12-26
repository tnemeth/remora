/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

class QWidget;

/**
 * Keeps all the lines of @p text visible: a QLabel or a KMessageWidget with word wrap.
 * By default, a window can become too small for them, because its layout only reserves the height of
 * one line. The other widgets then cover the text, or each other.
 */
void keepAllLines(QWidget *text);
