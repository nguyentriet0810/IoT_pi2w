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

# Keep local builds distinguishable from firmware built at a known revision.
IMAGE_VERSION_SUFFIX = "-v${DISTRO_VERSION}-${BOX1_BUILD_REVISION}"
ROOTFS_POSTPROCESS_COMMAND += "box1_write_identity;"
python box1_write_identity() {
    import json
    import re
    revision = d.getVar("BOX1_BUILD_REVISION")
    if not re.fullmatch(r"local|[0-9a-f]{40}", revision):
        bb.fatal("BOX1_BUILD_REVISION must be local or a full Git commit")
    directory = os.path.join(d.getVar("IMAGE_ROOTFS"), "usr/lib/box1")
    bb.utils.mkdirhier(directory)
    with open(os.path.join(directory, "firmware.json"), "w") as stream:
        json.dump({"version": d.getVar("DISTRO_VERSION"), "commit": revision,
                   "machine": d.getVar("MACHINE"), "target": d.getVar("PN")},
                  stream, sort_keys=True)
        stream.write("\n")
}
