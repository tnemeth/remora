# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

cmake_minimum_required(VERSION 3.24)
project(remora VERSION 0.2.0 LANGUAGES C CXX)

set(QT_MIN_VERSION 6.6.0)
set(KF_MIN_VERSION 6.25.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)

find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Core DBus Gui Network Widgets)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS
    ColorScheme
    Config
    ConfigWidgets
    CoreAddons
    Crash
    DBusAddons
    I18n
    IconThemes
    KIO
    WidgetsAddons
    XmlGui
)

find_package(OpenSSL 3 REQUIRED)
find_package(FreeRDP 3.27 REQUIRED)
find_package(WinPR 3.27 REQUIRED)

add_subdirectory(thirdparty/krdc)
add_subdirectory(src)
if (BUILD_TESTING)
    find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
    add_subdirectory(autotests)
endif()

install(PROGRAMS data/remora.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES data/remora.svg DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)
install(FILES data/io.github.tnemeth.remora.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES data/remora.1 DESTINATION ${KDE_INSTALL_MANDIR}/man1)
install(FILES data/remora.fr.1 DESTINATION ${KDE_INSTALL_MANDIR}/fr/man1 RENAME remora.1)
ki18n_install(po)

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
