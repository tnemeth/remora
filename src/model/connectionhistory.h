/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef REMORA_CONNECTIONHISTORY_H
#define REMORA_CONNECTIONHISTORY_H

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>

#include <chrono>

/** A session with a machine, or an attempt that failed. */
struct Connection {
    enum class Result {
        InProgress,
        Unknown, ///< The program stopped before the end of the session
        EndedByUser,
        Ended, ///< For another reason
        Failed, ///< There was no session
    };

    QDateTime start; ///< Of the session, or of the attempt
    QDateTime end; ///< Not valid while in progress, or if unknown
    Result result = Result::InProgress;
    QString reason; ///< In the language of the user. Only with Ended and Failed.

    /** Zero unless the session is over. */
    std::chrono::milliseconds duration() const;
};


/**
 * The last connections of each machine, by the id of the machine. Every change is saved at once,
 * in a file apart from the machines, which the user can give to others.
 *
 * Neither the accounts nor the passwords are kept here.
 */
class ConnectionHistory : public QObject
{
    Q_OBJECT

public:
    /** The oldest ones are forgotten beyond this number, for each machine. All are after one year. */
    static constexpr int MaximumConnections = 100;

    explicit ConnectionHistory(KSharedConfig::Ptr config, QObject *parent = nullptr);

    /** The user's own file. */
    static KSharedConfig::Ptr defaultConfig();

    /** The most recent first. */
    QList<Connection> connections(const QString &machine) const;
    bool isEmpty() const;

    /** A session starts now. */
    void start(const QString &machine);
    /** The session in progress ends now. Does nothing without one. An empty @p reason means that the user ended it. */
    void end(const QString &machine, const QString &reason);
    /** An attempt that started at @p start fails now. */
    void fail(const QString &machine, const QDateTime &start, const QString &reason);

    /** Both return false if the file still has what they erased. */
    bool clear(const QString &machine);
    bool clearAll();

Q_SIGNALS:
    void changed();

private:
    int add(const QString &machine, const Connection &connection);
    bool save();

    KSharedConfig::Ptr m_config;
    QHash<QString, int> m_current; ///< The number of the session in progress, by machine
};


#endif // REMORA_CONNECTIONHISTORY_H

