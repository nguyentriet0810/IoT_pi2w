# SPDX-License-Identifier: MIT
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
BOX1_ROLE = "${@d.getVar('BPN').removeprefix('box1-')}"
FILESEXTRAPATHS:prepend = "${BOX1_PROJECT_ROOT}/apps/${BPN}/src:${BOX1_PROJECT_ROOT}/configs/defaults:"
SRC_URI = "file://main.cpp file://${BOX1_ROLE}.json file://${BPN}.service"
S = "${UNPACKDIR}"
DEPENDS = "libbox1 nlohmann-json"
BOX1_LIBS ?= ""
RDEPENDS:${PN} = "box1-platform-config libbox1"
CONFFILES:${PN} = "${sysconfdir}/box1/${BOX1_ROLE}.json"

inherit systemd
SYSTEMD_SERVICE:${PN} = "${BPN}.service"
SYSTEMD_AUTO_ENABLE = "disable"

do_compile() {
    ${CXX} ${CPPFLAGS} ${CXXFLAGS} -std=c++17 ${S}/main.cpp ${LDFLAGS} -lbox1 ${BOX1_LIBS} -o ${BPN}
}

do_install() {
    install -Dm0755 ${B}/${BPN} ${D}${bindir}/${BPN}
    install -Dm0644 ${S}/${BOX1_ROLE}.json ${D}${sysconfdir}/box1/${BOX1_ROLE}.json
    install -Dm0644 ${S}/${BPN}.service ${D}${systemd_system_unitdir}/${BPN}.service
}
