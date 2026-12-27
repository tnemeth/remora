/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    screenshots.cpp
 *  \brief   Program that takes the screenshots of the documentation.
 *
 *           Connects to the test server, with invented servers, history and passwords. See
 *           scripts/screenshots.sh.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-27
 */

// Not a test: makes the images of README.md. Started by scripts/screenshots.sh, in a container
// with an empty home folder, as it writes invented servers in the settings of the user.

#include "savedpasswords.h"
#include "settings.h"
#include "ui/forgetdialog.h"
#include "ui/historydialog.h"
#include "ui/machinedialog.h"
#include "ui/managerwindow.h"
#include "ui/quickconnectdialog.h"
#include "ui/sessionbar.h"
#include "ui/sessionwindow.h"

#include <KAboutData>
#include <KActionCollection>
#include <KColorScheme>
#include <KIconTheme>
#include <KLocalizedString>
#include <KMessageDialog>
#include <KPasswordDialog>
#include <KStyleManager>

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QEventLoop>
#include <QFile>
#include <QLineEdit>
#include <QPixmap>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeWidget>

#include <chrono>

using namespace std::chrono_literals;

/*! Longest time to wait for the session. */
static constexpr std::chrono::milliseconds ConnectionTimeout = 60s;
/*! Time for the programs of the remote desktop to start, after the connection. */
static constexpr std::chrono::milliseconds DesktopDelay = 10s;
/*! Time for a window to be drawn. */
static constexpr std::chrono::milliseconds WindowDelay = 500ms;

/**
 *  \brief Ids of the servers that the images show.
 */
struct Servers {
    QString accounting; /*!< The only one that exists: the test server. */
    QString purchasing; /*!< Has settings to show.                      */
};


/**
 *  \brief Waits while the windows go on working.
 *
 * @param duration  time to wait
 */
static void waitFor(std::chrono::milliseconds duration)
{
    QEventLoop loop;
    QTimer::singleShot(duration, &loop, &QEventLoop::quit);
    loop.exec();
}


/**
 *  \brief Adds a server to the list.
 *
 * @param store     list of the servers
 * @param group     group of the server
 * @param name      name of the server
 * @param url       protocol, address and account
 * @param settings  settings that are not at their default
 * @return          the id of the server
 */
static QString add(MachineStore &store, const QString &group, const QString &name, const QUrl &url, const MachineFile::Settings &settings = {})
{
    Machine machine;
    machine.name = name;
    machine.group = group;
    machine.protocol = url.scheme();
    machine.address = url.host();
    machine.account = url.userName();
    return store.add(machine, settings);
}


/**
 *  \brief Fills the list of the servers.
 *
 * @return  the servers that the images show
 */
static Servers inventServers()
{
    const QString office = QStringLiteral("Office");
    const QString technical = QStringLiteral("Technical");
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);

    MachineStore store(MachineStore::defaultConfig());
    Servers servers;
    servers.accounting = add(store, office, QStringLiteral("Accounting"), QUrl(QStringLiteral("rdp://alice@accounting.example.org")));
    servers.purchasing = add(store,
                             office,
                             QStringLiteral("Purchasing"),
                             QUrl(QStringLiteral("rdp://alice@purchasing.example.org")),
                             {
                                 {QStringLiteral("dont_copy_passwords"), QStringLiteral("true")},
                                 {QStringLiteral("shareMedia"), documents},
                                 {QStringLiteral("sharePrinters"), QStringLiteral("true")},
                             });
    add(store, office, QStringLiteral("Reception"), QUrl(QStringLiteral("vnc://reception.example.org")));
    add(store, technical, QStringLiteral("Build machine"), QUrl(QStringLiteral("vnc://build.example.org")));
    add(store, technical, QStringLiteral("Database"), QUrl(QStringLiteral("rdp://admin@database.example.org")));
    add(store, technical, QStringLiteral("Workshop screen"), QUrl(QStringLiteral("vnc://workshop.example.org")));
    return servers;
}


/**
 *  \brief Writes the file of ConnectionHistory, which can only add connections that happen now.
 *
 * @param server  id of the server with a history
 */
static void inventHistory(const QString &server)
{
    struct Entry {
        int daysAgo;
        QTime start;
        std::chrono::minutes duration;
        QString result;
        QString reason;
    };
    const QString user = QStringLiteral("user");
    const QList<Entry> entries{
        {.daysAgo = 9, .start = QTime(8, 58), .duration = 213min, .result = user, .reason = {}},
        {.daysAgo = 8, .start = QTime(9, 4), .duration = 1min, .result = QStringLiteral("failed"), .reason = QStringLiteral("Server not responding")},
        {.daysAgo = 8, .start = QTime(9, 31), .duration = 187min, .result = user, .reason = {}},
        {.daysAgo = 6, .start = QTime(14, 2), .duration = 96min, .result = QStringLiteral("ended"), .reason = QStringLiteral("Network connection interrupted")},
        {.daysAgo = 6, .start = QTime(15, 41), .duration = 122min, .result = user, .reason = {}},
        {.daysAgo = 2, .start = QTime(9, 0), .duration = 451min, .result = user, .reason = {}},
        {.daysAgo = 1, .start = QTime(13, 30), .duration = 45min, .result = user, .reason = {}},
    };

    const KSharedConfig::Ptr config = ConnectionHistory::defaultConfig();
    KConfigGroup group = config->group(server);
    int number = 0;
    for (const Entry &entry : entries) {
        const QDateTime start = QDateTime(QDate::currentDate().addDays(-entry.daysAgo), entry.start).toUTC();
        const QDateTime end = start.addDuration(entry.duration);
        group.writeEntry(QString::number(++number), QStringList{start.toString(Qt::ISODate), end.toString(Qt::ISODate), entry.result, entry.reason});
    }
    config->sync();
}


