/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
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


/** Replaces the remote desktop when a session is over: says why, and how to connect again. */
class DisconnectedPage : public QWidget
{
    Q_OBJECT

public:
    /** @p server is its address, for the details that the user can copy. */
    DisconnectedPage(const ConnectionError &error, const QString &server, QWidget *parent = nullptr);

    /** Tells when the last attempt was. If it is @p recent, the message goes away for a moment, to be noticed. */
    void showAttempt(const QTime &time, bool recent);
    /** Lets the user choose whether to reconnect automatically. */
    void offerAutoReconnect(const QString &protocol, bool checked);
    void setDetailsShown(bool shown);

    /** Emits waited() after this time, unless the user decides otherwise. */
    void startCountdown(int seconds);
    /** Replaces the countdown while the server cannot be reached. Still emits waited() from time to time. */
    void waitForServer();
    void stopCountdown();

    /** What the choice to reconnect automatically does, which depends on the protocol. */
    static QString autoReconnectToolTip(const QString &protocol);

Q_SIGNALS:
    void reconnectRequested();
    /** The countdown is over. */
    void waited();
    /** The user has stopped the countdown. */
    void stopped();
    void closeRequested();
    void autoReconnectToggled(bool checked);
    void detailsToggled(bool shown);
    void detailsCopied();

private:
    void createDetails(const QString &text);
    void countDown();
    void updateCountdown();

    int m_seconds = 0; ///< Until the next attempt
    bool m_serverUnreachable = false;
    QTimer *m_timer = nullptr;
    KMessageWidget *m_message = nullptr;
    QLabel *m_countdown = nullptr;
    QPushButton *m_reconnect = nullptr;
    QPushButton *m_stop = nullptr;
    QCheckBox *m_autoReconnect = nullptr;
    QLabel *m_retried = nullptr;
    QPushButton *m_showDetails = nullptr;
    QPlainTextEdit *m_details = nullptr;
    QVBoxLayout *m_layout = nullptr;
};


#endif // REMORA_DISCONNECTEDPAGE_H

