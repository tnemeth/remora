#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Looks for mistakes in the code with clang-tidy and clazy, from the last build.
# Checks src/ and autotests/, or the folders given as arguments. The result is in dist/analysis.log.
source "$(dirname "$0")/common.sh"

if [ ! -f "$ROOT/build/compile_commands.json" ]; then
    echo "Nothing compiled: run scripts/build.sh first." >&2
    exit 1
fi
[ "$#" -gt 0 ] || set -- src autotests

docker build --quiet --build-arg "BUILD_IMAGE=$BUILD_IMAGE" --tag remora-analysis "$ROOT/docker/analysis" >/dev/null
BUILD_IMAGE=remora-analysis

mkdir -p "$ROOT/dist"
in_build bash -euc '
    # screenshots.cpp is not part of a normal build
    find "$@" -name "*.cpp" -not -name screenshots.cpp | LC_ALL=C sort >/tmp/files
    echo "Files to check: $(wc -l </tmp/files)"
    # The build uses GCC: Clang does not know all of its warnings
    status=0
    echo "== clang-tidy"
    xargs --max-procs="$JOBS" --max-args=1 \
        clang-tidy -p build --quiet --extra-arg=-Wno-unknown-warning-option </tmp/files 2>&1 || status=1
    echo "== clazy"
    xargs --max-procs="$JOBS" --max-args=1 \
        clazy-standalone -p build --checks=level0,level1 --extra-arg=-Wno-unknown-warning-option </tmp/files 2>&1 || status=1
    exit "$status"' analyze "$@" >"$ROOT/dist/analysis.log" || echo "Some files could not be checked: see the log." >&2

echo "Warnings by check:"
grep -oE "(warning|error): .*\[[^]]+\]$" "$ROOT/dist/analysis.log" | grep -oE "\[[^]]+\]$" | sort | uniq -c | sort -rn || true
echo "Whole output: $ROOT/dist/analysis.log"
