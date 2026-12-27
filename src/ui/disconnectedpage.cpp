/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    disconnectedpage.cpp
 *  \brief   Content of the page shown when a session is over, and its countdown.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-26
 */

#include "disconnectedpage.h"

#include "connectionerror.h"
#include "wrappedtext.h"

#include <KAboutData>
#include <KLocalizedString>
#include <KMessageWidget>

#include <QCheckBox>
#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

#include <chrono>

using namespace std::chrono_literals;

/*! Time during which the message goes away after a new attempt.
 *
 *      A new attempt can fail at once, with the same message. This lets the user notice it.
 */
static constexpr std::chrono::milliseconds RetryNotice = 500ms;

/*! Time before trying to reach a server that does not answer, in seconds.
 *
 *      Remora tries anyway, in case it is wrong about the server.
 */
static constexpr int UnreachableDelay = 60;

/*! Space between two buttons, in pixels. */
static constexpr int ButtonSpacing = 8;


/**
 *  \brief Gathers everything that helps to understand an error, without the account nor the
 *         password.
 *
 * @param error   error to describe
 * @param server  address of the server
 * @return        a text of several lines, for the user or a bug report
 */
static QString detailsText(const ConnectionError &error, const QString &server)
{
    QStringList lines{
        QStringLiteral("Remora %1").arg(KAboutData::applicationData().version()),
        i18nc("@info %1 is an address", "Server: %1", server),
        i18nc("@info %1 is what Remora was doing", "Step: %1", ConnectionError::stageName(error.stage)),
        i18nc("@info %1 is the kind of error", "Error: %1", error.title),
    };
    if (!error.message.isEmpty()) {
        lines.append(error.message);
    }
    if (!error.details.isEmpty()) {
        lines.append(i18nc("@info %1 is a technical text", "Technical details: %1", error.details));
    }
    if (!error.steps.isEmpty()) {
        lines.append(QString());
        lines.append(i18nc("@info before a list", "What you can try:"));
        for (const QString &step : error.steps) {
            lines.append(QStringLiteral("- ") + step);
        }
    }
    return lines.join(QLatin1Char('\n'));
}


DisconnectedPage::DisconnectedPage(const ConnectionError &error, const QString &server, QWidget *parent)
    : QWidget(parent)
{
    // One short sentence. The details have the rest.
    const QString reason = error.message.isEmpty() ? error.title : error.message;
    // Escaped, as the text can come from the server
    m_message = new KMessageWidget(QLatin1String("<qt>") + reason.toHtmlEscaped() + QLatin1String("</qt>"), this);
    m_message->setMessageType(KMessageWidget::Error);
    m_message->setIcon(QIcon::fromTheme(QStringLiteral("dialog-error")));
    m_message->setCloseButtonVisible(false);
    m_message->setWordWrap(true);
    keepAllLines(m_message);
    // Not on the page, where it would replace the width that the buttons need
    m_message->setMinimumWidth(50 * fontMetrics().averageCharWidth());

    m_countdown = new QLabel(this);
    m_countdown->setObjectName(QStringLiteral("countdown"));
    m_timer = new QTimer(this);
    m_timer->setInterval(1s);
    connect(m_timer, &QTimer::timeout, this, &DisconnectedPage::countDown);

    m_reconnect = new QPushButton(QIcon::fromTheme(QStringLiteral("view-refresh")), QString(), this);
    m_reconnect->setObjectName(QStringLiteral("reconnect"));
    connect(m_reconnect, &QPushButton::clicked, this, [this] {
        stopCountdown();
        Q_EMIT reconnectRequested();
    });
    m_stop = new QPushButton(QIcon::fromTheme(QStringLiteral("process-stop")), i18nc("@action:button", "Stop Reconnecting"), this);
    m_stop->setObjectName(QStringLiteral("stopReconnecting"));
    connect(m_stop, &QPushButton::clicked, this, [this] {
        stopCountdown();
        m_reconnect->setFocus(Qt::OtherFocusReason); // The button that had it is gone
        Q_EMIT stopped();
    });
    auto *close = new QPushButton(QIcon::fromTheme(QStringLiteral("window-close")), i18nc("@action:button", "Close"), this);
    close->setObjectName(QStringLiteral("close"));
    connect(close, &QPushButton::clicked, this, &DisconnectedPage::closeRequested);
    for (QPushButton *button : {m_reconnect, m_stop, close}) {
        button->setAutoDefault(true); // Enter also presses it
    }
    setFocusProxy(m_reconnect);

    m_autoReconnect = new QCheckBox(i18nc("@option:check", "Reconnect automatically"), this);
    m_autoReconnect->setObjectName(QStringLiteral("autoReconnect"));
    m_autoReconnect->hide();
    connect(m_autoReconnect, &QCheckBox::toggled, this, &DisconnectedPage::autoReconnectToggled);
    m_retried = new QLabel(this);
    m_retried->setObjectName(QStringLiteral("retried"));
    m_retried->hide();

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(ButtonSpacing);
    buttons->addStretch();
    buttons->addWidget(m_reconnect);
    buttons->addWidget(m_stop);
    buttons->addWidget(close);
    buttons->addStretch();
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(24, 24, 24, 24);
    m_layout->setSpacing(24);
    m_layout->addStretch(1);
    m_layout->addWidget(m_message);
    m_layout->addWidget(m_countdown, 0, Qt::AlignHCenter);
    m_layout->addLayout(buttons);
    m_layout->addWidget(m_autoReconnect, 0, Qt::AlignHCenter);
    m_layout->addWidget(m_retried, 0, Qt::AlignHCenter);
    createDetails(detailsText(error, server));
    m_layout->addStretch(1);
    updateCountdown();
}


