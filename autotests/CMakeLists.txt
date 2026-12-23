# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

include(ECMAddTests)

ecm_add_test(managerwindowtest.cpp
    TEST_NAME managerwindowtest
    LINK_LIBRARIES remora_ui KF6::CoreAddons Qt6::Test
)
set_tests_properties(managerwindowtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

ecm_add_test(savedpasswordstest.cpp
    TEST_NAME savedpasswordstest
    LINK_LIBRARIES krdccore Qt6::Test
)

# Uses the fake server of the KRDC tests
find_package(PkgConfig REQUIRED)
pkg_check_modules(VNCSERVER REQUIRED IMPORTED_TARGET libvncserver)
set(KRDC_TESTS_DIR ${PROJECT_SOURCE_DIR}/thirdparty/krdc/autotests)
ecm_add_test(sessionwindowtest.cpp ${KRDC_TESTS_DIR}/fakevncserver.cpp
    TEST_NAME sessionwindowtest
    LINK_LIBRARIES remora_ui Qt6::Network Qt6::Test PkgConfig::VNCSERVER
)
target_include_directories(sessionwindowtest PRIVATE ${KRDC_TESTS_DIR})
# Loaded by path, so the test uses this build's plugin and not an installed one
target_compile_definitions(sessionwindowtest PRIVATE VNC_PLUGIN_FILE="$<TARGET_FILE:krdc_vncplugin>")
add_dependencies(sessionwindowtest krdc_vncplugin)
set_tests_properties(sessionwindowtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
