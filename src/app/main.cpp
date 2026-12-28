/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    main.cpp
 *  \brief   Entry point of Remora: command line, single instance and D-Bus commands.
 *
 *           Only one Remora manages the servers at a time. A second one sends its command line
 *           to the first one, then exits. The options that delete something do their work
 *           without showing any window, and print the result.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "savedpasswords.h"
#include "ui/managerwindow.h"
#include "ui/rememberedcertificates.h"

#include <KAboutData>
#include <KCrash>
#include <KDBusService>
#include <KIconTheme>
#include <KLocalizedString>
#include <KStyleManager>

#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QIcon>

#include <algorithm>
#include <cstdio>

/*! The name that KDBusService gives to the program, from its domain. */
static constexpr char DBusService[] = "io.github.tnemeth.remora";
/*! D-Bus path of the Commands object. */
static constexpr char CommandsPath[] = "/Commands";
/*! D-Bus interface of the Commands object. */
static constexpr char CommandsInterface[] = "io.github.tnemeth.remora.Commands";


/**
 *  \brief What another Remora can ask on D-Bus, when its command line needs an answer to print.
 */
class Commands : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.tnemeth.remora.Commands")


public:
    /**
     *  \brief Creates the object that answers the commands.
     *
     * @param window  main window, which does the work and must live longer than this object
     */
    explicit Commands(ManagerWindow &window)
        : m_window(window)
    {
    }


public Q_SLOTS:
    /**
     *  \brief Deletes a server from the list.
     *
     * @param name  name of the server
     * @return      the error to print, or an empty text if the server is deleted
     */
    QString deleteServer(const QString &name)
    {
        return m_window.deleteServer(name);
    }


private:
    ManagerWindow &m_window; /*!< Main window, which does the work. */
};