void DisconnectedPage::createDetails(const QString &text)
{
    m_showDetails = new QPushButton(this);
    m_showDetails->setObjectName(QStringLiteral("showDetails"));
    connect(m_showDetails, &QPushButton::clicked, this, [this] {
        const bool shown = m_details->isHidden();
        setDetailsShown(shown);
        Q_EMIT detailsToggled(shown);
    });
    auto *copy = new QPushButton(QIcon::fromTheme(QStringLiteral("edit-copy")), i18nc("@action:button", "Copy Details"), this);
    copy->setObjectName(QStringLiteral("copyDetails"));
    connect(copy, &QPushButton::clicked, this, [this] {
        QGuiApplication::clipboard()->setText(m_details->toPlainText());
        Q_EMIT detailsCopied();
    });

    m_details = new QPlainTextEdit(text, this);
    m_details->setObjectName(QStringLiteral("details"));
    m_details->setReadOnly(true);
    m_details->setMinimumHeight(6 * m_details->fontMetrics().lineSpacing());

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(ButtonSpacing);
    buttons->addStretch();
    buttons->addWidget(m_showDetails);
    buttons->addWidget(copy);
    buttons->addStretch();
    m_layout->addLayout(buttons);
    m_layout->addWidget(m_details, 4);
    setDetailsShown(false);
}


void DisconnectedPage::showAttempt(const QTime &time, bool recent)
{
    m_retried->setText(i18nc("@info %1 is a time", "Last attempt at %1", QLocale().toString(time, QStringLiteral("HH:mm:ss"))));
    m_retried->show();
    if (recent) {
        QSizePolicy policy = m_message->sizePolicy();
        policy.setRetainSizeWhenHidden(true); // The buttons stay in place
        m_message->setSizePolicy(policy);
        m_message->hide();
        QTimer::singleShot(RetryNotice, m_message, &QWidget::show);
    }
}


void DisconnectedPage::offerAutoReconnect(const QString &protocol, bool checked)
{
    m_autoReconnect->setToolTip(autoReconnectToolTip(protocol));
    const QSignalBlocker blocker(m_autoReconnect); // Not a choice of the user
    m_autoReconnect->setChecked(checked);
    m_autoReconnect->show();
}


void DisconnectedPage::setDetailsShown(bool shown)
{
    m_details->setVisible(shown);
    m_showDetails->setText(shown ? i18nc("@action:button", "Hide Details") : i18nc("@action:button", "Show Details"));
}


void DisconnectedPage::startCountdown(int seconds)
{
    m_seconds = seconds;
    m_serverUnreachable = false;
    m_timer->start();
    updateCountdown();
}


void DisconnectedPage::waitForServer()
{
    startCountdown(UnreachableDelay);
    m_serverUnreachable = true;
    updateCountdown();
}


void DisconnectedPage::stopCountdown()
{
    m_timer->stop();
    updateCountdown();
}


void DisconnectedPage::countDown()
{
    --m_seconds;
    if (m_seconds > 0) {
        updateCountdown();
        return;
    }
    stopCountdown();
    Q_EMIT waited();
}


void DisconnectedPage::updateCountdown()
{
    const bool waiting = m_timer->isActive();
    m_countdown->setText(m_serverUnreachable ? i18nc("@info", "Waiting for the server, to reconnect as soon as it answers…")
                                             : i18ncp("@info", "Reconnecting in %1 second…", "Reconnecting in %1 seconds…", m_seconds));
    m_countdown->setVisible(waiting);
    m_stop->setVisible(waiting);
    m_reconnect->setText(waiting ? i18nc("@action:button", "Reconnect Now") : i18nc("@action:button", "Reconnect"));
}


QString DisconnectedPage::autoReconnectToolTip(const QString &protocol)
{
    if (protocol == QLatin1String("vnc")) {
        return i18nc("@info:tooltip",
                     "Connects again when the session is lost. VNC does not tell whether you logged out: Remora can then open a new desktop. "
                     "To leave without closing the desktop, use Disconnect.");
    }
    return i18nc("@info:tooltip", "Connects again when the session is lost, but not after you log out.");
}

