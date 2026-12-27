/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "fakevncserver.h"
#include "remoteviewfactory.h"
#include "settings.h"
#include "ui/filesaccountdialog.h"
#include "ui/forgetdialog.h"
#include "ui/historydialog.h"
#include "ui/machinedetails.h"
#include "ui/machinedialog.h"
#include "ui/managerwindow.h"
#include "ui/questions.h"
#include "ui/quickconnectdialog.h"
#include "ui/restoredialog.h"
#include "ui/sessionbar.h"
#include "ui/sessionwindow.h"
#include "ui/sharedfolderdialog.h"

#include <KAboutData>
#include <KConfig>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KMessageWidget>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QGroupBox>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QLocale>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QSet>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <memory>
#include <utility>

static constexpr int Timeout = 20000;

static bool s_longTexts = false;


/** Makes a text of Remora 40 % longer, as a translation can be. */
static const char *translated(const char *domain, const char *text)
{
    const QByteArray original(text);
    if (!s_longTexts || qstrcmp(domain, "remora") != 0 || original.size() < 4) {
        return text;
    }
    const qsizetype extra = original.size() * 2 / 5 + 1;
    static QSet<QByteArray> texts; // KLocalizedString can keep the pointer
    return texts.insert(original + ' ' + QByteArray("words ").repeated(extra / 6 + 1).left(extra).trimmed())->constData();
}


// The program uses these functions instead of those of the KI18n library, which have the same names.
// The texts are then already long when the windows are built, as with a real translation.
KLocalizedString ki18ndc(const char *domain, const char *context, const char *text)
{
    return ki18nc(context, translated(domain, text)).withDomain(domain);
}


KLocalizedString kxi18ndc(const char *domain, const char *context, const char *text)
{
    return kxi18nc(context, translated(domain, text)).withDomain(domain);
}


/** The visible widgets that @p layout arranges. */
static QWidgetList arrangedWidgets(QLayout *layout)
{
    QWidgetList widgets;
    for (int i = 0; i < layout->count(); ++i) {
        QLayoutItem *item = layout->itemAt(i);
        if (QLayout *child = item->layout()) {
            widgets += arrangedWidgets(child);
        } else if (QWidget *widget = item->widget(); widget && widget->isVisible()) {
            widgets.append(widget);
        }
    }
    return widgets;
}


static QString describe(const QWidget *widget)
{
    QString text;
    if (const auto *label = qobject_cast<const QLabel *>(widget)) {
        text = label->text();
    } else if (const auto *button = qobject_cast<const QAbstractButton *>(widget)) {
        text = button->text();
    } else if (const auto *group = qobject_cast<const QGroupBox *>(widget)) {
        text = group->title();
    }
    return QStringLiteral("%1 \"%2\" %3x%4 at %5,%6 \"%7\"")
        .arg(QLatin1String(widget->metaObject()->className()), widget->objectName())
        .arg(widget->width())
        .arg(widget->height())
        .arg(widget->x())
        .arg(widget->y())
        .arg(text.left(60));
}


/** What is wrong with the size of @p widget. Empty if its text is whole. */
static QString cutText(const QWidget *widget)
{
    if (const auto *label = qobject_cast<const QLabel *>(widget); label && !label->text().isEmpty()) {
        if (label->wordWrap()) {
            const int needed = label->heightForWidth(label->width());
            return label->height() < needed ? QStringLiteral("needs a height of %1").arg(needed) : QString();
        }
        const int needed = label->sizeHint().width();
        return label->width() < needed ? QStringLiteral("needs a width of %1").arg(needed) : QString();
    }
    if (qobject_cast<const QAbstractButton *>(widget) || qobject_cast<const QGroupBox *>(widget) || qobject_cast<const QComboBox *>(widget)
        || qobject_cast<const QAbstractSpinBox *>(widget)) {
        const QSize needed = widget->minimumSizeHint();
        if (widget->width() < needed.width() || widget->height() < needed.height()) {
            return QStringLiteral("needs %1x%2").arg(needed.width()).arg(needed.height());
        }
    }
    return {};
}


