# SPDX-License-Identifier: MIT
LICENSE = "MIT"

inherit core-image

COMPATIBLE_MACHINE = "^raspberrypi0-2w-64$"
IMAGE_LINGUAS = ""
IMAGE_INSTALL = "packagegroup-core-boot ${BOX1_PACKAGEGROUPS} ${CORE_IMAGE_EXTRA_INSTALL}"

# GPIO is always enabled. SD remains opt-in.
IMAGE_BOOT_FILES:append = " devicetree/box1-gpio.dtbo;overlays/box1-gpio.dtbo"
IMAGE_BOOT_FILES:append = " devicetree/box1-sd-spi.dtbo;overlays/box1-sd-spi.dtbo"
do_image_wic[depends] += "box1-overlays:do_deploy"
