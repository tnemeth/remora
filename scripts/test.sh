#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Runs the tests of the last build.
source "$(dirname "$0")/common.sh"

in_build ctest --test-dir build --output-on-failure --no-tests=error "$@"
