# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 platform, applications and hardware diagnostics"
LICENSE = "MIT"

inherit packagegroup

RDEPENDS:${PN} = " \
    packagegroup-box1-base \
    packagegroup-box1-apps \
    i2c-tools \
    libgpiod-tools \
    mosquitto-clients \
    openssl-bin \
    sqlite3 \
    usbutils \
    util-linux-blkid \
    util-linux-lsblk \
    wpa-supplicant-cli \
"
