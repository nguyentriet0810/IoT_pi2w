# SPDX-License-Identifier: MIT
SUMMARY = "Box 1 read-only production baseline for provisioned devices"
BOX1_PACKAGEGROUPS = "packagegroup-box1-base packagegroup-box1-apps"
require box1-image.inc

IMAGE_FEATURES:append = " read-only-rootfs"

# Skip only this target when a lab configuration is selected. This keeps
# bitbake -p and the bring-up target usable in the same layer.
python () {
    features = set((d.getVar("IMAGE_FEATURES") or "").split())
    forbidden = {
        "empty-root-password", "allow-empty-password", "allow-root-login",
        "debug-tweaks", "dbg-pkgs", "dev-pkgs", "tools-debug", "tools-sdk",
        "ssh-server-dropbear", "ssh-server-openssh", "package-management",
        "read-only-rootfs-delayed-postinsts", "serial-autologin-root",
    }
    conflicts = sorted(features & forbidden)
    if conflicts or "read-only-rootfs" not in features:
        raise bb.parse.SkipRecipe("Box 1 production requires read-only-rootfs and excludes lab features: %s" % " ".join(conflicts))
    if d.getVar("BOX1_LAB") == "1":
        raise bb.parse.SkipRecipe("Box 1 production cannot use kas/lab.yml")
}

# Reject diagnostic groups even when pulled in transitively by another recipe.
PACKAGE_EXCLUDE:append = " packagegroup-box1-bringup packagegroup-box1-debug"
