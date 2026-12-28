include(ECMAddTests)

find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)

# krdc_add_test(<name> <sources>...): <name>.cpp is added to the sources.
function(krdc_add_test name)
    ecm_add_test(${name}.cpp ${ARGN}
        TEST_NAME ${name}
        LINK_LIBRARIES Qt::Test krdccore
        ENVIRONMENT QT_QPA_PLATFORM=offscreen
    )
endfunction()

krdc_add_test(keyboardcapturetest)
krdc_add_test(typetexttest)

# Qt's offscreen clipboard always returns ownsClipboard() == false, which RemoteConnection's echo/loop checks rely on.
find_program(XVFB_RUN xvfb-run)
find_program(XAUTH xauth)
if(XVFB_RUN AND XAUTH)
    execute_process(COMMAND ${XVFB_RUN} --help OUTPUT_VARIABLE _xvfb_run_help ERROR_QUIET)
    if(_xvfb_run_help MATCHES "--auto-display")
        set(_xvfb_run_args -d -w 0)
    else()
        # Remora: Debian's xvfb-run does not list --auto-display
        set(_xvfb_run_args -a)
    endif()
    add_executable(clipboardtest clipboardtest.cpp)
    ecm_mark_as_test(clipboardtest)
    target_link_libraries(clipboardtest PRIVATE Qt::Test krdccore)
    add_test(NAME clipboardtest COMMAND ${XVFB_RUN} ${_xvfb_run_args} $<TARGET_FILE:clipboardtest>)
endif()

# The fake server needs libssh built with WITH_SERVER (the flatpak turns it off)
if(LIBSSH_FOUND AND EXISTS "${LIBSSH_INCLUDE_DIR}/libssh/server.h")
    krdc_add_test(sshtunneltest fakesshserver.cpp)
    target_include_directories(sshtunneltest PRIVATE ${LIBSSH_INCLUDE_DIR})
    target_link_libraries(sshtunneltest Qt::Network ${LIBSSH_LIBRARIES} ${CMAKE_DL_LIBS})
endif()

if(WITH_RDP)
    set(rdp_plugin_tests rdpfiletest rdphostsettingstest)
    krdc_add_test(rdpfiletest)
    krdc_add_test(rdphostsettingstest)

    # Creates the fake server's certificate
    find_package(OpenSSL 3)
    set_package_properties(OpenSSL PROPERTIES
        PURPOSE "Tests of RDP connections"
        TYPE OPTIONAL
    )
    if(OpenSSL_FOUND)
        # Remora: the check against a chosen certificate authority
        krdc_add_test(rdpcertificatetest ../rdp/rdpcertificate.cpp testcertificates.cpp)
        target_include_directories(rdpcertificatetest PRIVATE ../rdp)
        target_link_libraries(rdpcertificatetest Qt::Network OpenSSL::Crypto)

        foreach(test rdpconnectiontest rdpinputtest rdpkeyboardtest)
            list(APPEND rdp_plugin_tests ${test})
            krdc_add_test(${test} fakerdpserver.cpp)
            target_include_directories(${test} PRIVATE ${FreeRDP_INCLUDE_DIR} ${WinPR_INCLUDE_DIR})
            target_link_libraries(${test} Qt::Network freerdp winpr OpenSSL::Crypto)
        endforeach()
        # Remora: the test replaces a function that the plugin calls
        set_target_properties(rdpconnectiontest PROPERTIES ENABLE_EXPORTS ON)
        target_link_libraries(rdpconnectiontest ${CMAKE_DL_LIBS})

        target_sources(rdpconnectiontest PRIVATE fakerdpgateway.cpp testcertificates.cpp)

        find_package(FreeRDP-Server 3.27)
        set_package_properties(FreeRDP-Server PROPERTIES
            PURPOSE "Tests of RDP clipboard, display resize and drive channels"
            TYPE OPTIONAL
        )
        if(FreeRDP-Server_FOUND)
            # Remora: rdpsharedfoldertest
            foreach(test rdpclipboardtest rdpdisplaytest rdpsharedfoldertest)
                list(APPEND rdp_plugin_tests ${test})
                krdc_add_test(${test} fakerdpserver.cpp)
                target_compile_definitions(${test} PRIVATE HAVE_FREERDP_SERVER)
                target_include_directories(${test} PRIVATE ${FreeRDP_INCLUDE_DIR} ${WinPR_INCLUDE_DIR})
                target_link_libraries(${test} Qt::Network freerdp freerdp-server winpr OpenSSL::Crypto)
            endforeach()
            # Remora: the test replaces functions of CUPS
            set_target_properties(rdpsharedfoldertest PROPERTIES ENABLE_EXPORTS ON)
        endif()
    endif()

    foreach(test ${rdp_plugin_tests})
        # Loaded by path, so the test uses this build's plugin and not an installed one.
        target_compile_definitions(${test} PRIVATE RDP_PLUGIN_FILE="$<TARGET_FILE:krdc_rdpplugin>")
        add_dependencies(${test} krdc_rdpplugin)
    endforeach()
endif()

if(WITH_SPICE)
    krdc_add_test(spicefiletest)
    # Loaded by path, so the test uses this build's plugin and not an installed one.
    target_compile_definitions(spicefiletest PRIVATE SPICE_PLUGIN_FILE="$<TARGET_FILE:krdc_spiceplugin>")
    add_dependencies(spicefiletest krdc_spiceplugin)

    pkg_check_modules(SPICESERVER spice-server QUIET IMPORTED_TARGET)
    if(SPICESERVER_FOUND)
        krdc_add_test(spiceconnectiontest fakespiceserver.cpp)
        target_link_libraries(spiceconnectiontest Qt::Network PkgConfig::SPICESERVER)
        # Loaded by path, so the test uses this build's plugin and not an installed one.
        target_compile_definitions(spiceconnectiontest PRIVATE SPICE_PLUGIN_FILE="$<TARGET_FILE:krdc_spiceplugin>")
        add_dependencies(spiceconnectiontest krdc_spiceplugin)
    endif()
