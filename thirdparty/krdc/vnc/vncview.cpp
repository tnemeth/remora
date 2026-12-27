/*
    SPDX-FileCopyrightText: 2007-2013 Urs Wolfer <uwolfer@kde.org>
    SPDX-FileCopyrightText: 2021 Rafał Lalik <rafallalik@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "vncview.h"
#include "remotecursor.h"
#include "vncconnection.h"

#include <KLocalizedString>
#include <KMessageDialog>

#include <QPainter>
#include <QtMath>

// The limits of RDP. A smaller desktop would be of no use.
static constexpr int MIN_DESKTOP_SIZE = 200;
static constexpr int MAX_DESKTOP_SIZE = 8192;

VncView::VncView(VncConnection *connection, QWidget *parent)
    : RemoteView(connection, parent)
    , m_vncConnection(connection)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFocusPolicy(Qt::WheelFocus);

    // Wait until the user stops dragging
    m_desktopResizeTimer.setSingleShot(true);
    m_desktopResizeTimer.setInterval(500);
    connect(&m_desktopResizeTimer, &QTimer::timeout, this, &VncView::requestDesktopSize);
    connect(connection, &VncConnection::desktopResizable, this, &VncView::requestDesktopSize);
    connect(connection, &RemoteConnection::viewOnlyChanged, this, &VncView::requestDesktopSize);
    connect(connection, &RemoteConnection::viewOnlyChanged, this, &VncView::updateCursor);
    connect(connection, &VncConnection::certificateConfirmationRequested, this, &VncView::confirmCertificate);
    connect(connection, &VncConnection::readableLoginConfirmationRequested, this, &VncView::confirmReadableLogin);
    connect(connection, &VncConnection::cursorMoved, this, &VncView::setRemoteCursorPosition);
}

void VncView::confirmCertificate(const QString &title, const QString &question, const QString &details)
{
    auto *dialog = new KMessageDialog(KMessageDialog::WarningContinueCancel, question, this);
    dialog->setCaption(title);
    dialog->setDetails(details);
    dialog->setDontAskAgainText(i18nc("@label", "Remember this certificate"));
    dialog->setButtons(KStandardGuiItem::cont(), KGuiItem(), KStandardGuiItem::cancel());

    openPrompt(dialog, [this, dialog](int result) {
        if (result == KMessageDialog::PrimaryAction) {
            m_vncConnection->acceptCertificate(dialog->isDontAskAgainChecked());
        } else {
            m_vncConnection->cancel();
        }
    });
}

void VncView::confirmReadableLogin()
{
    auto *dialog = new KMessageDialog(KMessageDialog::WarningContinueCancel,
                                      xi18nc("@info",
                                             "<para>The server <resource>%1</resource> asks for your user name and password without protecting them.</para>"
                                             "<para>Anyone who can watch the network could read them.</para>",
                                             m_vncConnection->url().host()),
                                      this);
    dialog->setCaption(i18nc("@title:window", "Unprotected Password"));
    dialog->setButtons(KGuiItem(i18nc("@action:button", "Send Anyway")), KGuiItem(), KStandardGuiItem::cancel());

    openPrompt(dialog, [this](int result) {
        if (result == KMessageDialog::PrimaryAction) {
            m_vncConnection->acceptReadableLogin();
        } else {
            m_vncConnection->cancel();
        }
    });
}

QPixmap VncView::takeScreenshot()
{
    // At the actual size, even if the view shows it larger or smaller
    QImage image;
    m_vncConnection->withFramebuffer([&image](const QImage &framebuffer) {
        image = framebuffer.copy();
    });
    return QPixmap::fromImage(image);
}

QSize VncView::sizeHint() const
{
    return size();
}

QSize VncView::minimumSizeHint() const
{
    return size();
}

void VncView::updateConfiguration()
{
    RemoteView::updateConfiguration();
    requestDesktopSize();

    if (!parentWidget()) {
        return;
    }

    if (m_vncConnection->status() == RemoteConnection::Connected && !window()->isFullScreen()) {
        const bool wantScale = m_vncConnection->hostSettings()->windowedScale();
        if (wantScale != scaling()) {
            enableScaling(wantScale);
            return;
        }
    }

    // Update the scaling mode in case KeepAspectRatio changed
    scaleResize(parentWidget()->width(), parentWidget()->height());
}

void VncView::scaleResize(int w, int h)
{
    RemoteView::scaleResize(w, h);
    m_desktopResizeTimer.start();
}

void VncView::showEvent(QShowEvent *event)
{
    RemoteView::showEvent(event);
    m_desktopResizeTimer.start();
}

void VncView::resizeEvent(QResizeEvent *event)
{
    RemoteView::resizeEvent(event);
    updateCursor();
}

void VncView::handleFramebufferResized()
{
    RemoteView::handleFramebufferResized();
    updateCursor();
}

void VncView::handleDevicePixelRatioChange()
{
    m_desktopResizeTimer.start();
    RemoteView::handleDevicePixelRatioChange();
}

bool VncView::windowFollowsFramebuffer() const
{
    // The window and the desktop must not both follow each other
    return !m_vncConnection->resizesDesktop();
}

void VncView::requestDesktopSize()
{
    // A tab gets its size when it is shown
    if (isVisible()) {
        // Rounded down, or scroll bars could appear
        const auto pixels = [factor = devicePixelRatioF()](int length) {
            return qBound(MIN_DESKTOP_SIZE, qFloor(length * factor), MAX_DESKTOP_SIZE);
        };
        const QSize area = sizeWithoutScrollBars();
        m_vncConnection->requestDesktopSize({pixels(area.width()), pixels(area.height())});
    }
}

void VncView::showLocalCursor(LocalCursorState state)
{
    RemoteView::showLocalCursor(state);
    updateCursor();
}

void VncView::setRemoteCursor(const QCursor &cursor)
{
    update(remoteCursorRect().toAlignedRect());
    m_remoteCursor = cursor;
    updateCursor();
}

void VncView::setRemoteCursorPosition(std::optional<QPoint> position)
{
    if (m_remoteCursorPosition == position) {
        return;
    }
    update(remoteCursorRect().toAlignedRect());
    m_remoteCursorPosition = position;
    updateCursor();
}

QRectF VncView::remoteCursorRect() const
{
    if (!m_remoteCursorPosition) {
        return {};
    }
    return remoteCursorRectInView(m_remoteCursor, *m_remoteCursorPosition, QRect(QPoint(), m_vncConnection->framebufferSize()), size());
}

void VncView::paintEvent(QPaintEvent *event)
{
    RemoteView::paintEvent(event);

    QPainter painter(this);
    paintRemoteCursor(painter, m_remoteCursor, remoteCursorRect());
}

void VncView::handleMouseEvent(QMouseEvent *event)
{
    setRemoteCursorPosition(std::nullopt);
    RemoteView::handleMouseEvent(event);
}

void VncView::handleWheelEvent(QWheelEvent *event)
{
    setRemoteCursorPosition(std::nullopt);
    RemoteView::handleWheelEvent(event);
}

void VncView::updateCursor()
{
    const bool serverDrawsCursor = m_vncConnection->viewOnly() || localCursorState() == CursorOn;
    const QRect painted = remoteCursorRect().toAlignedRect();
    update(painted);
    if (serverDrawsCursor) {
        m_remoteCursorPosition.reset();
        setCursor(localDefaultCursor());
    } else if (!painted.isEmpty()) {
        setCursor(Qt::BlankCursor);
    } else {
        setCursor(scaledRemoteCursor(m_remoteCursor, qMin(m_horizontalFactor, m_verticalFactor), devicePixelRatioF()));
    }
    m_vncConnection->setServerDrawsCursor(serverDrawsCursor);
}
