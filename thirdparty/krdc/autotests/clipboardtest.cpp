/*
    SPDX-FileCopyrightText: 2026 Tony Murray <murraytony@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "hostsettings.h"
#include "remoteview.h"

#include <KConfig>

#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QImage>
#include <QMimeData>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QTest>
#include <QThread>
#include <QUrl>

#include <memory>

struct ClipboardPayload {
    bool hasText = false;
    QString text;
    bool hasHtml = false;
    QString html;
    bool hasUrls = false;
    QList<QUrl> urls;
    bool hasImage = false;
    QImage image;

    static ClipboardPayload fromText(const QString &value)
    {
        ClipboardPayload p;
        p.hasText = true;
        p.text = value;
        return p;
    }

    static ClipboardPayload fromHtml(const QString &textValue, const QString &htmlValue)
    {
        ClipboardPayload p;
        p.hasText = true;
        p.text = textValue;
        p.hasHtml = true;
        p.html = htmlValue;
        return p;
    }

    static ClipboardPayload fromImage(const QImage &imageValue)
    {
        ClipboardPayload p;
        p.hasImage = true;
        p.image = imageValue;
        return p;
    }
};
Q_DECLARE_METATYPE(ClipboardPayload)

static QMimeData *makeMimeData(const ClipboardPayload &payload)
{
    auto *data = new QMimeData;
    if (payload.hasText) {
        data->setText(payload.text);
    }
    if (payload.hasHtml) {
        data->setHtml(payload.html);
    }
    if (payload.hasUrls) {
        data->setUrls(payload.urls);
    }
    if (payload.hasImage) {
        data->setImageData(payload.image);
    }
    return data;
}

static QMimeData *textMimeData(const QString &text)
{
    auto *data = new QMimeData;
    data->setText(text);
    return data;
}

static QImage solidImage(const QColor &color)
{
    QImage image(2, 2, QImage::Format_ARGB32);
    image.fill(color);
    return image;
}

class ClipboardView : public RemoteView
{
public:
    explicit ClipboardView(RemoteStatus initialStatus = Connected)
        : m_config(QString(), KConfig::SimpleConfig)
        , m_settings(m_config.group(QStringLiteral("host")))
    {
        if (initialStatus != Disconnected) {
            setStatus(initialStatus);
        }
    }

    HostSettings *hostSettings() override
    {
        return &m_settings;
    }

    QList<ClipboardPayload> received;

protected:
    bool startConnection() override
    {
        return true;
    }
    void startQuittingConnection() override
    {
    }
    void handleKeyEvent(QKeyEvent *) override
    {
    }
    void handleWheelEvent(QWheelEvent *) override
    {
    }
    void handleMouseEvent(QMouseEvent *) override
    {
    }
    void handleLocalClipboardChanged(const QMimeData *data) override
    {
        ClipboardPayload payload;
        payload.hasText = data->hasText();
        if (payload.hasText) {
            payload.text = data->text();
        }
        payload.hasHtml = data->hasHtml();
        if (payload.hasHtml) {
            payload.html = data->html();
        }
        payload.hasUrls = data->hasUrls();
        if (payload.hasUrls) {
            payload.urls = data->urls();
        }
        payload.hasImage = data->hasImage();
        if (payload.hasImage) {
            payload.image = qvariant_cast<QImage>(data->imageData());
        }
        received.append(payload);
    }

private:
    KConfig m_config;
    HostSettings m_settings;
};

// Another application that selects or copies text: what this process owns is not sent
class OtherApplication
{
public:
    ~OtherApplication()
    {
        stop();
    }
    bool own(const QString &text, QClipboard::Mode mode)
    {
        stop();
        m_process.start(QCoreApplication::applicationFilePath(),
                        {mode == QClipboard::Selection ? QStringLiteral("--select") : QStringLiteral("--copy"), text});
        return m_process.waitForStarted() && QTest::qWaitFor([&] {
                   return QApplication::clipboard()->text(mode) == text;
               });
    }

private:
    void stop()
    {
        m_process.kill();
        m_process.waitForFinished();
    }
    QProcess m_process;
};

class ClipboardTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void cleanup();

    void echoLoopSuppression_data();
    void echoLoopSuppression();
    void crossSessionFileUrlsClearInsteadOfRelaying();
    void emptyTextOnlyOfferIgnored();
    void guardsBlockLocalToRemote_data();
    void guardsBlockLocalToRemote();
    void guardsBlockRemoteToLocal_data();
    void guardsBlockRemoteToLocal();
    void crossThreadDeliveryCancelledWhenViewDestroyed();
    void localSelectionSent_data();
    void localSelectionSent();
    void sameClipboardKeepsNewerSelection();
    void remoteTextSetsSelection_data();
    void remoteTextSetsSelection();
};

void ClipboardTest::cleanup()
{
    QApplication::clipboard()->clear(QClipboard::Clipboard);
    QApplication::clipboard()->clear(QClipboard::Selection);
    QCoreApplication::processEvents();
}

void ClipboardTest::echoLoopSuppression_data()
{
    QTest::addColumn<ClipboardPayload>("fromA");
    QTest::addColumn<ClipboardPayload>("fromB");
    QTest::addColumn<bool>("expectRelayToA");

    QTest::newRow("CRLF echo of LF text suppressed") << ClipboardPayload::fromText(QStringLiteral("line1\nline2"))
                                                     << ClipboardPayload::fromText(QStringLiteral("line1\r\nline2")) << false;
    QTest::newRow("changed text relayed") << ClipboardPayload::fromText(QStringLiteral("line1\nline2"))
                                          << ClipboardPayload::fromText(QStringLiteral("line1\nline3")) << true;
    QTest::newRow("changed HTML with same text relayed") << ClipboardPayload::fromHtml(QStringLiteral("hello"), QStringLiteral("<b>hello</b>"))
                                                         << ClipboardPayload::fromHtml(QStringLiteral("hello"), QStringLiteral("<i>hello</i>")) << true;
    QTest::newRow("identical image echo suppressed") << ClipboardPayload::fromImage(solidImage(Qt::red)) << ClipboardPayload::fromImage(solidImage(Qt::red))
                                                     << false;
    QTest::newRow("changed image relayed") << ClipboardPayload::fromImage(solidImage(Qt::red)) << ClipboardPayload::fromImage(solidImage(Qt::blue)) << true;
}

void ClipboardTest::echoLoopSuppression()
{
    QFETCH(ClipboardPayload, fromA);
    QFETCH(ClipboardPayload, fromB);
    QFETCH(bool, expectRelayToA);

    ClipboardView viewA;
    ClipboardView viewB;

    viewA.remoteClipboardChanged(makeMimeData(fromA));
    QCOMPARE(viewB.received.size(), 1);
    QVERIFY(viewA.received.isEmpty());
    viewB.received.clear();

    viewB.remoteClipboardChanged(makeMimeData(fromB));

    QVERIFY(viewB.received.isEmpty());
    if (expectRelayToA) {
        QCOMPARE(viewA.received.size(), 1);
        QCOMPARE(viewA.received.first().text, fromB.text);
        QCOMPARE(viewA.received.first().html, fromB.html);
        QCOMPARE(viewA.received.first().image, fromB.image);
    } else {
        QVERIFY(viewA.received.isEmpty());
    }
}

void ClipboardTest::crossSessionFileUrlsClearInsteadOfRelaying()
{
    ClipboardView viewA;
    ClipboardView viewB;

    const QList<QUrl> fuseUrls = {QUrl::fromLocalFile(QStringLiteral("/tmp/rdp-fuse/secret.txt"))};
    auto *data = new QMimeData;
    data->setUrls(fuseUrls);
    data->setText(QStringLiteral("/tmp/rdp-fuse/secret.txt"));

    viewA.remoteClipboardChanged(data);

    // Local clipboard keeps the URLs for local paste, but the other view gets an empty-text clear.
    const QMimeData *local = QApplication::clipboard()->mimeData(QClipboard::Clipboard);
    QVERIFY(local);
    QCOMPARE(local->urls(), fuseUrls);
    QVERIFY(viewA.received.isEmpty());
    QCOMPARE(viewB.received.size(), 1);
    QVERIFY(!viewB.received.first().hasUrls);
    QVERIFY(viewB.received.first().urls.isEmpty());
    QVERIFY(viewB.received.first().hasText);
    QVERIFY(viewB.received.first().text.isEmpty());
}

void ClipboardTest::emptyTextOnlyOfferIgnored()
{
    ClipboardView viewA;
    ClipboardView viewB;

    viewA.remoteClipboardChanged(textMimeData(QString()));

    const QMimeData *local = QApplication::clipboard()->mimeData(QClipboard::Clipboard);
    QVERIFY(local && local->hasText() && local->text().isEmpty());
    QVERIFY(viewB.received.isEmpty());

    // Empty text accompanied by another format (e.g. an image) must still be relayed.
    const QImage image = solidImage(Qt::green);
    ClipboardPayload emptyTextWithImage = ClipboardPayload::fromImage(image);
    emptyTextWithImage.hasText = true;
    viewA.remoteClipboardChanged(makeMimeData(emptyTextWithImage));
    QCOMPARE(viewB.received.size(), 1);
    QVERIFY(viewB.received.first().hasImage);
    QCOMPARE(viewB.received.first().image, image);
}

void ClipboardTest::guardsBlockLocalToRemote_data()
{
    QTest::addColumn<bool>("viewOnly");
    QTest::addColumn<bool>("clipboardSharing");
    QTest::addColumn<bool>("connected");

    QTest::newRow("view-only") << true << true << true;
    QTest::newRow("clipboard sharing disabled") << false << false << true;
    QTest::newRow("disconnected") << false << true << false;
}

void ClipboardTest::guardsBlockLocalToRemote()
{
    QFETCH(bool, viewOnly);
    QFETCH(bool, clipboardSharing);
    QFETCH(bool, connected);

    ClipboardView viewA;
    ClipboardView viewB(connected ? RemoteView::Connected : RemoteView::Disconnected);
    viewB.setViewOnly(viewOnly);
    viewB.hostSettings()->setClipboardSharing(clipboardSharing);

    viewA.remoteClipboardChanged(textMimeData(QStringLiteral("from-a")));

    QVERIFY(viewB.received.isEmpty());
}

void ClipboardTest::guardsBlockRemoteToLocal_data()
{
    QTest::addColumn<bool>("viewOnly");
    QTest::addColumn<bool>("clipboardSharing");

    QTest::newRow("view-only") << true << true;
    QTest::newRow("clipboard sharing disabled") << false << false;
}

void ClipboardTest::guardsBlockRemoteToLocal()
{
    QFETCH(bool, viewOnly);
    QFETCH(bool, clipboardSharing);

    ClipboardView viewA;
    ClipboardView viewB;

    viewB.remoteClipboardChanged(textMimeData(QStringLiteral("existing")));
    viewB.received.clear();

    viewA.setViewOnly(viewOnly);
    viewA.hostSettings()->setClipboardSharing(clipboardSharing);

    QMimeData *blocked = textMimeData(QStringLiteral("blocked"));
    const QPointer<QMimeData> guard(blocked);
    viewA.remoteClipboardChanged(blocked);

    QVERIFY(guard.isNull());
    QCOMPARE(QApplication::clipboard()->text(QClipboard::Clipboard), QStringLiteral("existing"));
    QVERIFY(viewB.received.isEmpty());
}

void ClipboardTest::crossThreadDeliveryCancelledWhenViewDestroyed()
{
    auto viewA = std::make_unique<ClipboardView>();
    ClipboardView viewB;

    QMimeData *data = textMimeData(QStringLiteral("after-destroy"));
    const QPointer<QMimeData> guard(data);

    std::unique_ptr<QThread> worker(QThread::create([view = viewA.get(), data]() {
        view->remoteClipboardChanged(data);
    }));
    worker->start();
    QVERIFY(worker->wait(5000));

    // Destroy the view before the main thread processes the queued delivery.
    viewA.reset();
    QCoreApplication::processEvents();

    QVERIFY(guard.isNull());
    QVERIFY(QApplication::clipboard()->text(QClipboard::Clipboard).isEmpty());
    QVERIFY(viewB.received.isEmpty());
}

void ClipboardTest::localSelectionSent_data()
{
    QTest::addColumn<bool>("clipboardSharing");
    QTest::addColumn<bool>("selectionSharing");
    QTest::addColumn<bool>("viewOnly");
    QTest::addColumn<bool>("expectSent");

    QTest::newRow("shared") << true << true << false << true;
    QTest::newRow("selection not shared") << true << false << false << false;
    QTest::newRow("clipboard not shared") << false << true << false << false;
    QTest::newRow("view-only") << true << true << true << false;
}

void ClipboardTest::localSelectionSent()
{
    QFETCH(bool, clipboardSharing);
    QFETCH(bool, selectionSharing);
    QFETCH(bool, viewOnly);
    QFETCH(bool, expectSent);

    ClipboardView view;
    view.hostSettings()->setClipboardSharing(clipboardSharing);
    view.hostSettings()->setSelectionSharing(selectionSharing);
    view.setViewOnly(viewOnly);

    OtherApplication other;
    QVERIFY(other.own(QStringLiteral("selected"), QClipboard::Selection));
    if (!expectSent) {
        QTest::qWait(3 * RemoteView::selectionDelay);
        QVERIFY(view.received.isEmpty());
        return;
    }
    QTRY_COMPARE(view.received.size(), 1);
    QCOMPARE(view.received.first().text, QStringLiteral("selected"));

    // Announced again with the same text
    Q_EMIT QApplication::clipboard()->selectionChanged();
    QTest::qWait(3 * RemoteView::selectionDelay);
    QCOMPARE(view.received.size(), 1);
}

void ClipboardTest::sameClipboardKeepsNewerSelection()
{
    ClipboardView view;
    view.hostSettings()->setSelectionSharing(true);

    OtherApplication copying;
    QVERIFY(copying.own(QStringLiteral("copied"), QClipboard::Clipboard));
    QTRY_COMPARE(view.received.size(), 1);

    OtherApplication selecting;
    QVERIFY(selecting.own(QStringLiteral("selected"), QClipboard::Selection));
    QTRY_COMPARE(view.received.size(), 2);

    Q_EMIT QApplication::clipboard()->dataChanged();
    QCOMPARE(view.received.size(), 2);

    // Once the remote desktop has copied something, the same text can be sent again
    view.remoteClipboardChanged(textMimeData(QStringLiteral("remote")));
    QVERIFY(copying.own(QStringLiteral("copied"), QClipboard::Clipboard));
    QTRY_COMPARE(view.received.size(), 3);
    QCOMPARE(view.received.last().text, QStringLiteral("copied"));
}

void ClipboardTest::remoteTextSetsSelection_data()
{
    QTest::addColumn<bool>("selectionSharing");

    QTest::newRow("shared") << true;
    QTest::newRow("not shared") << false;
}

void ClipboardTest::remoteTextSetsSelection()
{
    QFETCH(bool, selectionSharing);

    ClipboardView viewA;
    ClipboardView viewB;
    viewA.hostSettings()->setSelectionSharing(selectionSharing);
    viewB.hostSettings()->setSelectionSharing(selectionSharing);

    viewA.remoteClipboardChanged(textMimeData(QStringLiteral("remote")));

    QCOMPARE(QApplication::clipboard()->text(QClipboard::Clipboard), QStringLiteral("remote"));
    QCOMPARE(QApplication::clipboard()->text(QClipboard::Selection), selectionSharing ? QStringLiteral("remote") : QString());

    // The other session gets it once, and nothing comes back
    QTest::qWait(3 * RemoteView::selectionDelay);
    QCOMPARE(viewB.received.size(), 1);
    QVERIFY(viewA.received.isEmpty());
}

int main(int argc, char *argv[])
{
    // Isolate from the desktop session bus and Plasma platform theme
    qputenv("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    qunsetenv("XDG_CURRENT_DESKTOP");
    qunsetenv("QT_QPA_PLATFORMTHEME");
    qputenv("QT_QPA_PLATFORM", "xcb");
    QStandardPaths::setTestModeEnabled(true);

    QApplication app(argc, argv);
    if (const QStringList arguments = app.arguments(); arguments.size() == 3 && (arguments[1] == QLatin1String("--select") || arguments[1] == QLatin1String("--copy"))) {
        // See OtherApplication
        QApplication::clipboard()->setText(arguments[2], arguments[1] == QLatin1String("--select") ? QClipboard::Selection : QClipboard::Clipboard);
        return app.exec();
    }
    ClipboardTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "clipboardtest.moc"
