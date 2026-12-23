# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

# Shared by the other scripts, which source this file.

set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BASE_IMAGE=${BASE_IMAGE:-debian:testing}
BUILD_IMAGE=remora-build
RUN_IMAGE=remora-run
# Prefix of the images and containers of the test servers
TEST_PREFIX=remora-test
# Each compiler takes several hundred MB: one per processor can fill the memory.
JOBS=${JOBS:-4}
# Beyond this, the system stops a process of the container and not another one.
BUILD_MEMORY=${BUILD_MEMORY:-4g}

# Runs a command in the build image as the calling user, so files keep their owner.
in_build() {
    local tty=()
    [ -t 0 ] && [ -t 1 ] && tty=(-it)
    if ! docker image inspect "$BUILD_IMAGE" >/dev/null 2>&1; then
        echo "Missing image: run scripts/image.sh first." >&2
        return 1
    fi
    # The caller has no account in the image, and libssh finds the home folder
    # through it.
    mkdir -p "$ROOT/.cache"
    printf '%s\n' \
        "root:x:0:0:root:/root:/bin/bash" \
        "builder:x:$(id -u):$(id -g)::/tmp:/bin/bash" >"$ROOT/.cache/passwd"
    docker run --rm "${tty[@]}" \
        --user "$(id -u):$(id -g)" \
        --memory "$BUILD_MEMORY" --memory-swap "$BUILD_MEMORY" \
        --env "JOBS=$JOBS" \
        --env "DEB_BUILD_OPTIONS=parallel=$JOBS" \
        --env HOME=/tmp \
        --env LANG=C.UTF-8 \
        --volume "$ROOT:/src" \
        --volume "$ROOT/.cache/passwd:/etc/passwd:ro" \
        "$BUILD_IMAGE" "$@"
}
