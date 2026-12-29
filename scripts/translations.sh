#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Brings the texts of the program into the translation files, po/<language>/remora.po.
# With the code of a language, such as "fr", also creates its file.
source "$(dirname "$0")/common.sh"

in_build bash -euc '
    texts=/tmp/remora.pot
    podir=/tmp ./Messages.sh
    # Otherwise, the files would change each time
    sed -i "/^\"POT-Creation-Date:/d" "$texts"
    for language in "$@"; do
        if [ ! -e "po/$language/remora.po" ]; then
            mkdir -p "po/$language"
            msginit --no-translator --locale="$language" --input="$texts" --output-file="po/$language/remora.po"
        fi
    done
    for file in po/*/remora.po; do
        # A text that changed keeps its old translation, marked "fuzzy": it is not used until reviewed
        msgmerge --quiet --update --backup=none --previous "$file" "$texts"
        msgattrib --no-obsolete --output-file="$file" "$file"
        printf "%s: " "$file"
        msgfmt --check-format --check-accelerators="&" --statistics --output-file=/dev/null "$file"
    done' translations "$@"