endif()

if(WITH_VNC)
    pkg_check_modules(VNCSERVER libvncserver QUIET IMPORTED_TARGET)
    if(VNCSERVER_FOUND)
        krdc_add_test(vnctest fakevncserver.cpp)
        target_link_libraries(vnctest Qt::Network Qt::GuiPrivate PkgConfig::VNCSERVER)
        # Loaded by path, so the test uses this build's plugin and not an installed one.
        target_compile_definitions(vnctest PRIVATE VNC_PLUGIN_FILE="$<TARGET_FILE:krdc_vncplugin>" SUPPORT_DESKTOP_RESIZE=${SUPPORT_DESKTOP_RESIZE})
        add_dependencies(vnctest krdc_vncplugin)
    endif()

    # Remora: encryption with certificates, which libvncserver does not offer
    krdc_add_test(vncencryptiontest fakevencryptserver.cpp testcertificates.cpp)
    kde_target_enable_exceptions(vncencryptiontest PRIVATE)
    target_link_libraries(vncencryptiontest Qt::Network OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
    target_compile_definitions(vncencryptiontest PRIVATE VNC_PLUGIN_FILE="$<TARGET_FILE:krdc_vncplugin>")
    add_dependencies(vncencryptiontest krdc_vncplugin)
endif()

# Remora: certificates of servers behind an SSH tunnel
if(TARGET sshtunneltest AND TARGET rdpconnectiontest AND TARGET vncencryptiontest)
    krdc_add_test(tunnelcertificatetest fakerdpserver.cpp fakesshserver.cpp fakevencryptserver.cpp testcertificates.cpp)
    kde_target_enable_exceptions(tunnelcertificatetest PRIVATE)
    target_include_directories(tunnelcertificatetest PRIVATE ${FreeRDP_INCLUDE_DIR} ${WinPR_INCLUDE_DIR} ${LIBSSH_INCLUDE_DIR})
    target_link_libraries(tunnelcertificatetest
        Qt::Network freerdp winpr OpenSSL::SSL OpenSSL::Crypto Threads::Threads ${LIBSSH_LIBRARIES} ${CMAKE_DL_LIBS}
    )
    target_compile_definitions(tunnelcertificatetest PRIVATE
        RDP_PLUGIN_FILE="$<TARGET_FILE:krdc_rdpplugin>"
        VNC_PLUGIN_FILE="$<TARGET_FILE:krdc_vncplugin>"
    )
    add_dependencies(tunnelcertificatetest krdc_rdpplugin krdc_vncplugin)
endif()

# On other platforms, QtKeychain doesn't use D-Bus and would open the user's keychain. Before 0.16, it can't be told to use KWallet.
if(UNIX AND NOT APPLE AND TARGET vnctest AND Qt6Keychain_VERSION VERSION_GREATER_EQUAL 0.16)
    find_program(DBUS_RUN_SESSION dbus-run-session)
    if(TARGET Qt6::DBus AND DBUS_RUN_SESSION)
        # Remora: with fakevencryptserver and testcertificates, for the key of a client certificate
        krdc_add_test(savedpasswordtest fakekwallet.cpp fakevencryptserver.cpp fakevncserver.cpp testcertificates.cpp)
        kde_target_enable_exceptions(savedpasswordtest PRIVATE)
        target_link_libraries(savedpasswordtest
            Qt::DBus Qt::Network Qt6Keychain::Qt6Keychain PkgConfig::VNCSERVER OpenSSL::SSL OpenSSL::Crypto Threads::Threads
        )
        target_compile_definitions(savedpasswordtest PRIVATE
            DBUS_RUN_SESSION="${DBUS_RUN_SESSION}"
            PRIVATE_BUS_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/privatebus.conf"
            VNC_PLUGIN_FILE="$<TARGET_FILE:krdc_vncplugin>"
        )
        add_dependencies(savedpasswordtest krdc_vncplugin)
        if(TARGET rdpconnectiontest)
            # Remora: with fakeproxy
            target_sources(savedpasswordtest PRIVATE fakeproxy.cpp fakerdpgateway.cpp fakerdpserver.cpp)
            target_include_directories(savedpasswordtest PRIVATE ${FreeRDP_INCLUDE_DIR} ${WinPR_INCLUDE_DIR})
            target_link_libraries(savedpasswordtest freerdp winpr OpenSSL::Crypto)
            target_compile_definitions(savedpasswordtest PRIVATE HAVE_RDP RDP_PLUGIN_FILE="$<TARGET_FILE:krdc_rdpplugin>")
            add_dependencies(savedpasswordtest krdc_rdpplugin)
        endif()
        if(TARGET spiceconnectiontest)
            target_sources(savedpasswordtest PRIVATE fakespiceserver.cpp)
            target_link_libraries(savedpasswordtest PkgConfig::SPICESERVER)
            target_compile_definitions(savedpasswordtest PRIVATE HAVE_SPICE SPICE_PLUGIN_FILE="$<TARGET_FILE:krdc_spiceplugin>")
            add_dependencies(savedpasswordtest krdc_spiceplugin)
        endif()
    endif()
endif()
