# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later

# RDP and VNC servers to try Remora on. The accounts are fictitious and their
# passwords public: never expose these servers on a network.

ARG BASE_IMAGE=debian:testing

# A fictitious authority, and the certificate it gives to the servers. The key of
# the authority is not kept.
FROM ${BASE_IMAGE} AS certificates
RUN apt-get update \
    && apt-get install -y --no-install-recommends openssl \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /certificates
RUN openssl req -x509 -newkey rsa:2048 -nodes -days 3650 \
        -subj "/CN=Remora test authority" -addext "keyUsage=critical,keyCertSign,cRLSign" \
        -keyout authority.key -out authority.pem \
    && openssl req -new -newkey rsa:2048 -nodes \
        -subj "/CN=Remora test server" -keyout server.key -out server.csr \
    && printf '%s\n' \
        "basicConstraints=critical,CA:FALSE" \
        "extendedKeyUsage=serverAuth" \
        "subjectAltName=IP:127.0.0.1,DNS:localhost" >server.ext \
    && openssl x509 -req -in server.csr -days 3650 -extfile server.ext \
        -CA authority.pem -CAkey authority.key -out server.pem \
    && rm authority.key server.csr server.ext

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
COPY menu.xml /etc/skel/.config/openbox/menu.xml
# A normal account and an administrator, to try several accounts on one machine
RUN useradd --create-home --shell /bin/bash alice \
    && useradd --create-home --shell /bin/bash admin \
    && echo "alice:alice-test" | chpasswd \
    && echo "admin:admin-test" | chpasswd

FROM desktop AS rdp
# fuse3 lets xrdp show the folder shared by the client. microsocks and tinyproxy-bin are the proxies.
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        fuse3 \
        microsocks \
        ssl-cert \
        tinyproxy-bin \
        xorgxrdp \
        xrdp \
    && rm -rf /var/lib/apt/lists/*
COPY --from=certificates --chown=xrdp:xrdp /certificates/ /etc/remora-test/
RUN sed -i \
        -e 's|^certificate=.*|certificate=/etc/remora-test/server.pem|' \
        -e 's|^key_file=.*|key_file=/etc/remora-test/server.key|' \
        /etc/xrdp/xrdp.ini \
    && grep -qx 'certificate=/etc/remora-test/server.pem' /etc/xrdp/xrdp.ini \
    && grep -qx 'key_file=/etc/remora-test/server.key' /etc/xrdp/xrdp.ini
COPY start-rdp /usr/local/bin/
COPY tinyproxy.conf /etc/remora-test/
EXPOSE 3389 3128 1080
CMD ["start-rdp", "tls"]

FROM desktop AS vnc
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        tigervnc-standalone-server \
        tigervnc-tools \
    && rm -rf /var/lib/apt/lists/*
COPY --from=certificates --chown=alice:alice /certificates/ /etc/remora-test/
# Checks the accounts of the system. The server can only check its own, alice.
RUN printf '%s\n' "auth required pam_unix.so" "account required pam_unix.so" >/etc/pam.d/remora-test
COPY start-vnc /usr/local/bin/
RUN mkdir -p /tmp/.X11-unix && chmod 1777 /tmp/.X11-unix
USER alice
WORKDIR /home/alice
# This VNC password type is limited to 8 characters
RUN echo "vnc-test" | vncpasswd -f >/home/alice/vnc-password \
    && chmod 600 /home/alice/vnc-password
EXPOSE 5900
CMD ["start-vnc", "password"]
