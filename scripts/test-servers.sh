#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Starts or stops the RDP and VNC test servers: test-servers.sh start|stop|status|new-certificate
# new-certificate gives another certificate to the TLS servers, until the next start.
# They only listen on this machine, as their passwords are public.
source "$(dirname "$0")/common.sh"

RDP_PORT=${RDP_PORT:-13389}
RDP_OLD_PORT=${RDP_OLD_PORT:-13390}
HTTP_PROXY_PORT=${HTTP_PROXY_PORT:-13128}
SOCKS_PROXY_PORT=${SOCKS_PROXY_PORT:-11080}
VNC_PORT=${VNC_PORT:-15900}
VNC_TLS_PORT=${VNC_TLS_PORT:-15901}
VNC_ACCOUNTS_PORT=${VNC_ACCOUNTS_PORT:-15902}
SERVERS=(rdp rdp-old vnc vnc-tls vnc-accounts)
# Limit for each server. A VNC desktop takes about 50 MB.
SERVER_MEMORY=${SERVER_MEMORY:-512m}

usage() {
    echo "Usage: $0 start|stop|status|new-certificate" >&2
    exit 2
}

stop_server() {
    if docker container inspect "$TEST_PREFIX-$1" >/dev/null 2>&1; then
        docker rm --force "$TEST_PREFIX-$1" >/dev/null
        echo "Stopped: $1"
    fi
}

build_image() {
    docker build \
        --build-arg "BASE_IMAGE=$BASE_IMAGE" \
        --target "$1" \
        --tag "$TEST_PREFIX-$1" \
        "$ROOT/docker/test-servers"
}

# start_server NAME HOST_PORT IMAGE CONTAINER_PORT COMMAND...
start_server() {
    local name=$TEST_PREFIX-$1 server=$1 host_port=$2 image=$TEST_PREFIX-$3 port=$4
    shift 4
    local options=()
    if [ "$server" = rdp ]; then
        # xrdp mounts the folder shared by the client with FUSE. This weakens the
        # isolation of the container, so the other servers do without it.
        options=(--device /dev/fuse --cap-add SYS_ADMIN --security-opt apparmor=unconfined)
        # The proxies are in the same container, and reach the server at 127.0.0.1:3389
        options+=(--publish "127.0.0.1:$HTTP_PROXY_PORT:3128" --publish "127.0.0.1:$SOCKS_PROXY_PORT:1080")
    fi
    stop_server "$server"
    docker run --detach --init \
        --name "$name" \
        --hostname "$name" \
        --memory "$SERVER_MEMORY" --memory-swap "$SERVER_MEMORY" \
        --shm-size 256m \
        --publish "127.0.0.1:$host_port:$port" \
        "${options[@]}" \
        "$image" "$@" >/dev/null

    # Checked from inside: Docker accepts connections before the server is ready
    for _ in {1..30}; do
        if docker exec "$name" bash -c ": </dev/tcp/127.0.0.1/$port" 2>/dev/null; then
            echo "Started: $server"
            return
        fi
        sleep 0.5
    done
    echo "FAILED: the $server server does not answer. Its log:" >&2
    docker logs --tail 30 "$name" >&2
    return 1
}

[ $# -eq 1 ] || usage
case $1 in
start)
    build_image rdp
    build_image vnc
    start_server rdp "$RDP_PORT" rdp 3389 start-rdp tls
    start_server rdp-old "$RDP_OLD_PORT" rdp 3389 start-rdp old
    start_server vnc "$VNC_PORT" vnc 5900 start-vnc password
    start_server vnc-tls "$VNC_TLS_PORT" vnc 5900 start-vnc tls
    start_server vnc-accounts "$VNC_ACCOUNTS_PORT" vnc 5900 start-vnc accounts

    mkdir -p "$ROOT/dist"
    docker cp --quiet "$TEST_PREFIX-rdp:/etc/remora-test/authority.pem" "$ROOT/dist/remora-test-authority.pem"
    cat <<EOF

rdp://127.0.0.1:$RDP_PORT   TLS             alice / alice-test, admin / admin-test
rdp://127.0.0.1:$RDP_OLD_PORT   without TLS     alice / alice-test, admin / admin-test
vnc://127.0.0.1:$VNC_PORT   not encrypted   vnc-test
vnc://127.0.0.1:$VNC_TLS_PORT   TLS             alice / alice-test
vnc://127.0.0.1:$VNC_ACCOUNTS_PORT   not encrypted   alice / alice-test

Proxies to rdp://127.0.0.1:3389, the first server as they see it:
127.0.0.1:$HTTP_PROXY_PORT         HTTP            carol / carol-test
127.0.0.1:$SOCKS_PROXY_PORT         SOCKS           carol / carol-test

Authority of the TLS servers: dist/remora-test-authority.pem
EOF
    ;;
stop)
    for server in "${SERVERS[@]}"; do
        stop_server "$server"
    done
    ;;
new-certificate)
    # They read these files again for each connection. The files keep their owner and permissions.
    folder=/etc/remora-test
    docker exec "$TEST_PREFIX-rdp" openssl req -x509 -newkey rsa:2048 -nodes -days 3650 -quiet \
        -subj "/CN=Remora new test server" -addext "subjectAltName=IP:127.0.0.1,DNS:localhost" \
        -keyout /tmp/new.key -out /tmp/new.pem
    for file in key pem; do
        docker exec "$TEST_PREFIX-rdp" cat "/tmp/new.$file" \
            | docker exec --interactive "$TEST_PREFIX-vnc-tls" sh -c "cat >$folder/server.$file"
        docker exec "$TEST_PREFIX-rdp" sh -c "cat /tmp/new.$file >$folder/server.$file"
    done
    docker exec "$TEST_PREFIX-rdp" openssl x509 -in "$folder/server.pem" -noout -fingerprint -sha256
    ;;
status)
    docker ps --all --filter "name=^$TEST_PREFIX-" --format 'table {{.Names}}\t{{.Status}}\t{{.Ports}}'
    ;;
*)
    usage
    ;;
esac
