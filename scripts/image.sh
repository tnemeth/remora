#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds the image used to compile, test and package. Pulls the latest base image.
source "$(dirname "$0")/common.sh"

docker build --pull --no-cache \
    --build-arg "BASE_IMAGE=$BASE_IMAGE" \
    --target build \
    --tag "$BUILD_IMAGE" \
    "$ROOT/docker"
