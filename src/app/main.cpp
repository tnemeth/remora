/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "ui/managerwindow.h"

#include <KAboutData>
#include <KCrash>
#include <KIconTheme>
#include <KLocalizedString>
#include <KStyleManager>

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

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
    about.setDesktopFileName(QStringLiteral("remora"));
    about.setBugAddress(QByteArrayLiteral("tnemeth@free.fr"));
    KAboutData::setApplicationData(about);
    KCrash::initialize();
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("preferences-desktop-remote-desktop")));

    QCommandLineParser parser;
    about.setupCommandLine(&parser);
    parser.process(app);
    about.processCommandLine(&parser);

    // KMainWindow deletes itself on close
    auto *window = new ManagerWindow;
    window->show();

    return QApplication::exec();
}
