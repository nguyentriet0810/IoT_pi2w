# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 SPI0 RFID reader"
require recipes-box1/box1-service.inc

SRC_URI += "file://iso14443a.hpp"
