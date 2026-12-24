/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionwindow.h"

#include "hostsettings.h"
#include "questions.h"
#include "remoteviewfactory.h"
#include "sessionbar.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KMessageDialog>
#include <KMessageWidget>
#include <KStandardGuiItem>

#include <QApplication>
#include <QCloseEvent>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStatusBar>
#include <QVBoxLayout>

#include <utility>

namespace
{
/** Tells the view how much room it has, so it can scale or change the remote resolution. */
class SessionArea : public QScrollArea
{
public:
    using QScrollArea::QScrollArea;

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QScrollArea::resizeEvent(event);
        if (auto *view = qobject_cast<RemoteView *>(widget())) {
            view->scaleResize(width() - 2 * frameWidth(), height() - 2 * frameWidth());
        }
    }
};
}

SessionWindow::SessionWindow(RemoteViewFactory *factory, const QUrl &url, const KConfigGroup &settings, QWidget *parent)
    : QMainWindow(parent)
    , m_name(url.toDisplayString(QUrl::StripTrailingSlash))
    , m_area(new SessionArea(this))
    , m_view(factory->createView(this, url, settings))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(m_name);
    resize(1024, 768);

    m_area->setFrameStyle(QFrame::NoFrame);
    m_area->setAlignment(Qt::AlignCenter);

    m_securityWarning = new KMessageWidget(this);
    m_securityWarning->setMessageType(KMessageWidget::Warning);
    m_securityWarning->setPosition(KMessageWidget::Header);
    m_securityWarning->setWordWrap(true);
    m_securityWarning->hide();

    auto *content = new QWidget(this);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    layout->addWidget(m_securityWarning);
    layout->addWidget(m_area, 1);
    setCentralWidget(content);

    const HostSettings *hostSettings = m_view->hostSettings();
    m_view->showLocalCursor(hostSettings->showLocalCursor() ? RemoteView::CursorOn : RemoteView::CursorOff);
    m_view->setViewOnly(hostSettings->viewOnly());
    m_view->setZoomFactor(hostSettings->zoomFactor() / 100.0);
    // The RDP view has its own setting, which it already follows. This call would overwrite it.
    if (!m_view->scaling()) {
        m_view->enableScaling(hostSettings->windowedScale());
    }
    m_area->setWidget(m_view);
    connect(new SessionBar(m_area), &SessionBar::managerRequested, this, &SessionWindow::managerRequested);

    connect(m_view, &RemoteView::statusChanged, this, &SessionWindow::updateStatus);
    connect(m_view, &RemoteView::connectionError, this, &SessionWindow::handleError);
    connect(m_view, &RemoteView::disconnected, this, &SessionWindow::handleDisconnected);
    connect(m_view, &RemoteView::keyboardReleaseRequested, this, [this] {
        setFocus(Qt::OtherFocusReason);
    });
}

SessionWindow::~SessionWindow()
{
    if (RemoteView *view = std::exchange(m_view, nullptr)) {
        // Views emit signals while they are deleted
        view->disconnect(this);
        delete view;
    }
}

void SessionWindow::open()
{
    show();
    m_view->setFocus(Qt::OtherFocusReason);
    updateStatus(m_view->status());
    m_view->start();
}

void SessionWindow::endSession()
{
    releaseView(); // Nothing is left to confirm
    close();
}

RemoteView *SessionWindow::view() const
{
    return m_view;
}

QPixmap SessionWindow::screenshot() const
{
    return m_view && m_view->status() == RemoteView::Connected ? m_view->takeScreenshot() : QPixmap();
}

QString SessionWindow::statusText(RemoteView::RemoteStatus status)
{
    switch (status) {
    case RemoteView::Connecting:
        return i18nc("@info:status", "Connecting…");
    case RemoteView::Authenticating:
        return i18nc("@info:status", "Authenticating…");
    case RemoteView::Preparing:
        return i18nc("@info:status", "Preparing the session…");
    case RemoteView::Connected:
        return i18nc("@info:status", "Connected");
    case RemoteView::Disconnecting:
        return i18nc("@info:status", "Disconnecting…");
    case RemoteView::Disconnected:
        return i18nc("@info:status", "Disconnected");
    }
    return {};
}

void SessionWindow::closeEvent(QCloseEvent *event)
{
    // Never holds back the end of the desktop session
    if (m_view && m_view->status() == RemoteView::Connected && !qApp->isSavingSession() && Questions::isAsked(Questions::Question::CloseSession)) {
        event->ignore();
        confirmClosing();
        return;
    }
    releaseView();
    QMainWindow::closeEvent(event);
}

