#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Removes build outputs. With --all, also the test settings, servers and Docker images.
source "$(dirname "$0")/common.sh"

rm -rf "$ROOT/build" "$ROOT/dist" "$ROOT/.cache"
if [ "${1:-}" = --all ]; then
    rm -rf "$ROOT/.run-home"
    "$ROOT/scripts/test-servers.sh" stop
    for image in "$RUN_IMAGE" "$BUILD_IMAGE" "$TEST_PREFIX-rdp" "$TEST_PREFIX-vnc"; do
        if docker image inspect "$image" >/dev/null 2>&1; then
            docker image rm "$image"
        fi
    done
fi
