#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Removes Remora from the machine where the package was installed.
# With --data, also deletes its passwords, settings and cache. Standalone: copied to dist/.
set -euo pipefail

# Before removing the package: only Remora knows its keychain entries
if [ "${1:-}" = --data ] && command -v remora >/dev/null; then
    read -r -p "Forget the passwords saved by Remora? [y/N] " answer
    if [ "$answer" = y ] && ! remora --forget-passwords; then
        echo "Some passwords are still in the keychain. Nothing was removed." >&2
        exit 1
    fi
fi

if dpkg-query -W -f='${db:Status-Status}' remora >/dev/null 2>&1; then
    # apt lists the packages it will remove and asks for confirmation
    sudo apt-get purge --autoremove remora
else
    echo "The remora package is not installed."
fi

if [ "${1:-}" = --data ]; then
    config=${XDG_CONFIG_HOME:-$HOME/.config}
    cache=${XDG_CACHE_HOME:-$HOME/.cache}
    data=${XDG_DATA_HOME:-$HOME/.local/share}
    state=${XDG_STATE_HOME:-$HOME/.local/state}
    found=()
    for path in "$config/remorarc" "$config/remoramachinesrc" "$config/remora" "$cache/remora" "$data/remora" \
        "$state/remorastaterc" "$state/remorahistoryrc"; do
        [ -e "$path" ] && found+=("$path")
    done
    if [ "${#found[@]}" -eq 0 ]; then
        echo "No Remora data found."
        exit 0
    fi
    printf '%s\n' "These files will be deleted:" "${found[@]}"
    read -r -p "Delete them? [y/N] " answer
    if [ "$answer" = y ]; then
        rm -rf -- "${found[@]}"
    fi
fi