void SessionWindow::confirmClosing()
{
    if (m_closeQuestion) {
        return;
    }
    auto *dialog =
        new KMessageDialog(KMessageDialog::WarningContinueCancel, xi18nc("@info", "Disconnect from <resource>%1</resource>?", windowTitle()), this);
    m_closeQuestion = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setCaption(i18nc("@title:window", "Close Session"));
    dialog->setButtons(KGuiItem(i18nc("@action:button", "Disconnect"), QStringLiteral("network-disconnect")), KGuiItem(), KStandardGuiItem::cancel());
    dialog->setDontAskAgainText(i18nc("@option:check", "Do not ask again"));
    connect(dialog, &QDialog::finished, this, [this, dialog](int result) {
        if (result != KMessageDialog::PrimaryAction) {
            return;
        }
        if (dialog->isDontAskAgainChecked()) {
            Questions::stopAsking(Questions::Question::CloseSession);
            Q_EMIT questionStopped();
        }
        // The dialog, a child of this window, is still emitting this signal
        QMetaObject::invokeMethod(this, &SessionWindow::endSession, Qt::QueuedConnection);
    });
    dialog->open();
}

void SessionWindow::updateStatus(RemoteView::RemoteStatus status)
{
    if (!m_view) {
        return;
    }
    if (status == RemoteView::Connected) {
        m_wasConnected = true;
        // Warnings from the connection phase do not explain a later disconnection
        m_error.reset();
        showSecurity();
    }
    statusBar()->showMessage(statusText(status));
    Q_EMIT statusChanged(status);
}

void SessionWindow::showSecurity()
{
    // The tunnel encrypts the connection, and has checked the key of the server
    if (m_view->usesSshTunnel()) {
        return;
    }
    switch (m_view->encryption()) {
    case RemoteView::Encryption::Unknown:
    case RemoteView::Encryption::Encrypted:
        return;
    case RemoteView::Encryption::NotSecure:
        m_securityWarning->setText(
            i18nc("@info", "This session is not secure. Others on the network could see the remote desktop and what you type, or change them."));
        break;
    case RemoteView::Encryption::ServerNotVerified:
        m_securityWarning->setText(
            i18nc("@info", "This session is encrypted, but nothing proves that this is the right server. Someone could be intercepting the connection."));
        break;
    }
    m_securityWarning->show();
}

void SessionWindow::handleError(const ConnectionError &error)
{
    // Only the first fatal error is the cause, the next ones come from the teardown
    if (!m_view || m_view->canceledByUser() || (m_error && m_error->fatal)) {
        return;
    }
    m_error = error;
    if (error.fatal) {
        // VNC does not say that the user logged out, unlike RDP: the server only closes
        // the connection. A reason worth reading comes with a message.
        const bool loggedOut = m_wasConnected && error.stage == ConnectionError::Stage::SessionEnded && error.message.isEmpty();
        // The view is still emitting this signal: release it later
        QMetaObject::invokeMethod(
            this,
            [this, error, loggedOut] {
                if (!m_view) {
                    return;
                }
                if (loggedOut) {
                    endSession();
                } else {
                    endWithError(error);
                }
            },
            Qt::QueuedConnection);
    } else {
        statusBar()->showMessage(error.title);
    }
}

void SessionWindow::handleDisconnected()
{
    // The reason may arrive just after this signal
    QMetaObject::invokeMethod(
        this,
        [this] {
            if (!m_view) {
                return;
            }
            if (m_view->canceledByUser()) {
                endSession();
            } else if (m_error && m_error->fatal) {
                // handleError() already deals with it
            } else if (m_error) {
                endWithError(*m_error);
            } else {
                endWithError(ConnectionError::create(m_wasConnected ? ConnectionError::Stage::SessionEnded : ConnectionError::Stage::Unknown));
            }
        },
        Qt::QueuedConnection);
}

void SessionWindow::endWithError(const ConnectionError &error)
{
    releaseView();

    // One short sentence. The log has the details.
    const QString reason = error.message.isEmpty() ? error.title : error.message;
    auto *content = new QWidget(this);
    // Escaped, as the text can come from the server
    auto *message = new KMessageWidget(QLatin1String("<qt>") + reason.toHtmlEscaped() + QLatin1String("</qt>"), content);
    message->setMessageType(KMessageWidget::Error);
    message->setIcon(QIcon::fromTheme(QStringLiteral("dialog-error")));
    message->setCloseButtonVisible(false);
    message->setWordWrap(true);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->addStretch();
    layout->addWidget(message);
    layout->addStretch();
    setCentralWidget(content); // Deletes the previous one
    m_securityWarning = nullptr;
    m_area = nullptr;
    statusBar()->showMessage(statusText(RemoteView::Disconnected));
    Q_EMIT statusChanged(RemoteView::Disconnected);
}

void SessionWindow::releaseView()
{
    // Cleared first: quitting emits signals that must find the session already ended
    RemoteView *view = std::exchange(m_view, nullptr);
    if (!view) {
        return;
    }
    if (m_closeQuestion) {
        m_closeQuestion->reject(); // The session ended before the answer
    }
    if (!view->isQuitting()) {
        view->startQuitting();
    }
    m_area->takeWidget();
    view->deleteLater();
}
