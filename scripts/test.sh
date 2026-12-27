#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Runs the tests of the last build.
# With --changed, only those whose programs changed since they last passed.
# Other options are given to ctest.
source "$(dirname "$0")/common.sh"

if [ "$#" -gt 0 ] && [ "$1" != --changed ]; then
    in_build ctest --test-dir build --output-on-failure --no-tests=error "$@"
    exit
fi

# build/passed/ keeps, for each test, a checksum of what it ran when it last passed.
in_build bash -euc '
    # Everything a test depends on: its declaration, its program, the library and
    # the plugins of the engine, the translations, and the packages of the image.
    fingerprint() {
        local program=build/bin/$1 plugin
        {
            grep -rhF --include=CTestTestfile.cmake "(\"$1\" " build | sed "s/_BACKTRACE_TRIPLES.*//"
            sha256sum /var/lib/dpkg/status
            if [ -f "$program" ]; then
                sha256sum "$program"
                if readelf -d "$program" | grep -q libremora_krdccore; then
                    sha256sum build/bin/libremora_krdccore.so.*
                fi
                for plugin in build/bin/remora_*plugin.so; do
                    # The program holds this name in UTF-16
                    if tr -d "\0" <"$program" | grep -qaF "${plugin##*/}"; then
                        sha256sum "$plugin"
                    fi
                done
                if tr -d "\0" <"$program" | grep -qaF /build/locale; then
                    find build/locale -name "*.mo" -exec sha256sum {} +
                fi
            else
                date +%s%N # A script, which reads the sources: always run it
            fi
        } | sha256sum
    }

    mkdir -p build/passed
    names=$(ctest --test-dir build --show-only | sed -n "s/^ *Test *#[0-9]*: *//p")
    if [ -z "$names" ]; then
        echo "FAILED: no test found. Run scripts/build.sh first." >&2
        exit 1
    fi
    declare -A fingerprints=()
    skipped=0
    for name in $names; do
        current=$(fingerprint "$name")
        if [ "$1" = --changed ] && [ -f "build/passed/$name" ] && [ "$(<"build/passed/$name")" = "$current" ]; then
            skipped=$((skipped + 1))
        else
            fingerprints[$name]=$current
        fi
    done
    if [ "$skipped" -gt 0 ]; then
        echo "Tests skipped, unchanged since they last passed: $skipped"
    fi
    if [ "${#fingerprints[@]}" -eq 0 ]; then
        exit 0
    fi

    failed=build/Testing/Temporary/LastTestsFailed.log
    rm -f "$failed"
    selection=$(IFS="|"; echo "${!fingerprints[*]}")
    status=0
    # The tests mostly wait: run them together
    ctest --test-dir build --output-on-failure --no-tests=error \
        --parallel "$JOBS" --tests-regex "^($selection)\$" || status=$?
    # With 8, ctest finished and lists the failed tests. Otherwise it was stopped.
    if [ "$status" -eq 0 ] || { [ "$status" -eq 8 ] && [ -f "$failed" ]; }; then
        for name in "${!fingerprints[@]}"; do
            if [ "$status" -ne 0 ] && grep -qx "[0-9]*:$name" "$failed"; then
                rm -f "build/passed/$name"
            else
                echo "${fingerprints[$name]}" >"build/passed/$name"
            fi
        done
    fi
    exit "$status"' test "${1:-}"
