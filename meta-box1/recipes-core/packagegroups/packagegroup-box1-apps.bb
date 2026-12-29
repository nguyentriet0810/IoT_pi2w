# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 application services"
LICENSE = "MIT"

inherit packagegroup

RDEPENDS:${PN} = " \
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
"
