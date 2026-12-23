#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds the Debian package into dist/ and checks it with lintian.
source "$(dirname "$0")/common.sh"

mkdir -p "$ROOT/dist"
rm -f "$ROOT"/dist/remora*.deb
# dpkg-buildpackage writes to the parent directory, so work on a copy
in_build bash -ec '
    mkdir -p /tmp/work/remora
    tar -C /src -c CMakeLists.txt LICENSES UPSTREAM.md autotests data debian src thirdparty | tar -C /tmp/work/remora -x
    cd /tmp/work/remora
    dpkg-buildpackage --build=binary --no-sign
    cp ../remora_*.deb /src/dist/
    lintian --fail-on error ../remora_*.changes'
cp "$ROOT/scripts/uninstall.sh" "$ROOT/dist/"
ls -l "$ROOT/dist"
