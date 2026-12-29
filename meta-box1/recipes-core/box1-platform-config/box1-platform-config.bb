# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 IO reference, USB naming and modem UART ownership"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

FILESEXTRAPATHS:prepend := "${BOX1_PROJECT_ROOT}/configs/hardware:"
SRC_URI = "file://hardware.json file://boxes.json file://99-box1-usb.rules"
S = "${UNPACKDIR}"

inherit allarch

do_install() {
    install -d ${D}${sysconfdir}/box1
    install -m 0644 ${UNPACKDIR}/hardware.json ${D}${sysconfdir}/box1/hardware.json
    install -m 0644 ${UNPACKDIR}/boxes.json ${D}${sysconfdir}/box1/boxes.json
    install -d ${D}${sysconfdir}/udev/rules.d
    install -m 0644 ${UNPACKDIR}/99-box1-usb.rules ${D}${sysconfdir}/udev/rules.d/

    # Reserve the modem UART. This recipe never pulses PWRKEY or sends AT.
    install -d ${D}${sysconfdir}/systemd/system
    for unit in serial-getty@serial0.service serial-getty@ttyAMA0.service hciuart.service; do
        ln -s /dev/null ${D}${sysconfdir}/systemd/system/$unit
    done
}

CONFFILES:${PN} = "${sysconfdir}/box1/boxes.json ${sysconfdir}/box1/hardware.json ${sysconfdir}/udev/rules.d/99-box1-usb.rules"
FILES:${PN} = "${sysconfdir}/box1 ${sysconfdir}/udev/rules.d/99-box1-usb.rules ${sysconfdir}/systemd/system"
