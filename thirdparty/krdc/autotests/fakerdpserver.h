/*
    SPDX-FileCopyrightText: 2026 Tony Murray <murraytony@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef FAKERDPSERVER_H
#define FAKERDPSERVER_H

#include <QStringList>
#include <QTcpServer>
#include <QTemporaryDir>

#include <freerdp/peer.h>

#include <functional>

#ifdef HAVE_FREERDP_SERVER
#include <QByteArray>
#include <QList>
#include <freerdp/server/cliprdr.h>
#include <freerdp/server/disp.h>
#include <freerdp/server/rdpdr.h>
#include <QMap>
#include <optional>
#endif

class QSocketNotifier;

/**
 * An RDP server on a free loopback port that records the input events it receives. It runs in
 * the event loop of the thread that creates it, and serves one connection at a time.
 *
 * It needs TLS: without it, FreeRDP 3 clients can lose the connection when they send input from
 * another thread than the one that reads. Clients in this process trust its certificate, which is
 * for localhost.
 */
class FakeRdpServer : public QTcpServer
{
public:
    FakeRdpServer();
    ~FakeRdpServer() override;

    /** Those of the latest connection in the order received, such as "key 1e down" (hexadecimal scan code) or "text U+0061 up" (UTF-16 code unit). */
    QStringList keyboardEvents;
    /** Pointer and wheel events of the latest connection in the order received, such as "ptr 9000 100,50" or "ext 8001 100,50". */
    QStringList mouseEvents;
    /** The Windows keyboard layout ID the client announced. */
    quint32 keyboardLayout = 0;
    /** The login that the client sent. */
    QString userName;
    QString password;
    /** Called when a client has logged in, while it waits for the server to set up the session. */
    std::function<void()> onLogin;

    /** Requires Network Level Authentication, and accepts no login. */
    bool rejectLogins = false;

    /** Only offers RDP's own security, without TLS. */
    bool withoutTls = false;

    /** The PEM file with the server's certificate and its key. */
    QString certificateFile() const;
    /** Makes a new certificate for localhost, for the next connections. */
    void renewCertificate();

    /** Hides the pointer of the client. */
    void hidePointer();

    /** Closes the connection, after telling the client why if @p errorInfo is one of the ERRINFO_ codes. */
    void disconnectClient(quint32 errorInfo = 0);

#ifdef HAVE_FREERDP_SERVER
    struct ClipboardFormat {
        quint32 id = 0;
        QString name;
    };

    struct ClipboardDataResponse {
        bool ok = false;
        QByteArray data;
    };

    struct MonitorLayout {
        quint32 flags = 0;
        quint32 width = 0;
        quint32 height = 0;
    };

    bool enableClipboard = false;
    bool enableDisplay = false;
    bool enableDrives = false; ///< And printers

    bool clipboardReady = false;
    QList<QList<ClipboardFormat>> clientFormatLists;
    QList<ClipboardDataResponse> clientDataResponses;
    QList<quint32> clientDataRequests;
    std::function<std::optional<QByteArray>(quint32 formatId)> onClientFormatDataRequest;

    std::optional<qint32> dispCreationStatus;
    QList<QList<MonitorLayout>> monitorLayouts;

    /** The names of the drives that the client shares now, by device ID. The protocol cuts them to 7 characters. */
    QMap<quint32, QString> clientDrives;
    /** The names of the printers that the client shares. */
    QStringList clientPrinters;

    bool requestClientClipboardData(quint32 formatId);
    bool sendServerFormatList(const QList<ClipboardFormat> &formats);
    bool sendDisplayControlCaps();
#endif

protected:
    void incomingConnection(qintptr socket) override;

private:
    void closeConnection();
#ifdef HAVE_FREERDP_SERVER
    static BOOL onActivate(freerdp_peer *peer);
    static BOOL onDvcCreation(void *userdata, UINT32 channelId, INT32 creationStatus);
    static BOOL onDispChannelIdAssigned(DispServerContext *context, UINT32 channelId);
    static UINT onDispMonitorLayout(DispServerContext *context, const DISPLAY_CONTROL_MONITOR_LAYOUT_PDU *pdu);
    static UINT onDriveCreate(RdpdrServerContext *context, const RdpdrDevice *device);
    static UINT onDriveDelete(RdpdrServerContext *context, UINT32 deviceId);
    static UINT onPrinterCreate(RdpdrServerContext *context, const RdpdrDevice *device);
    void activateChannels();
    void checkVcm();
    void checkClipboard();
#endif

    const QTemporaryDir m_dir;
    const QByteArray m_certificate;
    freerdp_peer *m_peer = nullptr;
    QSocketNotifier *m_notifier = nullptr;
#ifdef HAVE_FREERDP_SERVER
    quint64 m_connectionId = 0;
    bool m_channelsActivated = false;
    HANDLE m_vcm = nullptr;
    QSocketNotifier *m_vcmNotifier = nullptr;
    CliprdrServerContext *m_cliprdr = nullptr;
    QSocketNotifier *m_cliprdrNotifier = nullptr;
    DispServerContext *m_disp = nullptr;
    std::optional<quint32> m_dispChannelId;
    RdpdrServerContext *m_rdpdr = nullptr;
#endif
};

#endif
