/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    managerwindowtest.cpp
 *  \brief   Tests of the main window, of the server settings and of the dialogs that it opens.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "savedpasswords.h"
#include "testcertificates.h"
#include "ui/advancedform.h"
#include "ui/displayform.h"
#include "ui/forgetdialog.h"
#include "ui/historydialog.h"
#include "ui/inputform.h"
#include "ui/machinedetails.h"
#include "ui/machinedialog.h"
#include "ui/machinelist.h"
#include "ui/machinemodel.h"
#include "ui/managerwindow.h"
#include "ui/quickconnectdialog.h"
#include "ui/rememberedcertificates.h"
#include "ui/restoredialog.h"
#include "ui/securityform.h"
#include "ui/serversecrets.h"
#include "ui/sharesform.h"

#include <KAboutData>
#include <KActionCollection>
#include <KConfig>
#include <KConfigGroup>
#include <KMessageDialog>
#include <KMessageWidget>
#include <KStandardAction>

#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHash>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMimeData>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalSpy>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QTreeWidget>

#include <memory>
#include <utility>

/*! Keys and values, as in the settings file. */
using RawSettings = QList<std::pair<const char *, const char *>>;

// Choices of the zoom in the display page
static constexpr int FixedZoom = 0;     /*!< Zoom in percent.                   */
static constexpr int FitWidth = 1;      /*!< Image as wide as the window.       */
static constexpr int FitHeight = 2;     /*!< Image as high as the window.       */
static constexpr int FitWindow = 3;     /*!< Whole image visible.               */
static constexpr int ResizeDesktop = 4; /*!< Desktop of the size of the window. */
static constexpr int FitDesktop = 5;    /*!< Window of the size of the desktop. */


/**
 *  \brief Tests ManagerWindow and its dialogs, without connecting to a server.
 */
class ManagerWindowTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    /**
     *  \brief Uses the test folders instead of those of the user.
     */
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KAboutData::setApplicationData(KAboutData(QStringLiteral("remora"), QStringLiteral("Remora"), QStringLiteral("0")));
    }


    /**
     *  \brief Creates the temporary folder.
     */
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
    }


    /**
     *  \brief Checks the menus, the welcome page and the actions without any server.
     */
    void opensWithMenus()
    {
        // The standard menus appear even when remoraui.rc is missing: only a warning tells
        QTest::failOnWarning(QRegularExpression(QStringLiteral("cannot find .rc file")));

        ManagerWindow window(openConfig());
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QVERIFY(!window.menuBar()->actions().isEmpty());
        QVERIFY(window.actionCollection()->action(KStandardAction::name(KStandardAction::Quit)));
        QVERIFY(!window.findChild<MachineList *>()->isVisible()); // The welcome page is shown
        const auto *quickConnect = window.findChild<QPushButton *>(QStringLiteral("welcomeQuickConnect"));
        QVERIFY(quickConnect && quickConnect->isVisible());
        QVERIFY(isEnabled(window, "new_machine"));
        for (const char *name : {"configure_machine",
                                 "show_history",
                                 "duplicate_machine",
                                 "save_machine",
                                 "save_all_machines",
                                 "remove_machine",
                                 "move_up",
                                 "move_down",
                                 "rename_group",
                                 "disconnect_machine"}) {
            QVERIFY2(!isEnabled(window, name), name);
        }
    }


    /**
     *  \brief Checks that a new server is selected and saved.
     */
    void addsAMachine()
    {
        {
            ManagerWindow window(openConfig());
            window.show();
            trigger(window, "new_machine");
            auto *dialog = window.findChild<MachineDialog *>();
            QVERIFY(dialog);
            QPushButton *ok = dialog->button(QDialogButtonBox::Ok);
            QVERIFY(!ok->isEnabled());
            field(dialog, "name")->setText(QStringLiteral("Accounting"));
            dialog->findChild<QComboBox *>(QStringLiteral("group"))->setCurrentText(QStringLiteral("Office"));
            field(dialog, "address")->setText(QStringLiteral("192.0.2.10"));
            QVERIFY(ok->isEnabled());
            ok->click();

            const auto *list = window.findChild<MachineList *>();
            QVERIFY(list->isVisible());
            QVERIFY(!list->currentId().isEmpty());
            QVERIFY(isEnabled(window, "configure_machine"));
            QVERIFY(isEnabled(window, "rename_group"));
        }

        const MachineStore store(openConfig());
        QCOMPARE(store.machines().size(), 1);
        const Machine machine = store.machines().first();
        QCOMPARE(machine.name, QStringLiteral("Accounting"));
        QCOMPARE(machine.group, QStringLiteral("Office"));
        QCOMPARE(machine.protocol, QStringLiteral("rdp"));
        QCOMPARE(machine.address, QStringLiteral("192.0.2.10"));
        QCOMPARE(machine.port, 0);
    }


    /**
     *  \brief Checks which buttons are next to the list, and which ones are with the details.
     */
    void showsButtonsNextToWhatTheyActOn()
    {
        addMachines({QStringLiteral("A")});
        ManagerWindow window(openConfig());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QVERIFY(!window.findChild<QToolBar *>());
        const auto *list = window.findChild<MachineList *>();
        const auto *details = window.findChild<MachineDetails *>();
        QVERIFY(list && details);
        QCOMPARE(buttons(window, list), QStringList({QStringLiteral("new_machine"), QStringLiteral("quick_connect")}));
        QCOMPARE(buttons(window, details),
                 QStringList({QStringLiteral("connect_machine"),
                              QStringLiteral("disconnect_machine"),
                              QStringLiteral("configure_machine"),
                              QStringLiteral("show_history"),
                              QStringLiteral("remove_machine")}));
    }


    /**
     *  \brief Checks that both sides of the buttons have the same margin, whatever the width of
     *         the window.
     */
    void keepsDeleteAtTheRightEdge()
    {
        addMachines({QStringLiteral("A")});
        ManagerWindow window(openConfig());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        const auto *details = window.findChild<MachineDetails *>();
        const auto children = details->findChildren<QToolButton *>();
        QCOMPARE(children.size(), 5);
        const QToolButton *first = children.first();
        const QToolButton *last = children.last();
        QCOMPARE(last->defaultAction()->objectName(), QStringLiteral("remove_machine"));
        for (const QSize &size : {QSize(1, 1), QSize(1400, 700)}) {
            window.resize(size);
            QCoreApplication::processEvents();
            const int leftMargin = first->mapTo(details, QPoint()).x();
            const int rightMargin = details->width() - last->mapTo(details, QPoint()).x() - last->width();
            QCOMPARE(rightMargin, leftMargin);
        }
    }


    /**
     *  \brief Checks that only the settings scroll in a small window.
     */
    void keepsButtonsVisibleWhenSmall()
    {
        addMachines({QStringLiteral("A")});
        ManagerWindow window(openConfig());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.resize(1, 1);
        QCoreApplication::processEvents();

        const auto *details = window.findChild<MachineDetails *>();
        const auto children = details->findChildren<QToolButton *>();
        QCOMPARE(children.size(), 5);
        const auto *scrollArea = details->findChild<QScrollArea *>();
        QVERIFY(scrollArea);
        QVERIFY(scrollArea->verticalScrollBar()->maximum() > 0);
        QCOMPARE(scrollArea->horizontalScrollBar()->maximum(), 0);
        for (const QToolButton *button : children) {
            const QRect place(button->mapTo(details, QPoint()), button->size());
            QVERIFY2(details->rect().contains(place), qPrintable(button->text()));
            QVERIFY(!scrollArea->isAncestorOf(button));
        }
    }


    /**
     *  \brief Checks the option that hides the texts of the buttons, also in the next window.
     */
    void hidesTheTextsOfTheButtons()
    {
        addMachines({QStringLiteral("A")});
        int widthWithTexts = 0;
        for (const bool iconsOnly : {false, true}) {
            ManagerWindow window(openConfig());
            QAction *option = window.actionCollection()->action(QStringLiteral("toolbar_icons_only"));
            QVERIFY(option);
            QVERIFY(!option->isChecked());
            const auto *details = window.findChild<MachineDetails *>();
            const auto children = details->findChildren<QToolButton *>();
            QCOMPARE(children.size(), 5);
            QPixmap icon(64, 64);
            icon.fill(Qt::red);
            const int iconSize = details->style()->pixelMetric(QStyle::PM_ToolBarIconSize, nullptr, details);
            for (const QToolButton *button : children) {
                QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
                QCOMPARE(button->iconSize(), QSize(iconSize, iconSize));
                button->defaultAction()->setIcon(icon); // The icon theme can be missing
            }
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            if (iconsOnly) {
                option->trigger();
            }
            for (int i = 0; i < 5; ++i) { // A layout can ask for another one, and Qt only applies the smallest size when resizing
                QCoreApplication::processEvents();
                window.resize(1, 1);
            }
            QCoreApplication::processEvents();

            for (const QToolButton *button : children) {
                QCOMPARE(button->toolButtonStyle(), iconsOnly ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
                QVERIFY(!button->toolTip().isEmpty());
                const QRect place(button->mapTo(details, QPoint()), button->size());
                QVERIFY2(details->rect().contains(place), qPrintable(button->text()));
                QCOMPARE_GE(button->width(), button->sizeHint().width());
                QCOMPARE_GE(button->height(), button->sizeHint().height());
            }
            const int leftMargin = children.first()->mapTo(details, QPoint()).x();
            const QToolButton *last = children.last();
            QCOMPARE(details->width() - last->mapTo(details, QPoint()).x() - last->width(), leftMargin);
            if (iconsOnly) {
                QCOMPARE_LT(children.first()->width(), widthWithTexts);
            }
            widthWithTexts = children.first()->width();
        }

        const ManagerWindow next(openConfig());
        QVERIFY(next.actionCollection()->action(QStringLiteral("toolbar_icons_only"))->isChecked());
        QCOMPARE(next.findChild<MachineDetails *>()->findChild<QToolButton *>()->toolButtonStyle(), Qt::ToolButtonIconOnly);
    }


    /**
     *  \brief Lists settings of the engine, with the lines to show for them.
     */
    void showsAllSettings_data()
    {
        QTest::addColumn<QString>("protocol");
        QTest::addColumn<RawSettings>("settings");
        QTest::addColumn<QString>("group");
        QTest::addColumn<QStringList>("expected");
        const QString rdp = QStringLiteral("rdp");
        const QString vnc = QStringLiteral("vnc");
        const QString display = QStringLiteral("display");
        const QString input = QStringLiteral("input");
        const QString shares = QStringLiteral("shares");
        const QString advanced = QStringLiteral("advanced");
        const QString security = QStringLiteral("security");

        QTest::newRow("RDP display") << rdp << RawSettings{} << display
                                     << QStringList{QStringLiteral("Resolution: Follow the size of the window"),
                                                    QStringLiteral("Zoom: Image scaled to the window"),
                                                    QStringLiteral("Colors: Best available"),
                                                    QStringLiteral("Size of texts and windows: Automatic")};
        QTest::newRow("RDP custom display") << rdp
                                            << RawSettings{{"resolution", "5"},
                                                        {"width", "1000"},
                                                        {"height", "700"},
                                                        {"scaleToSize", "false"},
                                                        {"desktopScaleFactor", "2"},
                                                        {"desktopScaleFactorCustom", "150"}}
                                            << display
                                            << QStringList{QStringLiteral("Resolution: Custom"),
                                                           QStringLiteral("Custom size: 1000 × 700"),
                                                           QStringLiteral("Zoom: 100 %"),
                                                           QStringLiteral("Colors: Best available"),
                                                           QStringLiteral("Size of texts and windows: 150 %")};
        // The compression has no effect without the custom quality
        QTest::newRow("VNC display") << vnc << RawSettings{{"compressLevel", "8"}} << display
                                     << QStringList{QStringLiteral("Zoom: 100 %"),
                                                    QStringLiteral("Quality: Medium"),
                                                    QStringLiteral("Colors: Depends on the quality")};
        QTest::newRow("VNC custom quality") << vnc << RawSettings{{"windowedScale", "true"}, {"quality", "4"}, {"compressLevel", "8"}} << display
                                            << QStringList{QStringLiteral("Zoom: Image scaled to the window"),
                                                           QStringLiteral("Quality: Custom"),
                                                           QStringLiteral("Compression level: 8"),
                                                           QStringLiteral("Allow JPEG compression, which loses details: Yes"),
                                                           QStringLiteral("JPEG quality: 7"),
                                                           QStringLiteral("Colors: Depends on the quality")};
        QTest::newRow("VNC zoom") << vnc << RawSettings{{"zoomFactor", "150"}} << display
                                  << QStringList{QStringLiteral("Zoom: 150 %"),
                                                 QStringLiteral("Quality: Medium"),
                                                 QStringLiteral("Colors: Depends on the quality")};
        QTest::newRow("VNC width") << vnc << RawSettings{{"windowedFit", "1"}} << display
                                   << QStringList{QStringLiteral("Zoom: Image fitted to the width of the window"),
                                                  QStringLiteral("Quality: Medium"),
                                                  QStringLiteral("Colors: Depends on the quality")};
        QTest::newRow("VNC window") << vnc << RawSettings{{"windowFitsDesktop", "true"}, {"zoomFactor", "150"}} << display
                                    << QStringList{QStringLiteral("Zoom: Window fitted to the remote desktop (150 %)"),
                                                   QStringLiteral("Quality: Medium"),
                                                   QStringLiteral("Colors: Depends on the quality")};
        QTest::newRow("VNC without JPEG") << vnc
                                          << RawSettings{{"windowedScale", "true"}, {"resizeDesktop", "true"}, {"quality", "4"}, {"enableJpeg", "false"}}
                                          << display
                                          << QStringList{QStringLiteral("Zoom: Remote desktop resized to the window"),
                                                         QStringLiteral("Quality: Custom"),
                                                         QStringLiteral("Compression level: 5"),
                                                         QStringLiteral("Allow JPEG compression, which loses details: No"),
                                                         QStringLiteral("Colors: Depends on the quality")};
        QTest::newRow("RDP input") << rdp << RawSettings{{"viewOnly", "true"}} << input
                                   << QStringList{QStringLiteral("Keyboard layout: Same as This Computer"), QStringLiteral("View only: Yes")};
        QTest::newRow("VNC input") << vnc << RawSettings{{"scroll_multiplier", "4"}} << input
                                   << QStringList{QStringLiteral("Mouse wheel speed: 4 ×"), QStringLiteral("View only: No")};
        QTest::newRow("RDP shares") << rdp << RawSettings{{"shareMedia", "/srv/a folder"}, {"sound", "2"}} << shares
                                    << QStringList{QStringLiteral("Share the clipboard: Yes"),
                                                   QStringLiteral("Also share the selected text (middle button): No"),
                                                   QStringLiteral("Except passwords from password managers: No"),
                                                   QStringLiteral("Shared folder: a folder (/srv/a folder)"),
                                                   QStringLiteral("Sound: None"),
                                                   QStringLiteral("Let the remote desktop use the microphone: No"),
                                                   QStringLiteral("Let the remote desktop use the printers: No")};
        QTest::newRow("VNC shares") << vnc << RawSettings{} << shares
                                    << QStringList{QStringLiteral("Share the clipboard: Yes"),
                                                   QStringLiteral("Also share the selected text (middle button): No"),
                                                   QStringLiteral("Except passwords from password managers: No"),
                                                   QStringLiteral("SSH account for files: Asked the first time"),
                                                   QStringLiteral("SSH port for files: 22")};
        QTest::newRow("VNC without clipboard") << vnc << RawSettings{{"clipboardSharing", "false"}, {"filesAccount", "bob"}, {"filesPort", "2222"}} << shares
                                               << QStringList{QStringLiteral("Share the clipboard: No"),
                                                              QStringLiteral("SSH account for files: bob"),
                                                              QStringLiteral("SSH port for files: 2222")};
        // The tunnel has its own account
        QTest::newRow("VNC shares with a tunnel") << vnc << RawSettings{{"clipboardSharing", "false"}, {"filesAccount", "bob"}, {"use_ssh_tunnel", "true"}} << shares
                                                  << QStringList{QStringLiteral("Share the clipboard: No")};
        // The server of a gateway that is not used has no effect
        QTest::newRow("RDP advanced") << rdp << RawSettings{{"gatewayServer", "gateway"}} << advanced
                                      << QStringList{QStringLiteral("Reconnect automatically: No"), QStringLiteral("Record the connection history: Yes"),
                                                     QStringLiteral("Connect to the console (administration) session: No"),
                                                     QStringLiteral("Keep the remote session from locking: No"),
                                                     QStringLiteral("Connect through a Remote Desktop Gateway: No"),
                                                     QStringLiteral("Connect through a proxy server: No"),
                                                     QStringLiteral("Connect through an SSH tunnel: No")};
        QTest::newRow("RDP routes") << rdp
                                    << RawSettings{{"useGateway", "true"}, {"gatewayServer", "gateway:4443"}, {"useProxy", "true"}, {"proxyProtocol", "1"}}
                                    << advanced
                                    << QStringList{QStringLiteral("Reconnect automatically: No"), QStringLiteral("Record the connection history: Yes"),
                                                   QStringLiteral("Connect to the console (administration) session: No"),
                                                   QStringLiteral("Keep the remote session from locking: No"),
                                                   QStringLiteral("Connect through a Remote Desktop Gateway: Yes"),
                                                   QStringLiteral("Server: gateway:4443"),
                                                   QStringLiteral("Account: Same as for the remote desktop"),
                                                   QStringLiteral("Transport: Automatic"),
                                                   QStringLiteral("Connect through a proxy server: Yes"),
                                                   QStringLiteral("Type: SOCKS"),
                                                   QStringLiteral("Server: Not given"),
                                                   QStringLiteral("Account: None"),
                                                   QStringLiteral("Connect through an SSH tunnel: No")};
        QTest::newRow("VNC advanced") << vnc << RawSettings{} << advanced
                                      << QStringList{QStringLiteral("Reconnect automatically: No"), QStringLiteral("Record the connection history: Yes"), QStringLiteral("Connect through an SSH tunnel: No")};
        QTest::newRow("VNC tunnel") << vnc << RawSettings{{"use_ssh_tunnel", "true"}, {"ssh_tunnel_port", "2222"}} << advanced
                                    << QStringList{QStringLiteral("Reconnect automatically: No"), QStringLiteral("Record the connection history: Yes"),
                                                   QStringLiteral("Connect through an SSH tunnel: Yes"),
                                                   QStringLiteral("SSH account: Same name as on this computer"),
                                                   QStringLiteral("SSH port: 2222"),
                                                   QStringLiteral("The remote desktop only accepts local connections: No")};
        QTest::newRow("RDP security") << rdp << RawSettings{} << security
                                      << QStringList{QStringLiteral("Encrypted connection with certificates: Yes"), QStringLiteral("Unknown certificate: Ask")};
        QTest::newRow("VNC security") << vnc << RawSettings{{"certificateAuthority", "/a.pem"}} << security
                                      << QStringList{QStringLiteral("Encrypted connection with certificates: No")};
        QTest::newRow("VNC certificates") << vnc
                                          << RawSettings{{"requireEncryption", "true"},
                                                      {"serverVerification", "2"},
                                                      {"certificateAuthority", "/a.pem"},
                                                      {"clientCertificate", "/c.pem"}}
                                          << security
                                          << QStringList{QStringLiteral("Encrypted connection with certificates: Yes"),
                                                         QStringLiteral("Unknown certificate: Only accept the authority below"),
                                                         QStringLiteral("Authority: /a.pem"),
                                                         QStringLiteral("Client certificate: /c.pem"),
                                                         QStringLiteral("Client key: In the file of the certificate")};
    }


    /**
     *  \brief Checks the lines of the details for a group of settings.
     */
    void showsAllSettings()
    {
        QFETCH(const QString, protocol);
        QFETCH(const RawSettings, settings);
        QFETCH(const QString, group);
        QFETCH(const QStringList, expected);
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup saved = config.group(QStringLiteral("host"));
        for (const auto &[key, value] : settings) {
            saved.writeEntry(key, QString::fromLatin1(value));
        }
        Machine machine = example(QStringLiteral("Server"));
        machine.protocol = protocol;

        MachineDetails details({});
        details.showMachine(machine, saved);
        QCOMPARE(shownLines(details, group), expected);
        details.showMachine(machine, saved); // Replaces the lines
        QCOMPARE(shownLines(details, group), expected);
    }


    /**
     *  \brief Checks the lines about the server itself.
     */
    void showsTheGeneralSettings()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        const KConfigGroup settings = config.group(QStringLiteral("host"));
        MachineDetails details({});
        details.showMachine(example(QStringLiteral("Server")), settings);
        QCOMPARE(shownLines(details, QStringLiteral("general")),
                 QStringList({QStringLiteral("Group: None"),
                              QStringLiteral("Protocol: RDP"),
                              QStringLiteral("Host: 192.0.2.1"),
                              QStringLiteral("Port: 3389"),
                              QStringLiteral("Account: Asked when connecting")}));
    }


    /**
     *  \brief Checks the last connection in the details, then the list of the history and its
     *         clearing.
     */
    void showsTheHistory()
    {
        addMachines({QStringLiteral("A"), QStringLiteral("B")});
        ManagerWindow window(openConfig());
        window.show();
        auto *history = window.findChild<ConnectionHistory *>();
        const auto *details = window.findChild<MachineDetails *>();
        QVERIFY(history && details);
        QVERIFY(history->clearAll()); // Of an earlier run
        QVERIFY(!isEnabled(window, "clear_history"));
        const QString id = window.findChild<MachineList *>()->currentId();
        const auto lastConnection = [details] {
            return shownLines(*details, QStringLiteral("general")).constLast();
        };
        QCOMPARE(lastConnection(), QStringLiteral("Last connection: None in the history"));

        history->start(id);
        QVERIFY(lastConnection().startsWith(QStringLiteral("Last connection: In progress, since ")));
        history->end(id, QString());
        const QString ended = lastConnection();
        static const QRegularExpression date(QStringLiteral(": \\d{4}-\\d\\d-\\d\\d \\d\\d:\\d\\d, for "));
        QVERIFY2(ended.contains(date), qPrintable(ended));
        history->fail(id, QDateTime::currentDateTime(), QStringLiteral("Server <b>not</b> found"));
        QCOMPARE(lastConnection(), ended); // Not a connection
        history->addCertificateChange(id, Connection::Result::CertificateRefused, QStringLiteral("0a:1b:2c"), false);
        history->addCertificateChange(id, Connection::Result::CertificateRemembered, QStringLiteral("3d:4e:5f"), true);
        QCOMPARE(lastConnection(), ended);
        history->start(id);
        history->end(id, QStringLiteral("Closed by the server"));
        QVERIFY(isEnabled(window, "clear_history"));

        trigger(window, "show_history");
        const QPointer<HistoryDialog> dialog = window.findChild<HistoryDialog *>();
        QVERIFY(dialog);
        const auto *list = dialog->findChild<QTreeWidget *>();
        auto *clear = dialog->findChild<QPushButton *>(QStringLiteral("clearHistory"));
        QVERIFY(list && clear);
        const auto reasons = [list] {
            QStringList result;
            for (int row = 0; row < list->topLevelItemCount(); ++row) {
                result.append(list->topLevelItem(row)->text(3));
            }
            return result;
        };
        const QStringList expected{QStringLiteral("Closed by the server"),
                                   QStringLiteral("The certificate of the gateway had changed: you accepted and remembered it"),
                                   QStringLiteral("The certificate of the server had changed: you refused it"),
                                   QStringLiteral("Could not connect: Server <b>not</b> found"),
                                   QStringLiteral("You disconnected or logged out")};
        QCOMPARE(reasons(), expected);
        QVERIFY(!list->topLevelItem(0)->text(2).isEmpty());
        QVERIFY(list->topLevelItem(1)->toolTip(3).contains(QStringLiteral("3d:4e:5f")));
        QVERIFY(list->topLevelItem(1)->text(2).isEmpty()); // It has no duration
        QVERIFY(list->topLevelItem(3)->text(2).isEmpty());
        history->start(id); // The list follows
        QCOMPARE(list->topLevelItem(0)->text(1), QStringLiteral("In progress"));
        history->end(id, QString());

        clear->click();
        QPointer<KMessageDialog> question = dialog->findChild<KMessageDialog *>();
        QVERIFY(question);
        question->reject();
        QTRY_VERIFY(!question);
        QCOMPARE(history->connections(id).size(), 6);
        clear->click();
        question = dialog->findChild<KMessageDialog *>();
        QVERIFY(question);
        question->done(KMessageDialog::PrimaryAction);
        QVERIFY(reasons().isEmpty());
        QVERIFY(!clear->isEnabled());
        QCOMPARE(lastConnection(), QStringLiteral("Last connection: None in the history"));
        dialog->reject();
        QTRY_VERIFY(!dialog);
    }


    /**
     *  \brief Checks what deleting, duplicating and clearing do to the history.
     */
    void clearsTheHistoryOfAllServers()
    {
        addMachines({QStringLiteral("A"), QStringLiteral("B")});
        ManagerWindow window(openConfig());
        auto *history = window.findChild<ConnectionHistory *>();
        QVERIFY(history);
        const auto machines = window.findChild<MachineStore *>()->machines();
        for (const Machine &machine : machines) {
            history->start(machine.id);
            history->end(machine.id, QString());
        }

        // Deleting a server only erases its own history
        QCOMPARE(window.deleteServer(QStringLiteral("A")), QString());
        QVERIFY(history->connections(machines.first().id).isEmpty());
        QCOMPARE(history->connections(machines.last().id).size(), 1);

        trigger(window, "duplicate_machine");
        QVERIFY(history->connections(window.findChild<MachineList *>()->currentId()).isEmpty());

        trigger(window, "clear_history");
        auto *question = window.findChild<KMessageDialog *>();
        QVERIFY(question);
        QVERIFY(!history->isEmpty()); // Nothing before the answer
        question->done(KMessageDialog::PrimaryAction);
        QVERIFY(history->isEmpty());
        QVERIFY(!isEnabled(window, "clear_history"));
    }


    /**
     *  \brief Checks that the history tells when the user has turned it off.
     */
    void turnsTheHistoryOff()
    {
        addMachines({QStringLiteral("A")});
        ManagerWindow window(openConfig());
        const auto isTurnedOff = [&window] {
            trigger(window, "show_history");
            auto *dialog = window.findChild<HistoryDialog *>();
            const bool turnedOff = dialog->findChild<QLabel *>()->text().contains(QStringLiteral("turned off"));
            delete dialog;
            return turnedOff;
        };
        QVERIFY(!isTurnedOff());
        trigger(window, "configure_machine");
        auto *settings = window.findChild<MachineDialog *>();
        QVERIFY(settings);
        auto *record = settings->findChild<QCheckBox *>(QStringLiteral("recordHistory"));
        QVERIFY(record && record->isChecked());
        record->setChecked(false);
        settings->button(QDialogButtonBox::Ok)->click();
        QVERIFY(isTurnedOff());
        const MachineStore store(openConfig());
        QCOMPARE(store.settings(store.machines().first().id).readEntry("recordHistory", true), false);
    }


    /**
     *  \brief Checks that the values are in one column, even with a long path.
     */
    void alignsTheSettings()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup settings = config.group(QStringLiteral("host"));
        settings.writeEntry("requireEncryption", true);
        settings.writeEntry("serverVerification", 2);
        settings.writeEntry("certificateAuthority", QString(QLatin1Char('/') + QString(300, QLatin1Char('a'))));
        settings.writeEntry("use_ssh_tunnel", true);
        Machine machine = example(QStringLiteral("Server"));
        machine.protocol = QStringLiteral("vnc");

        MachineDetails details({});
        details.showMachine(machine, settings);
        details.resize(800, 600);
        details.show();
        QVERIFY(QTest::qWaitForWindowExposed(&details));
        const auto *scrollArea = details.findChild<QScrollArea *>();
        QVERIFY(scrollArea);
        QCOMPARE(scrollArea->widget()->width(), scrollArea->viewport()->width()); // Despite the long path

        QSet<int> positions;
        for (const char *name : {"display", "input", "shares", "advanced", "security"}) {
            const auto values = details.findChild<QGroupBox *>(QLatin1String(name))->findChildren<QLineEdit *>();
            QVERIFY(!values.isEmpty());
            for (const QLineEdit *value : values) {
                QVERIFY(value->isReadOnly());
                positions.insert(value->mapTo(&details, QPoint()).x());
            }
        }
        QCOMPARE(positions.size(), 1);
    }


    /**
     *  \brief Checks that the labels of the details do not wrap, even with a large font.
     */
    void keepsTheLabelsOnOneLine()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup settings = config.group(QStringLiteral("host"));
        settings.writeEntry("quality", 4); // Shows more lines
        settings.writeEntry("useGateway", true);
        settings.writeEntry("useProxy", true);
        settings.writeEntry("use_ssh_tunnel", true);
        settings.writeEntry("requireEncryption", true);
        const QFont font = QApplication::font();
        const auto restore = qScopeGuard([font] {
            QApplication::setFont(font);
        });
        QFont largeFont = font;
        largeFont.setPointSizeF(font.pointSizeF() * 1.4);
        const QList<std::pair<QString, QFont>> cases{{QStringLiteral("rdp"), font},
                                                     {QStringLiteral("vnc"), font},
                                                     {QStringLiteral("rdp"), largeFont},
                                                     {QStringLiteral("vnc"), largeFont}};
        for (const auto &[protocol, caseFont] : cases) {
            QApplication::setFont(caseFont);
            Machine machine = example(QStringLiteral("Server"));
            machine.protocol = protocol;
            MachineDetails details({});
            details.showMachine(machine, settings);
            details.resize(46 * details.fontMetrics().height(), 600); // What the main window leaves when it opens for the first time
            details.show();
            QVERIFY(QTest::qWaitForWindowExposed(&details));
            for (const char *name : {"display", "input", "shares", "advanced", "security"}) {
                const auto labels = details.findChild<QGroupBox *>(QLatin1String(name))->findChildren<QLabel *>();
                QVERIFY(!labels.isEmpty());
                for (const QLabel *label : labels) {
                    QVERIFY2(label->heightForWidth(label->width()) < 2 * label->fontMetrics().lineSpacing(), qPrintable(label->text()));
                }
            }
        }
    }


    /**
     *  \brief Checks the details after creating, changing and duplicating a server.
     */
    void updatesTheSettingsShown()
    {
        ManagerWindow window(openConfig());
        window.show();
        const auto *details = window.findChild<MachineDetails *>();
        const auto isViewOnly = [details] {
            return shownLines(*details, QStringLiteral("input")).contains(QStringLiteral("View only: Yes"));
        };
        const auto accept = [&window](bool viewOnly) {
            auto *dialog = window.findChild<MachineDialog *>();
            dialog->findChild<QCheckBox *>(QStringLiteral("viewOnly"))->setChecked(viewOnly);
            dialog->button(QDialogButtonBox::Ok)->click();
            QCoreApplication::sendPostedEvents(dialog, QEvent::DeferredDelete);
        };

        trigger(window, "new_machine");
        auto *dialog = window.findChild<MachineDialog *>();
        QVERIFY(dialog);
        field(dialog, "name")->setText(QStringLiteral("A"));
        field(dialog, "address")->setText(QStringLiteral("server"));
        accept(true);
        QVERIFY(isViewOnly());

        trigger(window, "configure_machine");
        QVERIFY(window.findChild<MachineDialog *>());
        accept(false);
        QVERIFY(!isViewOnly());

        trigger(window, "configure_machine");
        QVERIFY(window.findChild<MachineDialog *>());
        accept(true);
        trigger(window, "duplicate_machine");
        QVERIFY(isViewOnly());
    }


    /**
     *  \brief Checks the proportions and the colors of the preview, and its text without image.
     */
    void showsAPreview()
    {
        MachineDetails details({});
        const auto *preview = details.findChild<QLabel *>(QStringLiteral("preview"));
        QVERIFY(preview);
        QVERIFY(!preview->text().isEmpty());

        QPixmap screenshot(1000, 1000);
        screenshot.fill(Qt::red);
        details.setPreview(screenshot);
        const QSizeF size = preview->pixmap().deviceIndependentSize();
        QCOMPARE(size.width(), size.height()); // Not distorted
        QCOMPARE(size.height(), preview->height());

        // The pixels of a VNC session, whose unused byte is zero
        QImage image(1000, 1000, QImage::Format_ARGB32_Premultiplied);
        image.fill(0x002f5d7cU);
        details.setPreview(QPixmap::fromImage(image));
        const QImage shown = preview->pixmap().toImage();
        QCOMPARE(shown.pixelColor(shown.rect().center()), QColor(0x2f, 0x5d, 0x7c));

        details.setPreview({});
        QVERIFY(preview->pixmap().isNull());
        QVERIFY(!preview->text().isEmpty());
    }


    /**
     *  \brief Checks that the choice to hide the previews is remembered.
     */
    void hidesPreviews()
    {
        addMachines({QStringLiteral("A")});
        for (const bool shown : {true, false}) {
            ManagerWindow window(openConfig());
            window.show();
            const auto *preview = window.findChild<QLabel *>(QStringLiteral("preview"));
            QVERIFY(preview);
            QCOMPARE(preview->isVisible(), shown); // Remembered from the previous window
            trigger(window, "show_previews");
            QCOMPARE(preview->isVisible(), !shown);
        }
    }


    /**
     *  \brief Checks the order of the list and the actions that move a server.
     */
    void duplicatesAndMoves()
    {
        addMachines({QStringLiteral("A"), QStringLiteral("B")});
        ManagerWindow window(openConfig());
        const auto *model = window.findChild<MachineModel *>();
        QCOMPARE(names(model), QStringList({QStringLiteral("A"), QStringLiteral("B")}));

        // The first machine is selected, and stays selected when it moves
        QVERIFY(!isEnabled(window, "move_up"));
        trigger(window, "move_down");
        QCOMPARE(names(model), QStringList({QStringLiteral("B"), QStringLiteral("A")}));
        QVERIFY(isEnabled(window, "move_up"));
        QVERIFY(!isEnabled(window, "move_down"));

        trigger(window, "duplicate_machine");
        QCOMPARE(names(model), QStringList({QStringLiteral("B"), QStringLiteral("A"), QStringLiteral("A (copy)")}));
        QVERIFY(!isEnabled(window, "move_down")); // The copy is selected
    }


    /**
     *  \brief Checks that a server is only deleted after the confirmation.
     */
    void removesAfterConfirmation()
    {
        addMachines({QStringLiteral("A"), QStringLiteral("B")});
        ManagerWindow window(openConfig());
        const auto *model = window.findChild<MachineModel *>();

        trigger(window, "remove_machine");
        auto *dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        dialog->reject();
        QCOMPARE(names(model), QStringList({QStringLiteral("A"), QStringLiteral("B")}));
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());

        trigger(window, "remove_machine");
        dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        dialog->done(KMessageDialog::PrimaryAction);
        QCOMPARE(names(model), QStringList{QStringLiteral("B")});
    }


    /**
     *  \brief Checks that deleting offers to forget what no other server uses, and only forgets
     *         it if asked.
     */
    void offersToForgetWhenRemoving()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QLatin1String("/freerdp/server");
        QDir folder(path);
        folder.removeRecursively(); // Of an earlier run
        QVERIFY(folder.mkpath(path));
        const QString certificate = path + QLatin1String("/192.0.2.1_3389.pem");
        QFile file(certificate);
        QVERIFY(file.open(QFile::WriteOnly));
        file.close();
        const QString key = QStringLiteral("rdp://alice@192.0.2.1");
        SavedPasswords::add(key);
        const auto cleanup = qScopeGuard([&] {
            SavedPasswords::remove(key);
            QFile::remove(certificate);
        });

        addMachines({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")});
        ManagerWindow window(openConfig());
        const auto *model = window.findChild<MachineModel *>();
        // The items and the text of the box, or nothing without a box
        const auto offered = [&window] {
            QStringList result;
            const auto *dialog = window.findChild<KMessageDialog *>();
            const auto *box = dialog ? dialog->findChild<QCheckBox *>() : nullptr;
            if (box && box->isVisible()) {
                const auto *list = dialog->findChild<QListWidget *>();
                for (int row = 0; list && row < list->count(); ++row) {
                    result.append(list->item(row)->text());
                }
                result.append(box->text().remove(QLatin1Char('&')));
                if (box->isChecked()) {
                    result.append(QStringLiteral("checked"));
                }
            }
            return result;
        };
        const auto remove = [&window] {
            window.findChild<KMessageDialog *>()->done(KMessageDialog::PrimaryAction);
        };
        const auto selectFirst = [&window] {
            const QString id = window.findChild<MachineStore *>()->machines().constFirst().id;
            window.findChild<MachineList *>()->select(id);
        };

        // The two others have the same server and account
        trigger(window, "remove_machine");
        QVERIFY(window.findChild<KMessageDialog *>());
        QCOMPARE(offered(), QStringList());
        remove();
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());
        QCOMPARE(names(model), QStringList({QStringLiteral("B"), QStringLiteral("C")}));
        selectFirst();
        trigger(window, "remove_machine");
        QVERIFY(window.findChild<KMessageDialog *>());
        remove();
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());
        QCOMPARE(names(model), QStringList{QStringLiteral("C")});

        // Forgets nothing unless asked
        selectFirst();
        trigger(window, "remove_machine");
        QCOMPARE(offered(),
                 QStringList({QStringLiteral("Password of alice"),
                              QStringLiteral("Certificate"),
                              QStringLiteral("Also forget its saved passwords and its certificate")}));
        remove();
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());
        QVERIFY(names(model).isEmpty());
        QVERIFY(QFile::exists(certificate));
        QVERIFY(SavedPasswords::keys().contains(key));

        // Without the password, as this test has no keychain
        SavedPasswords::remove(key);
        addMachines({QStringLiteral("D")});
        ManagerWindow other(openConfig());
        trigger(other, "remove_machine");
        auto *dialog = other.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        auto *box = dialog->findChild<QCheckBox *>();
        QVERIFY(box);
        QCOMPARE(box->text().remove(QLatin1Char('&')), QStringLiteral("Also forget its certificate"));
        box->setChecked(true);
        dialog->reject(); // Nothing is forgotten without deleting
        QTRY_VERIFY(!other.findChild<KMessageDialog *>());
        QVERIFY(QFile::exists(certificate));

        trigger(other, "remove_machine");
        dialog = other.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        dialog->findChild<QCheckBox *>()->setChecked(true);
        dialog->done(KMessageDialog::PrimaryAction);
        QVERIFY(!QFile::exists(certificate));
    }


    /**
     *  \brief Checks that the servers of a file are the same after saving and loading.
     */
    void savesAndLoadsAFile()
    {
        const QString path = m_dir->filePath(QStringLiteral("saved.remora"));
        const MachineFile::Entry entry{.machine = example(QStringLiteral("A"), QStringLiteral("Office")),
                                       .settings = {{QStringLiteral("viewOnly"), QStringLiteral("true")}}};
        {
            MachineStore store(openConfig());
            store.add(entry.machine, entry.settings);
            store.add(example(QStringLiteral("B"), QStringLiteral("Office")));
        }
        {
            ManagerWindow window(openConfig());
            chooseFile(window, "save_machine", path);
            const MachineFile::Content saved = MachineFile::read(path);
            QCOMPARE(saved.entries.size(), 1);
            QCOMPARE(saved.entries.first().machine, entry.machine);
            QCOMPARE(saved.entries.first().settings, entry.settings);

            chooseFile(window, "save_all_machines", path);
            QCOMPARE(MachineFile::read(path).entries.size(), 2);
        }

        ManagerWindow window(KSharedConfig::openConfig(m_dir->filePath(QStringLiteral("other")), KConfig::SimpleConfig));
        QVERIFY(!isEnabled(window, "save_all_machines"));
        chooseFile(window, "load_machines", path);
        QVERIFY(!window.findChild<KMessageDialog *>());
        QCOMPARE(loadedNames(window), QStringList({QStringLiteral("A"), QStringLiteral("B")}));
        const auto *store = window.findChild<MachineStore *>();
        const QString id = window.findChild<MachineList *>()->currentId();
        QCOMPARE(store->machine(id)->name, QStringLiteral("A"));
        QCOMPARE(store->machine(id)->group, QStringLiteral("Office"));
        QCOMPARE(store->settings(id).readEntry("viewOnly", false), true);

        window.loadFile(path); // Nothing new: no question
        QVERIFY(!window.findChild<KMessageDialog *>());
        QCOMPARE(loadedNames(window), QStringList({QStringLiteral("A"), QStringLiteral("B")}));
    }


    /**
     *  \brief Lists the answers, with the expected servers.
     */
    void asksBeforeReplacing_data()
    {
        QTest::addColumn<int>("answer");
        QTest::addColumn<QStringList>("expected");
        QTest::addColumn<int>("port"); // Of A
        const QString a = QStringLiteral("A");
        const QString c = QStringLiteral("C");
        QTest::newRow("replace") << int(KMessageDialog::PrimaryAction) << QStringList({a, c}) << 3390;
        QTest::newRow("keep both") << int(KMessageDialog::SecondaryAction) << QStringList({a, QStringLiteral("a (copy)"), c}) << 0;
        QTest::newRow("cancel") << int(QDialog::Rejected) << QStringList{a} << 0;
    }


    /**
     *  \brief Checks what each answer does to a server that is already in the list.
     */
    void asksBeforeReplacing()
    {
        QFETCH(const int, answer);
        QFETCH(const QStringList, expected);
        QFETCH(const int, port);
        MachineFile::Entry changed{.machine = example(QStringLiteral("a")), .settings = {}};
        changed.machine.port = 3390;
        const QString path = m_dir->filePath(QStringLiteral("changed.remora"));
        QVERIFY(MachineFile::write(path, {changed, {.machine = example(QStringLiteral("C")), .settings = {}}}));

        addMachines({QStringLiteral("A")});
        ManagerWindow window(openConfig());
        const auto *store = window.findChild<MachineStore *>();
        const QString id = store->machines().first().id;
        window.loadFile(path);
        auto *dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        QCOMPARE(store->machines().size(), 1); // Nothing before the answer
        dialog->done(answer);

        QStringList result = loadedNames(window);
        result.sort(Qt::CaseInsensitive);
        QCOMPARE(result.join(QLatin1Char('|')).toUpper(), expected.join(QLatin1Char('|')).toUpper());
        QCOMPARE(store->machine(id)->port, port);
    }


    /**
     *  \brief Checks the question before loading a server that shares a folder.
     */
    void asksBeforeSharingAFolder()
    {
        const QString path = m_dir->filePath(QStringLiteral("shared.remora"));
        QVERIFY(MachineFile::write(path,
                                   {{.machine = example(QStringLiteral("A")), .settings = {{QStringLiteral("shareMedia"), QStringLiteral("/home")}}}}));
        ManagerWindow window(openConfig());
        window.loadFile(path);
        auto *dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        dialog->reject();
        QVERIFY(loadedNames(window).isEmpty());
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());

        window.loadFile(path);
        dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        dialog->done(KMessageDialog::PrimaryAction);
        QCOMPARE(loadedNames(window), QStringList{QStringLiteral("A")});
    }


    /**
     *  \brief Checks the questions before loading servers that are not secure or that share
     *         devices.
     */
    void asksBeforeLoadingWithoutEncryption()
    {
        Machine vnc = example(QStringLiteral("B"));
        vnc.protocol = QStringLiteral("vnc");
        const MachineFile::Settings settings{{QStringLiteral("requireEncryption"), QStringLiteral("false")}};
        MachineFile::Settings withDevices = settings;
        withDevices.insert(QStringLiteral("microphone"), QStringLiteral("true"));
        withDevices.insert(QStringLiteral("sharePrinters"), QStringLiteral("true"));
        const QString path = m_dir->filePath(QStringLiteral("readable.remora"));
        QVERIFY(MachineFile::write(path, {{.machine = example(QStringLiteral("A")), .settings = withDevices}, {.machine = vnc, .settings = settings}}));
        ManagerWindow window(openConfig());
        window.loadFile(path);
        QPointer<KMessageDialog> dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        const auto *list = dialog->findChild<QListWidget *>();
        QVERIFY(list);
        QCOMPARE(list->count(), 1); // This is the default of VNC
        QCOMPARE(list->item(0)->text(), QStringLiteral("A"));
        dialog->done(KMessageDialog::PrimaryAction);
        QVERIFY(loadedNames(window).isEmpty()); // One more question
        QTRY_VERIFY(!dialog);

        dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        list = dialog->findChild<QListWidget *>();
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->item(0)->text(), QStringLiteral("A: microphone"));
        QCOMPARE(list->item(1)->text(), QStringLiteral("A: printers"));
        dialog->done(KMessageDialog::PrimaryAction);
        QCOMPARE(loadedNames(window).size(), 2);
    }


    /**
     *  \brief Checks the connection by name, also right after loading a file, and the error for
     *         an unknown name.
     */
    void connectsByName()
    {
        addMachines({QStringLiteral("A"), QStringLiteral("B")});
        ManagerWindow window(openConfig());
        const auto *list = window.findChild<MachineList *>();
        const auto *store = window.findChild<MachineStore *>();
        window.connectToServer(QStringLiteral("unknown"));
        auto *dialog = window.findChild<KMessageDialog *>();
        QVERIFY(dialog);
        QVERIFY(window.isVisible()); // Shows itself to explain the error
        QVERIFY(clickOnlyButton(dialog));
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());

        window.connectToServer(QStringLiteral("b"));
        QVERIFY(!window.findChild<KMessageDialog *>());
        QCOMPARE(store->machine(list->currentId())->name, QStringLiteral("B"));
        trigger(window, "disconnect_machine");

        // Also right after loading a file, for a machine that is not the first one
        const QString path = m_dir->filePath(QStringLiteral("two.remora"));
        QVERIFY(MachineFile::write(path, {{.machine = example(QStringLiteral("C")), .settings = {}}, {.machine = example(QStringLiteral("D")), .settings = {}}}));
        window.loadFile(path, QStringLiteral("D"));
        QVERIFY(!window.findChild<KMessageDialog *>());
        QCOMPARE(store->machine(list->currentId())->name, QStringLiteral("D"));
        trigger(window, "disconnect_machine");
    }


    /**
     *  \brief Checks that only a name that exists once is deleted, without any window.
     */
    void deletesByName()
    {
        addMachines({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("c")});
        ManagerWindow window(openConfig());
        const auto *model = window.findChild<MachineModel *>();

        QCOMPARE(window.deleteServer(QStringLiteral("b")), QString());
        const QStringList left{QStringLiteral("A"), QStringLiteral("C"), QStringLiteral("c")};
        QCOMPARE(names(model), left);

        // Unknown, then ambiguous
        for (const QString &name : {QStringLiteral("B"), QStringLiteral("C")}) {
            QVERIFY(!window.deleteServer(name).isEmpty());
            QCOMPARE(names(model), left);
        }
        // The command line shows the errors
        QVERIFY(!window.findChild<KMessageDialog *>());
        QVERIFY(!window.isVisible());
    }


    /**
     *  \brief Checks the errors about the addresses that are not valid.
     */
    void refusesInvalidAddresses()
    {
        ManagerWindow window(openConfig());
        window.connectToServer(QStringLiteral("rdp://"));
        QVERIFY(window.findChild<KMessageDialog *>());
        QVERIFY(window.isVisible());

        const QStringList protocols{QStringLiteral("rdp"), QStringLiteral("vnc")};
        QVERIFY(QuickConnectDialog::problem(QStringLiteral("vnc://alice@server:5901"), protocols).isEmpty());
        QVERIFY(!QuickConnectDialog::problem(QStringLiteral("rdp://"), protocols).isEmpty());
        QVERIFY(QuickConnectDialog::problem(QStringLiteral("ssh://server"), protocols).contains(QStringLiteral("ssh")));
    }


    /**
     *  \brief Checks that closing the window ends the program when there is no session.
     */
    void finishesWhenClosed()
    {
        ManagerWindow window(openConfig());
        const QSignalSpy finished(&window, &ManagerWindow::finished);
        window.present();
        QVERIFY(window.isVisible());
        window.close();
        QTRY_COMPARE(finished.size(), 1);
    }


    /**
     *  \brief Checks the servers found from the names of the certificate files.
     */
    void findsTheServersOfCertificates()
    {
        using RememberedCertificates::server;
        QCOMPARE(server(QStringLiteral("/path/freerdp/server/my_server.test_3389.pem")).toString(), QStringLiteral("rdp://my_server.test:3389"));
        QCOMPARE(server(QStringLiteral("/path/vnc/server/%3a%3a1_15900.pem")).toString(), QStringLiteral("vnc://[::1]:15900"));
        QVERIFY(!server(QStringLiteral("/path/vnc/server/other.pem")).isValid());
        QVERIFY(!server(QStringLiteral("/path/vnc/server/other_file.pem")).isValid());
    }


    /**
     *  \brief Checks the texts and the order of the passwords and certificates to forget.
     */
    void groupsWhatToForgetByServer()
    {
        const QStringList passwords{
            QStringLiteral("rdp://alice@srv1"),
            QStringLiteral("rdp://admin@srv1:3389?domain=OFFICE"),
            QStringLiteral("GATEWAYrdp://alice@srv1?domain=OFFICE/gateway.example:4443"),
            QStringLiteral("PROXYrdp://srv1/carol%40office%2Fit@proxy.example:8080"),
            QStringLiteral("SSHTUNNELvnc://srv2:1"),
            QStringLiteral("CLIENTKEYvnc://srv2:5901"),
            QStringLiteral("vnc://[::1]"),
            QStringLiteral("strange"),
        };
        const QStringList certificates{
            QStringLiteral("/path/freerdp/server/srv1_3389.pem"),
            QStringLiteral("/path/vnc/server/srv1_5900.pem"),
            QStringLiteral("/path/vnc/server/srv2_5901.pem"),
            QStringLiteral("/path/vnc/server/other.pem"),
        };
        const auto machine = [](const char *name, const char *protocol, const char *account) {
            Machine result;
            result.name = QLatin1String(name);
            result.protocol = QLatin1String(protocol);
            result.address = QStringLiteral("SRV1");
            result.account = QLatin1String(account);
            return result;
        };
        const ForgetDialog dialog(passwords, certificates, {machine("User", "rdp", "alice"), machine("Admin", "rdp", "admin")});

        QStringList shown;
        const auto *tree = dialog.findChild<QTreeWidget *>();
        for (int row = 0; row < tree->topLevelItemCount(); ++row) {
            const QTreeWidgetItem *server = tree->topLevelItem(row);
            shown.append(server->text(0));
            for (int child = 0; child < server->childCount(); ++child) {
                shown.append(QStringLiteral("- ") + server->child(child)->text(0));
            }
        }
        QCOMPARE(shown,
                 QStringList({
                     QStringLiteral("[::1]:5900 (VNC)"),
                     QStringLiteral("- Password"),
                     QStringLiteral("other.pem"),
                     QStringLiteral("- Certificate"),
                     QStringLiteral("srv1:3389 (RDP): User, Admin"),
                     QStringLiteral("- Password of alice"),
                     QStringLiteral("- Password of OFFICE\\admin"),
                     QStringLiteral("- Password of the gateway gateway.example:4443, for OFFICE\\alice"),
                     QStringLiteral("- Password of the proxy server proxy.example:8080, for carol@office/it"),
                     QStringLiteral("- Certificate"),
                     QStringLiteral("srv1:5900 (VNC)"),
                     QStringLiteral("- Certificate"),
                     QStringLiteral("srv2:5901 (VNC)"),
                     QStringLiteral("- Password of the SSH tunnel"),
                     QStringLiteral("- Passphrase of the client key"),
                     QStringLiteral("- Certificate"),
                     QStringLiteral("strange"),
                     QStringLiteral("- Password"),
                 }));
    }


    /**
     *  \brief Checks the boxes of the entries, of the servers and of the whole list.
     */
    void choosesWhatToForget()
    {
        const QStringList passwords{QStringLiteral("rdp://alice@a"), QStringLiteral("rdp://admin@a"), QStringLiteral("rdp://alice@b")};
        const QStringList certificates{QStringLiteral("/path/freerdp/server/a_3389.pem"), QStringLiteral("/path/freerdp/server/b_3389.pem")};
        ForgetDialog dialog(passwords, certificates, {});
        auto *all = dialog.findChild<QCheckBox *>();
        QTreeWidgetItem *first = dialog.findChild<QTreeWidget *>()->topLevelItem(0);
        const QPushButton *forget = nullptr;
        const auto buttons = dialog.findChildren<QPushButton *>();
        for (const QPushButton *button : buttons) {
            if (button->text().remove(QLatin1Char('&')) == QLatin1String("Forget")) {
                forget = button;
            }
        }
        QVERIFY(forget);

        // Nothing is chosen in advance
        QVERIFY(dialog.passwords().isEmpty());
        QVERIFY(dialog.certificates().isEmpty());
        QVERIFY(!forget->isEnabled());

        // The password of one account, not that of the other
        first->child(1)->setCheckState(0, Qt::Checked);
        QCOMPARE(dialog.passwords(), QStringList{passwords.at(1)});
        QVERIFY(dialog.certificates().isEmpty());
        QCOMPARE(first->checkState(0), Qt::PartiallyChecked);
        QCOMPARE(all->checkState(), Qt::PartiallyChecked);
        QVERIFY(forget->isEnabled());

        // Everything about one server
        first->setCheckState(0, Qt::Checked);
        QCOMPARE(dialog.passwords(), passwords.mid(0, 2));
        QCOMPARE(dialog.certificates(), certificates.mid(0, 1));

        all->click();
        QCOMPARE(dialog.passwords(), passwords);
        QCOMPARE(dialog.certificates(), certificates);
        QCOMPARE(all->checkState(), Qt::Checked);
        all->click();
        QVERIFY(dialog.passwords().isEmpty());
        QVERIFY(dialog.certificates().isEmpty());
        QCOMPARE(all->checkState(), Qt::Unchecked);
        QVERIFY(!forget->isEnabled());
    }


    /**
     *  \brief Checks that the lists never cover the buttons of their dialog.
     */
    void keepsTheButtonsBelowTheLists()
    {
        ForgetDialog forget({QStringLiteral("rdp://alice@srv1")}, {}, {});
        RestoreDialog restore({Questions::Question::Quit}, {}, {});
        for (QDialog *dialog : {static_cast<QDialog *>(&forget), static_cast<QDialog *>(&restore)}) {
            const auto *list = dialog->findChild<QAbstractItemView *>();
            const auto *buttons = dialog->findChild<QDialogButtonBox *>();
            QVERIFY(list && buttons);
            dialog->show();
            QVERIFY(list->geometry().bottom() < buttons->geometry().top());
            dialog->resize(1, 1); // As small as it can be
            QCoreApplication::processEvents();
            QVERIFY(list->geometry().bottom() < buttons->geometry().top());
        }
    }


    /**
     *  \brief Checks that only the chosen certificates are deleted, and that an error is shown.
     */
    void forgetsCertificates()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QLatin1String("/freerdp/server");
        QDir folder(path);
        folder.removeRecursively(); // Of an earlier run
        const QString vncPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QLatin1String("/vnc/server");
        QDir(vncPath).removeRecursively();
        const QStringList oldKeys = SavedPasswords::keys();
        for (const QString &key : oldKeys) {
            SavedPasswords::remove(key);
        }
        ManagerWindow window(openConfig());

        trigger(window, "forget"); // Nothing to forget
        auto *nothing = window.findChild<KMessageDialog *>();
        QVERIFY(nothing);
        QVERIFY(clickOnlyButton(nothing));
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());

        QVERIFY(folder.mkpath(path));
        QVERIFY(folder.mkpath(vncPath));
        const QStringList names{path + QLatin1String("/a_3389.pem"), path + QLatin1String("/b_3390.pem"), vncPath + QLatin1String("/c_5900.pem")};
        for (const QString &name : names) {
            QFile file(name);
            QVERIFY(file.open(QFile::WriteOnly));
        }

        // Checks the servers of these rows, then closes the dialog
        const auto answer = [&window](const QList<int> &rows, int result) {
            trigger(window, "forget");
            auto *dialog = window.findChild<ForgetDialog *>();
            if (!dialog) {
                return false;
            }
            for (const int row : rows) {
                dialog->findChild<QTreeWidget *>()->topLevelItem(row)->setCheckState(0, Qt::Checked);
            }
            dialog->done(result);
            QCoreApplication::sendPostedEvents(dialog, QEvent::DeferredDelete);
            return true;
        };

        QVERIFY(answer({0, 1, 2}, QDialog::Rejected));
        QCOMPARE(RememberedCertificates::files().size(), 3);

        // The files of a read-only folder cannot be deleted
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        const bool answered = answer({0}, QDialog::Accepted);
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QVERIFY(answered);
        QCOMPARE(RememberedCertificates::files().size(), 3);
        QTRY_VERIFY(window.findChild<KMessageDialog *>()); // The error
        QVERIFY(clickOnlyButton(window.findChild<KMessageDialog *>()));
        QTRY_VERIFY(!window.findChild<KMessageDialog *>());

        // Only the chosen ones, for RDP and VNC
        QVERIFY(answer({0, 2}, QDialog::Accepted));
        QCOMPARE(RememberedCertificates::files(), QStringList{path + QLatin1String("/b_3390.pem")});
        QVERIFY(answer({0}, QDialog::Accepted));
        QVERIFY(RememberedCertificates::files().isEmpty());
        QTest::qWait(50);
        QVERIFY(!window.findChild<KMessageDialog *>());
    }


    /**
     *  \brief Checks that an invalid file shows an error and adds nothing.
     */
    void refusesAnInvalidFile()
    {
        ManagerWindow window(openConfig());
        window.loadFile(writeFile("bad.remora", "[Remora]\nFormat=1\n[Servers][1]\nName=A\nProtocol=rdp\nHost=server\n[Servers][2]\nName=B\n"));
        QVERIFY(window.findChild<KMessageDialog *>());
        QVERIFY(loadedNames(window).isEmpty());
    }


    /**
     *  \brief Checks the search by name and by group, which stops hiding a server that is
     *         selected.
     */
    void searches()
    {
        MachineStore store(openConfig());
        store.add(example(QStringLiteral("Accounting"), QStringLiteral("Office")));
        store.add(example(QStringLiteral("Desktop"), QStringLiteral("Office")));
        const QString id = store.add(example(QStringLiteral("Raspberry"), QStringLiteral("Home")));
        MachineModel model(&store);
        MachineList list(&model);
        const QAbstractItemModel *shown = list.findChild<QTreeView *>()->model();
        auto *search = list.findChild<QLineEdit *>();
        QCOMPARE(names(shown), QStringList({QStringLiteral("Accounting"), QStringLiteral("Desktop"), QStringLiteral("Raspberry")}));

        search->setText(QStringLiteral("rasp"));
        QCOMPARE(names(shown), QStringList{QStringLiteral("Raspberry")});
        search->setText(QStringLiteral("office"));
        QCOMPARE(names(shown), QStringList({QStringLiteral("Accounting"), QStringLiteral("Desktop")}));

        list.select(id); // Hidden by the search
        QCOMPARE(list.currentId(), id);
        QVERIFY(search->text().isEmpty());
    }


    /**
     *  \brief Checks the icon, the status and the texts of the servers in the list.
     */
    void showsProtocolAndStatus()
    {
        MachineStore store(openConfig());
        Machine machine = example(QStringLiteral("A <b>"));
        const QString id = store.add(machine);
        machine.name = QStringLiteral("B");
        machine.protocol = QStringLiteral("vnc");
        machine.port = 5901;
        const QString otherId = store.add(machine);
        MachineModel model(&store);

        const auto image = [&model](const QString &id) {
            return model.indexOf(id).data(Qt::DecorationRole).value<QIcon>().pixmap(16).toImage();
        };
        QVERIFY(!image(id).isNull());
        QVERIFY(image(id) != image(otherId));

        const auto status = [&model](const QString &id) {
            return model.indexOf(id).data(MachineModel::StatusRole).toInt();
        };
        QCOMPARE(status(id), int(RemoteConnection::Disconnected));
        model.setStatus(id, RemoteConnection::Connected);
        QCOMPARE(status(id), int(RemoteConnection::Connected));
        QCOMPARE(status(otherId), int(RemoteConnection::Disconnected));
        store.move(otherId, QString(), 0); // Builds the list again
        QCOMPARE(status(id), int(RemoteConnection::Connected));

        // All in words for who cannot see or tell the icons
        const QString name = QStringLiteral("A <b>");
        QCOMPARE(model.indexOf(id).data().toString(), name);
        const QString spoken = model.indexOf(id).data(Qt::AccessibleTextRole).toString();
        QVERIFY2(spoken.contains(name) && spoken.contains(QStringLiteral("RDP")) && spoken.contains(QStringLiteral("Connected")), qPrintable(spoken));
        const QString toolTip = model.indexOf(id).data(Qt::ToolTipRole).toString();
        QVERIFY2(toolTip.contains(name.toHtmlEscaped()) && toolTip.contains(QStringLiteral("Connected")), qPrintable(toolTip));
        QVERIFY(model.indexOf(otherId).data(Qt::ToolTipRole).toString().contains(QStringLiteral("vnc://192.0.2.1:5901")));
    }


    /**
     *  \brief Checks the height of a server in the list.
     */
    void showsAMachineOnOneLine()
    {
        MachineStore store(openConfig());
        store.add(example(QStringLiteral("A")));
        MachineModel model(&store);
        MachineList list(&model);
        list.show();
        QVERIFY(QTest::qWaitForWindowExposed(&list));
        const auto *view = list.findChild<QTreeView *>();
        const int height = view->visualRect(view->model()->index(0, 0)).height();
        QVERIFY(height > 0);
        QVERIFY2(height < 2 * view->fontMetrics().height(), qPrintable(QString::number(height)));
    }


    /**
     *  \brief Checks that a change of the list keeps the collapsed groups and the selection.
     */
    void keepsCollapsedGroups()
    {
        MachineStore store(openConfig());
        const QString id = store.add(example(QStringLiteral("A"), QStringLiteral("Office")));
        store.add(example(QStringLiteral("B"), QStringLiteral("Home")));
        MachineModel model(&store);
        MachineList list(&model);
        auto *view = list.findChild<QTreeView *>();
        view->collapse(view->model()->index(1, 0));
        list.select(id);

        store.add(example(QStringLiteral("C"), QStringLiteral("Office")));
        QVERIFY(view->isExpanded(view->model()->index(0, 0)));
        QVERIFY(!view->isExpanded(view->model()->index(1, 0)));
        QCOMPARE(list.currentId(), id);
    }


    /**
     *  \brief Lists where to drop a server, with the expected order.
     */
    void drops_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("onto"); // Group, empty for the top level
        QTest::addColumn<int>("row");
        QTest::addColumn<QStringList>("expected");

        // From: X, then Office: A B C. The row is a gap between machines, as the view gives it.
        const QString office = QStringLiteral("Office");
        const auto list = [](const char *names) {
            return QString::fromLatin1(names).split(QLatin1Char(' '));
        };
        QTest::newRow("down") << QStringLiteral("A") << office << 2 << list("X B A C");
        QTest::newRow("up") << QStringLiteral("C") << office << 0 << list("X C A B");
        QTest::newRow("same place") << QStringLiteral("B") << office << 1 << list("X A B C");
        QTest::newRow("on the group") << QStringLiteral("X") << office << -1 << list("A B C X");
        QTest::newRow("into the group") << QStringLiteral("X") << office << 1 << list("A X B C");
        QTest::newRow("out of the group") << QStringLiteral("B") << QString() << 0 << list("B X A C");
        QTest::newRow("empty space") << QStringLiteral("B") << QString() << -1 << list("X B A C");
        QTest::newRow("after the groups") << QStringLiteral("B") << QString() << 2 << list("X B A C");
    }


    /**
     *  \brief Checks the order of the list after dragging a server.
     */
    void drops()
    {
        QFETCH(const QString, name);
        QFETCH(const QString, onto);
        QFETCH(const int, row);
        QFETCH(const QStringList, expected);

        MachineStore store(openConfig());
        QHash<QString, QString> ids;
        ids[QStringLiteral("X")] = store.add(example(QStringLiteral("X")));
        for (const QString &added : {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")}) {
            ids[added] = store.add(example(added, QStringLiteral("Office")));
        }
        MachineModel model(&store);
        const std::unique_ptr<QMimeData> data(model.mimeData({model.indexOf(ids.value(name))}));
        const QModelIndex parent = onto.isEmpty() ? QModelIndex() : model.index(1, 0);
        QVERIFY(model.canDropMimeData(data.get(), Qt::MoveAction, row, 0, parent));
        model.dropMimeData(data.get(), Qt::MoveAction, row, 0, parent);
        QCoreApplication::processEvents();
        QCOMPARE(names(&model), expected);
    }


    /**
     *  \brief Checks that a wrong field shows a message and blocks the dialog, but only once
     *         the user has typed.
     */
    void explainsInvalidFields()
    {
        MachineDialog dialog(Machine{}, QStringList{});
        const auto *problems = dialog.findChild<KMessageWidget *>(QStringLiteral("problems"));
        const QPushButton *ok = dialog.button(QDialogButtonBox::Ok);
        QVERIFY(problems->text().isEmpty()); // Nothing typed yet
        QVERIFY(!ok->isEnabled());

        QTest::keyClicks(field(&dialog, "name"), QStringLiteral("Server"));
        QTest::keyClicks(field(&dialog, "address"), QStringLiteral("server:3389"));
        QVERIFY(!problems->text().isEmpty());
        QVERIFY(!ok->isEnabled());

        field(&dialog, "address")->setText(QStringLiteral("server"));
        QVERIFY(problems->text().isEmpty());
        QVERIFY(ok->isEnabled());
    }


    /**
     *  \brief Checks the message about the name of another server.
     */
    void refusesANameAlreadyTaken()
    {
        MachineDialog dialog(example(QStringLiteral("Server")), QStringList{}, {QStringLiteral("Desktop")});
        const auto *problems = dialog.findChild<KMessageWidget *>(QStringLiteral("problems"));
        const QPushButton *ok = dialog.button(QDialogButtonBox::Ok);
        QVERIFY(ok->isEnabled());

        field(&dialog, "name")->setText(QStringLiteral(" desktop "));
        QVERIFY(!ok->isEnabled());
        QVERIFY(!problems->text().isEmpty());
        QVERIFY(!problems->text().startsWith(QStringLiteral("•"))); // Only one message

        field(&dialog, "name")->setText(QStringLiteral("Desktop 2"));
        QVERIFY(ok->isEnabled());
        QVERIFY(problems->text().isEmpty());
    }


    /**
     *  \brief Checks that a server can keep its own name, but not take another one.
     */
    void configuresWithoutChangingTheName()
    {
        addMachines({QStringLiteral("A"), QStringLiteral("B")});
        ManagerWindow window(openConfig());
        trigger(window, "configure_machine");
        const auto *dialog = window.findChild<MachineDialog *>();
        QVERIFY(dialog);
        const QPushButton *ok = dialog->button(QDialogButtonBox::Ok);
        QVERIFY(ok->isEnabled()); // Its own name is not taken
        field(dialog, "name")->setText(QStringLiteral("B"));
        QVERIFY(!ok->isEnabled());
    }


    /**
     *  \brief Checks the names of two copies of the same server.
     */
    void namesEachCopyDifferently()
    {
        addMachines({QStringLiteral("A")});
        ManagerWindow window(openConfig());
        auto *list = window.findChild<MachineList *>();
        const QString id = list->currentId();
        trigger(window, "duplicate_machine");
        list->select(id);
        trigger(window, "duplicate_machine");

        QStringList result = names(window.findChild<MachineModel *>());
        result.sort();
        QCOMPARE(result, QStringList({QStringLiteral("A"), QStringLiteral("A (copy 2)"), QStringLiteral("A (copy)")}));
    }


    /**
     *  \brief Checks the buttons that save the settings and keep the dialog open.
     */
    void appliesWithoutClosing()
    {
        addMachines({QStringLiteral("A")});
        ManagerWindow window(openConfig());
        trigger(window, "configure_machine");
        const QPointer<MachineDialog> dialog = window.findChild<MachineDialog *>();
        QVERIFY(dialog);
        QPushButton *apply = dialog->button(QDialogButtonBox::Apply);
        const auto *connection = dialog->findChild<QPushButton *>(QStringLiteral("applyAndConnect"));
        auto *viewOnly = dialog->findChild<QCheckBox *>(QStringLiteral("viewOnly"));
        QVERIFY(apply && connection && viewOnly);
        QVERIFY(!apply->isEnabled());
        QVERIFY(connection->isEnabled());
        QCOMPARE(connection->text(), QStringLiteral("Connect"));

        viewOnly->click();
        QTRY_VERIFY(apply->isEnabled());
        QCOMPARE(connection->text(), QStringLiteral("Apply and Connect"));
        viewOnly->click(); // As before
        QTRY_VERIFY(!apply->isEnabled());

        viewOnly->click();
        field(dialog, "name")->setText(QStringLiteral("B"));
        QTRY_VERIFY(apply->isEnabled());
        apply->click();
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(!apply->isEnabled());
        QVERIFY(dialog->windowTitle().endsWith(QLatin1String(" B")));
        {
            const MachineStore store(openConfig());
            QCOMPARE(store.machines().first().name, QStringLiteral("B"));
            QVERIFY(store.settings(store.machines().first().id).readEntry("viewOnly", false));
        }

        field(dialog, "name")->clear();
        QTRY_VERIFY(!connection->isEnabled());
        QVERIFY(!apply->isEnabled());
        dialog->reject();
        QTRY_VERIFY(!dialog);
        QCOMPARE(MachineStore(openConfig()).machines().first().name, QStringLiteral("B"));

        // A new server is not in the list yet
        trigger(window, "new_machine");
        auto *creation = window.findChild<MachineDialog *>();
        QVERIFY(creation);
        QVERIFY(!creation->button(QDialogButtonBox::Apply));
        QVERIFY(!creation->findChild<QPushButton *>(QStringLiteral("applyAndConnect")));
    }


    /**
     *  \brief Checks that applying the dialog keeps the settings that the session changed in
     *         the meantime.
     */
    void keepsWhatTheSessionChanges()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        group.writeEntry("viewOnly", true);
        Machine machine = example(QStringLiteral("Server"));
        machine.id = QStringLiteral("id");
        machine.protocol = QStringLiteral("vnc");
        MachineDialog dialog(machine, QStringList{});
        dialog.loadSettings(group);

        // Changed by the session while the dialog is open
        group.writeEntry("zoomFactor", 150);
        group.writeEntry("filesAccount", "bob");
        auto *quality = dialog.findChild<QComboBox *>(QStringLiteral("quality"));
        quality->setCurrentIndex(quality->findData(3));
        for (int i = 0; i < 2; ++i) { // Each time
            dialog.applySettings(group);
            QCOMPARE(group.readEntry("zoomFactor", 0), 150);
            QCOMPARE(group.readEntry("filesAccount"), QStringLiteral("bob"));
            QCOMPARE(group.readEntry("quality", 0), 3);
            QVERIFY(group.readEntry("viewOnly", false));
        }

        // Another choice of zoom replaces it, but nothing else
        chooseZoom(dialog, FitWindow);
        dialog.applySettings(group);
        QVERIFY(!group.hasKey("zoomFactor"));
        QVERIFY(group.readEntry("windowedScale", false));
        QCOMPARE(group.readEntry("filesAccount"), QStringLiteral("bob"));
        dialog.findChild<QLineEdit *>(QStringLiteral("filesAccount"))->setText(QStringLiteral("carol"));
        dialog.applySettings(group);
        QCOMPARE(group.readEntry("filesAccount"), QStringLiteral("carol"));
    }


    /**
     *  \brief Checks the default port, a typed one and an invalid one.
     */
    void editsThePort()
    {
        Machine machine = example(QStringLiteral("Server"));
        machine.port = 13389;
        MachineDialog dialog(machine, QStringList{});
        QLineEdit *port = field(&dialog, "port");
        const QPushButton *ok = dialog.button(QDialogButtonBox::Ok);
        QCOMPARE(port->text(), QStringLiteral("13389"));

        // The default port is only a hint, never a text to delete
        port->clear();
        QVERIFY(port->placeholderText().contains(QStringLiteral("3389")));
        QCOMPARE(dialog.machine().port, 0);
        QVERIFY(ok->isEnabled());

        QTest::keyClicks(port, QStringLiteral("a3390"));
        QCOMPARE(dialog.machine().port, 3390);
        QVERIFY(ok->isEnabled());

        port->clear();
        QTest::keyClicks(port, QStringLiteral("70000"));
        QVERIFY(!ok->isEnabled());
        QVERIFY(!dialog.findChild<KMessageWidget *>(QStringLiteral("problems"))->text().isEmpty());
    }


    /**
     *  \brief Lists addresses to paste, with the expected fields.
     */
    void fillsFromAUri_data()
    {
        QTest::addColumn<QString>("uri");
        QTest::addColumn<QString>("expected"); // Protocol, address, port, account
        QTest::addColumn<bool>("accepted");
        const QString before = QStringLiteral("rdp 192.0.2.1 3390 bob");
        QTest::newRow("full") << QStringLiteral("vnc://alice@server:5901") << QStringLiteral("vnc server 5901 alice") << true;
        QTest::newRow("short") << QStringLiteral("vnc://server") << QStringLiteral("vnc server 0 ") << true;
        QTest::newRow("spaces") << QStringLiteral(" RDP://server ") << QStringLiteral("rdp server 0 ") << true;
        QTest::newRow("IPv6") << QStringLiteral("rdp://[::1]:3391") << QStringLiteral("rdp ::1 3391 ") << true;
        QTest::newRow("password") << QStringLiteral("rdp://alice:secret@server") << QStringLiteral("rdp server 0 alice") << true;
        QTest::newRow("unknown protocol") << QStringLiteral("ssh://server") << before << false;
        QTest::newRow("no protocol") << QStringLiteral("server") << before << false;
    }


    /**
     *  \brief Checks the fields filled from an address.
     */
    void fillsFromAUri()
    {
        QFETCH(const QString, uri);
        QFETCH(const QString, expected);
        QFETCH(const bool, accepted);
        Machine machine = example(QStringLiteral("Server"));
        machine.port = 3390;
        machine.account = QStringLiteral("bob");
        MachineDialog dialog(machine, QStringList{});
        field(&dialog, "uri")->setText(uri);

        const Machine filled = dialog.machine();
        QCOMPARE(QStringList({filled.protocol, filled.address, QString::number(filled.port), filled.account}).join(QLatin1Char(' ')), expected);
        QCOMPARE(filled.name, machine.name);
        QCOMPARE(dialog.findChild<KMessageWidget *>(QStringLiteral("problems"))->text().isEmpty(), accepted);
        QVERIFY(dialog.button(QDialogButtonBox::Ok)->isEnabled());
    }


    /**
     *  \brief Checks that the fields are wide enough for their hints.
     */
    void showsWholePlaceholders()
    {
        MachineDialog dialog(Machine{}, QStringList{});
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        dialog.resize(dialog.minimumSizeHint());
        QCoreApplication::processEvents();
        const auto fields = dialog.findChildren<QLineEdit *>();
        for (const QLineEdit *edit : fields) {
            if (!edit->isVisible()) {
                continue; // On another page
            }
            QVERIFY2(edit->width() > edit->fontMetrics().horizontalAdvance(edit->placeholderText()), qPrintable(edit->placeholderText()));
        }
    }


    /**
     *  \brief Checks that the dialog keeps its size when all the messages appear.
     */
    void hasRoomForAllMessages()
    {
        MachineDialog dialog(Machine{}, QStringList{});
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        dialog.resize(dialog.minimumSizeHint());

        const QSize size = dialog.size();
        QVERIFY(!dialog.findChild<KMessageWidget *>(QStringLiteral("problems"))->isVisible());

        QTest::keyClicks(field(&dialog, "uri"), QStringLiteral("ssh://server"));
        QTest::keyClicks(field(&dialog, "name"), QStringLiteral(" "));
        QTest::keyClicks(field(&dialog, "address"), QStringLiteral("server:3389"));
        QTest::keyClicks(field(&dialog, "port"), QStringLiteral("70000"));
        QCoreApplication::processEvents();

        const auto *problems = dialog.findChild<KMessageWidget *>(QStringLiteral("problems"));
        const QStringList lines = problems->text().split(QLatin1Char('\n'));
        QCOMPARE(lines.size(), 4);
        for (const QString &line : lines) {
            QVERIFY2(line.startsWith(QStringLiteral("• ")), qPrintable(line));
        }
        QVERIFY(problems->isVisible());
        QVERIFY(problems->height() >= problems->heightForWidth(problems->width()));
        QVERIFY(problems->parentWidget()->rect().contains(problems->geometry()));
        QCOMPARE(dialog.size(), size);
    }


    /**
     *  \brief Checks that two fields have the same width.
     */
    void groupIsAsWideAsTheName()
    {
        MachineDialog dialog(Machine{}, QStringList{});
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QCOMPARE(dialog.findChild<QComboBox *>(QStringLiteral("group"))->width(), field(&dialog, "name")->width());
    }


    /**
     *  \brief Checks that a server that is not changed stays the same.
     */
    void editsAllFields()
    {
        const Machine machine{
            .id = QStringLiteral("id"),
            .name = QStringLiteral("Server"),
            .group = QStringLiteral("Office"),
            .protocol = QStringLiteral("vnc"),
            .address = QStringLiteral("192.0.2.10"),
            .port = 5901,
            .account = QStringLiteral("alice"),
        };
        const MachineDialog dialog(machine, {QStringLiteral("Home"), QStringLiteral("Office")});
        QCOMPARE(dialog.machine(), machine);
    }


    /**
     *  \brief Lists servers to delete, with the passwords and certificates that become useless.
     */
    void findsWhatOnlyOneMachineUses_data()
    {
        QTest::addColumn<QString>("address"); // Of the deleted machine
        QTest::addColumn<QStringList>("others");
        QTest::addColumn<QStringList>("passwords");
        QTest::addColumn<QStringList>("certificates");

        const QString alice = QStringLiteral("rdp://alice@server");
        const QString admin = QStringLiteral("rdp://admin@server:3389?domain=OFFICE");
        const QString gateway = QStringLiteral("GATEWAYrdp://alice@server/gateway.example:4443");
        const QString tunnel = QStringLiteral("SSHTUNNELrdp://alice@server");
        const QString certificate = QStringLiteral("/path/freerdp/server/server_3389.pem");
        const QStringList all{alice, admin, gateway, tunnel};

        QTest::newRow("only machine") << alice << QStringList() << all << QStringList{certificate};
        QTest::newRow("only machine, without account") << QStringLiteral("rdp://server") << QStringList() << all << QStringList{certificate};
        QTest::newRow("other servers") << alice
                                       << QStringList{QStringLiteral("rdp://alice@other"), QStringLiteral("rdp://alice@server:3390"), QStringLiteral("vnc://alice@server")}
                                       << all << QStringList{certificate};
        QTest::newRow("other account") << alice << QStringList{QStringLiteral("rdp://bob@server")} << QStringList{alice, gateway, tunnel} << QStringList();
        QTest::newRow("same account") << alice << QStringList{QStringLiteral("rdp://bob@server"), QStringLiteral("rdp://alice@SERVER:3389")} << QStringList()
                                      << QStringList();
        QTest::newRow("domain") << QStringLiteral("rdp://OFFICE%5Cadmin@server") << QStringList{alice} << QStringList{admin} << QStringList();
        QTest::newRow("other domain") << QStringLiteral("rdp://HOME%5Cadmin@server") << QStringList{alice} << QStringList() << QStringList();
        QTest::newRow("typed account, server still used") << QStringLiteral("rdp://server") << QStringList{alice} << QStringList() << QStringList();
        QTest::newRow("VNC display number") << QStringLiteral("vnc://server:1") << QStringList() << QStringList{QStringLiteral("vnc://server:5901")}
                                            << QStringList{QStringLiteral("/path/vnc/server/server_5901.pem")};
        QTest::newRow("VNC without account") << QStringLiteral("vnc://server:5901") << QStringList{QStringLiteral("vnc://alice@server:1")}
                                             << QStringList{QStringLiteral("vnc://server:5901")} << QStringList();
        const QString clientKey = QStringLiteral("CLIENTKEYvnc://keys");
        QTest::newRow("client key") << QStringLiteral("vnc://alice@keys") << QStringList() << QStringList{clientKey} << QStringList();
        QTest::newRow("client key, server still used") << QStringLiteral("vnc://keys") << QStringList{QStringLiteral("vnc://alice@keys")} << QStringList()
                                                       << QStringList();
        const QString proxy = QStringLiteral("PROXYrdp://behind/carol@proxy.example");
        QTest::newRow("proxy") << QStringLiteral("rdp://alice@behind") << QStringList() << QStringList{proxy} << QStringList();
        QTest::newRow("proxy, server still used") << QStringLiteral("rdp://alice@behind") << QStringList{QStringLiteral("rdp://admin@behind")} << QStringList()
                                                  << QStringList();
        QTest::newRow("nothing saved") << QStringLiteral("rdp://alice@unknown") << QStringList() << QStringList() << QStringList();
    }


    /**
     *  \brief Checks what to forget with a server.
     */
    void findsWhatOnlyOneMachineUses()
    {
        QFETCH(const QString, address);
        QFETCH(const QStringList, others);
        QFETCH(const QStringList, passwords);
        QFETCH(const QStringList, certificates);
        const auto machine = [](const QString &text) {
            const QUrl url(text);
            Machine result;
            result.protocol = url.scheme();
            result.address = url.host();
            result.port = url.port(0);
            result.account = url.userName();
            return result;
        };
        QList<Machine> otherMachines;
        for (const QString &other : others) {
            otherMachines.append(machine(other));
        }
        const ServerSecrets::Entries all{
            .passwords =
                {
                    QStringLiteral("rdp://alice@server"),
                    QStringLiteral("rdp://admin@server:3389?domain=OFFICE"),
                    QStringLiteral("GATEWAYrdp://alice@server/gateway.example:4443"),
                    QStringLiteral("SSHTUNNELrdp://alice@server"),
                    QStringLiteral("rdp://alice@server:3390"),
                    QStringLiteral("rdp://alice@other"),
                    QStringLiteral("vnc://server:5901"),
                    QStringLiteral("CLIENTKEYvnc://keys"),
                    QStringLiteral("PROXYrdp://behind/carol@proxy.example"),
                    QStringLiteral("strange"),
                },
            .certificates =
                {
                    QStringLiteral("/path/freerdp/server/server_3389.pem"),
                    QStringLiteral("/path/freerdp/server/server_3390.pem"),
                    QStringLiteral("/path/vnc/server/server_5901.pem"),
                    QStringLiteral("/path/vnc/server/other.pem"),
                },
        };
        const ServerSecrets::Entries found = ServerSecrets::usedOnlyBy(machine(address), otherMachines, all);
        QCOMPARE(found.passwords, passwords);
        QCOMPARE(found.certificates, certificates);
    }


    /**
     *  \brief Lists typed addresses, with the expected URL.
     */
    void parsesAddresses_data()
    {
        QTest::addColumn<QString>("address");
        QTest::addColumn<QString>("expected");
        QTest::newRow("server") << QStringLiteral("rdp://server") << QStringLiteral("rdp://server");
        QTest::newRow("spaces") << QStringLiteral(" vnc://server ") << QStringLiteral("vnc://server");
        QTest::newRow("capitals") << QStringLiteral("RDP://server") << QStringLiteral("rdp://server");
        QTest::newRow("user and port") << QStringLiteral("rdp://alice@server:13389") << QStringLiteral("rdp://alice@server:13389");
        QTest::newRow("IPv6") << QStringLiteral("rdp://[::1]:3389") << QStringLiteral("rdp://[::1]:3389");
        QTest::newRow("empty") << QString() << QString();
        QTest::newRow("no protocol") << QStringLiteral("server") << QString();
        QTest::newRow("no protocol, port") << QStringLiteral("server:3389") << QString();
        QTest::newRow("no protocol, user") << QStringLiteral("alice@server") << QString();
        QTest::newRow("no protocol, slashes") << QStringLiteral("//server") << QString();
        QTest::newRow("no server") << QStringLiteral("rdp://") << QString();
        QTest::newRow("bad port") << QStringLiteral("rdp://server:abc") << QString();
        QTest::newRow("path") << QStringLiteral("rdp://server/path") << QString();
    }


    /**
     *  \brief Checks the address of the quick connection.
     */
    void parsesAddresses()
    {
        QFETCH(const QString, address);
        QFETCH(const QString, expected);
        QCOMPARE(QuickConnectDialog::parseAddress(address), QUrl(expected));
    }


    /**
     *  \brief Checks which fields of the display page each protocol has.
     */
    void displayFollowsTheProtocol()
    {
        DisplayForm form;
        auto *resolution = form.findChild<QComboBox *>(QStringLiteral("resolution"));
        const auto *quality = form.findChild<QComboBox *>(QStringLiteral("quality"));
        const auto *zoom = form.findChild<QButtonGroup *>(QStringLiteral("zoom"));
        const auto *percent = form.findChild<QSpinBox *>(QStringLiteral("zoomPercent"));
        const auto *level = form.findChild<QSlider *>(QStringLiteral("compressionLevel"));
        const auto *width = form.findChild<QSpinBox *>(QStringLiteral("width"));
        QVERIFY(resolution && quality && zoom && percent && level && width);
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));

        for (const bool rdp : {true, false}) {
            form.setProtocol(rdp ? QStringLiteral("rdp") : QStringLiteral("vnc"));
            QCOMPARE(resolution->isVisibleTo(&form), rdp);
            QCOMPARE(quality->isVisibleTo(&form), !rdp);
            QVERIFY(zoom->button(FixedZoom)->isVisibleTo(&form));
            QCOMPARE(zoom->checkedId(), rdp ? FitWindow : FixedZoom);
            QCOMPARE(percent->isEnabled(), !rdp);
            QCOMPARE(percent->value(), 100);
            QCOMPARE(zoom->button(ResizeDesktop)->isVisibleTo(&form), !rdp);
            QCOMPARE(level->isVisibleTo(&form), !rdp);
            form.save(group);
            QVERIFY(group.keyList().isEmpty()); // Only defaults
        }

        // The choice comes back with the protocol
        chooseZoom(form, ResizeDesktop);
        form.setProtocol(QStringLiteral("rdp"));
        QCOMPARE(zoom->checkedId(), FitWindow);
        form.setProtocol(QStringLiteral("vnc"));
        QCOMPARE(zoom->checkedId(), ResizeDesktop);
        form.setProtocol(QStringLiteral("rdp"));

        QVERIFY(!width->isEnabled());
        resolution->setCurrentIndex(resolution->findData(5)); // Custom
        QVERIFY(width->isEnabled());
    }


    /**
     *  \brief Checks the settings written and read by the display page, for RDP.
     */
    void savesTheDisplayOfRdp()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        DisplayForm form;
        form.setProtocol(QStringLiteral("rdp"));
        const auto choose = [&form](const char *name, int value) {
            auto *choice = form.findChild<QComboBox *>(QLatin1String(name));
            choice->setCurrentIndex(choice->findData(value));
        };
        choose("resolution", 5);
        form.findChild<QSpinBox *>(QStringLiteral("width"))->setValue(1000);
        form.findChild<QSpinBox *>(QStringLiteral("height"))->setValue(700);
        choose("rdpColors", 3);
        choose("desktopScale", 2);
        form.findChild<QSpinBox *>(QStringLiteral("customDesktopScale"))->setValue(150);
        chooseZoom(form, FixedZoom);
        form.findChild<QSpinBox *>(QStringLiteral("zoomPercent"))->setValue(125);
        form.save(group);
        const QMap<QString, QString> expected{
            {QStringLiteral("resolution"), QStringLiteral("5")},
            {QStringLiteral("width"), QStringLiteral("1000")},
            {QStringLiteral("height"), QStringLiteral("700")},
            {QStringLiteral("scaleToSize"), QStringLiteral("false")},
            {QStringLiteral("zoomFactor"), QStringLiteral("125")},
            {QStringLiteral("colorDepth"), QStringLiteral("3")},
            {QStringLiteral("acceleration"), QStringLiteral("3")}, // Fewer colors need it off
            {QStringLiteral("desktopScaleFactor"), QStringLiteral("2")},
            {QStringLiteral("desktopScaleFactorCustom"), QStringLiteral("150")},
        };
        QCOMPARE(group.entryMap(), expected);

        DisplayForm loaded;
        loaded.setProtocol(QStringLiteral("rdp"));
        loaded.load(group);
        KConfigGroup copy = config.group(QStringLiteral("copy"));
        loaded.save(copy);
        QCOMPARE(copy.entryMap(), expected);

        // Nothing is left of RDP, whose colors have other values
        loaded.setProtocol(QStringLiteral("vnc"));
        loaded.save(copy);
        QVERIFY(copy.keyList().isEmpty());
    }


    /**
     *  \brief Checks the settings written and read by the display page, for VNC.
     */
    void savesTheDisplayOfVnc()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        DisplayForm form;
        form.setProtocol(QStringLiteral("vnc"));
        auto *quality = form.findChild<QComboBox *>(QStringLiteral("quality"));
        auto *colors = form.findChild<QComboBox *>(QStringLiteral("vncColors"));
        quality->setCurrentIndex(quality->findData(3));
        colors->setCurrentIndex(colors->findData(2));
        chooseZoom(form, FitWindow);
        form.save(group);
        const QMap<QString, QString> expected{
            {QStringLiteral("quality"), QStringLiteral("3")},
            {QStringLiteral("colorDepth"), QStringLiteral("2")},
            {QStringLiteral("windowedScale"), QStringLiteral("true")},
        };
        QCOMPARE(group.entryMap(), expected);

        DisplayForm loaded;
        loaded.setProtocol(QStringLiteral("vnc"));
        loaded.load(group);
        KConfigGroup copy = config.group(QStringLiteral("copy"));
        loaded.save(copy);
        QCOMPARE(copy.entryMap(), expected);
    }


    /**
     *  \brief Lists the choices of zoom, with all the settings they write.
     */
    void savesTheZoom_data()
    {
        QTest::addColumn<QString>("protocol");
        QTest::addColumn<int>("choice");
        QTest::addColumn<int>("percent");
        QTest::addColumn<RawSettings>("expected");
        const QString rdp = QStringLiteral("rdp");
        const QString vnc = QStringLiteral("vnc");

        QTest::newRow("RDP window") << rdp << FitWindow << 100 << RawSettings{};
        QTest::newRow("RDP width") << rdp << FitWidth << 100 << RawSettings{{"scaleToSize", "false"}, {"windowedFit", "1"}};
        QTest::newRow("RDP height") << rdp << FitHeight << 100 << RawSettings{{"scaleToSize", "false"}, {"windowedFit", "2"}};
        QTest::newRow("RDP actual size") << rdp << FixedZoom << 100 << RawSettings{{"scaleToSize", "false"}};
        QTest::newRow("RDP fixed") << rdp << FixedZoom << 150 << RawSettings{{"scaleToSize", "false"}, {"zoomFactor", "150"}};
        QTest::newRow("RDP desktop") << rdp << FitDesktop << 100 << RawSettings{{"scaleToSize", "false"}, {"windowFitsDesktop", "true"}};
        QTest::newRow("VNC window") << vnc << FitWindow << 100 << RawSettings{{"windowedScale", "true"}};
        QTest::newRow("VNC width") << vnc << FitWidth << 100 << RawSettings{{"windowedFit", "1"}};
        QTest::newRow("VNC height") << vnc << FitHeight << 100 << RawSettings{{"windowedFit", "2"}};
        QTest::newRow("VNC actual size") << vnc << FixedZoom << 100 << RawSettings{};
        QTest::newRow("VNC fixed") << vnc << FixedZoom << 25 << RawSettings{{"zoomFactor", "25"}};
        QTest::newRow("VNC resized") << vnc << ResizeDesktop << 100 << RawSettings{{"resizeDesktop", "true"}};
        QTest::newRow("VNC desktop") << vnc << FitDesktop << 150 << RawSettings{{"windowFitsDesktop", "true"}, {"zoomFactor", "150"}};
    }


    /**
     *  \brief Checks that each choice of zoom replaces the others in the settings, and is read
     *         again.
     */
    void savesTheZoom()
    {
        QFETCH(const QString, protocol);
        QFETCH(const int, choice);
        QFETCH(const int, percent);
        QFETCH(const RawSettings, expected);
        QMap<QString, QString> expectedMap;
        for (const auto &[key, value] : expected) {
            expectedMap.insert(QLatin1String(key), QLatin1String(value));
        }
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        group.writeEntry("windowedFit", choice == FitWidth ? FitHeight : FitWidth);
        group.writeEntry("zoomFactor", 300);
        group.writeEntry("windowedScale", true);
        group.writeEntry("windowFitsDesktop", choice != FitDesktop);

        DisplayForm form;
        form.setProtocol(protocol);
        form.load(group);
        chooseZoom(form, choice);
        form.findChild<QSpinBox *>(QStringLiteral("zoomPercent"))->setValue(percent);
        form.save(group);
        QCOMPARE(group.entryMap(), expectedMap);

        DisplayForm loaded;
        loaded.setProtocol(protocol);
        loaded.load(group);
        const auto *zoom = loaded.findChild<QButtonGroup *>(QStringLiteral("zoom"));
        const auto *loadedPercent = loaded.findChild<QSpinBox *>(QStringLiteral("zoomPercent"));
        QCOMPARE(zoom->checkedId(), choice);
        QVERIFY(!zoom->checkedButton()->toolTip().isEmpty());
        if (choice == FitDesktop) { // Only the resolution of RDP can follow the window
            QCOMPARE(zoom->checkedButton()->toolTip().contains(QStringLiteral("no effect")), protocol == QStringLiteral("rdp"));
        }
        QCOMPARE(loadedPercent->value(), percent);
        QCOMPARE(loadedPercent->isEnabled(), choice == FixedZoom);
        const auto *fittedPercent = loaded.findChild<QSpinBox *>(QStringLiteral("fittedZoomPercent"));
        QCOMPARE(fittedPercent->value(), percent); // The same number, next to the other choice
        QCOMPARE(fittedPercent->isEnabled(), choice == FitDesktop);
    }


    /**
     *  \brief Checks that the label of the zoom is in line with the first choice, and that the
     *         choices are evenly spaced, with a field or not.
     */
    void alignsTheChoicesOfZoom()
    {
        for (const QString &protocol : {QStringLiteral("rdp"), QStringLiteral("vnc")}) {
            DisplayForm form;
            form.setProtocol(protocol);
            form.show();
            QVERIFY(QTest::qWaitForWindowExposed(&form));
            const auto *layout = qobject_cast<QFormLayout *>(form.layout());
            const auto *zoom = form.findChild<QButtonGroup *>(QStringLiteral("zoom"));
            QVERIFY(layout && zoom);
            const auto center = [&form](const QWidget *widget) {
                return widget->mapTo(&form, widget->rect().center()).y();
            };

            QList<int> centers;
            for (const QAbstractButton *button : zoom->buttons()) {
                if (button->isVisible()) {
                    centers.append(center(button));
                }
            }
            QCOMPARE(centers.size(), protocol == QStringLiteral("rdp") ? 5 : 6);
            const QWidget *label = layout->labelForField(zoom->buttons().constFirst()->parentWidget());
            QVERIFY(label);
            QVERIFY2(qAbs(center(label) - centers.at(0)) <= 1, qPrintable(QStringLiteral("%1, %2").arg(center(label)).arg(centers.at(0))));
            const int step = centers.at(1) - centers.at(0);
            QVERIFY(step > 0);
            for (int i = 2; i < centers.size(); ++i) {
                QVERIFY2(qAbs(centers.at(i) - centers.at(i - 1) - step) <= 1, qPrintable(QString::number(i)));
            }
        }
    }


    /**
     *  \brief Checks which choice of zoom wins when the file has several ones, as in the session.
     */
    void readsOneZoom()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        DisplayForm form;
        form.setProtocol(QStringLiteral("vnc"));
        const auto *zoom = form.findChild<QButtonGroup *>(QStringLiteral("zoom"));
        group.writeEntry("zoomFactor", 150);
        group.writeEntry("windowFitsDesktop", true);
        form.load(group);
        QCOMPARE(zoom->checkedId(), FitDesktop);
        group.writeEntry("windowedFit", FitHeight);
        form.load(group);
        QCOMPARE(zoom->checkedId(), FitHeight);
        group.writeEntry("windowedScale", true);
        form.load(group);
        QCOMPARE(zoom->checkedId(), FitWindow);
        group.writeEntry("resizeDesktop", true);
        form.load(group);
        QCOMPARE(zoom->checkedId(), ResizeDesktop);

        // The settings of VNC mean nothing for RDP
        form.setProtocol(QStringLiteral("rdp"));
        form.load(group);
        QCOMPARE(zoom->checkedId(), FitWindow);
        group.writeEntry("scaleToSize", false);
        form.load(group);
        QCOMPARE(zoom->checkedId(), FitHeight);
        group.writeEntry("windowedFit", 9); // Unknown
        group.deleteEntry("windowFitsDesktop");
        form.load(group);
        QCOMPARE(zoom->checkedId(), FixedZoom);
    }


    /**
     *  \brief Checks the fields and the settings of the page about the keyboard and mouse.
     */
    void savesTheKeyboardAndMouse()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        InputForm form;
        auto *layout = form.findChild<QComboBox *>(QStringLiteral("keyboardLayout"));
        auto *wheelSpeed = form.findChild<QSpinBox *>(QStringLiteral("wheelSpeed"));
        auto *viewOnly = form.findChild<QCheckBox *>(QStringLiteral("viewOnly"));
        QVERIFY(layout && wheelSpeed && viewOnly);
        for (const bool rdp : {true, false}) {
            form.setProtocol(rdp ? QStringLiteral("rdp") : QStringLiteral("vnc"));
            QCOMPARE(layout->isVisibleTo(&form), rdp);
            QCOMPARE(wheelSpeed->isVisibleTo(&form), !rdp);
            form.save(group);
            QVERIFY(group.keyList().isEmpty()); // Only defaults
        }

        layout->setCurrentIndex(layout->findData(12)); // French
        wheelSpeed->setValue(4);
        viewOnly->setChecked(true);
        const QMap<QString, QString> expectedVnc{
            {QStringLiteral("scroll_multiplier"), QStringLiteral("4")},
            {QStringLiteral("viewOnly"), QStringLiteral("true")},
        };
        const QMap<QString, QString> expectedRdp{
            {QStringLiteral("keyboardLayout"), QStringLiteral("12")},
            {QStringLiteral("viewOnly"), QStringLiteral("true")},
        };
        for (const bool rdp : {false, true}) {
            const QString protocol = rdp ? QStringLiteral("rdp") : QStringLiteral("vnc");
            const auto &expected = rdp ? expectedRdp : expectedVnc;
            form.setProtocol(protocol);
            form.save(group); // Also removes the setting of the other protocol
            QCOMPARE(group.entryMap(), expected);

            InputForm loaded;
            loaded.setProtocol(protocol);
            loaded.load(group);
            KConfigGroup copy = config.group(QStringLiteral("copy"));
            loaded.save(copy);
            QCOMPARE(copy.entryMap(), expected);
        }
    }


    /**
     *  \brief Checks that the hint about the shared folder does not wrap, and leaves no empty
     *         line.
     */
    void keepsTheHintsOfTheSharesOnOneLine()
    {
        SharesForm form;
        form.resize(110 * form.fontMetrics().averageCharWidth(), form.sizeHint().height());
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        const auto *sound = form.findChild<QComboBox *>(QStringLiteral("sound"));
        const auto *folderHint = form.findChild<QLabel *>(QStringLiteral("folderHint"));
        auto *folder = form.findChild<QComboBox *>(QStringLiteral("sharedFolder"));
        const auto *layout = qobject_cast<QFormLayout *>(form.layout());
        QVERIFY(sound && folderHint && folder && layout);
        for (const QString &shared : {QString(), QStringLiteral("DynamicDrives"), QStringLiteral("/srv/a folder")}) {
            QVERIFY(folder->setProperty("folder", shared));
            QCoreApplication::processEvents(); // The layout follows the new text
            QVERIFY2(folderHint->height() < 2 * folderHint->fontMetrics().lineSpacing(), qPrintable(folderHint->text()));
            // No empty line between the fields
            const int room = sound->geometry().top() - folder->geometry().bottom();
            QVERIFY2(room < 1.5 * folderHint->fontMetrics().lineSpacing() + 2 * layout->verticalSpacing(), qPrintable(QString::number(room)));
        }
    }


    /**
     *  \brief Checks the fields and the settings of the page about the shares.
     */
    void savesTheShares()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        SharesForm form;
        auto *clipboard = form.findChild<QCheckBox *>(QStringLiteral("clipboard"));
        auto *selection = form.findChild<QCheckBox *>(QStringLiteral("selection"));
        auto *blockPasswords = form.findChild<QCheckBox *>(QStringLiteral("blockPasswords"));
        auto *folder = form.findChild<QComboBox *>(QStringLiteral("sharedFolder"));
        auto *sound = form.findChild<QComboBox *>(QStringLiteral("sound"));
        auto *microphone = form.findChild<QCheckBox *>(QStringLiteral("microphone"));
        auto *printers = form.findChild<QCheckBox *>(QStringLiteral("printers"));
        auto *filesAccount = form.findChild<QLineEdit *>(QStringLiteral("filesAccount"));
        auto *filesPort = form.findChild<QSpinBox *>(QStringLiteral("filesPort"));
        QVERIFY(clipboard && selection && blockPasswords && folder && sound && microphone && printers && filesAccount && filesPort);
        QVERIFY(folder->findData(QStringLiteral("DynamicDrives")) >= 0); // The removable drives
        for (const bool rdp : {true, false}) {
            form.setProtocol(rdp ? QStringLiteral("rdp") : QStringLiteral("vnc"));
            QCOMPARE(folder->isVisibleTo(&form), rdp);
            QCOMPARE(sound->isVisibleTo(&form), rdp);
            QCOMPARE(microphone->isVisibleTo(&form), rdp);
            QCOMPARE(printers->isVisibleTo(&form), rdp);
            QCOMPARE(form.findChild<QLabel *>(QStringLiteral("folderHint"))->isVisibleTo(&form), rdp);
            QVERIFY(selection->isVisibleTo(&form));
            QVERIFY(blockPasswords->isVisibleTo(&form));
            QCOMPARE(filesAccount->isVisibleTo(&form), !rdp);
            QCOMPARE(filesPort->isVisibleTo(&form), !rdp);
            form.save(group);
            QVERIFY(group.keyList().isEmpty()); // Only defaults
        }

        const auto *folderHint = form.findChild<QLabel *>(QStringLiteral("folderHint"));
        QVERIFY(folderHint->text().contains(QStringLiteral("cannot see")));
        QVERIFY(!microphone->isChecked());
        QVERIFY(!printers->isChecked());
        QVERIFY(folder->setProperty("folder", QStringLiteral("DynamicDrives")));
        QVERIFY(folderHint->text().contains(QStringLiteral("these drives")));
        const QString path = QStringLiteral("/srv/a folder");
        QVERIFY(folder->setProperty("folder", path));
        QVERIFY(folderHint->text().contains(QStringLiteral("this folder")));
        sound->setCurrentIndex(sound->findData(2)); // None
        microphone->setChecked(true);
        printers->setChecked(true);
        selection->setChecked(true);
        blockPasswords->setChecked(true);
        clipboard->setChecked(false);
        filesAccount->setText(QStringLiteral("bob"));
        filesPort->setValue(2222);
        QVERIFY(!selection->isEnabled());
        QVERIFY(!blockPasswords->isEnabled());
        const QMap<QString, QString> expectedVnc{
            {QStringLiteral("clipboardSharing"), QStringLiteral("false")},
            {QStringLiteral("selectionSharing"), QStringLiteral("true")},
            {QStringLiteral("dont_copy_passwords"), QStringLiteral("true")},
            {QStringLiteral("filesAccount"), QStringLiteral("bob")},
            {QStringLiteral("filesPort"), QStringLiteral("2222")},
        };
        const QMap<QString, QString> expectedRdp{
            {QStringLiteral("clipboardSharing"), QStringLiteral("false")},
            {QStringLiteral("selectionSharing"), QStringLiteral("true")},
            {QStringLiteral("dont_copy_passwords"), QStringLiteral("true")},
            {QStringLiteral("shareMedia"), path},
            {QStringLiteral("sound"), QStringLiteral("2")},
            {QStringLiteral("microphone"), QStringLiteral("true")},
            {QStringLiteral("sharePrinters"), QStringLiteral("true")},
        };
        for (const bool rdp : {false, true}) {
            const QString protocol = rdp ? QStringLiteral("rdp") : QStringLiteral("vnc");
            const auto &expected = rdp ? expectedRdp : expectedVnc;
            form.setProtocol(protocol);
            form.save(group); // Also removes the settings of the other protocol
            QCOMPARE(group.entryMap(), expected);

            SharesForm loaded;
            loaded.setProtocol(protocol);
            loaded.load(group);
            KConfigGroup copy = config.group(QStringLiteral("copy"));
            loaded.save(copy);
            QCOMPARE(copy.entryMap(), expected);
        }
    }


    /**
     *  \brief Checks that the account for the files is turned off with a tunnel, but kept.
     */
    void tunnelReplacesTheAccountOfTheFiles()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        group.writeEntry("filesAccount", "bob");
        group.writeEntry("use_ssh_tunnel", true);
        const QMap<QString, QString> expected = group.entryMap();

        Machine machine = example(QStringLiteral("Server"));
        machine.protocol = QStringLiteral("vnc");
        MachineDialog dialog(machine, QStringList{});
        const auto *account = dialog.findChild<QLineEdit *>(QStringLiteral("filesAccount"));
        const auto *port = dialog.findChild<QSpinBox *>(QStringLiteral("filesPort"));
        auto *tunnel = dialog.findChild<QGroupBox *>(QStringLiteral("tunnel"));
        QVERIFY(account && port && tunnel);
        QVERIFY(account->isEnabled());

        dialog.loadSettings(group);
        QVERIFY(!account->isEnabled());
        QVERIFY(!port->isEnabled());
        dialog.saveSettings(group);
        QCOMPARE(group.entryMap(), expected);

        tunnel->setChecked(false);
        QVERIFY(account->isEnabled());
        QVERIFY(port->isEnabled());
    }


    /**
     *  \brief Checks the settings written and read by the advanced page.
     */
    void savesTheAdvancedSettings()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        AdvancedForm form;
        for (const QString &protocol : {QStringLiteral("rdp"), QStringLiteral("vnc")}) {
            form.setProtocol(protocol);
            form.save(group);
            QVERIFY(group.keyList().isEmpty()); // Only defaults
        }

        const QMap<QString, QString> common{
            {QStringLiteral("autoReconnect"), QStringLiteral("true")},
            {QStringLiteral("recordHistory"), QStringLiteral("false")},
            {QStringLiteral("use_ssh_tunnel"), QStringLiteral("true")},
            {QStringLiteral("ssh_tunnel_user_name"), QStringLiteral("alice")},
            {QStringLiteral("ssh_tunnel_port"), QStringLiteral("2222")},
            {QStringLiteral("use_ssh_tunnel_loopback"), QStringLiteral("true")},
        };
        QMap<QString, QString> expectedRdp{
            {QStringLiteral("consoleMode"), QStringLiteral("true")},
            {QStringLiteral("PreventSessionLock"), QStringLiteral("true")},
            {QStringLiteral("useGateway"), QStringLiteral("true")},
            {QStringLiteral("gatewayServer"), QStringLiteral("gateway:4443")},
            {QStringLiteral("gatewayUsername"), QStringLiteral("bob")},
            {QStringLiteral("gatewayDomain"), QStringLiteral("EXAMPLE")},
            {QStringLiteral("gatewayTransportType"), QStringLiteral("2")},
            {QStringLiteral("useProxy"), QStringLiteral("true")},
            {QStringLiteral("proxyHost"), QStringLiteral("proxy")},
            {QStringLiteral("proxyUsername"), QStringLiteral("carol")},
            {QStringLiteral("proxyProtocol"), QStringLiteral("1")},
        };
        expectedRdp.insert(common);
        for (auto it = expectedRdp.cbegin(); it != expectedRdp.cend(); ++it) {
            group.writeEntry(it.key(), it.value());
        }

        form.load(group);
        for (const bool rdp : {true, false}) {
            form.setProtocol(rdp ? QStringLiteral("rdp") : QStringLiteral("vnc"));
            KConfigGroup copy = config.group(QStringLiteral("copy"));
            form.save(copy); // Also removes the settings of the other protocol
            QCOMPARE(copy.entryMap(), rdp ? expectedRdp : common);
        }

        // What is turned off leaves nothing
        for (const char *route : {"gateway", "proxy", "tunnel"}) {
            form.findChild<QGroupBox *>(QLatin1String(route))->setChecked(false);
        }
        form.findChild<QCheckBox *>(QStringLiteral("autoReconnect"))->setChecked(false);
        form.findChild<QCheckBox *>(QStringLiteral("recordHistory"))->setChecked(true); // The default
        form.save(group);
        QVERIFY(group.keyList().isEmpty());
        form.setProtocol(QStringLiteral("rdp"));
        form.save(group);
        QCOMPARE(group.keyList().size(), 2); // The two boxes of the session
    }


    /**
     *  \brief Checks the messages about the gateway, the tunnel and the proxy.
     */
    void advancedProblems()
    {
        AdvancedForm form;
        auto *gateway = form.findChild<QGroupBox *>(QStringLiteral("gateway"));
        auto *server = form.findChild<QLineEdit *>(QStringLiteral("gatewayServer"));
        auto *tunnel = form.findChild<QGroupBox *>(QStringLiteral("tunnel"));
        const auto *problems = form.findChild<KMessageWidget *>(QStringLiteral("advancedProblems"));
        QVERIFY(gateway && server && tunnel && problems);
        QVERIFY(!problems->isVisibleTo(&form));

        gateway->setChecked(true);
        QVERIFY(problems->isVisibleTo(&form)); // No server
        for (const QString &invalid : {QStringLiteral("gateway:99999"), QStringLiteral("gateway:0")}) {
            server->setText(invalid);
            QVERIFY(problems->isVisibleTo(&form));
        }
        server->setText(QStringLiteral("gateway:4443"));
        QVERIFY(!problems->isVisibleTo(&form));

        tunnel->setChecked(true);
        QVERIFY(problems->isVisibleTo(&form)); // Not both
        form.setProtocol(QStringLiteral("vnc")); // Has no gateway
        QVERIFY(!problems->isVisibleTo(&form));
        tunnel->setChecked(false);
        form.setProtocol(QStringLiteral("rdp"));

        auto *proxy = form.findChild<QGroupBox *>(QStringLiteral("proxy"));
        auto *proxyServer = form.findChild<QLineEdit *>(QStringLiteral("proxyServer"));
        auto *proxyAccount = form.findChild<QLineEdit *>(QStringLiteral("proxyAccount"));
        QVERIFY(proxy && proxyServer && proxyAccount);
        proxy->setChecked(true);
        proxyServer->setText(QStringLiteral("proxy:8080"));
        QVERIFY(!problems->isVisibleTo(&form));
        proxyAccount->setText(QStringLiteral("carol"));
        QVERIFY(problems->isVisibleTo(&form)); // Its password is not encrypted
        QCOMPARE(problems->messageType(), KMessageWidget::Warning);
        proxyServer->clear();
        QCOMPARE(problems->messageType(), KMessageWidget::Error);
        proxy->setChecked(false);
        QVERIFY(!problems->isVisibleTo(&form));
    }


    /**
     *  \brief Checks the fields that only have an effect with the custom quality.
     */
    void customQualityEnablesTheCompression()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        group.writeEntry("quality", 4);
        group.writeEntry("compressLevel", 8);
        group.writeEntry("jpegQuality", 2);
        const QMap<QString, QString> expected = group.entryMap();

        Machine machine = example(QStringLiteral("Server"));
        machine.protocol = QStringLiteral("vnc");
        MachineDialog dialog(machine, QStringList{});
        auto *quality = dialog.findChild<QComboBox *>(QStringLiteral("quality"));
        const auto *level = dialog.findChild<QSlider *>(QStringLiteral("compressionLevel"));
        auto *jpeg = dialog.findChild<QCheckBox *>(QStringLiteral("jpeg"));
        const auto *jpegQuality = dialog.findChild<QSlider *>(QStringLiteral("jpegQuality"));
        QVERIFY(quality && level && jpeg && jpegQuality);
        QVERIFY(!level->isEnabled());
        QVERIFY(!jpeg->isEnabled());
        QVERIFY(!jpegQuality->isEnabled());

        dialog.loadSettings(group);
        QVERIFY(level->isEnabled());
        QVERIFY(jpegQuality->isEnabled());
        const auto *shown = level->parentWidget()->findChild<QLabel *>();
        QVERIFY(shown);
        QCOMPARE(shown->text(), QStringLiteral("8"));
        dialog.saveSettings(group);
        QCOMPARE(group.entryMap(), expected);

        jpeg->setChecked(false);
        QVERIFY(!jpegQuality->isEnabled());
        dialog.saveSettings(group);
        QVERIFY(!group.readEntry("enableJpeg", true));
        QVERIFY(!group.hasKey("jpegQuality"));

        quality->setCurrentIndex(quality->findData(3));
        QVERIFY(!level->isEnabled());
        dialog.saveSettings(group);
        QCOMPARE(group.keyList(), QStringList{QStringLiteral("quality")});
    }


    /**
     *  \brief Checks that the dialog reads and writes the settings of all its pages.
     */
    void savesAllPages()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        group.writeEntry("resolution", 4);
        group.writeEntry("keyboardLayout", 12);
        group.writeEntry("viewOnly", true);
        group.writeEntry("sound", 2);
        group.writeEntry("consoleMode", true);
        const QMap<QString, QString> expected = group.entryMap();

        MachineDialog dialog(example(QStringLiteral("Server")), QStringList{});
        dialog.loadSettings(group);
        KConfigGroup copy = config.group(QStringLiteral("copy"));
        dialog.saveSettings(copy);
        QCOMPARE(copy.entryMap(), expected);
    }


    /**
     *  \brief Checks the defaults of each protocol, and that the choices of the user stay.
     */
    void securityDefaultsFollowTheProtocol()
    {
        SecurityForm form;
        const auto *required = form.findChild<QCheckBox *>(QStringLiteral("required"));
        auto *verification = form.findChild<QComboBox *>(QStringLiteral("verification"));
        const auto *clientKey = form.findChild<QLineEdit *>(QStringLiteral("clientKey"));
        QVERIFY(required && verification && clientKey);

        form.setProtocol(QStringLiteral("rdp"));
        QVERIFY(required->isChecked());
        QVERIFY(verification->isEnabled());
        QCOMPARE(verification->currentData().toInt(), 0); // Ask
        QVERIFY(!clientKey->isVisibleTo(&form));

        form.setProtocol(QStringLiteral("vnc"));
        QVERIFY(!required->isChecked());
        QVERIFY(!verification->isEnabled());
        QCOMPARE(verification->currentData().toInt(), 0); // Ask
        QVERIFY(clientKey->isVisibleTo(&form));

        // Nothing to save until the user chooses
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        form.save(group);
        QVERIFY(group.keyList().isEmpty());

        // A choice of the user stays when the protocol changes
        form.setProtocol(QStringLiteral("rdp"));
        verification->setCurrentIndex(verification->findData(1));
        form.setProtocol(QStringLiteral("vnc"));
        form.setProtocol(QStringLiteral("rdp"));
        QCOMPARE(verification->currentData().toInt(), 1);
    }


    /**
     *  \brief Checks the settings written and read by the security page.
     */
    void savesSecurity()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        SecurityForm form;
        form.setProtocol(QStringLiteral("vnc"));
        auto *required = form.findChild<QCheckBox *>(QStringLiteral("required"));
        auto *verification = form.findChild<QComboBox *>(QStringLiteral("verification"));
        required->setChecked(true);
        verification->setCurrentIndex(verification->findData(2));
        form.findChild<QLineEdit *>(QStringLiteral("authority"))->setText(QStringLiteral(" /path/authority.pem "));
        form.findChild<QLineEdit *>(QStringLiteral("clientCertificate"))->setText(QStringLiteral("/path/client.pem"));
        form.findChild<QLineEdit *>(QStringLiteral("clientKey"))->setText(QStringLiteral("/path/client.key"));
        form.save(group);
        QCOMPARE(group.readEntry("requireEncryption", false), true);
        QCOMPARE(group.readEntry("serverVerification", 0), 2);
        QCOMPARE(group.readEntry("certificateAuthority", QString()), QStringLiteral("/path/authority.pem"));
        QCOMPARE(group.readEntry("clientCertificate", QString()), QStringLiteral("/path/client.pem"));
        QCOMPARE(group.readEntry("clientKey", QString()), QStringLiteral("/path/client.key"));

        SecurityForm loaded;
        loaded.setProtocol(QStringLiteral("vnc"));
        loaded.load(group);
        KConfigGroup copy = config.group(QStringLiteral("copy"));
        loaded.save(copy);
        QCOMPARE(copy.entryMap(), group.entryMap());

        // RDP has no client certificate
        loaded.setProtocol(QStringLiteral("rdp"));
        loaded.save(copy);
        QCOMPARE(copy.readEntry("certificateAuthority", QString()), QStringLiteral("/path/authority.pem"));
        QVERIFY(!copy.hasKey("clientCertificate"));
        QVERIFY(!copy.hasKey("clientKey"));

        // Greyed fields must have no effect
        required->setChecked(false);
        form.save(group);
        QCOMPARE(group.keyList(), QStringList{QStringLiteral("requireEncryption")});
        QCOMPARE(group.readEntry("requireEncryption", true), false);
    }


    /**
     *  \brief Checks the messages about the file of the authority.
     */
    void checksTheAuthority()
    {
        SecurityForm form;
        const auto *problems = form.findChild<KMessageWidget *>(QStringLiteral("securityProblems"));
        auto *verification = form.findChild<QComboBox *>(QStringLiteral("verification"));
        auto *authority = form.findChild<QLineEdit *>(QStringLiteral("authority"));
        QVERIFY(problems->text().isEmpty());
        QVERIFY(!authority->isEnabled());

        verification->setCurrentIndex(verification->findData(2));
        QVERIFY(authority->isEnabled());
        QVERIFY(!problems->text().isEmpty()); // No file yet
        authority->setText(writeFile("authority.pem", createCertificate("Authority", nullptr, nullptr).pem()));
        QTRY_VERIFY(problems->text().isEmpty());
        authority->setText(writeFile("text.pem", "Not a certificate"));
        QTRY_VERIFY(!problems->text().isEmpty());
        QCOMPARE(problems->messageType(), KMessageWidget::Error);
    }


    /**
     *  \brief Lists files of certificates and keys, with the expected message.
     */
    void checksTheClientCertificate_data()
    {
        QTest::addColumn<QString>("certificate");
        QTest::addColumn<QString>("key");
        QTest::addColumn<QString>("expected"); // Part of the message
        QTest::addColumn<bool>("error");
        const QString none;
        const QString client = QStringLiteral("client.pem");
        QTest::newRow("none") << none << none << none << false;
        QTest::newRow("two files") << client << QStringLiteral("client.key") << none << false;
        QTest::newRow("one file") << QStringLiteral("both.pem") << none << none << false;
        QTest::newRow("readable by others") << client << QStringLiteral("shared.key") << QStringLiteral("Other users") << false;
        QTest::newRow("one file readable by others") << QStringLiteral("shared.pem") << none << QStringLiteral("Other users") << false;
        QTest::newRow("no key") << client << none << QStringLiteral("no private key") << true;
        QTest::newRow("no certificate") << none << QStringLiteral("client.key") << QStringLiteral("goes with the key") << true;
        QTest::newRow("missing file") << QStringLiteral("missing.pem") << none << QStringLiteral("no certificate") << true;
        QTest::newRow("encrypted key") << client << QStringLiteral("encrypted.key") << none << false; // Asked for later
        QTest::newRow("other key") << client << QStringLiteral("other.key") << QStringLiteral("does not belong") << true;
    }


    /**
     *  \brief Checks the messages about the client certificate and its key.
     */
    void checksTheClientCertificate()
    {
        QFETCH(const QString, certificate);
        QFETCH(const QString, key);
        QFETCH(const QString, expected);
        QFETCH(const bool, error);

        const Certificate client = createCertificate("Client", nullptr, nullptr);
        const auto others = QFileDevice::ReadGroup | QFileDevice::ReadOther;
        writeFile("client.pem", client.pem(), others); // Not a secret
        writeFile("client.key", client.keyPem());
        writeFile("both.pem", client.pem() + client.keyPem());
        writeFile("shared.key", client.keyPem(), others);
        writeFile("shared.pem", client.pem() + client.keyPem(), others);
        writeFile("encrypted.key", client.keyPem("secret"));
        writeFile("other.key", createCertificate("Other", nullptr, nullptr).keyPem());

        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup group = config.group(QStringLiteral("host"));
        group.writeEntry("requireEncryption", true);
        group.writeEntry("clientCertificate", certificate.isEmpty() ? QString() : m_dir->filePath(certificate));
        group.writeEntry("clientKey", key.isEmpty() ? QString() : m_dir->filePath(key));
        SecurityForm form;
        form.setProtocol(QStringLiteral("vnc"));
        form.load(group);

        const auto *problems = form.findChild<KMessageWidget *>(QStringLiteral("securityProblems"));
        QCOMPARE(problems->text().isEmpty(), expected.isEmpty());
        QVERIFY2(problems->text().contains(expected), qPrintable(problems->text()));
        if (!expected.isEmpty()) {
            QCOMPARE(problems->messageType(), error ? KMessageWidget::Error : KMessageWidget::Warning);
        }

        // Not used, so not checked
        form.findChild<QCheckBox *>(QStringLiteral("required"))->setChecked(false);
        QVERIFY(problems->text().isEmpty());
    }


    /**
     *  \brief Checks that the choice about the encryption is saved, both ways.
     */
    void keepsTheSecurityOfAMachine()
    {
        {
            ManagerWindow window(openConfig());
            trigger(window, "new_machine");
            auto *dialog = window.findChild<MachineDialog *>();
            QVERIFY(dialog);
            field(dialog, "uri")->setText(QStringLiteral("vnc://server"));
            field(dialog, "name")->setText(QStringLiteral("Server"));
            auto *required = dialog->findChild<QCheckBox *>(QStringLiteral("required"));
            QVERIFY(!required->isChecked()); // The default of VNC
            required->setChecked(true);
            dialog->button(QDialogButtonBox::Ok)->click();
        }
        {
            const MachineStore store(openConfig());
            QCOMPARE(store.settings(store.machines().first().id).readEntry("requireEncryption", false), true);
        }
        {
            ManagerWindow window(openConfig());
            trigger(window, "configure_machine");
            auto *dialog = window.findChild<MachineDialog *>();
            QVERIFY(dialog);
            auto *required = dialog->findChild<QCheckBox *>(QStringLiteral("required"));
            QVERIFY(required->isChecked());
            required->setChecked(false);
            dialog->button(QDialogButtonBox::Ok)->click();
        }
        const MachineStore store(openConfig());
        QCOMPARE(store.settings(store.machines().first().id).readEntry("requireEncryption", true), false);
    }


    /**
     *  \brief Checks that the security of the quick connection follows the typed address.
     */
    void quickConnectionFollowsTheProtocol()
    {
        QuickConnectDialog dialog({QStringLiteral("rdp"), QStringLiteral("vnc")});
        const auto *form = dialog.findChild<SecurityForm *>();
        const auto *required = dialog.findChild<QCheckBox *>(QStringLiteral("required"));
        auto *address = dialog.findChild<QLineEdit *>(QStringLiteral("quickAddress"));
        QVERIFY(form && required && address);
        QVERIFY(!form->isEnabled());
        address->setText(QStringLiteral("vnc://server"));
        QVERIFY(form->isEnabled());
        QVERIFY(!required->isChecked());
        address->setText(QStringLiteral("rdp://server"));
        QVERIFY(required->isChecked());
    }


