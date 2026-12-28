/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    connectionhistory.h
 *  \brief   History of the connections to each machine.
 *
 *           The history is only used to show the user when a machine was used, why a session
 *           ended, and when the certificate of the server changed. The main window records
 *           the connections, and HistoryDialog shows them.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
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

/**
 *  \brief A session with a machine, an attempt that failed, or a certificate that was not the
 *         one the user had accepted for good.
 */
struct Connection {
    /*! How a connection ended, or what became of the new certificate. */
    enum class Result {
        InProgress,            /*!< The session is open.                                 */
        Unknown,               /*!< The program stopped before the end of the session.   */
        EndedByUser,           /*!< The user closed the session.                         */
        Ended,                 /*!< For another reason.                                  */
        Failed,                /*!< There was no session.                                */
        CertificateAccepted,   /*!< The user accepted the new certificate for this time. */
        CertificateRemembered, /*!< The user accepted the new certificate for good.      */
        CertificateRefused,    /*!< The user refused the new certificate.                */
        CertificateBlocked,    /*!< The settings of the machine refused it.              */
    };

    QDateTime start;                    /*!< Of the session or of the attempt, or when it was answered. */
    QDateTime end = {};                 /*!< Not valid while in progress, if unknown, or for a
                                             certificate.                                               */
    Result result = Result::InProgress; /*!< How it ended.                                              */
    QString reason = {};                /*!< In the language of the user. Only with Ended and Failed.   */
    QString fingerprint = {};           /*!< SHA-256 of the new certificate. Only for a certificate.    */
    bool gateway = false;               /*!< Whether the certificate is the one of the gateway.         */

    /**
     *  \brief Tells whether this is a change of certificate, and not a connection.
     *
     * @retval true   the certificate was not the one accepted before
     * @retval false  this is a session, or an attempt that failed
     */
    bool isCertificateChange() const;

    /**
     *  \brief Tells how long the session lasted.
     *
     * @return  the duration, zero unless the session is over
     */
    std::chrono::milliseconds duration() const;
};


/**
 *  \brief The last connections of each machine, by the id of the machine.
 *
 *      Every change is saved at once, in a file apart from the machines, which the user can
 *      give to others.
 *
 *      Neither the accounts nor the passwords are kept here.
 */
class ConnectionHistory : public QObject
{
    Q_OBJECT

public:
    /*! Maximum number of connections kept for each machine.
     *
     *      The oldest ones are forgotten beyond this number. All are after one year.
     */
    static constexpr int MaximumConnections = 100;

    /**
     *  \brief Opens the history, and forgets the connections that are too old.
     *
     * @param config  file of the history, see defaultConfig()
     * @param parent  owner of this object
     */
    explicit ConnectionHistory(KSharedConfig::Ptr config, QObject *parent = nullptr);

    /**
     *  \brief Gives the user's own file.
     *
     * @return  the file used by the application, unlike those of the tests
     */
    static KSharedConfig::Ptr defaultConfig();

    /**
     *  \brief Lists the connections to a machine.
     *
     * @param machine  id of the machine
     * @return         the connections, the most recent first
     */
    QList<Connection> connections(const QString &machine) const;

    /**
     *  \brief Tells whether the history has no connection at all.
     *
     * @retval true   no machine has a history
     * @retval false  at least one machine has a history
     */
    bool isEmpty() const;

    /**
     *  \brief Records that a session starts now.
     *
     * @param machine  id of the machine
     */
    void start(const QString &machine);

    /**
     *  \brief Records that the session in progress ends now.
     *
     *      Does nothing if the machine has no session in progress.
     *
     * @param machine  id of the machine
     * @param reason   why the session ended, in the language of the user, or an empty text if
     *                 the user ended it
     */
    void end(const QString &machine, const QString &reason);

    /**
     *  \brief Records that an attempt to connect fails now.
     *
     * @param machine  id of the machine
     * @param start    when the attempt started
     * @param reason   why it failed, in the language of the user
     */
    void fail(const QString &machine, const QDateTime &start, const QString &reason);

    /**
     *  \brief Records that a machine shows now another certificate than the one accepted before.
     *
     *      Does not change the session in progress.
     *
     * @param machine      id of the machine
     * @param result       what became of the certificate, one of the results for them
     * @param fingerprint  SHA-256 of the new certificate
     * @param gateway      whether it is the certificate of the gateway
     */
    void addCertificateChange(const QString &machine, Connection::Result result, const QString &fingerprint, bool gateway);

    /**
     *  \brief Erases the history of a machine.
     *
     * @param machine  id of the machine
     * @retval true    the history is erased
     * @retval false   the file still has what should be erased
     */
    bool clear(const QString &machine);

    /**
     *  \brief Erases the history of all machines.
     *
     * @retval true   the history is erased
     * @retval false  the file still has what should be erased
     */
    bool clearAll();

Q_SIGNALS:
    /**
     *  \brief Emitted after each change of the history.
     */
    void changed();

private:
    /**
     *  \brief Writes a new connection, then forgets those in excess.
     *
     * @param machine     id of the machine
     * @param connection  connection to write
     * @return            the number of the connection in the file
     */
    int add(const QString &machine, const Connection &connection);

    /**
     *  \brief Writes the file to the disk and emits changed().
     *
     * @retval true   the file is written
     * @retval false  the changes are only in memory
     */
    bool save();

    KSharedConfig::Ptr m_config;   /*!< File of the history, with one group per machine.   */
    QHash<QString, int> m_current; /*!< The number of the session in progress, by machine. */
};


#endif // REMORA_CONNECTIONHISTORY_H

