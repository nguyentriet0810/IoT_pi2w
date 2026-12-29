#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Run from an initialized BitBake build directory, without the lab overlay.
set -euo pipefail
repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)
work=$(mktemp -d)
trap 'rm -f "$work/lab.conf" "$work/rejected.log"; rmdir "$work"' EXIT
bitbake -p
for profile in bringup dev production; do
    target="box1-$profile-image"
    bitbake -g "$target"
    for dep in libbox1 box1-overlays packagegroup-box1-base packagegroup-box1-apps; do
        grep -qx "$dep" pn-buildlist || { echo "$target missing $dep" >&2; exit 1; }
    done
    case "$profile" in
        bringup)
            grep -qx packagegroup-box1-bringup pn-buildlist
            if grep -qx packagegroup-box1-debug pn-buildlist; then exit 1; fi ;;
        dev)
            grep -qx packagegroup-box1-bringup pn-buildlist
            grep -qx packagegroup-box1-debug pn-buildlist ;;
        production)
            if grep -Ex 'packagegroup-box1-(debug|bringup)' pn-buildlist; then exit 1; fi
            bitbake -e "$target" | grep '^IMAGE_FEATURES=' | grep -w 'read-only-rootfs' ;;
    esac
    echo "$target OK"
done

# Reuse the actual two settings from the kas overlay without modifying local.conf.
sed -n 's/^    \(BOX1_LAB .*\|EXTRA_IMAGE_FEATURES:append .*\)$/\1/p' "$repo/kas/lab.yml" > "$work/lab.conf"
grep -q empty-root-password "$work/lab.conf"
bitbake -R "$work/lab.conf" -g box1-bringup-image
if bitbake -R "$work/lab.conf" -g box1-production-image > "$work/rejected.log" 2>&1; then
    echo "Unexpected production target with lab login" >&2
    exit 1
fi
grep -F 'Box 1 production' "$work/rejected.log" || { cat "$work/rejected.log" >&2; exit 1; }
echo "Production rejected lab configuration as expected"
