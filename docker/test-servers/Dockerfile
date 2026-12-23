# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

# RDP and VNC servers to try Remora on. The accounts are fictitious and their
# passwords public: never expose these servers on a network.

ARG BASE_IMAGE=debian:testing

FROM ${BASE_IMAGE} AS desktop
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        fonts-dejavu-core \
        mousepad \
        openbox \
        x11-xserver-utils \
        xterm \
    && rm -rf /var/lib/apt/lists/*
COPY xsession /etc/skel/.xsession
# A normal account and an administrator, to try several accounts on one machine
RUN useradd --create-home --shell /bin/bash alice \
    && useradd --create-home --shell /bin/bash admin \
    && echo "alice:alice-test" | chpasswd \
    && echo "admin:admin-test" | chpasswd

FROM desktop AS rdp
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ssl-cert \
        xorgxrdp \
        xrdp \
    && rm -rf /var/lib/apt/lists/*
COPY start-rdp /usr/local/bin/
EXPOSE 3389
CMD ["start-rdp"]

FROM desktop AS vnc
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        tigervnc-standalone-server \
        tigervnc-tools \
    && rm -rf /var/lib/apt/lists/*
COPY start-vnc /usr/local/bin/
RUN mkdir -p /tmp/.X11-unix && chmod 1777 /tmp/.X11-unix
USER alice
WORKDIR /home/alice
# This VNC password type is limited to 8 characters
RUN echo "vnc-test" | vncpasswd -f >/home/alice/vnc-password \
    && chmod 600 /home/alice/vnc-password
EXPOSE 5900
CMD ["start-vnc"]
