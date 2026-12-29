#!/bin/sh
# SPDX-License-Identifier: MIT
# Run on a booted Box 1 as a read-only smoke check. Do not start workers.
set -eu
identity=/usr/lib/box1/firmware.json
test -r "$identity"
cat "$identity"
grep -Fq '"machine": "raspberrypi0-2w-64"' "$identity"
if [ "$#" -gt 0 ]; then
    grep -Fq "\"commit\": \"$1\"" "$identity"
fi
systemctl is-active --quiet box1-status.service
box1-status --query >/dev/null
for service in auth collector controller display input modem mqtt network qr rfid status storage; do
    test -x "/usr/bin/box1-$service"
    test -r "/etc/box1/$service.json"
done
test -e /dev/i2c-1
test -e /dev/spidev0.0
test -e /dev/serial0
for group in box1-mode-a box1-mode-b box1-pwrkey; do
    test -r /sys/firmware/devicetree/base/soc/gpio@*/"$group"/brcm,pins
done
if grep -Fq '"target": "box1-production-image"' "$identity"; then
    awk '$2 == "/" && $4 ~ /(^|,)ro(,|$)/ { found=1 } END { exit !found }' /proc/mounts
    for tool in gdb gdbserver strace; do
        if command -v "$tool" >/dev/null; then echo "Unexpected $tool"; exit 1; fi
    done
fi
echo "Box 1 boot smoke PASS"
