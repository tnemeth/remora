# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: BSD-2-Clause

add_library(remora_model STATIC
    model/connectionhistory.cpp
    model/connectionhistory.h
    model/machine.cpp
    model/machine.h
    model/machinefile.cpp
    model/machinefile.h
    model/machinestore.cpp
    model/machinestore.h
)
target_include_directories(remora_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(remora_model PUBLIC
    Qt6::Core
    KF6::ConfigCore
)

add_library(remora_ui STATIC
    ui/advancedform.cpp
    ui/advancedform.h
    ui/disconnectedpage.cpp
    ui/disconnectedpage.h
    ui/displayform.cpp
    ui/displayform.h
    ui/edgescroller.cpp
    ui/edgescroller.h
    ui/filesaccountdialog.cpp
    ui/filesaccountdialog.h
    ui/forgetdialog.cpp
    ui/forgetdialog.h
    ui/formsummary.cpp
    ui/formsummary.h
    ui/historydialog.cpp
    ui/historydialog.h
    ui/inputform.cpp
    ui/inputform.h
    ui/machinedetails.cpp
    ui/machinedetails.h
    ui/machinedialog.cpp
    ui/machinedialog.h
    ui/machinelist.cpp
    ui/machinelist.h
    ui/machinemodel.cpp
    ui/machinemodel.h
    ui/managerwindow.cpp
    ui/managerwindow.h
    ui/problemlist.cpp
    ui/problemlist.h
    ui/protocolicon.cpp
    ui/protocolicon.h
    ui/questions.cpp
    ui/questions.h
    ui/quickconnectdialog.cpp
    ui/quickconnectdialog.h
    ui/rememberedcertificates.cpp
    ui/rememberedcertificates.h
    ui/remotefiles.cpp
    ui/remotefiles.h
    ui/restoredialog.cpp
    ui/restoredialog.h
    ui/securityform.cpp
    ui/securityform.h
    ui/serversecrets.cpp
    ui/serversecrets.h
    ui/serverwatch.cpp
    ui/serverwatch.h
    ui/sessionbar.cpp
    ui/sessionbar.h
    ui/sessionwindow.cpp
    ui/sessionwindow.h
    ui/sharedfolderdialog.cpp
    ui/sharedfolderdialog.h
    ui/sharesform.cpp
    ui/sharesform.h
    ui/wrappedtext.cpp
    ui/wrappedtext.h
    ui/zoommenu.cpp
    ui/zoommenu.h
    # Also part of the plugins, which the window cannot link to
    ${PROJECT_SOURCE_DIR}/thirdparty/krdc/rdp/rdpkeyboard.cpp
    ${PROJECT_SOURCE_DIR}/thirdparty/krdc/rdp/sharedfolderfield.cpp
    ${PROJECT_SOURCE_DIR}/thirdparty/krdc/vnc/vncclientcertificate.cpp
)
target_compile_definitions(remora_ui PRIVATE
    TRANSLATION_DOMAIN="remora"
    # The RDP plugin can share removable drives, so offer them
    HAVE_RDPDR_HOTPLUG
)
target_include_directories(remora_ui
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE
        ${PROJECT_SOURCE_DIR}/thirdparty/krdc/rdp
        ${PROJECT_SOURCE_DIR}/thirdparty/krdc/vnc
)
# Only for the numbers of the keyboard layouts. SYSTEM hides the warnings of these headers.
target_include_directories(remora_ui SYSTEM PRIVATE ${FreeRDP_INCLUDE_DIR} ${WinPR_INCLUDE_DIR})
target_link_libraries(remora_ui PUBLIC
    Qt6::Network
    Qt6::Widgets
    KF6::ConfigWidgets
    KF6::CoreAddons
    KF6::I18n
    KF6::WidgetsAddons
    KF6::XmlGui
    krdccore
    remora_model
    PRIVATE
        KF6::KIOGui
        OpenSSL::Crypto
)
# KDE Frameworks 6 still looks for this prefix
qt_add_resources(remora_ui "remora_ui_resources"
    PREFIX "/kxmlgui5/remora"
    BASE ui
    FILES ui/remoraui.rc
)

add_executable(remora app/main.cpp)
target_compile_definitions(remora PRIVATE
    KRDC_VERSION="${KRDC_VERSION}"
    REMORA_VERSION="${PROJECT_VERSION}"
    TRANSLATION_DOMAIN="remora"
)
target_link_libraries(remora PRIVATE
    remora_ui
    Qt6::DBus
    KF6::ColorScheme
    KF6::CoreAddons
    KF6::Crash
    KF6::DBusAddons
    KF6::IconThemes
)
# krdccore is installed apart from the system libraries
set_target_properties(remora PROPERTIES
    INSTALL_RPATH ${KDE_INSTALL_FULL_LIBDIR}/remora
    INSTALL_RPATH_USE_LINK_PATH FALSE
)
install(TARGETS remora ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
