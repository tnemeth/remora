#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Installs, starts and removes the package in a fresh container, next to krdc.
# lintian has already checked the content of its files, in package.sh.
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

    for path in applications/remora.desktop icons/hicolor/scalable/apps/remora.svg \
        metainfo/io.github.tnemeth.remora.metainfo.xml man/man1/remora.1.gz \
        locale/fr/LC_MESSAGES/remora.mo man/fr/man1/remora.1.gz; do
        [ -s "/usr/share/$path" ] || { echo "FAILED: missing file: /usr/share/$path"; exit 1; }
    done
    grep -qx "Icon=remora" /usr/share/applications/remora.desktop || { echo "FAILED: the menu entry has another icon"; exit 1; }
    grep -qx "Exec=remora" /usr/share/applications/remora.desktop || { echo "FAILED: the menu entry has another command"; exit 1; }
    echo "OK: menu entry, icon, description, manual page and translations"

    export QT_QPA_PLATFORM=offscreen
    remora --version
    status=0
    timeout 5 remora || status=$?
    # timeout returns 124 when the application was still running
    [ "$status" -eq 124 ] || { echo "FAILED: remora stopped with status $status"; exit 1; }
    echo "OK: starts and keeps running"

    dpkg -L remora | while read -r path; do [ -d "$path" ] || echo "$path"; done >/tmp/files
    data="$HOME/.config/remorarc $HOME/.config/remoramachinesrc $HOME/.config/remora/file
        $HOME/.cache/remora/file $HOME/.local/share/remora/file
        $HOME/.local/state/remorastaterc $HOME/.local/state/remorahistoryrc"
    other=$HOME/.config/krdcrc
    for path in $data $other; do
        mkdir -p "$(dirname "$path")"
        echo "[Test]" >>"$path"
    done
    verify_data() { # kept or deleted
        for path in $data; do
            if [ -e "$path" ]; then found=kept; else found=deleted; fi
            [ "$found" = "$1" ] || { echo "FAILED: $found: $path"; exit 1; }
        done
        [ -e "$other" ] || { echo "FAILED: deleted, but not from Remora: $other"; exit 1; }
    }
    verify_removed() {
        while read -r path; do
            [ ! -e "$path" ] || { echo "FAILED: left behind: $path"; exit 1; }
        done </tmp/files
    }

    # The container has no sudo, and nobody to answer apt
    sudo() { "$@" -y </dev/null; }
    export -f sudo
    uninstall() { # The answers, then the options
        printf "$1" | /dist/uninstall.sh "${@:2}" >/tmp/uninstall.log 2>&1 || { tail -30 /tmp/uninstall.log; echo "FAILED: uninstall.sh ${*:2}"; exit 1; }
    }

    uninstall ""
    verify_removed
    verify_data kept
    echo "OK: uninstall.sh removes the package and keeps the data"

    apt-get install -y -qq --no-install-recommends /dist/remora_*.deb >/tmp/apt.log 2>&1 || { tail -30 /tmp/apt.log; exit 1; }
    uninstall "n\nn\n" --data # Keeps the passwords, then the files
    verify_removed
    verify_data kept
    uninstall "y\n" --data # Without the package, only asks about the files
    verify_data deleted
    echo "OK: uninstall.sh --data deletes the data only if the user agrees"'
