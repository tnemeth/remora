add_library(krdc_vncplugin MODULE)
target_compile_definitions(krdc_vncplugin PRIVATE TRANSLATION_DOMAIN=\"remora\")

target_sources(krdc_vncplugin PRIVATE
    vnchostsettingsdialog.cpp
    vnchostsettings.cpp
    vncclientthread.cpp
    vncclientcertificate.cpp
    vncconnection.cpp
    vncservercertificate.cpp
    vncviewfactory.cpp
    vncview.cpp
)

ecm_qt_declare_logging_category(krdc_vncplugin
    HEADER krdc_debug.h
    IDENTIFIER KRDC
    CATEGORY_NAME KRDC
)

ki18n_wrap_ui(krdc_vncplugin
    vncpreferences.ui
)

target_link_libraries(krdc_vncplugin
    Qt::Core
    KF6::ConfigCore
    KF6::CoreAddons
    KF6::KCMUtils
    Qt::Gui
    PkgConfig::VNCCLIENT
    PkgConfig::GNUTLS
    OpenSSL::Crypto
    krdccore
)

target_compile_definitions(krdc_vncplugin PRIVATE SUPPORT_UTF8_CLIPBOARD=${SUPPORT_UTF8_CLIPBOARD} SUPPORT_DESKTOP_RESIZE=${SUPPORT_DESKTOP_RESIZE})

if(HAIKU)
    target_link_libraries(krdc_vncplugin network)
endif()

add_library(kcm_krdc_vncplugin)
target_compile_definitions(kcm_krdc_vncplugin PRIVATE TRANSLATION_DOMAIN=\"remora\" SUPPORT_DESKTOP_RESIZE=${SUPPORT_DESKTOP_RESIZE})

target_sources(kcm_krdc_vncplugin PRIVATE
    vncpreferences.cpp
)

target_link_libraries(kcm_krdc_vncplugin
    Qt::Core
    KF6::ConfigCore
    KF6::CoreAddons
    KF6::KCMUtils
    KF6::XmlGui
    Qt::Gui
    krdccore
)

add_dependencies(kcm_krdc_vncplugin krdc_vncplugin)

# Remora: own plugin name and folder, KRDC's settings module is not installed
set_target_properties(krdc_vncplugin PROPERTIES OUTPUT_NAME remora_vncplugin)
install(TARGETS krdc_vncplugin DESTINATION ${KDE_INSTALL_PLUGINDIR}/remora)
