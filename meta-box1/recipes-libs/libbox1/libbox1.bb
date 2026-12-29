# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 shared C++ runtime, device discovery and local IPC"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
FILESEXTRAPATHS:prepend := "${BOX1_PROJECT_ROOT}/libs/libbox1/include/box1:${BOX1_PROJECT_ROOT}/libs/libbox1/src:"
SRC_URI = "file://box1.hpp file://fd.hpp file://runtime.cpp file://hardware.cpp file://gpio.cpp file://device.cpp"
S = "${UNPACKDIR}"
DEPENDS = "nlohmann-json"

inherit useradd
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

do_compile() {
    ${CXX} ${CPPFLAGS} ${CXXFLAGS} -std=c++17 -fPIC -shared \
        ${S}/hardware.cpp ${S}/gpio.cpp ${S}/device.cpp ${S}/runtime.cpp ${LDFLAGS} -Wl,-soname,libbox1.so.1 -o libbox1.so.1
}

do_install() {
    install -Dm0644 ${S}/box1.hpp ${D}${includedir}/box1.hpp
    install -Dm0755 ${B}/libbox1.so.1 ${D}${libdir}/libbox1.so.1
    ln -s libbox1.so.1 ${D}${libdir}/libbox1.so
}