private:
    /**
     *  \brief Chooses a zoom in the display page.
     *
     * @param parent  page, or dialog that contains it
     * @param choice  value of the choice
     */
    static void chooseZoom(const QWidget &parent, int choice)
    {
        parent.findChild<QButtonGroup *>(QStringLiteral("zoom"))->button(choice)->click();
    }


    /**
     *  \brief Closes a message as the user does.
     *
     * @param dialog  message to close
     * @return        whether it had exactly one visible button, with a text
     */
    static bool clickOnlyButton(KMessageDialog *dialog)
    {
        const auto *box = dialog->findChild<QDialogButtonBox *>();
        if (!box || box->buttons().size() != 1) {
            return false;
        }
        QAbstractButton *button = box->buttons().constFirst();
        if (!button->isVisible() || button->text().isEmpty()) {
            return false;
        }
        button->click();
        return true;
    }


    /**
     *  \brief Creates an RDP machine.
     *
     * @param name   name of the machine
     * @param group  group of the machine, empty for none
     * @return       the machine, without id
     */
    static Machine example(const QString &name, const QString &group = QString())
    {
        Machine machine;
        machine.name = name;
        machine.group = group;
        machine.protocol = QStringLiteral("rdp");
        machine.address = QStringLiteral("192.0.2.1");
        return machine;
    }


    /**
     *  \brief Creates a file in the temporary folder.
     *
     * @param name     name of the file
     * @param content  content of the file
     * @param others   permissions of the other users, none by default
     * @return         the path of the file
     */
    QString writeFile(const char *name, const QByteArray &content, QFileDevice::Permissions others = {}) const
    {
        QFile file(m_dir->filePath(QLatin1String(name)));
        if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size()
            || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | others)) {
            qFatal("Cannot write %s", name);
        }
        return file.fileName();
    }


    /**
     *  \brief Adds machines to the file, before the window opens it.
     *
     * @param names  names of the machines
     */
    void addMachines(const QStringList &names) const
    {
        MachineStore store(openConfig());
        for (const QString &name : names) {
            store.add(example(name));
        }
    }


    /**
     *  \brief Lists the names of the machines, from top to bottom.
     *
     * @param model   list or tree of machines
     * @param parent  group to read, or everything by default
     * @return        the names
     */
    static QStringList names(const QAbstractItemModel *model, const QModelIndex &parent = QModelIndex())
    {
        QStringList result;
        for (int row = 0; row < model->rowCount(parent); ++row) {
            const QModelIndex index = model->index(row, 0, parent);
            if (index.data(MachineModel::IdRole).toString().isEmpty()) {
                result += names(model, index);
            } else {
                result += index.data().toString();
            }
        }
        return result;
    }


    /**
     *  \brief Lists the visible buttons.
     *
     * @param window  main window
     * @param parent  widget that contains the buttons
     * @return        the names of their actions
     */
    static QStringList buttons(const ManagerWindow &window, const QWidget *parent)
    {
        QStringList result;
        const auto children = parent->findChildren<QToolButton *>();
        for (const QToolButton *button : children) {
            const QAction *action = button->defaultAction();
            // The search field has a button of its own
            if (action && button->isVisible() && window.actionCollection()->actions().contains(action)) {
                result.append(action->objectName());
            }
        }
        return result;
    }


    /**
     *  \brief Lists the lines of a group of settings.
     *
     * @param details  details of a server
     * @param group    name of the group
     * @return         the lines, such as "Port: 3389"
     */
    static QStringList shownLines(const MachineDetails &details, const QString &group)
    {
        QStringList result;
        const auto *box = details.findChild<QGroupBox *>(group);
        const auto labels = box->findChildren<QLabel *>();
        const auto values = box->findChildren<QLineEdit *>();
        for (qsizetype i = 0; i < qMin(labels.size(), values.size()); ++i) {
            result.append(labels.at(i)->text() + QLatin1Char(' ') + values.at(i)->text());
        }
        return result;
    }


    /**
     *  \brief Lists the machines of the main window.
     *
     * @param window  main window
     * @return        the names, from top to bottom
     */
    static QStringList loadedNames(const ManagerWindow &window)
    {
        return names(window.findChild<MachineModel *>());
    }


    /**
     *  \brief Triggers an action that asks for a file, and chooses one.
     *
     * @param window  main window
     * @param action  name of the action
     * @param path    file to choose
     */
    static void chooseFile(const ManagerWindow &window, const char *action, const QString &path)
    {
        trigger(window, action);
        auto *dialog = window.findChild<QFileDialog *>();
        QVERIFY(dialog);
        Q_EMIT dialog->fileSelected(path);
        delete dialog;
    }


    /**
     *  \brief Finds a text field of the settings.
     *
     * @param dialog  settings of a server
     * @param name    name of the field
     * @return        the field, or a null pointer if there is none
     */
    static QLineEdit *field(const MachineDialog *dialog, const char *name)
    {
        return dialog->findChild<QLineEdit *>(QLatin1String(name));
    }


    /**
     *  \brief Tells whether an action can be used.
     *
     * @param window  main window
     * @param action  name of the action
     * @return        whether it is enabled
     */
    static bool isEnabled(const ManagerWindow &window, const char *action)
    {
        return window.actionCollection()->action(QLatin1String(action))->isEnabled();
    }


    /**
     *  \brief Triggers an action.
     *
     * @param window  main window
     * @param action  name of the action
     */
    static void trigger(const ManagerWindow &window, const char *action)
    {
        window.actionCollection()->action(QLatin1String(action))->trigger();
    }


    /**
     *  \brief Opens the file of the machines, in the temporary folder.
     *
     * @return  the file
     */
    KSharedConfig::Ptr openConfig() const
    {
        return KSharedConfig::openConfig(m_dir->filePath(QStringLiteral("machines")), KConfig::SimpleConfig);
    }


    std::unique_ptr<QTemporaryDir> m_dir; /*!< Folder of the files, new for each test. */
};


QTEST_MAIN(ManagerWindowTest)

#include "managerwindowtest.moc"

