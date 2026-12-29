# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 MQTT TLS QoS 1 publisher"
require recipes-box1/box1-service.inc

DEPENDS += "mosquitto"
BOX1_LIBS = "-lmosquitto"
