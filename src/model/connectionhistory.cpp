/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    connectionhistory.cpp
 *  \brief   Reading and writing of the history file.
 *
 *           Each machine has a group in the file, named after its id. Each connection is an
 *           entry of this group: its key is a number, its value is a list with the start, the
 *           end, the result and the reason. Dates are in UTC. For a change of certificate,
 *           the fingerprint and "gateway" or "server" follow.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */

#include "connectionhistory.h"

#include <algorithm>
#include <array>
#include <utility>


namespace
{
/*! Short name for the results of a connection. */
using Result = Connection::Result;

/*! How the file names the results.
 *
 *      Unknown is what InProgress becomes when the program starts again.
 */
constexpr std::array ResultNames{
    std::pair{Result::InProgress, "started"},
    std::pair{Result::EndedByUser, "user"},
    std::pair{Result::Ended, "ended"},
    std::pair{Result::Failed, "failed"},
    std::pair{Result::CertificateAccepted, "certificate-accepted"},
    std::pair{Result::CertificateRemembered, "certificate-remembered"},
    std::pair{Result::CertificateRefused, "certificate-refused"},
    std::pair{Result::CertificateBlocked, "certificate-blocked"},
};


/*! What the file writes for the certificate of a gateway. */
constexpr QLatin1String GatewayName("gateway");


/**
 *  \brief Gives the name of a result in the file.
 *
 * @param result  result to look for
 * @return        the name, empty for a result that is never written
 */
QString nameOf(Result result)
{
    const auto it = std::find_if(ResultNames.begin(), ResultNames.end(), [result](const auto &entry) {
        return entry.first == result;
    });
    return it == ResultNames.end() ? QString() : QLatin1String(it->second);
}


/**
 *  \brief Finds a result from its name in the file.
 *
 * @param name  name read from the file
 * @return      the result, Unknown if no result has this name
 */
Result resultNamed(const QString &name)
{
    const auto it = std::find_if(ResultNames.begin(), ResultNames.end(), [&name](const auto &entry) {
        return name == QLatin1String(entry.second);
    });
    return it == ResultNames.end() ? Result::Unknown : it->first;
}


/**
 *  \brief Lists the connections of a machine.
 *
 *      Each connection has a number as its key: the higher, the more recent.
 *
 * @param group  group of the machine
 * @return       the numbers, in ascending order
 */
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


/**
 *  \brief Reads a connection from the file.
 *
 * @param group   group of the machine
 * @param number  number of the connection
 * @return        the connection, with invalid dates if they cannot be read
 */
Connection read(const KConfigGroup &group, int number)
{
    const QStringList fields = group.readEntry(QString::number(number), QStringList());
    return {
        .start = QDateTime::fromString(fields.value(0), Qt::ISODate),
        .end = QDateTime::fromString(fields.value(1), Qt::ISODate),
        .result = resultNamed(fields.value(2)),
        .reason = fields.value(3),
        .fingerprint = fields.value(4),
        .gateway = fields.value(5) == GatewayName,
    };
}


/**
 *  \brief Writes a connection to the file.
 *
 * @param group       group of the machine
 * @param number      number of the connection, replaced if it exists
 * @param connection  connection to write
 */
void write(KConfigGroup &group, int number, const Connection &connection)
{
    const auto text = [](const QDateTime &time) {
        return time.toUTC().toString(Qt::ISODate); // Empty if not valid
    };
    QStringList fields{text(connection.start), text(connection.end), nameOf(connection.result), connection.reason};
    if (connection.isCertificateChange()) {
        fields << connection.fingerprint << (connection.gateway ? GatewayName : QLatin1String("server"));
    }
    group.writeEntry(QString::number(number), fields);
}


/**
 *  \brief Forgets the connections in excess, those older than one year and those without a
 *         valid date.
 *
 * @param group  group of the machine
 */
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


bool Connection::isCertificateChange() const
{
    switch (result) {
    case Result::CertificateAccepted:
    case Result::CertificateRemembered:
    case Result::CertificateRefused:
    case Result::CertificateBlocked:
        return true;
    case Result::InProgress:
    case Result::Unknown:
    case Result::EndedByUser:
    case Result::Ended:
    case Result::Failed:
        break;
    }
    return false;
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


void ConnectionHistory::addCertificateChange(const QString &machine, Connection::Result result, const QString &fingerprint, bool gateway)
{
    add(machine, {.start = QDateTime::currentDateTimeUtc(), .result = result, .fingerprint = fingerprint, .gateway = gateway});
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

