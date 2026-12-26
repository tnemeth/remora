/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "wrappedtext.h"

#include <QDialog>
#include <QLabel>
#include <QLayout>
#include <QResizeEvent>

#include <algorithm>

namespace
{
/** Follows the width of a text, which gives its number of lines. */
class LineKeeper : public QObject
{
public:
    explicit LineKeeper(QWidget *text)
        : QObject(text)
    {
        text->installEventFilter(this);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::Resize: {
            const auto *resize = static_cast<QResizeEvent *>(event);
            if (resize->size().width() != resize->oldSize().width()) {
                reserveHeight(static_cast<QWidget *>(watched));
            }
            break;
        }
        case QEvent::Show:
        case QEvent::FontChange:
        case QEvent::LayoutRequest: // The text of a KMessageWidget changed
            reserveHeight(static_cast<QWidget *>(watched));
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    static void reserveHeight(QWidget *text)
    {
        text->setMinimumHeight(0); // A label counts it in the height it needs
        if (const int height = text->heightForWidth(text->width()); height > 0) {
            text->setMinimumHeight(height);
        }
    }
};
}

void keepAllLines(QWidget *text)
{
    new LineKeeper(text);
}

void fitToExplanation(QDialog *dialog, QLabel *explanation)
{
    const int character = explanation->fontMetrics().averageCharWidth();
    explanation->setWordWrap(false);
    const int longestLine = explanation->sizeHint().width() + character;
    explanation->setWordWrap(true);
    // Not less than the longest word, which can be the name of a server
    explanation->setMinimumWidth(std::max(explanation->minimumSizeHint().width(), 50 * character));
    keepAllLines(explanation);

    const QMargins margins = dialog->layout()->contentsMargins();
    const int width = std::max(std::min(longestLine, 110 * character) + margins.left() + margins.right(), dialog->minimumSizeHint().width());
    const int height = dialog->heightForWidth(width);
    dialog->resize(width, height > 0 ? height : dialog->sizeHint().height());
}