namespace
{
/**
 *  \brief Adds the authors of the connection engine to the About dialog.
 *
 *      Names, roles and copyrights come from KRDC's own About dialog and file headers.
 *
 * @param about  description of the application to complete
 */
void addKrdcCredits(KAboutData &about)
{
    const QString krdcUrl = QStringLiteral("https://invent.kde.org/network/krdc");

    about.setCopyrightStatement(
        i18n("© 2026, Thomas Nemeth\n"
             "\n"
             "Connection engine from KRDC:\n"
             "© 2007-2016, Urs Wolfer\n"
             "© 2001-2003, Tim Jansen\n"
             "© 2002-2003, Arend van Beelen jr.\n"
             "© 2000-2002, Const Kaplinsky\n"
             "© 2000, Tridia Corporation\n"
             "© 1999, AT&T Laboratories Boston\n"
             "© 1999-2003, Matthew Chapman\n"
             "© 2009, Collabora Ltd"));
    about.setOtherText(
        i18n("The connection engine comes from KRDC, the KDE remote desktop client. "
             "All credit for it goes to the KRDC authors. "
             "Remora is an independent project, not published or endorsed by KDE."));
    about.addComponent(i18n("KRDC"), i18n("RDP and VNC connection engine"), QStringLiteral(KRDC_VERSION), krdcUrl, KAboutLicense::GPL_V2);

    about.addCredit(QStringLiteral("Urs Wolfer"), i18n("KRDC: developer, maintainer"), QStringLiteral("uwolfer@kde.org"));
    about.addCredit(QStringLiteral("Tony Murray"), i18n("KRDC: developer"), QStringLiteral("murraytony@gmail.com"));
    about.addCredit(QStringLiteral("Tim Jansen"), i18n("KRDC: former developer"), QStringLiteral("tim@tjansen.de"));
    about.addCredit(QStringLiteral("Arend van Beelen jr."), i18n("KRDC: initial RDP backend"), QStringLiteral("arend@auton.nl"));
    about.addCredit(QStringLiteral("Brad Hards"), i18n("KRDC: Google Summer of Code 2007 project mentor"), QStringLiteral("bradh@frogmouth.net"));

    const QStringList copyrightHolders{
        QStringLiteral("Fabio Bas"),
        QStringLiteral("Arjen Hiemstra"),
        QStringLiteral("AceLan Kao"),
        QStringLiteral("Rafał Lalik"),
        QStringLiteral("David Redondo"),
        QStringLiteral("Ilya Pominov"),
        QStringLiteral("Klarälvdalens Datakonsult AB (KDAB)"),
    };
    for (const QString &name : copyrightHolders) {
        about.addCredit(name, i18n("KRDC: contributor"));
    }
    about.addCredit(i18n("All other KRDC contributors"), i18n("Listed in UPSTREAM.md and in the KRDC history"), QString(), krdcUrl);
    about.addCredit(i18n("LibVNCServer / LibVNCClient developers"),
                    i18n("VNC client library"),
                    QStringLiteral("libvncserver-common@lists.sf.net"),
                    QStringLiteral("http://libvncserver.sourceforge.net/"));
}


/**
 *  \brief Prints errors, one per line, on the standard error output.
 *
 * @param errors  errors to print, can be empty
 * @return        the exit code of the program
 * @retval 0      there is no error
 * @retval 1      there is at least one error
 */
int reportErrors(const QStringList &errors)
{
    for (const QString &error : errors) {
        std::fprintf(stderr, "%s\n", qPrintable(error));
    }
    return errors.isEmpty() ? 0 : 1;
}


/**
 *  \brief Deletes the remembered certificates of all servers and prints how many.
 *
 * @return  the exit code of the program, see reportErrors()
 */
int forgetCertificates()
{
    const QStringList files = RememberedCertificates::files();
    QStringList errors;
    const QStringList failed = RememberedCertificates::forget(files);
    for (const QString &file : failed) {
        errors.append(i18n("Could not delete %1", file));
    }
    std::printf("%s\n", qPrintable(i18np("%1 certificate forgotten.", "%1 certificates forgotten.", files.size() - failed.size())));
    return reportErrors(errors);
}


/**
 *  \brief Deletes all the passwords saved by Remora and prints how many.
 *
 *      Runs the event loop until the wallet has answered.
 *
 * @return  the exit code of the program, see reportErrors()
 */
int forgetPasswords()
{
    SavedPasswords::forgetAll(qApp, [](const SavedPasswords::Result &result) {
        std::printf("%s\n", qPrintable(i18np("%1 password forgotten.", "%1 passwords forgotten.", result.forgotten)));
        QCoreApplication::exit(reportErrors(result.errors));
    });
    return QApplication::exec();
}


/**
 *  \brief Deletes a server from the list and prints the result.
 *
 *      Asks the Remora that already runs, if any: it has the list in memory, and knows the open
 *      sessions.
 *
 * @param name  name of the server
 * @return      the exit code of the program, see reportErrors()
 */
int deleteServer(const QString &name)
{
    QString error;
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && bus.interface()->isServiceRegistered(QLatin1String(DBusService))) {
        QDBusMessage call = QDBusMessage::createMethodCall(QLatin1String(DBusService),
                                                           QLatin1String(CommandsPath),
                                                           QLatin1String(CommandsInterface),
                                                           QStringLiteral("deleteServer"));
        call << name;
        const QDBusReply<QString> reply = bus.call(call);
        error = reply.isValid() ? reply.value() : reply.error().message();
    } else {
        ManagerWindow window; // Never shown
        error = window.deleteServer(name);
    }
    if (!error.isEmpty()) {
        return reportErrors({error});
    }
    std::printf("%s\n", qPrintable(i18n("Server “%1” deleted.", name)));
    return 0;
}


/**
 *  \brief Does what a command line asks for, from this program or from a later one.
 *
 *      Shows the main window, unless the command line only asks for a connection.
 *
 * @param window         main window, which does the work
 * @param parser         command line, already parsed
 * @param connectOption  the option that gives a server to connect to
 * @param folder         folder where the command was typed, for relative file names
 */
void handleRequest(ManagerWindow &window, const QCommandLineParser &parser, const QCommandLineOption &connectOption, const QString &folder)
{
    const QStringList files = parser.positionalArguments();
    const QString server = parser.value(connectOption);
    if (server.isEmpty()) {
        window.present();
    }
    if (!files.isEmpty()) {
        window.loadFile(QDir(folder).absoluteFilePath(files.first()), server);
    } else if (!server.isEmpty()) {
        window.connectToServer(server);
    }
}
}


/**
 *  \brief Starts Remora, or does what the command line asks for.
 *
 * @param argc  number of arguments
 * @param argv  arguments
 * @return      the exit code of the program
 */
