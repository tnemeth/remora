#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Compiles the application into build/.
source "$(dirname "$0")/common.sh"

in_build sh -c '
    cmake -S . -B build -G Ninja \
        -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        -DCMAKE_CXX_COMPILER_LAUNCHER=ccache &&
    cmake --build build --parallel "$JOBS"'
