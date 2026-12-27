/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    disconnectedpage.h
 *  \brief   Page shown in the window of a session when the connection is lost or fails.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */


#ifndef REMORA_DISCONNECTEDPAGE_H
#define REMORA_DISCONNECTEDPAGE_H

#include <QWidget>

class ConnectionError;
class KMessageWidget;
class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTime;
class QTimer;
class QVBoxLayout;


/**
 *  \brief Replaces the remote desktop when a session is over: says why, and how to connect
 *         again.
 */
class DisconnectedPage : public QWidget
{
    Q_OBJECT

public:
    /**
     *  \brief Creates the page, without countdown.
     *
     * @param error   why the session is over
     * @param server  address of the server, for the details that the user can copy
     * @param parent  owner of this widget
     */
    DisconnectedPage(const ConnectionError &error, const QString &server, QWidget *parent = nullptr);

    /**
     *  \brief Tells when the last attempt was.
     *
     * @param time    time of the attempt
     * @param recent  whether the message goes away for a moment, to be noticed
     */
    void showAttempt(const QTime &time, bool recent);

    /**
     *  \brief Lets the user choose whether to reconnect automatically.
     *
     * @param protocol  URL scheme of the protocol, for the tooltip
     * @param checked   current choice
     */
    void offerAutoReconnect(const QString &protocol, bool checked);

    /**
     *  \brief Shows or hides the details of the error.
     *
     * @param shown  whether to show them
     */
    void setDetailsShown(bool shown);

    /**
     *  \brief Starts the time before the next attempt.
     *
     *      Emits waited() after this time, unless the user decides otherwise.
     *
     * @param seconds  time to wait, in seconds
     */
    void startCountdown(int seconds);

    /**
     *  \brief Replaces the countdown while the server cannot be reached.
     *
     *      Still emits waited() from time to time.
     */
    void waitForServer();

    /**
     *  \brief Stops the countdown, or the wait for the server.
     */
    void stopCountdown();

    /**
     *  \brief Explains what the choice to reconnect automatically does.
     *
     * @param protocol  URL scheme of the protocol, on which the explanation depends
     * @return          the text of the tooltip
     */
    static QString autoReconnectToolTip(const QString &protocol);

Q_SIGNALS:
    /**
     *  \brief Emitted when the user wants to connect again now.
     */
    void reconnectRequested();

    /**
     *  \brief Emitted when the countdown is over.
     */
    void waited();

    /**
     *  \brief Emitted when the user has stopped the countdown.
     */
    void stopped();

    /**
     *  \brief Emitted when the user wants to close the session.
     */
    void closeRequested();

    /**
     *  \brief Emitted when the user chooses whether to reconnect automatically.
     *
     * @param checked  the new choice
     */
    void autoReconnectToggled(bool checked);

    /**
     *  \brief Emitted when the user shows or hides the details.
     *
     * @param shown  whether they are shown
     */
    void detailsToggled(bool shown);

    /**
     *  \brief Emitted when the user has copied the details to the clipboard.
     */
    void detailsCopied();

private:
    /**
     *  \brief Creates the text with the details and its buttons.
     *
     * @param text  details of the error
     */
    void createDetails(const QString &text);

    /**
     *  \brief Counts one second, and emits waited() at the end.
     */
    void countDown();

    /**
     *  \brief Updates the text of the countdown and the buttons that depend on it.
     */
    void updateCountdown();

    int m_seconds = 0;                    /*!< Until the next attempt.                          */
    bool m_serverUnreachable = false;     /*!< Whether the page waits for the server to answer. */
    QTimer *m_timer = nullptr;            /*!< Ticks every second during the countdown.         */
    KMessageWidget *m_message = nullptr;  /*!< Why the session is over.                         */
    QLabel *m_countdown = nullptr;        /*!< Time before the next attempt.                    */
    QPushButton *m_reconnect = nullptr;   /*!< Connects again now.                              */
    QPushButton *m_stop = nullptr;        /*!< Stops the countdown.                             */
    QCheckBox *m_autoReconnect = nullptr; /*!< Choice to reconnect automatically.               */
    QLabel *m_retried = nullptr;          /*!< Time of the last attempt.                        */
    QPushButton *m_showDetails = nullptr; /*!< Shows or hides the details.                      */
    QPlainTextEdit *m_details = nullptr;  /*!< Details of the error.                            */
    QVBoxLayout *m_layout = nullptr;      /*!< Layout of the whole page.                        */
};


#endif // REMORA_DISCONNECTEDPAGE_H

