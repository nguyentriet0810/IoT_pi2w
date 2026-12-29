# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 GPIO and external SPI1 SD overlays"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = "file://box1-gpio.dts file://box1-sd-spi.dts"
COMPATIBLE_MACHINE = "^raspberrypi0-2w-64$"

inherit devicetree

DT_FILES = "box1-gpio.dts box1-sd-spi.dts"
