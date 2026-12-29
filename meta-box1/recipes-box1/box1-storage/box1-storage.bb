# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 SPI SD durable SQLite queue"
require recipes-box1/box1-service.inc

DEPENDS += "sqlite3"
BOX1_LIBS = "-lsqlite3"
