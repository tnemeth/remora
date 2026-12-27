/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    wrappedtext.cpp
 *  \brief   Height of the texts of several lines.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */

#include "wrappedtext.h"

#include <QCoreApplication>
#include <QDialog>
#include <QLabel>
#include <QLayout>
#include <QResizeEvent>

#include <algorithm>


namespace
{
/**
 *  \brief Follows the width of a text, which gives its number of lines.
 */
class LineKeeper : public QObject
{
public:
    /*! Height given to the text. */
    enum class Room {
        AtLeastItsLines, /*!< The text can have empty lines around it.      */
        OnlyItsLines,    /*!< The text has exactly the height of its lines. */
    };


    /**
     *  \brief Starts to follow a text.
     *
     * @param text  widget to follow, and owner of this object
     * @param room  height to give to the text
     */
    LineKeeper(QWidget *text, Room room)
        : QObject(text)
        , m_room(room)
    {
        text->installEventFilter(this);
    }


    /**
     *  \brief Checks the height when the width, the font or the text changes.
     *
     * @param watched  the text
     * @param event    event to check
     * @return         whether the event stops here
     */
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
            // The layout of a KMessageWidget was computed just before, without its text, which was still hidden
            if (QLayout *layout = static_cast<QWidget *>(watched)->layout()) {
                layout->invalidate();
            }
            reserveHeight(static_cast<QWidget *>(watched));
            break;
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
    /**
     *  \brief Gives the text the height that it needs for its width.
     *
     * @param text  widget to change
     */
    void reserveHeight(QWidget *text) const
    {
        text->setMinimumHeight(0); // A label counts it in the height it needs
        if (const int height = text->heightForWidth(text->width()); height > 0) {
            text->setMinimumHeight(height);
            if (m_room == Room::OnlyItsLines) {
                text->setMaximumHeight(height);
            }
        }
    }


    const Room m_room; /*!< Height to give to the text. */
};
}


void keepAllLines(QWidget *text)
{
    new LineKeeper(text, LineKeeper::Room::AtLeastItsLines);
}


void keepOnlyItsLines(QLabel *label)
{
    new LineKeeper(label, LineKeeper::Room::OnlyItsLines);
}


void changeText(QLabel *label, const QString &text)
{
    label->setText(text);
    if (label->isVisible()) { // Otherwise its width is not known yet
        QEvent event(QEvent::LayoutRequest);
        QCoreApplication::sendEvent(label, &event);
    }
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

