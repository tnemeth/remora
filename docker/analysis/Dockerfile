# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

# Adds the analysis tools to the image that compiles. Built by scripts/analyze.sh.
ARG BUILD_IMAGE=remora-build
FROM ${BUILD_IMAGE}
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        clang-tidy \
        clazy \
    && rm -rf /var/lib/apt/lists/*
