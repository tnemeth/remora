/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    historydialog.cpp
 *  \brief   Content of the window with the connection history, and texts about the connections.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */

#include "historydialog.h"

#include "model/connectionhistory.h"
#include "model/machine.h"
#include "wrappedtext.h"

#include <KFormat>
#include <KLocalizedString>

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>


namespace
{
/*! Columns of the list. */
enum Column {
    StartColumn,    /*!< Start of the session or of the attempt, or time of the change. */
    EndColumn,      /*!< End of the session, or its state.                              */
    DurationColumn, /*!< Duration of the session.                                       */
    ReasonColumn,   /*!< Why the session ended, or what became of the certificate.      */
};


/**
 *  \brief Writes a date and time, in the same way in all the languages, to compare them easily.
 *
 * @param time  date and time
 * @return      the local date and time, without seconds
 */
QString timeText(const QDateTime &time)
{
    return time.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")); // The same in all the languages, easy to compare
}


/**
 *  \brief Writes the duration of a session.
 *
 * @param connection  connection to read
 * @return            the duration in words
 */
QString durationText(const Connection &connection)
{
    return KFormat().formatSpelloutDuration(static_cast<quint64>(connection.duration().count()));
}


/**
 *  \brief Writes what became of a new certificate.
 *
 * @param connection  change of certificate to read
 * @return            a sentence for the user
 */
QString certificateText(const Connection &connection)
{
    const bool gateway = connection.gateway;
    switch (connection.result) {
    case Connection::Result::CertificateAccepted:
        return gateway ? i18nc("@item:intable", "The certificate of the gateway had changed: you accepted it for that time")
                       : i18nc("@item:intable", "The certificate of the server had changed: you accepted it for that time");
    case Connection::Result::CertificateRemembered:
        return gateway ? i18nc("@item:intable", "The certificate of the gateway had changed: you accepted and remembered it")
                       : i18nc("@item:intable", "The certificate of the server had changed: you accepted and remembered it");
    case Connection::Result::CertificateRefused:
        return gateway ? i18nc("@item:intable", "The certificate of the gateway had changed: you refused it")
                       : i18nc("@item:intable", "The certificate of the server had changed: you refused it");
    default:
        break;
    }
    return gateway ? i18nc("@item:intable", "The certificate of the gateway had changed: the settings of this server refused it")
                   : i18nc("@item:intable", "The certificate of the server had changed: the settings of this server refused it");
}


/**
 *  \brief Writes a connection for the list.
 *
 * @param connection  connection to read
 * @return            one text for each Column
 */
QStringList columns(const Connection &connection)
{
    const QString start = timeText(connection.start);
    switch (connection.result) {
    case Connection::Result::InProgress:
        return {start, i18nc("@item:intable end of a session", "In progress"), QString(), QString()};
    case Connection::Result::Unknown:
        return {start,
                i18nc("@item:intable end of a session", "Unknown"),
                QString(),
                i18nc("@item:intable why a session ended", "Remora or this computer stopped during the session")};
    case Connection::Result::EndedByUser:
        return {start, timeText(connection.end), durationText(connection), i18nc("@item:intable why a session ended", "You disconnected or logged out")};
    case Connection::Result::Ended:
        return {start, timeText(connection.end), durationText(connection), connection.reason};
    case Connection::Result::CertificateAccepted:
    case Connection::Result::CertificateRemembered:
    case Connection::Result::CertificateRefused:
    case Connection::Result::CertificateBlocked:
        return {start, QString(), QString(), certificateText(connection)};
    case Connection::Result::Failed:
        break;
    }
    return {start, QString(), QString(), i18nc("@item:intable %1 is why, such as: Server not found", "Could not connect: %1", connection.reason)};
}
}


