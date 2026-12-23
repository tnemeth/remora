#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Runs the packaged application on this desktop (Wayland, X11, or X11 over SSH).
# Settings are kept in .run-home/. The host wallet and session bus are not shared.
source "$(dirname "$0")/common.sh"

docker build \
    --build-arg "BASE_IMAGE=$BASE_IMAGE" \
    --file "$ROOT/docker/Dockerfile" \
    --target run \
    --tag "$RUN_IMAGE" \
    "$ROOT/dist"

mkdir -p "$ROOT/.run-home"
args=(
    --rm
    --user "$(id -u):$(id -g)"
    --env HOME=/home/remora
    --env "LANG=C.UTF-8"
    --env "LANGUAGE=${LANGUAGE:-${LANG:-}}"
    --volume "$ROOT/.run-home:/home/remora"
    --env XDG_RUNTIME_DIR=/run/remora
    --tmpfs "/run/remora:mode=700,uid=$(id -u),gid=$(id -g)"
)

if [ -n "${WAYLAND_DISPLAY:-}" ]; then
    socket=$WAYLAND_DISPLAY
    [[ $socket = /* ]] || socket=$XDG_RUNTIME_DIR/$socket
    args+=(--env QT_QPA_PLATFORM=wayland --env WAYLAND_DISPLAY=wayland-0
           --volume "$socket:/run/remora/wayland-0")
elif [ -n "${DISPLAY:-}" ]; then
    # The host network keeps the host name that the X cookie is bound to, and
    # reaches the port opened by SSH. X access control stays enabled.
    args+=(--network host --env QT_QPA_PLATFORM=xcb --env "DISPLAY=$DISPLAY" --env QT_X11_NO_MITSHM=1)
    [ -d /tmp/.X11-unix ] && args+=(--volume /tmp/.X11-unix:/tmp/.X11-unix:ro)
    authority=${XAUTHORITY:-$HOME/.Xauthority}
    [ -f "$authority" ] && args+=(--volume "$authority:/run/xauthority:ro" --env XAUTHORITY=/run/xauthority)
else
    echo "No display: neither WAYLAND_DISPLAY nor DISPLAY is set." >&2
    exit 1
fi

docker run "${args[@]}" "$RUN_IMAGE" remora "$@"
