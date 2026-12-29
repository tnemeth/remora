/*
    SPDX-FileCopyrightText: 2026 Tony Murray <murraytony@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "fakevncserver.h"
#include "hostsettings.h"
#include "remoteviewfactory.h"
#include "settings.h"

#include <KConfig>
#include <KConfigGroup>
#include <KPasswordDialog>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QApplication>
#include <QBitmap>
#include <QClipboard>
#include <QFile>
#include <QFocusEvent>
#include <QImage>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QScopeGuard>
#include <QScrollArea>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>
#include <qpa/qwindowsysteminterface.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>

// Only reached when something is broken, so long enough for a busy machine
static constexpr std::chrono::seconds Timeout{30};

// Longer than the view and its thread take to ask for another desktop size
static constexpr std::chrono::milliseconds NoRequestDelay{1500};

// Stored 1-based values of the "quality" host setting
static constexpr int QualityHigh = 1;
static constexpr int QualityMedium = 2;
static constexpr int QualityLow = 3;
static constexpr int QualityCustom = 4;

// Stored values of the "colorDepth" host setting
static constexpr int ColorDepthAuto = 0;
static constexpr int ColorDepthTrueColor24 = 1;
static constexpr int ColorDepthHighColor16 = 2;
static constexpr int ColorDepthLowColor8 = 3;

struct KeyInput {
    QEvent::Type type = QEvent::None;
    Qt::Key key = Qt::Key_unknown;
    quint32 scanCode = 0; // XKB keycode: evdev KEY_* + 8
    quint32 keysym = 0;
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;
    bool autoRepeat = false;
    bool spontaneous = false;
};

static void sendKey(RemoteView *view, const KeyInput &input)
{
    if (input.spontaneous) {
        QWindowSystemInterface::handleExtendedKeyEvent(view->windowHandle(),
                                                       input.type,
                                                       input.key,
                                                       input.modifiers,
                                                       input.scanCode,
                                                       input.keysym,
                                                       0,
                                                       QString(),
                                                       input.autoRepeat);
        QWindowSystemInterface::flushWindowSystemEvents();
    } else {
        QKeyEvent event(input.type, input.key, input.modifiers, input.scanCode, input.keysym, 0, QString(), input.autoRepeat);
        QCoreApplication::sendEvent(view, &event);
    }
}

static void sendMouseMove(RemoteView *view, const QPointF &pos)
{
    QMouseEvent event(QEvent::MouseMove, pos, pos, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(view, &event);
}

static void sendWheel(RemoteView *view, const QPointF &pos, const QPoint &angleDelta)
{
    QWheelEvent event(pos, pos, QPoint(), angleDelta, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(view, &event);
}

class VncTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanup();

    void rejectedPasswordAsksAgain();
    void failedLogin_data();
    void failedLogin();
    void cancelPassword();
    void savesPasswordOnlyWhenAsked();
    void loginKeepsAddress();
    void shortPortExpansion_data();
    void shortPortExpansion();
    void keyboardEvents_data();
    void keyboardEvents();
    void typeText();
    void qemuExtendedKeys();
    void scaledPointerMapping();
    void keepsClicksWhenMovesAreMerged();
    void wheelScrolling();
    void clipboardPasswordHint_data();
    void clipboardPasswordHint();
    void serverClipboard();
    void colorDepthAndQuality_data();
    void colorDepthAndQuality();
    void unusualDesktopWidth_data();
    void unusualDesktopWidth();
    void refresh();
    void liveQualityUpdate();
    void viewOnlyKeepsCursorVisible();
    void remoteCursor();
    void remoteCursorScalesWithView();
    void cursorMovedAtServer();
#if SUPPORT_DESKTOP_RESIZE
    void resizeDesktop();
    void desktopFollowsWindow();
    void keepsDesktopSize_data();
    void keepsDesktopSize();
#endif

private:
    bool startWithWrongPassword(FakeVncServer::LoginAnswer answer = FakeVncServer::LoginAnswer::CheckPassword);
    KPasswordDialog *waitForPasswordDialog();
    bool connectView(const FakeVncServer::Options &options = {}, const std::function<void(KConfigGroup &)> &configure = {});
    QString receivedKeyEvents();
    bool flushPointerEvents();
    bool waitForCursor(Qt::CursorShape shape);
#if SUPPORT_DESKTOP_RESIZE
    void showInWindow(const QSize &size);
#endif

    RemoteViewFactory *m_factory = nullptr;
    KConfig m_config{QString(), KConfig::SimpleConfig}; // In memory
    std::unique_ptr<FakeVncServer> m_server;
    std::unique_ptr<QScrollArea> m_window;
    std::unique_ptr<RemoteView> m_view;
};

void VncTest::initTestCase()
{
    const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(VNC_PLUGIN_FILE)), this);
    QVERIFY2(result, qPrintable(result.errorText));
    m_factory = result.plugin;
    Settings::setWalletSupport(false); // Never use the keychain
}

void VncTest::cleanup()
{
    if (m_view) {
        m_view->connection()->startQuitting();
        m_view.reset();
    }
    m_window.reset();
    if (m_server) {
        QVERIFY(QTest::qWaitFor(
            [this] {
                return !m_server->hasClient();
            },
            Timeout));
        m_server.reset();
    }
    m_config.deleteGroup(QStringLiteral("host"));
    Settings::setVncResizeDesktop(false);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

bool VncTest::connectView(const FakeVncServer::Options &options, const std::function<void(KConfigGroup &)> &configure)
{
    m_config.deleteGroup(QStringLiteral("host"));
    KConfigGroup group = m_config.group(QStringLiteral("host"));
    if (configure) {
        configure(group);
    }

    m_server = std::make_unique<FakeVncServer>(options);
    const QUrl url(QStringLiteral("vnc://127.0.0.1:%1").arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group), nullptr));
    const QSignalSpy disconnected(m_view->connection(), &RemoteConnection::disconnected);
    const auto finished = [this, &disconnected] {
        return m_view->connection()->status() == RemoteConnection::Connected || !disconnected.isEmpty();
    };
    if (!m_view->connection()->start() || !QTest::qWaitFor(finished, Timeout) || !disconnected.isEmpty()) {
        return false;
    }

    // Give the view focus so Tab/Backtab go to the remote desktop instead of local focus traversal
    QFocusEvent focusIn(QEvent::FocusIn);
    QCoreApplication::sendEvent(m_view.get(), &focusIn);
    return true;
}

bool VncTest::startWithWrongPassword(FakeVncServer::LoginAnswer answer)
{
    m_server = std::make_unique<FakeVncServer>(FakeVncServer::Options{.password = QByteArrayLiteral("secret")});
    m_server->loginAnswer = answer;
    const QUrl url(QStringLiteral("vnc://:wrong@127.0.0.1:%1").arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
    return m_view->connection()->start();
}

KPasswordDialog *VncTest::waitForPasswordDialog()
{
    KPasswordDialog *visible = nullptr;
    const auto finished = [this, &visible] {
        const auto dialogs = m_view->findChildren<KPasswordDialog *>();
        const auto it = std::ranges::find_if(dialogs, &QWidget::isVisible);
        visible = it == dialogs.end() ? nullptr : *it;
        return visible || m_view->connection()->isQuitting();
    };
    return QTest::qWaitFor(finished, Timeout) ? visible : nullptr;
}

void VncTest::rejectedPasswordAsksAgain()
{
    QVERIFY(startWithWrongPassword());
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);

    for (const QString &password : {QStringLiteral("typo"), QStringLiteral("secret")}) {
        KPasswordDialog *dialog = waitForPasswordDialog();
        QVERIFY(dialog);
        QVERIFY(dialog->prompt().contains(QStringLiteral("VNC server")));
        dialog->setPassword(password);
        dialog->accept();
    }

    QTRY_VERIFY_WITH_TIMEOUT(m_view->connection()->status() == RemoteConnection::Connected || m_view->connection()->isQuitting(), Timeout);
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
    QCOMPARE(errors.size(), 0);
}

void VncTest::failedLogin_data()
{
    QTest::addColumn<FakeVncServer::LoginAnswer>("answer");
    QTest::addColumn<QString>("prompt");

    QTest::newRow("refused") << FakeVncServer::LoginAnswer::Reject << QStringLiteral("refused");
    QTest::newRow("connection lost") << FakeVncServer::LoginAnswer::Disconnect << QStringLiteral("lost");
    QTest::newRow("server blocks logins") << FakeVncServer::LoginAnswer::TooManyTries << QString(); // Trying again would extend the block
}

void VncTest::failedLogin()
{
    QFETCH(const FakeVncServer::LoginAnswer, answer);
    QFETCH(const QString, prompt);

    QVERIFY(startWithWrongPassword(answer));
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);
    KPasswordDialog *dialog = waitForPasswordDialog();

    if (prompt.isEmpty()) {
        QVERIFY(!dialog);
        QCOMPARE(errors.size(), 1);
        return;
    }
    QVERIFY(dialog);
    QVERIFY(dialog->prompt().contains(prompt));
    m_server->loginAnswer = FakeVncServer::LoginAnswer::CheckPassword;
    dialog->setPassword(QStringLiteral("secret"));
    dialog->accept();
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
}

void VncTest::cancelPassword()
{
    QVERIFY(startWithWrongPassword());
    const QSignalSpy errors(m_view->connection(), &RemoteConnection::connectionError);

    KPasswordDialog *dialog = waitForPasswordDialog();
    QVERIFY(dialog);
    const int connections = m_server->connectionCount();
    dialog->reject();

    QVERIFY(m_view->connection()->isQuitting());
    QVERIFY(m_view->connection()->canceledByUser()); // or the tab offers to connect again
    QVERIFY(QTest::qWaitFor(
        [this] {
            return !m_server->hasClient();
        },
        Timeout));
    QCOMPARE(m_server->connectionCount(), connections);
    QCOMPARE(errors.size(), 0);
}

void VncTest::savesPasswordOnlyWhenAsked()
{
    // Nothing is written to the keychain: no password of this test is accepted
    Settings::setWalletSupport(true);
    const auto restore = qScopeGuard([] {
        Settings::setWalletSupport(false);
    });

    QVERIFY(startWithWrongPassword());
    KPasswordDialog *dialog = waitForPasswordDialog();
    QVERIFY(dialog);
    QVERIFY(!dialog->keepPassword());
    dialog->setKeepPassword(true);
    dialog->setPassword(QStringLiteral("typo"));
    dialog->accept();

    // The choice stays for the next try
    dialog = waitForPasswordDialog();
    QVERIFY(dialog);
    QVERIFY(dialog->keepPassword());
    dialog->reject();
    m_view.reset();
    QTRY_VERIFY_WITH_TIMEOUT(!m_server->hasClient(), Timeout);

    // But not for the next connection to the same host
    QVERIFY(startWithWrongPassword());
    dialog = waitForPasswordDialog();
    QVERIFY(dialog);
    QVERIFY(!dialog->keepPassword());
    dialog->reject();
}

void VncTest::loginKeepsAddress()
{
    m_server = std::make_unique<FakeVncServer>(FakeVncServer::Options{.password = QByteArrayLiteral("secret")});
    const QUrl url(QStringLiteral("vnc://alice%2Badmin:secret@127.0.0.1:%1").arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);

    QCOMPARE(m_view->connection()->url(), url);
}

// Ends the input with a synthetic F12 so we know when the server has received every prior key
QString VncTest::receivedKeyEvents()
{
    sendKey(m_view.get(), {QEvent::KeyPress, Qt::Key_F12, 96, 0xffc9});
    sendKey(m_view.get(), {QEvent::KeyRelease, Qt::Key_F12, 96, 0xffc9});
    const QStringList &events = m_server->keyboardEvents;
    const auto received = [&events] {
        return events.endsWith(QStringLiteral("sym 0xffc9 up"));
    };
    if (!QTest::qWaitFor(received, Timeout)) {
        return QStringLiteral("F12 not received");
    }
    return events.first(events.size() - 2).join(QStringLiteral(", "));
}

bool VncTest::flushPointerEvents()
{
    sendMouseMove(m_view.get(), QPointF(0, 0));
    const FakeVncServer::PointerEvent sentinel{0, 0, 0};
    const auto received = [this, sentinel] {
        return !m_server->pointerEvents.isEmpty() && m_server->pointerEvents.constLast() == sentinel;
    };
    if (!QTest::qWaitFor(received, Timeout)) {
        return false;
    }
    m_server->pointerEvents.removeLast();
    return true;
}

// Keeps moving the pointer, as the server reports where its cursor is when it starts to send shapes
bool VncTest::waitForCursor(Qt::CursorShape shape)
{
    return QTest::qWaitFor(
        [this, shape] {
            sendMouseMove(m_view.get(), QPointF(10, 10));
            return m_server->encodingState().cursorShapes == (shape == Qt::BitmapCursor) && m_view->cursor().shape() == shape;
        },
        Timeout);
}

void VncTest::shortPortExpansion_data()
{
    QTest::addColumn<QUrl>("url");
    QTest::addColumn<int>("expectedPort");

    QTest::newRow("missing port") << QUrl(QStringLiteral("vnc://127.0.0.1")) << 5900;
    QTest::newRow("display 99") << QUrl(QStringLiteral("vnc://127.0.0.1:99")) << 5999;
    QTest::newRow("explicit port 100") << QUrl(QStringLiteral("vnc://127.0.0.1:100")) << 100;
}

void VncTest::shortPortExpansion()
{
    QFETCH(QUrl, url);
    QFETCH(int, expectedPort);

    KConfigGroup group = m_config.group(QStringLiteral("host"));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, group), nullptr));
    QCOMPARE(m_view->connection()->port(), expectedPort);
}

void VncTest::keyboardEvents_data()
{
    QTest::addColumn<QList<KeyInput>>("inputs");
    QTest::addColumn<QString>("expected");

    // Shift+Tab produces Key_Backtab with ISO_Left_Tab (0xfe20); VNC must send XK_Tab (0xff09)
    QTest::newRow("Backtab sent as Tab") << QList<KeyInput>{
        {QEvent::KeyPress, Qt::Key_Shift, 50, 0xffe1},
        {QEvent::KeyPress, Qt::Key_Backtab, 23, 0xfe20, Qt::ShiftModifier},
        {QEvent::KeyRelease, Qt::Key_Backtab, 23, 0xfe20, Qt::ShiftModifier},
        {QEvent::KeyRelease, Qt::Key_Shift, 50, 0xffe1},
    } << QStringLiteral("sym 0xffe1 down, sym 0xff09 down, sym 0xff09 up, sym 0xffe1 up");

    // Bug #206598: auto-repeat KeyRelease is stripped before sending to the server
    QTest::newRow("auto-repeat release stripped") << QList<KeyInput>{
        {QEvent::KeyPress, Qt::Key_A, 38, 0x61},
        {QEvent::KeyRelease, Qt::Key_A, 38, 0x61, Qt::NoModifier, true},
        {QEvent::KeyPress, Qt::Key_A, 38, 0x61, Qt::NoModifier, true},
        {QEvent::KeyRelease, Qt::Key_A, 38, 0x61},
    } << QStringLiteral("sym 0x61 down, sym 0x61 down, sym 0x61 up");

    // Releasing Shift before 'A' reports keysym 'a' (0x61) on release, but VNC must release 'A' (0x41)
    QTest::newRow("Shift released before key") << QList<KeyInput>{
        {QEvent::KeyPress, Qt::Key_Shift, 50, 0xffe1},
        {QEvent::KeyPress, Qt::Key_A, 38, 0x41, Qt::ShiftModifier},
        {QEvent::KeyRelease, Qt::Key_Shift, 50, 0xffe1},
        {QEvent::KeyRelease, Qt::Key_A, 38, 0x61},
    } << QStringLiteral("sym 0xffe1 down, sym 0x41 down, sym 0xffe1 up, sym 0x41 up");
}

void VncTest::keyboardEvents()
{
    QFETCH(QList<KeyInput>, inputs);
    QFETCH(QString, expected);

    QVERIFY(connectView());
    for (const KeyInput &input : inputs) {
        sendKey(m_view.get(), input);
    }
    QCOMPARE(receivedKeyEvents(), expected);
}

void VncTest::typeText()
{
    QVERIFY(connectView());

    QSignalSpy finished(m_view->connection(), &RemoteConnection::typingFinished);
    // \n delegates to RemoteConnection::typeCharacter (Return), é is Latin-1, € is Unicode, \x01 is skipped
    m_view->connection()->typeText(QStringLiteral("\n\u00e9\u20ac\x01"));
    QVERIFY(QTest::qWaitFor(
        [&finished] {
            return !finished.isEmpty();
        },
        Timeout));
    QCOMPARE(finished.constFirst().constFirst().toInt(), 1);
    QCOMPARE(receivedKeyEvents(), QStringLiteral("sym 0xff0d down, sym 0xff0d up, sym 0xe9 down, sym 0xe9 up, sym 0x10020ac down, sym 0x10020ac up"));
}

void VncTest::qemuExtendedKeys()
{
    FakeVncServer::Options options;
    options.qemuExtendedKeys = true;
    QVERIFY(connectView(options));

    m_view->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_view.get()));
    m_view->activateWindow();
    m_view->setFocus();

    // Physical regular key: XKB 38 = evdev 30 = XT 0x1e
    sendKey(m_view.get(), {QEvent::KeyPress, Qt::Key_A, 38, 0x61, Qt::NoModifier, false, true});
    sendKey(m_view.get(), {QEvent::KeyRelease, Qt::Key_A, 38, 0x61, Qt::NoModifier, false, true});
    // Physical E0-extended key: Right arrow, XKB 114 = evdev 0x6a -> XT 0x14d -> QEMU 0x80 | 0x4d = 0xcd
    sendKey(m_view.get(), {QEvent::KeyPress, Qt::Key_Right, 114, 0xff53, Qt::NoModifier, false, true});
    sendKey(m_view.get(), {QEvent::KeyRelease, Qt::Key_Right, 114, 0xff53, Qt::NoModifier, false, true});
    // Synthetic key combination sends keycode 0, falling back to plain RFB key events
    m_view->connection()->sendKeyCombination(QKeyCombination(Qt::Key_Delete));

    QCOMPARE(receivedKeyEvents(),
             QStringLiteral("ext 0x61 0x1e down, ext 0x61 0x1e up, ext 0xff53 0xcd down, ext 0xff53 0xcd up, sym 0xffff down, sym 0xffff up"));
}

// Regression of 3b16e039: exact scaled remote pixels must not round down, and fractional positions must floor
void VncTest::scaledPointerMapping()
{
    QVERIFY(connectView());

    // Factor 110/100 = 1.1: 33 / 1.1 is 29.999999999999996 in IEEE 754 (exact pixel 30); 2 / 1.1 is 1.818... (pixel 1)
    m_view->enableScaling(true);
    m_view->scaleResize(110, 110);

    sendMouseMove(m_view.get(), QPointF(33, 2));
    // Otherwise the next move could replace it
    QTRY_VERIFY_WITH_TIMEOUT(!m_server->pointerEvents.isEmpty(), Timeout);
    QVERIFY(flushPointerEvents());
    QCOMPARE(m_server->pointerEvents, (QList<FakeVncServer::PointerEvent>{{0, 30, 1}}));
}

// Waiting moves are merged, but a button must be pressed and released where the user did it
void VncTest::keepsClicksWhenMovesAreMerged()
{
    QVERIFY(connectView());
    const auto send = [this](QEvent::Type type, const QPointF &pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
        QMouseEvent event(type, pos, pos, button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(m_view.get(), &event);
    };
    for (int x = 1; x <= 50; ++x) {
        send(QEvent::MouseMove, QPointF(x, 20), Qt::NoButton, Qt::NoButton);
    }
    send(QEvent::MouseButtonPress, QPointF(50, 20), Qt::LeftButton, Qt::LeftButton);
    for (int x = 51; x <= 80; ++x) {
        send(QEvent::MouseMove, QPointF(x, 30), Qt::NoButton, Qt::LeftButton);
    }
    send(QEvent::MouseButtonRelease, QPointF(80, 30), Qt::LeftButton, Qt::NoButton);
    QVERIFY(flushPointerEvents());

    // The first event with each state of the buttons, and the last one before the next state
    using Event = FakeVncServer::PointerEvent;
    QList<Event> events;
    const QList<Event> &received = m_server->pointerEvents;
    for (qsizetype i = 0; i < received.size(); ++i) {
        const bool first = i > 0 && received.at(i).buttonMask != received.at(i - 1).buttonMask;
        const bool last = i + 1 < received.size() && received.at(i).buttonMask != received.at(i + 1).buttonMask;
        if (first || last) {
            events.append(received.at(i));
        }
    }
    QCOMPARE(events, (QList<Event>{{0, 50, 20}, {1, 50, 20}, {1, 80, 30}, {0, 80, 30}}));
}

void VncTest::wheelScrolling()
{
    QVERIFY(connectView());

    const QPointF pos(10, 20);
    // Partial deltas accumulate across events (+60 + 60 = 1 up tick)
    sendWheel(m_view.get(), pos, QPoint(0, 60));
    sendWheel(m_view.get(), pos, QPoint(0, 60));
    // Reversing direction resets the remainder (+60 then -60 = 0 ticks with -60 remainder, then -60 = 1 down tick)
    sendWheel(m_view.get(), pos, QPoint(0, 60));
    sendWheel(m_view.get(), pos, QPoint(0, -60));
    sendWheel(m_view.get(), pos, QPoint(0, -60));
    // Horizontal wheel ticks
    sendWheel(m_view.get(), pos, QPoint(120, 0));
    sendWheel(m_view.get(), pos, QPoint(-120, 0));

    // Host scroll_multiplier repeats each tick after live configuration update
    m_view->connection()->hostSettings()->configGroup().writeEntry("scroll_multiplier", 3);
    m_view->updateConfiguration();
    sendWheel(m_view.get(), pos, QPoint(0, 120));

    QVERIFY(flushPointerEvents());

    const QList<FakeVncServer::PointerEvent> expected = {
        {0x08, 10, 20},
        {0x00, 10, 20},
        {0x10, 10, 20},
        {0x00, 10, 20},
        {0x20, 10, 20},
        {0x00, 10, 20},
        {0x40, 10, 20},
        {0x00, 10, 20},
        {0x08, 10, 20},
        {0x00, 10, 20},
        {0x08, 10, 20},
        {0x00, 10, 20},
        {0x08, 10, 20},
        {0x00, 10, 20},
    };
    QCOMPARE(m_server->pointerEvents, expected);
}

void VncTest::clipboardPasswordHint_data()
{
    QTest::addColumn<bool>("dontCopyPasswords");
    QTest::addColumn<QStringList>("expectedCutTexts");

    QTest::newRow("blocked when dont_copy_passwords is enabled") << true << QStringList{QStringLiteral("plain")};
    QTest::newRow("sent when dont_copy_passwords is disabled") << false << QStringList{QStringLiteral("secret"), QStringLiteral("plain")};
}

void VncTest::clipboardPasswordHint()
{
    QFETCH(bool, dontCopyPasswords);
    QFETCH(QStringList, expectedCutTexts);

    QVERIFY(connectView({}, [dontCopyPasswords](KConfigGroup &group) {
        group.writeEntry("dont_copy_passwords", dontCopyPasswords);
    }));

    auto *secretData = new QMimeData;
    secretData->setText(QStringLiteral("secret"));
    secretData->setData(QStringLiteral("x-kde-passwordManagerHint"), QByteArrayLiteral("secret"));
    QApplication::clipboard()->setMimeData(secretData);

    // Follow with plain text on the same ordered TCP stream so waiting for it proves whether the secret was sent
    auto *plainData = new QMimeData;
    plainData->setText(QStringLiteral("plain"));
    QApplication::clipboard()->setMimeData(plainData);

    QVERIFY(QTest::qWaitFor(
        [this] {
            return m_server->cutTexts.contains(QStringLiteral("plain"));
        },
        Timeout));
    QCOMPARE(m_server->cutTexts, expectedCutTexts);
}

void VncTest::serverClipboard()
{
    QVERIFY(connectView());

    QApplication::clipboard()->clear();
    // Non-ASCII text catches UTF-8 vs Latin-1 decoding and the stripped trailing NUL in cuttext()
    const QString expected = QStringLiteral("caf\u00e9 \u20ac");
    m_server->sendServerCutText(expected);

    QVERIFY(QTest::qWaitFor(
        [&expected] {
            return QApplication::clipboard()->text() == expected;
        },
        Timeout));
}

void VncTest::colorDepthAndQuality_data()
{
    QTest::addColumn<int>("quality");
    QTest::addColumn<int>("colorDepth");
    QTest::addColumn<QByteArray>("desktopName");
    QTest::addColumn<int>("expectedBpp");
    QTest::addColumn<bool>("expectedTight");

    QTest::newRow("Low preset resolves Auto to 8-bit without Tight") << QualityLow << ColorDepthAuto << QByteArrayLiteral("FakeVNC") << 8 << false;
    QTest::newRow("LowColor8 disables Tight even on Medium preset") << QualityMedium << ColorDepthLowColor8 << QByteArrayLiteral("FakeVNC") << 8 << false;
    QTest::newRow("Intel AMT KVM forces 8-bit over TrueColor") << QualityMedium << ColorDepthTrueColor24 << QByteArrayLiteral("Intel(r) AMT KVM") << 8 << false;
    QTest::newRow("Medium preset negotiates 32-bit Tight") << QualityMedium << ColorDepthAuto << QByteArrayLiteral("FakeVNC") << 32 << true;
}

void VncTest::colorDepthAndQuality()
{
    QFETCH(int, quality);
    QFETCH(int, colorDepth);
    QFETCH(QByteArray, desktopName);
    QFETCH(int, expectedBpp);
    QFETCH(bool, expectedTight);

    FakeVncServer::Options options;
    options.desktopName = desktopName;
    QVERIFY(connectView(options, [quality, colorDepth](KConfigGroup &group) {
        group.writeEntry("quality", quality);
        group.writeEntry("colorDepth", colorDepth);
    }));

    const FakeVncServer::EncodingState state = m_server->encodingState();
    QCOMPARE(state.bitsPerPixel, expectedBpp);
    QCOMPARE(state.preferredEncoding == rfbEncodingTight, expectedTight);
    // QEMU's cursor shapes are broken in other formats (bug 497215)
    QCOMPARE(state.cursorShapes, expectedBpp == 32);
}

void VncTest::unusualDesktopWidth_data()
{
    QTest::addColumn<int>("width");
    QTest::addColumn<int>("colorDepth");

    for (const int width : {101, 102, 103, 1366}) {
        QTest::addRow("%d pixels, 32-bit", width) << width << ColorDepthTrueColor24;
        QTest::addRow("%d pixels, 16-bit", width) << width << ColorDepthHighColor16;
        QTest::addRow("%d pixels, 8-bit", width) << width << ColorDepthLowColor8;
    }
}

// Bug 264806: the picture is slanted if its rows don't have the expected length
void VncTest::unusualDesktopWidth()
{
    QFETCH(const int, width);
    QFETCH(const int, colorDepth);

    static constexpr int Height = 80;
    QVERIFY(connectView({.desktopSize = QSize(width, Height)}, [colorDepth](KConfigGroup &group) {
        group.writeEntry("quality", QualityHigh); // Exact colors
        group.writeEntry("colorDepth", colorDepth);
    }));
    QCOMPARE(m_view->connection()->framebufferSize(), QSize(width, Height));

    // The rows where the white part doesn't end at the right place
    const int edge = width / 2;
    const auto wrongRows = [this, edge] {
        int count = Height;
        m_view->connection()->withFramebuffer([&count, edge](const QImage &image) {
            count = 0;
            for (int y = 0; y < image.height(); ++y) {
                if (qGray(image.pixel(edge - 1, y)) < 200 || qGray(image.pixel(edge, y)) > 50) {
                    ++count;
                }
            }
        });
        return count;
    };
    QCOMPARE(wrongRows(), Height);
    m_server->paintWhite(QRect(0, 0, edge, Height));
    QTRY_COMPARE_WITH_TIMEOUT(wrongRows(), 0, Timeout);

    const QImage shown = m_view->grab().toImage();
    QCOMPARE(shown.size(), QSize(width, Height));
    for (int y = 0; y < Height; ++y) {
        QVERIFY2(qGray(shown.pixel(edge - 2, y)) > 200 && qGray(shown.pixel(edge + 1, y)) < 50, qPrintable(QString::number(y)));
    }
}

// Bug 124307: some servers forget to send changes
void VncTest::refresh()
{
    QVERIFY(connectView());
    QVERIFY(m_view->connection()->supportsRefresh());
    const auto isWhite = [this] {
        bool white = false;
        m_view->connection()->withFramebuffer([&white](const QImage &image) {
            white = qGray(image.pixel(50, 50)) > 200; // JPEG changes the colors a bit
        });
        return white;
    };

    QVERIFY(flushPointerEvents());
    m_server->paintWhite(QRect(40, 40, 20, 20), false);
    QVERIFY(flushPointerEvents());
    QVERIFY(!isWhite());

    m_view->connection()->setViewOnly(true); // Changes nothing at the server
    m_view->connection()->refresh();
    QTRY_VERIFY_WITH_TIMEOUT(isWhite(), Timeout);
    QCOMPARE(m_server->connectionCount(), 1);
}

void VncTest::liveQualityUpdate()
{
    QVERIFY(connectView({}, [](KConfigGroup &group) {
        group.writeEntry("quality", QualityMedium);
        group.writeEntry("colorDepth", ColorDepthTrueColor24);
    }));

    const int encodingsBefore = m_server->setEncodingsCount();
    KConfigGroup group = m_view->connection()->hostSettings()->configGroup();
    group.writeEntry("quality", QualityCustom);
    group.writeEntry("compressLevel", 2);
    group.writeEntry("enableJpeg", false);
    group.writeEntry("jpegQuality", 4);
    m_view->updateConfiguration();

    QVERIFY(QTest::qWaitFor(
        [this, encodingsBefore] {
            return m_server->setEncodingsCount() > encodingsBefore;
        },
        Timeout));
    QCOMPARE(m_server->connectionCount(), 1);
    const FakeVncServer::EncodingState updated = m_server->encodingState();
    QCOMPARE(updated.bitsPerPixel, 32);
    QCOMPARE(updated.preferredEncoding, rfbEncodingTight);
    QCOMPARE(updated.compressLevel, 2);
    QCOMPARE(updated.jpegQualityLevel, -1);
}

// The server draws its own cursor into the picture, so the local one must not be hidden
void VncTest::viewOnlyKeepsCursorVisible()
{
    m_server = std::make_unique<FakeVncServer>(FakeVncServer::Options{});
    const QUrl url(QStringLiteral("vnc://127.0.0.1:%1").arg(m_server->serverPort()));
    m_view.reset(m_factory->createView(m_factory->createConnection(url, m_config.group(QStringLiteral("host"))), nullptr));
    m_view->showLocalCursor(RemoteView::CursorOff);
    m_view->connection()->setViewOnly(true);

    QVERIFY(m_view->connection()->start());
    QTRY_COMPARE_WITH_TIMEOUT(m_view->connection()->status(), RemoteConnection::Connected, Timeout);
    QCOMPARE(m_view->cursor().shape(), Qt::ArrowCursor);
}

// Bugs 497215 and 442356
void VncTest::remoteCursor()
{
    QVERIFY(connectView());

    // QEMU never draws the cursor itself, so the local one takes the shape it sends
    QVERIFY(waitForCursor(Qt::BitmapCursor));

    // The server draws its cursor next to the local one
    m_view->showLocalCursor(RemoteView::CursorOn);
    QVERIFY(waitForCursor(Qt::ArrowCursor));
    m_view->showLocalCursor(RemoteView::CursorOff);
    QVERIFY(waitForCursor(Qt::BitmapCursor));

    m_view->connection()->setViewOnly(true);
    QVERIFY(waitForCursor(Qt::ArrowCursor));
    m_view->connection()->setViewOnly(false);
    QVERIFY(waitForCursor(Qt::BitmapCursor));
    QCOMPARE(m_server->connectionCount(), 1);
}

void VncTest::remoteCursorScalesWithView()
{
    QVERIFY(connectView());
    m_view->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_view.get()));
    QVERIFY(waitForCursor(Qt::BitmapCursor));
    const QSizeF size = m_view->cursor().pixmap().deviceIndependentSize();

    m_view->enableScaling(true);
    m_view->scaleResize(300, 300); // from 100x100
    QCOMPARE(m_view->cursor().pixmap().deviceIndependentSize(), size * 3);
}

void VncTest::cursorMovedAtServer()
{
    QVERIFY(connectView());
    // The framebuffer is black, and so is all but the cursor
    const auto paintedCursor = [this] {
        return QRegion(m_view->grab().createMaskFromColor(Qt::black)).boundingRect();
    };

    m_server->moveCursor(QPoint(50, 60));
    QTRY_VERIFY_WITH_TIMEOUT(paintedCursor().intersects(QRect(48, 58, 5, 5)), Timeout);
    QCOMPARE(m_view->cursor().shape(), Qt::BlankCursor); // or there would be two

    // The remote cursor follows the local one again
    sendMouseMove(m_view.get(), QPointF(10, 10));
    QCOMPARE(m_view->cursor().shape(), Qt::BitmapCursor);
    QCOMPARE(paintedCursor(), QRect());

    // Krfb reports the moves made here too
    m_server->moveCursor(QPoint(9, 9));
    QApplication::clipboard()->clear();
    m_server->sendServerCutText(QStringLiteral("after the move"));
    QTRY_COMPARE_WITH_TIMEOUT(QApplication::clipboard()->text(), QStringLiteral("after the move"), Timeout);
    QCOMPARE(m_view->cursor().shape(), Qt::BitmapCursor);
}

#if SUPPORT_DESKTOP_RESIZE
void VncTest::resizeDesktop()
{
    QVERIFY(connectView());
    const auto framebufferIs = [this](const QSize &size) {
        return QTest::qWaitFor(
            [this, size] {
                return m_view->connection()->framebufferSize() == size;
            },
            Timeout);
    };

    m_window = std::make_unique<QScrollArea>();
    m_window->setFrameStyle(QFrame::NoFrame);
    m_window->setWidget(m_view.get());
    m_window->resize(120, 110);
    m_window->show();

    // Off by default: the desktop may be shared
    m_view->updateConfiguration();
    QVERIFY(flushPointerEvents());
    QCOMPARE(m_server->desktopSizeRequests, QStringList());

    // Nor for a host saved with a scaling choice before the setting existed
    Settings::setVncResizeDesktop(true);
    KConfigGroup group = m_view->connection()->hostSettings()->configGroup();
    group.writeEntry("windowedScale", false);
    m_view->updateConfiguration();
    QVERIFY(flushPointerEvents());
    QCOMPARE(m_server->desktopSizeRequests, QStringList());

    // Zooming, which saves the scaling choice, keeps following the default
    group.deleteEntry("windowedScale");
    m_view->connection()->hostSettings()->setWindowedScale(false);
    m_window->resize(300, 205);
    m_view->scaleResize(300, 205);
    QVERIFY(framebufferIs(QSize(300, 200)));

    // Not repeated for the size that the server picked instead. updateConfiguration() requests without the timer.
    m_view->updateConfiguration();

    m_window->resize(400, 240);
    m_view->connection()->setViewOnly(true);
    m_window->resize(240, 208);
    m_view->connection()->setViewOnly(false);
    QVERIFY(framebufferIs(QSize(240, 208)));

    m_window->resize(320, 240);
    m_view->scaleResize(320, 240);
    QVERIFY(framebufferIs(QSize(320, 240)));

    // A tab in the background gets its size when it is shown
    m_window->hide();
    m_window->resize(260, 216);
    m_view->updateConfiguration();
    m_window->resize(280, 216);
    m_window->show();
    QVERIFY(framebufferIs(QSize(280, 216)));

    const QStringList expected = {
        QStringLiteral("300x205: 1+0+0 300x205"),
        QStringLiteral("240x208: 1+0+0 240x208"),
        QStringLiteral("320x240: 1+0+0 320x240"),
        QStringLiteral("280x216: 1+0+0 280x216"),
    };
    QCOMPARE(m_server->desktopSizeRequests, expected);
}

void VncTest::showInWindow(const QSize &size)
{
    if (!m_window) {
        m_window = std::make_unique<QScrollArea>();
        m_window->setFrameStyle(QFrame::NoFrame);
        m_window->setWidget(m_view.get());
    }
    m_window->resize(size);
    m_window->show();
    m_view->scaleResize(size.width(), size.height());
}

void VncTest::desktopFollowsWindow()
{
    QVERIFY(connectView({}, [](KConfigGroup &group) {
        group.writeEntry("resizeDesktop", true);
    }));
    const RemoteConnection *connection = m_view->connection();
    showInWindow(QSize(640, 480));
    QTRY_COMPARE_WITH_TIMEOUT(connection->framebufferSize(), QSize(640, 480), Timeout);
    QStringList expected{QStringLiteral("640x480: 1+0+0 640x480")};
    QCOMPARE(m_server->desktopSizeRequests, expected);

    // Another client can have the last word
    m_server->resizeDesktop(400, 304);
    QTRY_COMPARE_WITH_TIMEOUT(connection->framebufferSize(), QSize(400, 304), Timeout);
    showInWindow(QSize(640, 480));
    QTest::qWait(NoRequestDelay);
    QCOMPARE(m_server->desktopSizeRequests, expected);

    // Until the window changes, but never with a tiny desktop
    showInWindow(QSize(504, 48));
    QTRY_COMPARE_WITH_TIMEOUT(connection->framebufferSize(), QSize(504, 200), Timeout);
    expected << QStringLiteral("504x200: 1+0+0 504x200");
    QCOMPARE(m_server->desktopSizeRequests, expected);

    // Whatever the zoom
    m_view->setZoomFactor(2);
    showInWindow(QSize(600, 400));
    QTRY_COMPARE_WITH_TIMEOUT(connection->framebufferSize(), QSize(600, 400), Timeout);
    QCOMPARE(m_view->actualSize(), QSizeF(600, 400));
    QCOMPARE(m_view->size(), QSize(1200, 800));
}

void VncTest::keepsDesktopSize_data()
{
    using DesktopResize = FakeVncServer::DesktopResize;
    QTest::addColumn<DesktopResize>("support");
    QTest::addColumn<bool>("enabled");
    QTest::addColumn<bool>("viewOnly");
    QTest::addColumn<int>("requests");

    QTest::newRow("off by default") << DesktopResize::Accepted << false << false << 0;
    QTest::newRow("view only") << DesktopResize::Accepted << true << true << 0;
    QTest::newRow("unsupported") << DesktopResize::Unsupported << true << false << 0;
    QTest::newRow("refused") << DesktopResize::Refused << true << false << 1;
}

void VncTest::keepsDesktopSize()
{
    QFETCH(FakeVncServer::DesktopResize, support);
    QFETCH(bool, enabled);
    QFETCH(bool, viewOnly);
    QFETCH(int, requests);

    QVERIFY(connectView({.desktopResize = support}, [enabled](KConfigGroup &group) {
        if (enabled) {
            group.writeEntry("resizeDesktop", true);
        }
    }));
    m_view->connection()->setViewOnly(viewOnly);
    showInWindow(QSize(640, 480));
    QTest::qWait(NoRequestDelay);
    QTRY_COMPARE_WITH_TIMEOUT(m_server->desktopSizeRequests.size(), requests, Timeout);
    QCOMPARE(m_view->connection()->framebufferSize(), QSize(100, 100));

    // The session goes on
    m_view->connection()->setViewOnly(false);
    QVERIFY(flushPointerEvents());
    QCOMPARE(m_view->connection()->status(), RemoteConnection::Connected);
}
#endif

int main(int argc, char *argv[])
{
    QTemporaryDir home;
    for (const char *variable : {"HOME", "XDG_CONFIG_HOME", "XDG_CONFIG_DIRS", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"}) {
        qputenv(variable, QFile::encodeName(home.path()));
    }
    qputenv("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    qputenv("no_proxy", "*");
    qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    VncTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "vnctest.moc"