/** Makes @p window as small as it can be, then looks for widgets that overlap, leave their parent or cut their text. */
static QStringList problems(QWidget *window)
{
    window->resize(1, 1);
    for (int i = 0; i < 5; ++i) { // A layout can ask for another one
        QCoreApplication::processEvents();
    }

    QStringList result;
    QWidgetList parents = window->findChildren<QWidget *>();
    parents.prepend(window);
    for (QWidget *parent : std::as_const(parents)) {
        if (!parent->layout() || (parent != window && !parent->isVisible())) {
            continue;
        }
        const QWidgetList widgets = arrangedWidgets(parent->layout());
        for (qsizetype i = 0; i < widgets.size(); ++i) {
            const QWidget *widget = widgets.at(i);
            if (!parent->rect().contains(widget->geometry())) {
                result.append(QStringLiteral("%1 leaves %2").arg(describe(widget), describe(parent)));
            }
            if (const QString problem = cutText(widget); !problem.isEmpty()) {
                result.append(QStringLiteral("%1 %2").arg(describe(widget), problem));
            }
            for (qsizetype j = i + 1; j < widgets.size(); ++j) {
                if (widget->geometry().intersects(widgets.at(j)->geometry())) {
                    result.append(QStringLiteral("%1 covers %2").arg(describe(widget), describe(widgets.at(j))));
                }
            }
        }
    }
    return result;
}


/** Shows all the problems of @p window. Returns whether there are none. */
static bool isSound(QWidget *window, const char *name)
{
    const QStringList found = problems(window);
    qInfo("%s: at least %dx%d", name, window->width(), window->height());
    for (const QString &problem : found) {
        qWarning("%s: %s", name, qPrintable(problem));
    }
    return found.isEmpty();
}


