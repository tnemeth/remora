/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    protocolicon.cpp
 *  \brief   Drawing of the icons of the protocols.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "protocolicon.h"

#include <QFontDatabase>
#include <QIconEngine>
#include <QPainter>

#include <algorithm>


/**
 *  \brief Draws the icon at the size asked for, so it is sharp on any screen.
 */
class ProtocolIconEngine : public QIconEngine
{
public:
    /**
     *  \brief Prepares the letter and the color of a protocol.
     *
     * @param protocol  URL scheme of the protocol
     */
    explicit ProtocolIconEngine(const QString &protocol)
        : m_letter(protocol.left(1).toUpper())
        , m_color(protocol == QLatin1String("rdp")       ? QColor(0x29, 0x80, 0xb9)
                      : protocol == QLatin1String("vnc") ? QColor(0xc8, 0x50, 0x00)
                                                         : QColor(0x70, 0x7d, 0x8a))
    {
    }


    /**
     *  \brief Draws the icon.
     *
     * @param painter  where to draw
     * @param rect     place of the icon
     */
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode, QIcon::State) override
    {
        // The drawing is 16 units wide
        const qreal unit = std::min(rect.width(), rect.height()) / 16.0;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->translate(QRectF(rect).center() - QPointF(8, 8) * unit);
        painter->scale(unit, unit);

        const QRectF screen(0, 1, 16, 11);
        painter->setPen(Qt::NoPen);
        painter->setBrush(m_color);
        painter->drawRoundedRect(screen, 1.5, 1.5);
        painter->drawRect(QRectF(7, 12, 2, 2));
        painter->drawRect(QRectF(4, 14, 8, 1));

        QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
        font.setBold(true);
        font.setPixelSize(10);
        painter->setFont(font);
        painter->setPen(Qt::white);
        painter->drawText(screen, Qt::AlignCenter, m_letter);
        painter->restore();
    }


    /**
     *  \brief Draws the icon in an image.
     *
     * @param size   size of the image, in pixels
     * @param mode   not used, as Qt changes the image itself
     * @param state  not used
     * @return       the image, transparent around the icon
     */
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap result(size);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        paint(&painter, QRect(QPoint(), size), mode, state);
        return result;
    }


    /**
     *  \brief Copies this object, as Qt requires.
     *
     * @return  the copy
     */
    QIconEngine *clone() const override
    {
        return new ProtocolIconEngine(*this);
    }


private:
    const QString m_letter; /*!< First letter of the protocol. */
    const QColor m_color;   /*!< Color of the screen.          */
};


QIcon protocolIcon(const QString &protocol)
{
    return QIcon(new ProtocolIconEngine(protocol));
}

