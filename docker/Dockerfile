# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

ARG BASE_IMAGE=debian:testing

# Compiles, tests and packages. The source tree is mounted on /src, not copied.
FROM ${BASE_IMAGE} AS build
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        ccache \
        cmake \
        debhelper \
        extra-cmake-modules \
        gettext \
        libkf6colorscheme-dev \
        libkf6configwidgets-dev \
        libkf6coreaddons-dev \
        libkf6crash-dev \
        libkf6i18n-dev \
        libkf6iconthemes-dev \
        libkf6widgetsaddons-dev \
        libkf6xmlgui-dev \
        lintian \
        ninja-build \
        qt6-base-dev \
    && rm -rf /var/lib/apt/lists/*
ENV CCACHE_DIR=/src/.cache/ccache
WORKDIR /src

# Runs the packaged application. The build context is dist/.
FROM ${BASE_IMAGE} AS run
COPY remora_*.deb /tmp/
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        breeze-icon-theme \
        fonts-noto-core \
        kde-style-breeze \
        qt6-wayland \
        /tmp/remora_*.deb \
    && rm -rf /var/lib/apt/lists/* /tmp/remora_*.deb
CMD ["remora"]
