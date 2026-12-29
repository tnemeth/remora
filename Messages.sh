#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Writes all the texts to translate to $podir/remora.pot.
# The translation server of KDE looks for this name, and gives its own commands in XGETTEXT and
# XGETTEXT_PROGRAM. Without them, as in scripts/translations.sh and in a test, uses gettext directly.
set -euo pipefail

output=$(realpath "${podir:?is the folder where to write remora.pot}")/remora.pot
cd "$(dirname "$0")"

program=${XGETTEXT_PROGRAM:-xgettext}
options=(--from-code=UTF-8)
if [ -n "${XGETTEXT:-}" ]; then
    extract=("$XGETTEXT")
else
    options+=(
        --add-location=file
        --package-name=Remora
        --copyright-holder="Thomas Nemeth"
        --msgid-bugs-address=tnemeth@free.fr
    )
    extract=("$program" --language=C++ --kde)
    # The functions of KDE: with d for a domain, c for a context, p for a plural
    for prefix in i18n xi18n ki18n kxi18n kli18n kxli18n; do
        extract+=(
            "--keyword=$prefix:1" "--keyword=${prefix}c:1c,2"
            "--keyword=${prefix}p:1,2" "--keyword=${prefix}cp:1c,2,3"
            "--keyword=${prefix}d:2" "--keyword=${prefix}dc:2c,3"
            "--keyword=${prefix}dp:2,3" "--keyword=${prefix}dcp:2c,3,4"
        )
    done
fi

rm -f "$output"
{
    find src thirdparty/krdc \( -name "*.cpp" -o -name "*.h" \) -not -path "*/autotests/*"
    # The server of KDE adds the names of the translators in this file
    find . -maxdepth 1 -name rc.cpp
} | LC_ALL=C sort | "${extract[@]}" --files-from=- "${options[@]}" --output="$output"
find src thirdparty/krdc \( -name "*.ui" -o -name "*.rc" \) | LC_ALL=C sort \
    | "$program" --join-existing --its=po/forms.its --files-from=- "${options[@]}" --output="$output"
