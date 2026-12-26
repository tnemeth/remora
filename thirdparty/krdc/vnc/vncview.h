/*
    SPDX-FileCopyrightText: 2007-2013 Urs Wolfer <uwolfer@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef VNCVIEW_H
#define VNCVIEW_H

#include "remoteview.h"
#include "vncclientthread.h"
#include "vnchostsettings.h"

#include <QCursor>
#include <QHash>
#include <QPointer>

#include <memory>

class KMessageDialog;
class KPasswordDialog;
class QTimer;

extern "C" {
#include <rfb/rfbclient.h>
}

class VncView : public RemoteView
{
    Q_OBJECT

public:
    explicit VncView(QWidget *parent = nullptr, const QUrl &url = QUrl(), KConfigGroup configGroup = KConfigGroup());
    ~VncView() override;

    QSize framebufferSize() override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool isQuitting() const override;
    Encryption encryption() const override;
    bool supportsScaling() const override;
    bool supportsLocalCursor() const override;
    bool supportsViewOnly() const override;
    bool supportsClipboardSharing() const override;
    qreal currentZoom() const override;
    QSizeF actualSize() const override;

    HostSettings *hostSettings() override;

    void showLocalCursor(LocalCursorState state) override;
    void setViewOnly(bool viewOnly) override;
    void enableScaling(bool scale) override;

    void updateConfiguration() override;
    QPixmap takeScreenshot() override;

public Q_SLOTS:
    void scaleResize(int w, int h) override;

protected:
    bool startConnection() override;
    void startQuittingConnection() override;

    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void handleKeyEvent(QKeyEvent *event) override;
    bool typeCharacter(char32_t character) override;
    void handleWheelEvent(QWheelEvent *event) override;
    void handleMouseEvent(QMouseEvent *event) override;
    void handleLocalClipboardChanged(const QMimeData *data) override;
    void handleDevicePixelRatioChange() override;

private:
    // Sizes the view for the zoom while not scaling
    void applyZoom();
    bool updateFramebufferSize();
    // Asks the server for a desktop that fills the area, if the settings say so
    void requestDesktopSize();
    void updateCursor();
    void askForPassword(bool includingUsername, bool rejected);
    void confirmReadableLogin(bool includingUsername, bool rejected);

    VncClientThread *m_vncThread;
    int m_serverPort; // m_port becomes the local one of the SSH tunnel, which changes each time
    bool m_initDone;
    int m_buttonMask;
    bool m_quitFlag;
    bool m_firstPasswordTry;
    bool m_savePassword = false;
    bool m_keepPassword = false; // last state of the box that saves it, for the next try
    QString m_username;
    QString m_password;
    QString m_walletPassword; // null unless it was tried
    QPointer<KPasswordDialog> m_passwordDialog;
    QPointer<KMessageDialog> m_certificateDialog;
    QPointer<KMessageDialog> m_readableLoginDialog;
    bool m_readableLoginAccepted = false;
    Encryption m_encryption = Encryption::Unknown;
    qreal m_horizontalFactor;
    qreal m_verticalFactor;
    QSize m_framebufferSize; // latest remote framebuffer size in pixels
    QSize m_area; // the room for the view in the window
    QTimer *m_desktopSizeTimer; // waits for the end of the resizing of the window
    QSize m_frameSize; // the logical frame size the view was last laid out for
    int m_wheelRemainderV;
    int m_wheelRemainderH;
    int m_scrollMultiplier;
    std::unique_ptr<VncHostSettings> m_hostSettings;
    QCursor m_remoteCursor{Qt::BlankCursor}; // a server that doesn't send the shape draws the cursor itself
    struct PressedKey {
        rfbKeySym keysym;
        quint32 keycode;
    };
    QHash<quint32, PressedKey> m_pressedKeys; // by native scan code, to release what was pressed

private Q_SLOTS:
    void updateImage();
    void setCut(const QString &text);
    void requestPassword(bool includingUsername, bool readable, bool rejected);
    void confirmCertificate(const QByteArrayList &certificate);
    void outputErrorMessage(VncClientThread::FailureReason reason, const QString &details);
};

#endif