HistoryDialog::HistoryDialog(const ConnectionHistory *history, const Machine &machine, bool recording, QWidget *parent)
    : QDialog(parent)
    , m_history(history)
    , m_machine(machine.id)
{
    setWindowTitle(i18nc("@title:window %1 is the name of a server", "Connection History of %1", machine.name));

    QString text = i18nc("@info %1 is a number",
                         "Remora keeps the last %1 connections of this server, for one year at most.",
                         ConnectionHistory::MaximumConnections);
    if (!recording) {
        text += QLatin1Char('\n') + i18nc("@info", "New connections are not added: the history is turned off in the settings of this server.");
    }
    auto *explanation = new QLabel(text, this);
    explanation->setTextFormat(Qt::PlainText);

    m_list = new QTreeWidget(this);
    m_list->setHeaderLabels({i18nc("@title:column of a session", "Start"),
                             i18nc("@title:column of a session", "End"),
                             i18nc("@title:column of a session", "Duration"),
                             i18nc("@title:column why a session ended", "Reason")});
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setAlternatingRowColors(true);
    m_list->header()->setSectionsMovable(false);
    m_list->setMinimumSize(fontMetrics().averageCharWidth() * 60, fontMetrics().height() * 8);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_clear = buttons->addButton(i18nc("@action:button", "Clear History…"), QDialogButtonBox::ActionRole);
    m_clear->setObjectName(QStringLiteral("clearHistory"));
    m_clear->setIcon(QIcon::fromTheme(QStringLiteral("edit-clear-history")));
    m_clear->setAutoDefault(false);
    connect(m_clear, &QPushButton::clicked, this, &HistoryDialog::clearRequested);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(explanation);
    layout->addWidget(m_list, 1);
    layout->addWidget(buttons);

    connect(history, &ConnectionHistory::changed, this, &HistoryDialog::refresh);
    refresh();
    fitToExplanation(this, explanation);
    // To see the reasons and more of the list
    resize(std::max(width(), fontMetrics().averageCharWidth() * 120), height() + fontMetrics().height() * 8);
    m_list->setFocus();
}


QString HistoryDialog::lastConnection(const ConnectionHistory &history, const QString &machine)
{
    const QList<Connection> connections = history.connections(machine);
    const auto last = std::find_if(connections.begin(), connections.end(), [](const Connection &connection) {
        return connection.result != Connection::Result::Failed && !connection.isCertificateChange();
    });
    if (last == connections.end()) {
        return i18nc("@info last connection of a server", "None in the history");
    }
    const QString start = timeText(last->start);
    switch (last->result) {
    case Connection::Result::InProgress:
        return i18nc("@info last connection of a server, %1 is a date and time", "In progress, since %1", start);
    case Connection::Result::Unknown:
    case Connection::Result::Failed:
    case Connection::Result::CertificateAccepted:
    case Connection::Result::CertificateRemembered:
    case Connection::Result::CertificateRefused:
    case Connection::Result::CertificateBlocked:
        return start;
    case Connection::Result::EndedByUser:
    case Connection::Result::Ended:
        break;
    }
    return i18nc("@info last connection of a server, %1 is a date and time, %2 a duration", "%1, for %2", start, durationText(*last));
}


void HistoryDialog::refresh()
{
    m_list->clear();
    const QList<Connection> connections = m_history->connections(m_machine);
    for (const Connection &connection : connections) {
        auto *item = new QTreeWidgetItem(m_list, columns(connection));
        // The column can be too narrow. The server can have sent a part of this text.
        QString toolTip = item->text(ReasonColumn).toHtmlEscaped();
        if (connection.isCertificateChange()) {
            toolTip += QLatin1String("<br/>")
                + i18nc("@info:tooltip %1 is a long number", "SHA-256 fingerprint of the new certificate: %1", connection.fingerprint).toHtmlEscaped();
        }
        item->setToolTip(ReasonColumn, QLatin1String("<qt>") + toolTip + QLatin1String("</qt>"));
    }
    for (const Column column : {StartColumn, EndColumn, DurationColumn}) {
        m_list->resizeColumnToContents(column);
    }
    m_clear->setEnabled(!connections.isEmpty());
}