/** Checks all the windows at their smallest size, also with each translation, the long texts and the large font that some users have. */
class LayoutTest : public QObject
{
    Q_OBJECT


private Q_SLOTS:
    void initTestCase_data()
    {
        QTest::addColumn<QString>("language");
        QTest::addColumn<bool>("longTexts");
        QTest::addColumn<bool>("largeFont");
        QTest::addColumn<bool>("rightToLeft");
        QTest::newRow("English") << QString() << false << false << false;
        const QStringList languages = QDir(QStringLiteral(TRANSLATIONS_DIR)).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        QVERIFY(languages.contains(QLatin1String("fr")));
        for (const QString &language : languages) {
            QTest::newRow(qPrintable(language)) << language << false << false << (QLocale(language).textDirection() == Qt::RightToLeft);
        }
        QTest::newRow("long texts") << QString() << true << false << false;
        QTest::newRow("long texts, large font") << QString() << true << true << false;
        QTest::newRow("long texts, right to left") << QString() << true << false << true;
    }


    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KLocalizedString::addDomainLocaleDir(QByteArrayLiteral("remora"), QStringLiteral(TRANSLATIONS_DIR));
        KAboutData::setApplicationData(KAboutData(QStringLiteral("remora"), QStringLiteral("Remora"), QStringLiteral("0")));
        const auto result = KPluginFactory::instantiatePlugin<RemoteViewFactory>(KPluginMetaData(QStringLiteral(VNC_PLUGIN_FILE)), this);
        QVERIFY2(result, qPrintable(result.errorText));
        m_factory = result.plugin;
        Settings::setWalletSupport(false); // Never use the keychain
        m_font = QApplication::font();
    }


    void init()
    {
        QFETCH_GLOBAL(const QString, language);
        QFETCH_GLOBAL(const bool, longTexts);
        QFETCH_GLOBAL(const bool, largeFont);
        QFETCH_GLOBAL(const bool, rightToLeft);
        s_longTexts = longTexts;
        KLocalizedString::setLanguages({language.isEmpty() ? QStringLiteral("en_US") : language});
        QFont font = m_font;
        if (largeFont) {
            font.setPointSizeF(font.pointSizeF() * 1.5);
        }
        QApplication::setFont(font);
        QApplication::setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);

        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        // Another test can have hidden them
        const auto warnings = Questions::hiddenWarnings();
        for (const Questions::HiddenWarning &warning : warnings) {
            Questions::showAgain(warning);
        }
    }


    void usesTheRightTexts()
    {
        QFETCH_GLOBAL(const QString, language);
        QFETCH_GLOBAL(const bool, longTexts);
        const QuickConnectDialog dialog(QStringList{});
        if (language.isEmpty()) {
            QCOMPARE(dialog.windowTitle(), longTexts ? QStringLiteral("Quick Connect words") : QStringLiteral("Quick Connect"));
        } else {
            QCOMPARE_NE(dialog.windowTitle(), QStringLiteral("Quick Connect"));
        }
    }


    void welcome()
    {
        ManagerWindow window(openConfig());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(isSound(&window, "welcome"));
    }


    void manager()
    {
        {
            MachineStore store(openConfig());
            store.add(example(QStringLiteral("rdp")));
        }
        ManagerWindow window(openConfig());
        const auto *details = window.findChild<MachineDetails *>();
        addIcons(details);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(details->isVisible());
        QVERIFY(isSound(&window, "manager"));
    }


    void preview()
    {
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        MachineDetails details({});
        details.showMachine(example(QStringLiteral("rdp")), config.group(QStringLiteral("host")));
        details.setPreviewVisible(true);
        details.show();
        QVERIFY(QTest::qWaitForWindowExposed(&details));
        QVERIFY(isSound(&details, "preview"));
    }


    void machineDialog_data()
    {
        QTest::addColumn<QString>("protocol");
        QTest::newRow("RDP") << QStringLiteral("rdp");
        QTest::newRow("VNC") << QStringLiteral("vnc");
    }


    void machineDialog()
    {
        QFETCH(const QString, protocol);
        // With as many messages as possible on each page
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup settings = config.group(QStringLiteral("host"));
        settings.writeEntry("requireEncryption", true);
        settings.writeEntry("serverVerification", 2);
        settings.writeEntry("certificateAuthority", "/missing");
        settings.writeEntry("clientCertificate", "/missing");
        settings.writeEntry("useGateway", true);
        settings.writeEntry("useProxy", true);
        settings.writeEntry("use_ssh_tunnel", true);
        Machine machine = example(protocol);
        machine.id = QStringLiteral("id"); // Has more buttons than a new one
        MachineDialog dialog(machine, QStringList{});
        dialog.setConnected(true); // The longest text
        dialog.loadSettings(settings);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        const auto type = [&dialog](const char *field, const QString &text) {
            QTest::keyClicks(dialog.findChild<QLineEdit *>(QLatin1String(field)), text);
        };
        type("uri", QStringLiteral("ssh://server"));
        dialog.findChild<QLineEdit *>(QStringLiteral("name"))->clear();
        type("name", QStringLiteral(" "));
        dialog.findChild<QLineEdit *>(QStringLiteral("address"))->clear();
        type("address", QStringLiteral("server:3389"));
        type("port", QStringLiteral("70000"));

        QAbstractItemView *pages = nullptr;
        const auto views = dialog.findChildren<QAbstractItemView *>();
        for (QAbstractItemView *view : views) {
            if (view->isVisible() && view->model() && view->model()->rowCount() == 6) {
                pages = view;
            }
        }
        QVERIFY(pages);
        bool sound = true;
        for (int row = 0; row < 6; ++row) {
            const QModelIndex index = pages->model()->index(row, 0);
            pages->setCurrentIndex(index);
            const QString name = QStringLiteral("%1 page of %2").arg(index.data().toString(), protocol);
            sound = isSound(&dialog, qPrintable(name)) && sound; // Shows the problems of all the pages
        }
        QVERIFY(sound);
    }


    void quickConnect()
    {
        QuickConnectDialog dialog({QStringLiteral("rdp"), QStringLiteral("vnc")});
        dialog.findChild<QLineEdit *>(QStringLiteral("quickAddress"))->setText(QStringLiteral("vnc://server"));
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QVERIFY(isSound(&dialog, "quick connection"));
    }


    void forget()
    {
        ForgetDialog dialog({QStringLiteral("rdp://alice@server")}, {}, {});
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QVERIFY(isSound(&dialog, "forget"));
    }


    void history()
    {
        ConnectionHistory history(KSharedConfig::openConfig(m_dir->filePath(QStringLiteral("history")), KConfig::SimpleConfig));
        history.fail(QStringLiteral("id"), QDateTime::currentDateTime(), QStringLiteral("Server not found"));
        Machine machine = example(QStringLiteral("rdp"));
        machine.id = QStringLiteral("id");
        HistoryDialog dialog(&history, machine, false); // Has one more line
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        verifyOpensWithLines(dialog, 2);
        QVERIFY(isSound(&dialog, "history"));
    }


    void restore()
    {
        RestoreDialog dialog({Questions::Question::Quit}, {}, {});
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QVERIFY(isSound(&dialog, "restore"));
    }


    void sharedFolder()
    {
        SharedFolderDialog dialog(QString(), QString{});
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        verifyOpensWithLines(dialog, 1);
        QVERIFY(isSound(&dialog, "shared folder"));
        dialog.findChild<QComboBox *>(QStringLiteral("sharedFolder"))->setProperty("folder", QStringLiteral("DynamicDrives"));
        QVERIFY(isSound(&dialog, "shared drives"));
        verifyIsNarrow(dialog);
    }


    void filesAccount()
    {
        FilesAccountDialog dialog(QStringLiteral("a-long-server-name.department.example.org"), QStringLiteral("alice"));
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        verifyOpensWithLines(dialog, 2);
        QVERIFY(isSound(&dialog, "files account"));
        verifyIsNarrow(dialog);
    }


    void session()
    {
        FakeVncServer server;
        KConfig config(QString(), KConfig::SimpleConfig); // In memory
        KConfigGroup settings = config.group(QStringLiteral("host"));
        settings.writeEntry("autoReconnect", true); // For the countdown and its buttons
        const QUrl url(QStringLiteral("vnc://127.0.0.1:%1").arg(server.serverPort()));
        const QPointer<SessionWindow> window = new SessionWindow(m_factory, url, settings);
        addIcons(window->findChild<SessionBar *>());
        window->open();
        QTRY_VERIFY_WITH_TIMEOUT(window->view() && window->view()->connection()->status() == RemoteConnection::Connected, Timeout);
        QTRY_VERIFY(window->findChild<KMessageWidget *>()->isVisible()); // Not encrypted
        verifyButtonsAreAtTheEnd(window->findChild<KMessageWidget *>(QStringLiteral("securityWarning")));
        const bool warningSound = isSound(window, "session with a warning");
        Q_EMIT window->view()->connection()->gatewayMessage(QStringLiteral("The gateway restarts at noon.\nSave your work before, then wait for ten minutes."));
        const bool messageSound = isSound(window, "session with a message from the gateway");

        Q_EMIT window->view()->connection()->connectionError(ConnectionError::create(ConnectionError::Stage::ConnectionLost));
        QTRY_VERIFY(!window->view());
        QTRY_VERIFY(window->centralWidget()->findChild<KMessageWidget *>()->isVisible());
        const bool errorSound = isSound(window, "session with an error");
        window->centralWidget()->findChild<QPushButton *>(QStringLiteral("showDetails"))->click();
        const bool detailsSound = isSound(window, "session with the details of an error");
        QVERIFY(!window->view()); // Not reconnected in the meantime
        window->close();
        QTRY_VERIFY(!window);
        QVERIFY(warningSound && messageSound && errorSound && detailsSound);
    }


