/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "connectionhistory.h"

#include <algorithm>
#include <array>
#include <utility>


namespace
{
using Result = Connection::Result;

/** How the file names the results. Unknown is what InProgress becomes when the program starts again. */
constexpr std::array ResultNames{
    std::pair{Result::InProgress, "started"},
    std::pair{Result::EndedByUser, "user"},
    std::pair{Result::Ended, "ended"},
    std::pair{Result::Failed, "failed"},
};


QString nameOf(Result result)
{
    const auto it = std::find_if(ResultNames.begin(), ResultNames.end(), [result](const auto &entry) {
        return entry.first == result;
    });
    return it == ResultNames.end() ? QString() : QLatin1String(it->second);
}


Result resultNamed(const QString &name)
{
    const auto it = std::find_if(ResultNames.begin(), ResultNames.end(), [&name](const auto &entry) {
        return name == QLatin1String(entry.second);
    });
    return it == ResultNames.end() ? Result::Unknown : it->first;
}


/** Each connection has a number as its key: the higher, the more recent. */
QList<int> numbersOf(const KConfigGroup &group)
{
    QList<int> numbers;
    const QStringList keys = group.keyList();
    for (const QString &key : keys) {
        numbers.append(key.toInt());
    }
    std::sort(numbers.begin(), numbers.end());
    return numbers;
}


Connection read(const KConfigGroup &group, int number)
{
    const QStringList fields = group.readEntry(QString::number(number), QStringList());
    return {
        .start = QDateTime::fromString(fields.value(0), Qt::ISODate),
        .end = QDateTime::fromString(fields.value(1), Qt::ISODate),
        .result = resultNamed(fields.value(2)),
        .reason = fields.value(3),
    };
}


void write(KConfigGroup &group, int number, const Connection &connection)
{
    const auto text = [](const QDateTime &time) {
        return time.toUTC().toString(Qt::ISODate); // Empty if not valid
    };
    group.writeEntry(QString::number(number), QStringList{text(connection.start), text(connection.end), nameOf(connection.result), connection.reason});
}


void prune(KConfigGroup &group)
{
    const QDateTime oldest = QDateTime::currentDateTimeUtc().addYears(-1);
    const QList<int> numbers = numbersOf(group);
    const qsizetype excess = numbers.size() - ConnectionHistory::MaximumConnections;
    for (qsizetype i = 0; i < numbers.size(); ++i) {
        const QDateTime start = read(group, numbers.at(i)).start;
        if (i < excess || !start.isValid() || start < oldest) {
            group.deleteEntry(QString::number(numbers.at(i)));
        }
    }
}
}


std::chrono::milliseconds Connection::duration() const
{
    if (result == Result::Failed || !start.isValid() || !end.isValid()) {
        return {};
    }
    // The clock can have been set back
    return std::max(std::chrono::milliseconds(start.msecsTo(end)), std::chrono::milliseconds(0));
}


ConnectionHistory::ConnectionHistory(KSharedConfig::Ptr config, QObject *parent)
    : QObject(parent)
    , m_config(std::move(config))
{
    // Also for the machines that are not used any more
    const QStringList machines = m_config->groupList();
    for (const QString &machine : machines) {
        KConfigGroup group = m_config->group(machine);
        prune(group);
    }
    m_config->sync();
}


KSharedConfig::Ptr ConnectionHistory::defaultConfig()
{
    return KSharedConfig::openStateConfig(QStringLiteral("remorahistoryrc"));
}


QList<Connection> ConnectionHistory::connections(const QString &machine) const
{
    const KConfigGroup group = m_config->group(machine);
    const int current = m_current.value(machine);
    QList<Connection> result;
    const QList<int> numbers = numbersOf(group);
    for (const int number : numbers) {
        Connection connection = read(group, number);
        if (connection.result == Result::InProgress && number != current) {
            connection.result = Result::Unknown;
        }
        result.prepend(connection);
    }
    return result;
}


bool ConnectionHistory::isEmpty() const
{
    const QStringList machines = m_config->groupList();
    return std::all_of(machines.begin(), machines.end(), [this](const QString &machine) {
        return m_config->group(machine).keyList().isEmpty();
    });
}


void ConnectionHistory::start(const QString &machine)
{
    m_current[machine] = add(machine, {.start = QDateTime::currentDateTimeUtc(), .end = {}, .result = Result::InProgress, .reason = {}});
    save();
}


void ConnectionHistory::end(const QString &machine, const QString &reason)
{
    const int number = m_current.take(machine);
    if (number == 0) {
        return; // Not recorded, or erased in the meantime
    }
    KConfigGroup group = m_config->group(machine);
    Connection connection = read(group, number);
    connection.end = QDateTime::currentDateTimeUtc();
    connection.result = reason.isEmpty() ? Result::EndedByUser : Result::Ended;
    connection.reason = reason;
    write(group, number, connection);
    save();
}


void ConnectionHistory::fail(const QString &machine, const QDateTime &start, const QString &reason)
{
    add(machine, {.start = start, .end = QDateTime::currentDateTimeUtc(), .result = Result::Failed, .reason = reason});
    save();
}


bool ConnectionHistory::clear(const QString &machine)
{
    m_current.remove(machine);
    m_config->group(machine).deleteGroup();
    return save();
}


bool ConnectionHistory::clearAll()
{
    m_current.clear();
    const QStringList machines = m_config->groupList();
    for (const QString &machine : machines) {
        m_config->group(machine).deleteGroup();
    }
    return save();
}


int ConnectionHistory::add(const QString &machine, const Connection &connection)
{
    KConfigGroup group = m_config->group(machine);
    const QList<int> numbers = numbersOf(group);
    const int number = numbers.isEmpty() ? 1 : numbers.last() + 1;
    write(group, number, connection);
    prune(group);
    return number;
}


bool ConnectionHistory::save()
{
    const bool saved = m_config->sync();
    Q_EMIT changed();
    return saved;
}

