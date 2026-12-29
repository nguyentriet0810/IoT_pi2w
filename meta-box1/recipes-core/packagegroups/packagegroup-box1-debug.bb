# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 development tools"
LICENSE = "MIT"

inherit packagegroup

RDEPENDS:${PN} = " \
    gdb \
    strace \
"
