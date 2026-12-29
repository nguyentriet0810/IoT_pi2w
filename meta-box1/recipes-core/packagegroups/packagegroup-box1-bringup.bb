# SPDX-License-Identifier: MIT
SUMMARY = "Tools and platform configuration for Box 1 bring-up"
LICENSE = "MIT"

inherit packagegroup

RDEPENDS:${PN} = " \
    box1-platform-config \
    box1-network \
    box1-modem \
    box1-collector \
    box1-rfid \
    box1-qr \
    box1-display \
    box1-input \
    box1-storage \
    box1-mqtt \
    box1-auth \
    box1-controller \
    box1-status \
    ca-certificates \
    i2c-tools \
    iproute2 \
    libgpiod-tools \
    mosquitto-clients \
    openssl-bin \
    ppp \
    sqlite3 \
    usbutils \
    util-linux-blkid \
    util-linux-lsblk \
    wpa-supplicant \
    wpa-supplicant-cli \
"
