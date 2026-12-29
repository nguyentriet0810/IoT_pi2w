# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 SIM7600 UART and PPP manager"
require recipes-box1/box1-service.inc

SRC_URI += "file://box1-ppp.path file://box1-ppp.service"
RDEPENDS:${PN} += "ppp"
FILES:${PN} += "${systemd_system_unitdir}/box1-ppp.path ${systemd_system_unitdir}/box1-ppp.service"

do_install:append() {
    install -m0644 ${S}/box1-ppp.path ${S}/box1-ppp.service ${D}${systemd_system_unitdir}/
}
