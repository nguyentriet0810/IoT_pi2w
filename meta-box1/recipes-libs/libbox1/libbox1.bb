# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 shared C++ runtime, device discovery and local IPC"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
FILESEXTRAPATHS:prepend := "${BOX1_PROJECT_ROOT}/libs/libbox1:"
SRC_URI = "file://CMakeLists.txt file://include file://src"
S = "${UNPACKDIR}"
DEPENDS = "nlohmann-json"
RDEPENDS:${PN}-dev:append = " nlohmann-json-dev"

inherit cmake useradd
USERADD_PACKAGES = "${PN}"
GROUPADD_PARAM:${PN} = "--system box1"
# Stable identities for SO_PEERCRED and persistent SD file ownership.
USERADD_PARAM:${PN} = " \
    --system --gid box1 --no-create-home --shell /bin/false box1-modem; \
    --system --gid box1 --no-create-home --shell /bin/false box1-collector; \
    --system --gid box1 --no-create-home --shell /bin/false box1-storage; \
    --system --gid box1 --no-create-home --shell /bin/false box1-mqtt; \
    --system --gid box1 --no-create-home --shell /bin/false box1-network; \
    --system --gid box1 --no-create-home --shell /bin/false box1-auth; \
    --system --gid box1 --no-create-home --shell /bin/false box1-input; \
    --system --gid box1 --no-create-home --shell /bin/false box1-display; \
    --system --gid box1 --no-create-home --shell /bin/false box1-qr; \
    --system --gid box1 --no-create-home --shell /bin/false box1-rfid; \
    --system --gid box1 --no-create-home --shell /bin/false box1-controller"
