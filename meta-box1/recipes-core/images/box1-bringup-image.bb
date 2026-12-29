# SPDX-License-Identifier: MIT
SUMMARY = "Minimal Box 1 hardware bring-up image, not a production release"
LICENSE = "MIT"

inherit core-image

COMPATIBLE_MACHINE = "^raspberrypi0-2w-64$"
IMAGE_LINGUAS = ""
IMAGE_INSTALL = "packagegroup-core-boot packagegroup-box1-bringup ${CORE_IMAGE_EXTRA_INSTALL}"

# Deploy the overlay in both profiles; only kas/sd-spi.yml activates it.
IMAGE_BOOT_FILES:append = " devicetree/box1-sd-spi.dtbo;overlays/box1-sd-spi.dtbo"
do_image_wic[depends] += "box1-overlays:do_deploy"