int main(int argc, char *argv[])
{
    KIconTheme::initTheme();
    QApplication app(argc, argv);
    KStyleManager::initStyle();
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("remora"));

    KAboutData about(QStringLiteral("remora"),
                     i18n("Remora"),
                     QStringLiteral(REMORA_VERSION),
                     i18n("Remote desktop manager for RDP and VNC"),
                     KAboutLicense::GPL_V2);
    about.setLicense(KAboutLicense::GPL_V2, KAboutLicense::OrLaterVersions);
    about.addAuthor(QStringLiteral("Thomas Nemeth"), QString(), QStringLiteral("tnemeth@free.fr"));
    addKrdcCredits(about);
    about.setOrganizationDomain(QByteArrayLiteral("tnemeth.github.io")); // For the name on D-Bus
    about.setDesktopFileName(QStringLiteral("remora"));
    about.setHomepage(QStringLiteral("https://github.com/tnemeth/remora"));
    about.setBugAddress(QByteArrayLiteral("tnemeth@free.fr"));
    KAboutData::setApplicationData(about);
    KCrash::initialize();
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("remora")));

    QCommandLineParser parser;
    const QCommandLineOption forgetPasswordsOption(QStringLiteral("forget-passwords"), i18n("Delete all passwords saved by Remora, then exit."));
    const QCommandLineOption forgetCertificatesOption(QStringLiteral("forget-certificates"),
                                                      i18n("Delete all server certificates remembered by Remora, then exit."));
    const QCommandLineOption connectOption(QStringLiteral("connect"),
                                           i18n("Connect to the server with this name or address, without showing the main window."),
                                           i18n("server"));
    const QCommandLineOption deleteOption(QStringLiteral("delete"),
                                          i18n("Delete the server with this name from the list, without asking, then exit."),
                                          i18n("server"));
    parser.addOption(forgetPasswordsOption);
    parser.addOption(forgetCertificatesOption);
    parser.addOption(connectOption);
    parser.addOption(deleteOption);
    parser.addPositionalArgument(QStringLiteral("file"), i18n("A .remora file. Its servers are added to the list."), QStringLiteral("[file]"));
    about.setupCommandLine(&parser);
    parser.process(app);
    about.processCommandLine(&parser);

    // Together, they could seem to forget only the passwords of this server
    if (parser.isSet(deleteOption)
        && (parser.isSet(connectOption) || parser.isSet(forgetPasswordsOption) || parser.isSet(forgetCertificatesOption)
            || !parser.positionalArguments().isEmpty())) {
        return reportErrors({i18n("--delete cannot be used with a file or another option.")});
    }
    if (parser.isSet(forgetPasswordsOption) || parser.isSet(forgetCertificatesOption)) {
        const int certificates = parser.isSet(forgetCertificatesOption) ? forgetCertificates() : 0;
        const int passwords = parser.isSet(forgetPasswordsOption) ? forgetPasswords() : 0;
        return std::max(certificates, passwords);
    }

    const QStringList files = parser.positionalArguments();
    if (files.size() > 1) {
        std::fprintf(stderr, "%s\n", qPrintable(i18n("Only one file can be loaded.")));
        return 1;
    }

    if (parser.isSet(deleteOption)) {
        return deleteServer(parser.value(deleteOption));
    }

    // If Remora already runs, gives it the command line and exits. Without D-Bus, only starts.
    const KDBusService service(KDBusService::Unique | KDBusService::NoExitOnFailure);

    // The main window can be hidden while it still has sessions
    QApplication::setQuitOnLastWindowClosed(false);
    ManagerWindow window;
    Commands commands(window);
    QDBusConnection::sessionBus().registerObject(QLatin1String(CommandsPath), &commands, QDBusConnection::ExportAllSlots);
    QObject::connect(&window, &ManagerWindow::finished, &app, &QCoreApplication::quit);
    QObject::connect(&service, &KDBusService::activateRequested, &window, [&](const QStringList &arguments, const QString &folder) {
        // Already checked by the program that sends it. Empty when it comes from the desktop.
        parser.parse(arguments.isEmpty() ? QStringList{QCoreApplication::applicationName()} : arguments);
        handleRequest(window, parser, connectOption, folder);
    });
    handleRequest(window, parser, connectOption, QDir::currentPath());

    return QApplication::exec();
}


#include "main.moc"

