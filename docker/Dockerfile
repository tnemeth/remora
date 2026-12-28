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
        dbus-daemon \
        debhelper \
        extra-cmake-modules \
        freerdp3-dev \
        gettext \
        libgnutls28-dev \
        libkf6colorscheme-dev \
        libkf6completion-dev \
        libkf6config-dev \
        libkf6configwidgets-dev \
        libkf6coreaddons-dev \
        libkf6crash-dev \
        libkf6dbusaddons-dev \
        libkf6guiaddons-dev \
        libkf6i18n-dev \
        libkf6iconthemes-dev \
        libkf6kcmutils-dev \
        libkf6kio-dev \
        libkf6solid-dev \
        libkf6widgetsaddons-dev \
        libkf6windowsystem-dev \
        libkf6xmlgui-dev \
        libkrb5-dev \
        libkscreen-dev \
        libssh-dev \
        libssl-dev \
        libvncserver-dev \
        libwayland-dev \
        lintian \
        ninja-build \
        pkgconf \
        qt6-base-dev \
        qt6-base-private-dev \
        qt6-wayland-dev \
        qt6-wayland-dev-tools \
        qtkeychain-qt6-dev \
        xauth \
        xvfb \
    && rm -rf /var/lib/apt/lists/*
ENV CCACHE_DIR=/src/.cache/ccache
WORKDIR /src

# Runs the packaged application. The build context is dist/. Without
# libkf6iconthemes-bin and qt6-svg-plugins, which are only recommended by other
# packages, most icons are missing.
FROM ${BASE_IMAGE} AS run
COPY remora_*.deb /tmp/
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        breeze-icon-theme \
        fonts-noto-core \
        kde-style-breeze \
        libkf6iconthemes-bin \
        qt6-svg-plugins \
        qt6-wayland \
        /tmp/remora_*.deb \
    && rm -rf /var/lib/apt/lists/* /tmp/remora_*.deb
CMD ["remora"]
