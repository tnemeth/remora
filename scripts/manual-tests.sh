#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Compiles, runs the tests affected by the changes, then creates the package.
# Only shows the results and the problems. The whole output is in dist/manual-tests.log.

log=dist/manual-tests.log
mkdir -p dist

# The commands of the compiler contain words such as "error" in their options
commands='^\[[0-9]+/[0-9]+\]|ccache |^cd '
results='error:|warning:|CMake (Error|Warning)|FAIL|Failed|Passed|tests passed|Actual|Expected|Loc:'
results+='|needs (a |[0-9])| leaves | covers |\.deb'

(./scripts/build.sh && ./scripts/test.sh --changed && ./scripts/package.sh) 2>&1 \
    | tee "$log" \
    | grep --line-buffered -vE "$commands" \
    | grep --line-buffered -E "$results"
status=${PIPESTATUS[0]}

if [ "$status" -eq 0 ]; then
    echo "OK. Whole output: $log"
else
    echo "FAILED (code $status). End of $log:" >&2
    tail -n 20 "$log" >&2
fi
exit "$status"
