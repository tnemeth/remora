/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QMainWindow>
#include <QPixmap>
#include <QPointer>
#include <QUrl>

#include <optional>

#include "remoteview.h"

class KConfigGroup;
class KMessageDialog;
class KMessageWidget;
class QScrollArea;
class RemoteViewFactory;

/**
 * Shows one remote session. Closing it asks for confirmation while connected, then ends the
 * session and deletes the window. After an error, it stays open to explain it.
 */
class SessionWindow : public QMainWindow
{
    Q_OBJECT

public:
    /** @p settings are the engine's settings for this machine. */
    SessionWindow(RemoteViewFactory *factory, const QUrl &url, const KConfigGroup &settings, QWidget *parent = nullptr);
    ~SessionWindow() override;

    /** Shows the window, then connects: the engine needs the final size and screen. */
    void open();

    /** Ends the session and closes the window, without asking. */
    void endSession();

    /** Null once the session has ended. */
    RemoteView *view() const;

    /** The remote desktop as it is now. Null when not connected. */
    QPixmap screenshot() const;

    static QString statusText(RemoteView::RemoteStatus status);

Q_SIGNALS:
    void statusChanged(RemoteView::RemoteStatus status);
    /** The user wants to see the main window. */
    void managerRequested();
    /** The user does not want to see a question again. */
    void questionStopped();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void confirmClosing();
    void updateStatus(RemoteView::RemoteStatus status);
    void showSecurity();
    void handleError(const ConnectionError &error);
    void handleDisconnected();
    void endWithError(const ConnectionError &error);
    void releaseView();

    const QString m_name;
    QPointer<KMessageDialog> m_closeQuestion;
    KMessageWidget *m_securityWarning = nullptr;
    QScrollArea *m_area = nullptr;
    RemoteView *m_view = nullptr;
    std::optional<ConnectionError> m_error;
    bool m_wasConnected = false;
};
