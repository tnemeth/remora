/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "wrappedtext.h"

#include <QResizeEvent>
#include <QWidget>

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