private:
    /** The explanation of @p dialog must not wrap when it opens, unless it is long or translated. */
    static void verifyOpensWithLines(const QDialog &dialog, int lines)
    {
        QFETCH_GLOBAL(const QString, language);
        QFETCH_GLOBAL(const bool, longTexts);
        const auto labels = dialog.findChildren<QLabel *>();
        for (const QLabel *label : labels) {
            if (label->wordWrap() && !longTexts && language.isEmpty()) {
                QVERIFY(label->heightForWidth(label->width()) < (lines + 1) * label->fontMetrics().lineSpacing());
            }
        }
        QVERIFY(dialog.width() < 130 * dialog.fontMetrics().averageCharWidth());
    }


    /** Whatever the length of its text, @p dialog must not become wide. */
    static void verifyIsNarrow(const QDialog &dialog)
    {
        QFETCH_GLOBAL(const QString, language);
        // The average is the one of the Latin letters: those of other scripts can be wider
        const int characters = language.isEmpty() ? 80 : 100;
        QVERIFY(dialog.width() < characters * dialog.fontMetrics().averageCharWidth());
    }


    /** The buttons of @p message must be on the right, or on the left in a right-to-left language. */
    static void verifyButtonsAreAtTheEnd(const KMessageWidget *message)
    {
        QFETCH_GLOBAL(const bool, rightToLeft);
        const auto buttons = message->findChildren<QToolButton *>();
        QCOMPARE(buttons.size(), 2); // One hides the warning for good, the other one closes it
        for (const QToolButton *button : buttons) {
            QTRY_COMPARE(button->geometry().center().x() < message->width() / 2, rightToLeft);
        }
    }


    /** The tests can run without an icon theme. Qt always shows the text of a button without icon. */
    static void addIcons(const QWidget *parent)
    {
        QPixmap icon(16, 16);
        icon.fill(Qt::black);
        const auto buttons = parent->findChildren<QToolButton *>();
        for (const QToolButton *button : buttons) {
            if (QAction *action = button->defaultAction()) {
                action->setIcon(icon);
            }
        }
    }


    static Machine example(const QString &protocol)
    {
        Machine machine;
        machine.name = QStringLiteral("Server");
        machine.protocol = protocol;
        machine.address = QStringLiteral("192.0.2.1");
        return machine;
    }


    KSharedConfig::Ptr openConfig() const
    {
        return KSharedConfig::openConfig(m_dir->filePath(QStringLiteral("machines")), KConfig::SimpleConfig);
    }


    RemoteViewFactory *m_factory = nullptr;
    QFont m_font;
    std::unique_ptr<QTemporaryDir> m_dir;
};


QTEST_MAIN(LayoutTest)

#include "layouttest.moc"

