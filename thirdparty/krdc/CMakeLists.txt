# Builds the engine imported from KRDC. Adapted from KRDC's own top-level
# CMakeLists.txt: all credit for it goes to the KRDC authors.

# The application links to krdccore from another directory
set(CMAKE_FIND_PACKAGE_TARGETS_GLOBAL TRUE)
list(PREPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules)

include(ECMSetupVersion)
include(ECMQtDeclareLoggingCategory)
include(ECMDeprecationSettings)

find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Core DBus Gui Network WaylandClient Widgets)
if (Qt6Gui_VERSION VERSION_GREATER_EQUAL "6.10.0")
    find_package(Qt6GuiPrivate ${QT_MIN_VERSION} REQUIRED NO_MODULE)
endif()
set(HAVE_WAYLAND TRUE)

find_package(Qt6Keychain 0.15.0 REQUIRED)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS
    Completion
    Config
    CoreAddons
    GuiAddons
    I18n
    KCMUtils
    KIO
    Solid
    WidgetsAddons
    WindowSystem
    XmlGui
)
find_package(KF6Screen 6.0.0 REQUIRED)
find_package(LibSSH REQUIRED)
find_package(OpenSSL 3 REQUIRED)
find_package(Threads REQUIRED)

find_package(FreeRDP 3.27 REQUIRED)
find_package(WinPR 3.27 REQUIRED)
find_package(FreeRDP-Client 3.27 REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(VNCCLIENT REQUIRED IMPORTED_TARGET libvncclient>=0.9.15)
# libvncclient must use it too: Remora reads the server certificate from its TLS session
pkg_check_modules(GNUTLS REQUIRED IMPORTED_TARGET gnutls>=3.6)
set(SUPPORT_UTF8_CLIPBOARD 1)
set(SUPPORT_DESKTOP_RESIZE 1)

# Version of the KRDC development branch the code comes from
ecm_setup_version(27.03.70
    VARIABLE_PREFIX KRDC
    SOVERSION 7
)
# Shown in the About dialog
set(KRDC_VERSION ${KRDC_VERSION} PARENT_SCOPE)

ecm_set_disabled_deprecation_versions(QT 6.8
    KF 6.12
)

# Installed apart from the system libraries, so the plugins need its path
set(REMORA_PRIVATE_LIBDIR ${KDE_INSTALL_LIBDIR}/remora)
set(CMAKE_INSTALL_RPATH ${KDE_INSTALL_FULL_LIBDIR}/remora)
# Otherwise the folder of Debian's Kerberos development files is added
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH FALSE)

add_subdirectory(core)
add_subdirectory(rdp)
add_subdirectory(vnc)

if (BUILD_TESTING)
    set(WITH_RDP TRUE)
    set(WITH_VNC TRUE)
    add_subdirectory(autotests)

    # KRDC skips tests silently when one of their dependencies is missing
    foreach (test
        clipboardtest
        keyboardcapturetest
        rdpcertificatetest
        rdpclipboardtest
        rdpconnectiontest
        rdpdisplaytest
        rdpfiletest
        rdphostsettingstest
        rdpinputtest
        rdpkeyboardtest
        rdpsharedfoldertest
        sshtunneltest
        tunnelcertificatetest
        typetexttest
        vncencryptiontest
        vnctest
    )
        if (NOT TARGET ${test})
            message(FATAL_ERROR "The dependencies of ${test} are missing")
        endif()
    endforeach()
endif()
