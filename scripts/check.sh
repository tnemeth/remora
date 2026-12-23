#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Installs, starts and removes the package in a fresh container, next to krdc.
source "$(dirname "$0")/common.sh"

docker run --rm \
    --memory "$BUILD_MEMORY" --memory-swap "$BUILD_MEMORY" \
    --volume "$ROOT/dist:/dist:ro" \
    "$BASE_IMAGE" bash -ec '
    export DEBIAN_FRONTEND=noninteractive LANG=C.UTF-8
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends krdc /dist/remora_*.deb >/tmp/apt.log 2>&1 || { tail -30 /tmp/apt.log; exit 1; }
    echo "OK: installed next to krdc"

    plugins=$(dpkg -L remora | grep "/remora/remora_.*plugin\.so$")
    [ "$(echo "$plugins" | wc -l)" -eq 2 ] || { echo "FAILED: expected two plugins, found: $plugins"; exit 1; }
    for plugin in $plugins; do
        ! ldd "$plugin" | grep "not found" || { echo "FAILED: missing library for $plugin"; exit 1; }
    done
    echo "OK: the plugins find their libraries"

    export QT_QPA_PLATFORM=offscreen
    remora --version
    status=0
    timeout 5 remora || status=$?
    # timeout returns 124 when the application was still running
    [ "$status" -eq 124 ] || { echo "FAILED: remora stopped with status $status"; exit 1; }
    echo "OK: starts and keeps running"

    dpkg -L remora | while read -r path; do [ -d "$path" ] || echo "$path"; done >/tmp/files
    apt-get purge -y -qq remora >/dev/null
    while read -r path; do
        [ ! -e "$path" ] || { echo "FAILED: left behind: $path"; exit 1; }
    done </tmp/files
    echo "OK: removed completely"'
