#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Starts or stops the RDP and VNC test servers: test-servers.sh start|stop|status
# They only listen on this machine, as their passwords are public.
source "$(dirname "$0")/common.sh"

RDP_PORT=${RDP_PORT:-13389}
VNC_PORT=${VNC_PORT:-15900}

usage() {
    echo "Usage: $0 start|stop|status" >&2
    exit 2
}

stop_server() {
    if docker container inspect "$TEST_PREFIX-$1" >/dev/null 2>&1; then
        docker rm --force "$TEST_PREFIX-$1" >/dev/null
        echo "Stopped: $1"
    fi
}

# start_server NAME HOST_PORT CONTAINER_PORT
start_server() {
    local name=$TEST_PREFIX-$1
    docker build \
        --build-arg "BASE_IMAGE=$BASE_IMAGE" \
        --target "$1" \
        --tag "$name" \
        "$ROOT/docker/test-servers"
    stop_server "$1"
    docker run --detach --init \
        --name "$name" \
        --hostname "$name" \
        --shm-size 256m \
        --publish "127.0.0.1:$2:$3" \
        "$name" >/dev/null

    # Checked from inside: Docker accepts connections before the server is ready
    for _ in {1..30}; do
        if docker exec "$name" bash -c ": </dev/tcp/127.0.0.1/$3" 2>/dev/null; then
            echo "Started: $1"
            return
        fi
        sleep 0.5
    done
    echo "FAILED: the $1 server does not answer. Its log:" >&2
    docker logs --tail 30 "$name" >&2
    return 1
}

[ $# -eq 1 ] || usage
case $1 in
start)
    start_server rdp "$RDP_PORT" 3389
    start_server vnc "$VNC_PORT" 5900
    cat <<EOF

RDP: rdp://127.0.0.1:$RDP_PORT   accounts: alice / alice-test, admin / admin-test
VNC: vnc://127.0.0.1:$VNC_PORT   password: vnc-test

To reach them from another machine, connect to this one from there with:
    ssh -L $RDP_PORT:127.0.0.1:$RDP_PORT -L $VNC_PORT:127.0.0.1:$VNC_PORT <this machine>
EOF
    ;;
stop)
    stop_server rdp
    stop_server vnc
    ;;
status)
    docker ps --all --filter "name=^$TEST_PREFIX-" --format 'table {{.Names}}\t{{.Status}}\t{{.Ports}}'
    ;;
*)
    usage
    ;;
esac
