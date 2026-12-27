# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

include(ECMAddTests)

set(KRDC_TESTS_DIR ${PROJECT_SOURCE_DIR}/thirdparty/krdc/autotests)
ecm_add_test(managerwindowtest.cpp
    ${KRDC_TESTS_DIR}/testcertificates.cpp
    TEST_NAME managerwindowtest
    LINK_LIBRARIES remora_ui KF6::CoreAddons Qt6::Test OpenSSL::Crypto
)
target_include_directories(managerwindowtest PRIVATE ${KRDC_TESTS_DIR})
set_tests_properties(managerwindowtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

ecm_add_test(connectionhistorytest.cpp
    TEST_NAME connectionhistorytest
    LINK_LIBRARIES remora_model Qt6::Test
)

ecm_add_test(machinefiletest.cpp
    TEST_NAME machinefiletest
    LINK_LIBRARIES remora_model Qt6::Test
)

ecm_add_test(machinestoretest.cpp
    TEST_NAME machinestoretest
    LINK_LIBRARIES remora_model Qt6::Test
)

ecm_add_test(savedpasswordstest.cpp
    TEST_NAME savedpasswordstest
    LINK_LIBRARIES krdccore Qt6::Test
)

# Uses the fake servers of the engine's tests
find_package(PkgConfig REQUIRED)
pkg_check_modules(VNCSERVER REQUIRED IMPORTED_TARGET libvncserver)
ecm_add_test(sessionwindowtest.cpp
    ${KRDC_TESTS_DIR}/fakevencryptserver.cpp
    ${KRDC_TESTS_DIR}/fakevncserver.cpp
    ${KRDC_TESTS_DIR}/testcertificates.cpp
    TEST_NAME sessionwindowtest
    LINK_LIBRARIES remora_ui Qt6::Network Qt6::Test PkgConfig::VNCSERVER OpenSSL::SSL OpenSSL::Crypto Threads::Threads
)
kde_target_enable_exceptions(sessionwindowtest PRIVATE)
target_include_directories(sessionwindowtest PRIVATE ${KRDC_TESTS_DIR})
# Loaded by path, so the test uses this build's plugins and not installed ones
target_compile_definitions(sessionwindowtest PRIVATE
    RDP_PLUGIN_FILE="$<TARGET_FILE:krdc_rdpplugin>"
    VNC_PLUGIN_FILE="$<TARGET_FILE:krdc_vncplugin>"
)
add_dependencies(sessionwindowtest krdc_rdpplugin krdc_vncplugin)
set_tests_properties(sessionwindowtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

ecm_add_test(layouttest.cpp
    ${KRDC_TESTS_DIR}/fakevncserver.cpp
    TEST_NAME layouttest
    LINK_LIBRARIES remora_ui Qt6::Network Qt6::Test PkgConfig::VNCSERVER
)
target_include_directories(layouttest PRIVATE ${KRDC_TESTS_DIR})
target_compile_definitions(layouttest PRIVATE
    VNC_PLUGIN_FILE="$<TARGET_FILE:krdc_vncplugin>"
    TRANSLATIONS_DIR="${PROJECT_BINARY_DIR}/locale"
)
add_dependencies(layouttest krdc_vncplugin pofiles)
# gettext translates nothing in the C.UTF-8 locale, the only one of the container: give it another name
file(COPY /usr/lib/locale/C.utf8/ DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/locales/en_US.UTF-8)
set_tests_properties(layouttest PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;LOCPATH=${CMAKE_CURRENT_BINARY_DIR}/locales;LC_ALL=en_US.UTF-8"
)

# Not a test: only compiled by scripts/screenshots.sh
add_executable(screenshots EXCLUDE_FROM_ALL screenshots.cpp)
target_link_libraries(screenshots PRIVATE remora_ui KF6::ColorScheme KF6::IconThemes)
add_dependencies(screenshots krdc_rdpplugin krdc_vncplugin)

add_test(NAME translationstest COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/translationstest.sh ${PROJECT_SOURCE_DIR})

# They can write to the same settings file: never at the same time
set_tests_properties(layouttest managerwindowtest savedpasswordstest sessionwindowtest PROPERTIES RESOURCE_LOCK settings)
