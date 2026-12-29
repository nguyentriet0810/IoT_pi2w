# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 platform configuration and runtime dependencies"
LICENSE = "MIT"

inherit packagegroup

RDEPENDS:${PN} = " \
    box1-platform-config \
    box1-status \
    ca-certificates \
    iproute2 \
    ppp \
    wpa-supplicant \
"
