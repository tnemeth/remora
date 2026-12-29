#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds the Debian package into dist/ and checks it with lintian.
# With --full, also builds and runs the tests.
source "$(dirname "$0")/common.sh"

options=nocheck
case "${1:-}" in
"") ;;
--full) options= ;;
*)
    echo "Usage: $0 [--full]" >&2
    exit 2
    ;;
esac

mkdir -p "$ROOT/dist"
rm -f "$ROOT"/dist/remora*.deb
# dpkg-buildpackage writes to the parent directory, so work on a copy
in_build bash -ec '
    mkdir -p /tmp/work/remora
    tar -C /src -c CMakeLists.txt LICENSES Messages.sh UPSTREAM.md autotests data debian po src thirdparty | tar -C /tmp/work/remora -x
    cd /tmp/work/remora
    export DEB_BUILD_OPTIONS="$DEB_BUILD_OPTIONS $1"
    # Read by CMake. The cache is kept between two packages.
    export CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache
    dpkg-buildpackage --build=binary --no-sign
    cp ../remora_*.deb /src/dist/
    lintian --fail-on error ../remora_*.changes' package "$options"
cp "$ROOT/scripts/uninstall.sh" "$ROOT/dist/"
ls -l "$ROOT/dist"
if [ "$options" = nocheck ]; then
    echo "The tests were not run: use --full to include them."
fi
