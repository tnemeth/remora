# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

include(ECMAddTests)

ecm_add_test(managerwindowtest.cpp
    TEST_NAME managerwindowtest
    LINK_LIBRARIES remora_ui KF6::CoreAddons Qt6::Test
)
set_tests_properties(managerwindowtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
