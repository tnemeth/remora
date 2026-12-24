/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QMainWindow>
#include <QPixmap>
#include <QUrl>

#include <optional>

#include "remoteview.h"

class KConfigGroup;
class KMessageWidget;
class QScrollArea;
class RemoteViewFactory;

/** Shows one remote session. Deletes itself when closed, which ends the session. */
class SessionWindow : public QMainWindow
{
    Q_OBJECT

public:
    /** @p settings are the engine's settings for this machine. */
    SessionWindow(RemoteViewFactory *factory, const QUrl &url, const KConfigGroup &settings, QWidget *parent = nullptr);
    ~SessionWindow() override;

    /** Shows the window, then connects: the engine needs the final size and screen. */
    void open();

    /** Null once the session has ended. */
    RemoteView *view() const;

    /** The remote desktop as it is now. Null when not connected. */
    QPixmap screenshot() const;

    static QString statusText(RemoteView::RemoteStatus status);

Q_SIGNALS:
    void statusChanged(RemoteView::RemoteStatus status);
    /** The user wants to see the main window. */
    void managerRequested();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void updateStatus(RemoteView::RemoteStatus status);
    void showSecurity();
    void handleError(const ConnectionError &error);
    void handleDisconnected();
    void endWithError(const ConnectionError &error);
    void releaseView();

    const QString m_name;
    KMessageWidget *m_securityWarning = nullptr;
    QScrollArea *m_area = nullptr;
    RemoteView *m_view = nullptr;
    std::optional<ConnectionError> m_error;
    bool m_wasConnected = false;
};
