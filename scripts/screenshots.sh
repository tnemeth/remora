#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Makes the images of README.md again, in doc/screenshots/. Needs the package in dist/.
# The servers they show are invented, except one: a test server, started for this only.
# Only shows the steps and the results. The whole output is in dist/screenshots.log.
source "$(dirname "$0")/common.sh"

NAME=remora-screenshots
SERVER=$NAME-server
log=$ROOT/dist/screenshots.log
images=$ROOT/doc/screenshots

if ! compgen -G "$ROOT/dist/remora_*.deb" >/dev/null; then
    echo "Missing package: run scripts/package.sh first." >&2
    exit 1
fi

clean_up() {
    docker rm --force "$NAME" "$SERVER" >/dev/null 2>&1 || true
    docker network rm "$NAME" >/dev/null 2>&1 || true
}
trap clean_up EXIT
clean_up # What an interrupted run left

: >"$log"
step() { # The text to show, then the command
    echo "$1..."
    if ! "${@:2}" >>"$log" 2>&1; then
        echo "FAILED. End of $log:" >&2
        tail -n 25 "$log" >&2
        exit 1
    fi
}

compile() {
    "$ROOT/scripts/build.sh" && in_build cmake --build build --parallel "$JOBS" --target screenshots
}

build_images() {
    # The first one has the style and the icons of KDE
    docker build \
        --build-arg "BASE_IMAGE=$BASE_IMAGE" \
        --file "$ROOT/docker/Dockerfile" \
        --target run \
        --tag "$RUN_IMAGE" \
        "$ROOT/dist" &&
    docker build \
        --build-arg "BASE_IMAGE=$BASE_IMAGE" \
        --target rdp \
        --tag "$TEST_PREFIX-rdp" \
        "$ROOT/docker/test-servers"
}

start_server() {
    # Apart from the other networks. The alias is the address that the images show.
    docker network create --internal "$NAME" &&
    docker run --detach --init \
        --name "$SERVER" \
        --hostname "$TEST_PREFIX" \
        --network "$NAME" \
        --network-alias accounting.example.org \
        --memory 512m --memory-swap 512m \
        --shm-size 256m \
        "$TEST_PREFIX-rdp" start-rdp tls || return 1
    for _ in {1..30}; do
        if docker exec "$SERVER" bash -c ": </dev/tcp/127.0.0.1/3389" 2>/dev/null; then
            return
        fi
        sleep 0.5
    done
    docker logs --tail 30 "$SERVER"
    return 1
}

take() {
    # By default, the screen without display is too small for the main window
    mkdir -p "$images" "$ROOT/.cache"
    printf '%s\n' '{"screens": [{"name": "screen", "x": 0, "y": 0, "width": 1920, "height": 1080,' \
        '"logicalDpi": 96, "logicalBaseDpi": 96, "dpr": 1}]}' >"$ROOT/.cache/screen.json"
    # The home folder is empty, and only in memory
    timeout 180 docker run --rm \
        --name "$NAME" \
        --network "$NAME" \
        --user "$(id -u):$(id -g)" \
        --env HOME=/home/remora \
        --env LANG=C.UTF-8 \
        --env XDG_RUNTIME_DIR=/run/remora \
        --env QT_QPA_PLATFORM=offscreen:configfile=/src/.cache/screen.json \
        --env QT_PLUGIN_PATH=/plugins \
        --tmpfs "/home/remora:mode=700,uid=$(id -u),gid=$(id -g)" \
        --tmpfs "/run/remora:mode=700,uid=$(id -u),gid=$(id -g)" \
        --volume "$ROOT:/src:ro" \
        --volume "$ROOT/build/bin/remora_rdpplugin.so:/plugins/remora/remora_rdpplugin.so:ro" \
        --volume "$ROOT/build/bin/remora_vncplugin.so:/plugins/remora/remora_vncplugin.so:ro" \
        --volume "$images:/images" \
        "$RUN_IMAGE" /src/build/bin/screenshots /images
}

step "Compiling" compile
step "Building the images of the containers" build_images
step "Starting the test server" start_server
step "Taking the screenshots" take
ls -l "$images"
echo "OK. Whole output: $log"
