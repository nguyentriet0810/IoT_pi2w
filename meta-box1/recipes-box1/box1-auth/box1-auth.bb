# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 Offline access policy and audit"
require recipes-box1/box1-service.inc

DEPENDS += "openssl"
BOX1_LIBS = "-lcrypto"
