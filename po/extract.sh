#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Writes all the texts to translate to the file given as argument.
# Needs gettext: called by scripts/translations.sh and by a test, in the container.
set -euo pipefail

output=$(realpath "$1")
cd "$(dirname "$0")/.."

options=(
    --from-code=UTF-8
    --add-location=file
    --package-name=Remora
    --copyright-holder="Thomas Nemeth"
    --msgid-bugs-address=tnemeth@free.fr
    --output="$output"
)

# The functions of KDE: with d for a domain, c for a context, p for a plural
keywords=()
for prefix in i18n xi18n ki18n kxi18n kli18n kxli18n; do
    keywords+=(
        "--keyword=$prefix:1" "--keyword=${prefix}c:1c,2"
        "--keyword=${prefix}p:1,2" "--keyword=${prefix}cp:1c,2,3"
        "--keyword=${prefix}d:2" "--keyword=${prefix}dc:2c,3"
        "--keyword=${prefix}dp:2,3" "--keyword=${prefix}dcp:2c,3,4"
    )
done

rm -f "$output"
find src thirdparty/krdc \( -name "*.cpp" -o -name "*.h" \) -not -path "*/autotests/*" | LC_ALL=C sort \
    | xgettext --language=C++ --kde --files-from=- "${keywords[@]}" "${options[@]}"
find src thirdparty/krdc \( -name "*.ui" -o -name "*.rc" \) | LC_ALL=C sort \
    | xgettext --join-existing --its=po/forms.its --files-from=- "${options[@]}"

# Otherwise, the files would change each time
sed -i '/^"POT-Creation-Date:/d' "$output"