/**
 *  \brief Adds passwords and certificates to the lists.
 *
 *      Only their names: nothing is in the keychain, and the certificates are empty files.
 *
 * @return  whether the files are written
 */
static bool inventSecrets()
{
    SavedPasswords::add(QStringLiteral("rdp://alice@accounting.example.org"));
    SavedPasswords::add(QStringLiteral("rdp://alice@purchasing.example.org"));
    SavedPasswords::add(QStringLiteral("GATEWAYrdp://alice@purchasing.example.org/gateway.example.org"));
    SavedPasswords::add(QStringLiteral("SSHTUNNELrdp://admin@database.example.org"));

    // That of the test server is added when connecting to it
    const QDir data(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    for (const char *name : {"freerdp/server/purchasing.example.org_3389.pem", "vnc/server/build.example.org_5900.pem"}) {
        const QString path = data.filePath(QLatin1String(name));
        QFile file(path);
        if (!QDir().mkpath(QFileInfo(path).path()) || !file.open(QIODevice::WriteOnly)) {
            qWarning("Cannot write %s", qPrintable(path));
            return false;
        }
    }
    return true;
}


/**
 *  \brief Finds the window of the session.
 *
 * @return  the window, or a null pointer if there is none
 */
static SessionWindow *sessionWindow()
{
    const QWidgetList windows = QApplication::topLevelWidgets();
    for (QWidget *window : windows) {
        if (auto *session = qobject_cast<SessionWindow *>(window)) {
            return session;
        }
    }
    return nullptr;
}


/**
 *  \brief Waits for the session, and answers as the user would.
 *
 * @return  the window, or a null pointer if the session does not start
 */
static SessionWindow *waitForSession()
{
    QElapsedTimer timer;
    timer.start();
    while (!timer.hasExpired(ConnectionTimeout.count())) {
        waitFor(100ms);
        SessionWindow *session = sessionWindow();
        if (!session || !session->view()) {
            break;
        }
        if (session->view()->connection()->status() == RemoteConnection::Connected) {
            return session;
        }
        if (auto *certificate = session->findChild<KMessageDialog *>(); certificate && certificate->isVisible()) {
            certificate->setDontAskAgainChecked(true);
            certificate->done(KMessageDialog::PrimaryAction);
        }
        if (auto *login = session->findChild<KPasswordDialog *>(); login && login->isVisible()) {
            login->setPassword(QStringLiteral("alice-test")); // Public, see docker/test-servers/Dockerfile
            static_cast<QDialog *>(login)->accept();
        }
    }
    qWarning("No session with the test server");
    return nullptr;
}


/**
 *  \brief Opens a page of the settings. The pages have no names in the code: finds one by its
 *         title.
 *
 * @param dialog  settings of a server
 * @param title   title of the page
 * @return        whether the page exists
 */
static bool showPage(const MachineDialog *dialog, const QString &title)
{
    const auto views = dialog->findChildren<QAbstractItemView *>();
    for (QAbstractItemView *view : views) {
        if (!view->isVisible() || !view->model()) {
            continue;
        }
        const QModelIndexList found = view->model()->match(view->model()->index(0, 0), Qt::DisplayRole, title, 1, Qt::MatchExactly);
        if (!found.isEmpty()) {
            view->setCurrentIndex(found.first());
            return true;
        }
    }
    qWarning("No page %s", qPrintable(title));
    return false;
}


/**
 *  \brief Writes the images to a folder.
 */
class Photographer
{
public:
    /**
     *  \brief Prepares to write images.
     *
     * @param folder  folder that exists
     */
    explicit Photographer(const QString &folder)
        : m_folder(folder)
    {
    }


    /**
     *  \brief Writes the image of a window, without the title bar, which the desktop adds.
     *
     * @param window  window to show
     * @param name    name of the image, without extension
     * @return        whether the image is written
     */
    bool save(QWidget *window, const QString &name) const
    {
        waitFor(WindowDelay);
        const QString path = m_folder.filePath(name + QLatin1String(".png"));
        if (!window->grab().save(path, "PNG")) {
            qWarning("Cannot write %s", qPrintable(path));
            return false;
        }
        qInfo("%s: %dx%d", qPrintable(path), window->width(), window->height());
        return true;
    }


    /**
     *  \brief Opens the dialog of an action, writes its image, then closes it.
     *
     * @tparam Dialog   class of the dialog
     * @tparam Prepare  type of the function
     * @param manager   main window
     * @param action    name of the action
     * @param name      name of the image, without extension
     * @param prepare   changes the dialog before the image, and returns whether it is ready
     * @return          whether the image is written
     */
    template<typename Dialog, typename Prepare>
    bool saveDialog(const ManagerWindow &manager, const char *action, const QString &name, Prepare prepare) const
    {
        manager.actionCollection()->action(QLatin1String(action))->trigger();
        waitFor(WindowDelay);
        auto *dialog = manager.findChild<Dialog *>();
        if (!dialog) {
            qWarning("No window for %s", action);
            return false;
        }
        const bool saved = prepare(dialog) && save(dialog, name);
        static_cast<QDialog *>(dialog)->reject();
        waitFor(WindowDelay);
        return saved;
    }


private:
    QDir m_folder; /*!< Folder of the images. */
};


/**
 *  \brief Takes all the images.
 *
 * @param photographer  writes the images
 * @param servers       servers to show
 * @return              whether all the images are written
 */
static bool takeAll(const Photographer &photographer, const Servers &servers)
{
    ManagerWindow manager;
    manager.show();
    manager.connectToServer(QStringLiteral("Accounting"));
    SessionWindow *session = waitForSession();
    if (!session) {
        return false;
    }
    waitFor(DesktopDelay);

    // The bar opens when the mouse enters it
    auto *bar = session->findChild<SessionBar *>();
    const QPointF position = bar->rect().center();
    QEnterEvent enter(position, bar->mapTo(session, position), bar->mapToGlobal(position));
    QApplication::sendEvent(bar, &enter);
    bool saved = photographer.save(session, QStringLiteral("session"));

    manager.present(servers.accounting);
    saved = photographer.save(&manager, QStringLiteral("main-window")) && saved;

    saved = photographer.saveDialog<HistoryDialog>(manager,
                                                   "show_history",
                                                   QStringLiteral("history"),
                                                   [](HistoryDialog *) {
                                                       return true;
                                                   })
        && saved;
    saved = photographer.saveDialog<QuickConnectDialog>(manager,
                                                        "quick_connect",
                                                        QStringLiteral("quick-connect"),
                                                        [](const QuickConnectDialog *dialog) {
                                                            dialog->findChild<QLineEdit *>(QStringLiteral("quickAddress"))
                                                                ->setText(QStringLiteral("rdp://alice@archive.example.org:3390"));
                                                            return true;
                                                        })
        && saved;
    saved = photographer.saveDialog<ForgetDialog>(manager,
                                                  "forget",
                                                  QStringLiteral("forget"),
                                                  [](const ForgetDialog *dialog) {
                                                      dialog->findChild<QTreeWidget *>()->topLevelItem(0)->setCheckState(0, Qt::Checked);
                                                      return true;
                                                  })
        && saved;

    manager.present(servers.purchasing);
    saved = photographer.saveDialog<MachineDialog>(manager,
                                                   "configure_machine",
                                                   QStringLiteral("shares"),
                                                   [](const MachineDialog *dialog) {
                                                       return showPage(dialog, QStringLiteral("Shares"));
                                                   })
        && saved;

    session->endSession();
    waitFor(WindowDelay);
    return saved;
}


/**
 *  \brief Prepares the style and the invented data, then takes the images.
 *
 * @param argc  number of arguments
 * @param argv  arguments: the folder of the images
 * @retval 0    all the images are written
 * @retval 1    an image is missing, or the data cannot be prepared
 * @retval 2    the folder is not given
 */
int main(int argc, char *argv[])
{
    KIconTheme::initTheme();
    QApplication app(argc, argv);
    const QStringList arguments = QApplication::arguments();
    if (arguments.size() != 2) {
        qWarning("Usage: %s FOLDER", argv[0]);
        return 2;
    }

    // As in main.cpp, then the font and the colors that Plasma has by default
    KStyleManager::initStyle();
    QApplication::setFont(QFont(QStringLiteral("Noto Sans"), 10));
    QApplication::setPalette(KColorScheme::createApplicationPalette(KSharedConfig::openConfig()));
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("remora"));
    KLocalizedString::setLanguages({QStringLiteral("en_US")});
    KAboutData::setApplicationData(KAboutData(QStringLiteral("remora"), QStringLiteral("Remora"), QStringLiteral("0")));
    QApplication::setQuitOnLastWindowClosed(false);
    Settings::setWalletSupport(false); // There is no keychain in the container

    if (!MachineStore(MachineStore::defaultConfig()).machines().isEmpty()) {
        qWarning("This user already has servers: use an empty home folder");
        return 1;
    }
    const Servers servers = inventServers();
    inventHistory(servers.accounting);
    if (!inventSecrets()) {
        return 1;
    }
    return takeAll(Photographer(arguments.last()), servers) ? 0 : 1;
}

