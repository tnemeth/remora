# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

# Shared by the other scripts, which source this file.

set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BASE_IMAGE=${BASE_IMAGE:-debian:testing}
BUILD_IMAGE=remora-build
RUN_IMAGE=remora-run

# Runs a command in the build image as the calling user, so files keep their owner.
in_build() {
    local tty=()
    [ -t 0 ] && [ -t 1 ] && tty=(-it)
    if ! docker image inspect "$BUILD_IMAGE" >/dev/null 2>&1; then
        echo "Missing image: run scripts/image.sh first." >&2
        return 1
    fi
    docker run --rm "${tty[@]}" \
        --user "$(id -u):$(id -g)" \
        --env HOME=/tmp \
        --env LANG=C.UTF-8 \
        --volume "$ROOT:/src" \
        "$BUILD_IMAGE" "$@"
}
