# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 Status and operator interface controller"
require recipes-box1/box1-service.inc

SRC_URI += "file://box1.target"
SYSTEMD_SERVICE:${PN} += "box1.target"
FILES:${PN} += "${systemd_system_unitdir}/box1.target"

do_install:append() {
    install -m0644 ${S}/box1.target ${D}${systemd_system_unitdir}/box1.target
}
