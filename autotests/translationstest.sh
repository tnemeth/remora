#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Checks the translation files of the source folder given as argument.
set -euo pipefail

cd "$1"
folder=$(mktemp -d)
trap 'rm -rf "$folder"' EXIT
status=0

for file in po/*/remora.po; do
    # The variables such as %1, and the keys of the menus and buttons
    if ! msgfmt --check-format --check-accelerators="&" --output-file=/dev/null "$file"; then
        echo "FAILED: $file is not valid"
        status=1
    fi
done

# The languages that must have all the texts of the program
po/extract.sh "$folder/remora.pot"
for language in fr; do
    if ! msgcmp "po/$language/remora.po" "$folder/remora.pot"; then
        echo "FAILED: po/$language/remora.po is not complete: run scripts/translations.sh, then translate"
        status=1
    fi
done
exit "$status"
