# SPDX-License-Identifier: MIT
"""Compile, merge and pass the actual DT cells to libbox1 on the host."""
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
BUILD = Path(os.environ.get("BOX1_BUILD", ROOT / "build/host-debug"))
DTS = ROOT / "meta-box1/recipes-bsp/box1-overlays/files"


def run(*args):
    return subprocess.check_output(args, text=True).strip()


class OverlayTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.tmp = Path(temp.name)
        self.base = self.tmp / "base.dtb"
        source = self.tmp / "base.dts"
        source.write_text("""/dts-v1/;
        / {
            gpio: gpio { gpio-controller; #gpio-cells = <2>; };
            aux: aux {};
            spi1: spi { status = "disabled"; };
        };""")
        run("dtc", "-@", "-o", self.base, source)
        overlays = []
        for name in ("box1-gpio", "box1-sd-spi"):
            result = self.tmp / (name + ".dtbo")
            run("dtc", "-@", "-o", result, DTS / (name + ".dts"))
            overlays.append(result)
        self.tree = self.tmp / "merged.dtb"
        run("fdtoverlay", "-i", self.base, "-o", self.tree, *overlays)
        self.node = self.tmp / "of_node"
        for name in ("mode-a", "mode-b", "pwrkey"):
            group = self.node / ("box1-" + name)
            group.mkdir(parents=True)
            for prop in ("brcm,pins", "brcm,function", "brcm,pull"):
                value = self.cells("/gpio/" + group.name, prop)
                (group / prop).write_bytes(struct.pack(">I", *value))

    def cells(self, path, prop):
        return list(map(int, run("fdtget", "-t", "u", self.tree, path, prop).split()))

    def read_selector(self, expected):
        result = subprocess.run([BUILD / "test-selector", "--read-dt", self.node],
                                capture_output=True, text=True)
        if expected is None:
            self.assertEqual(result.returncode, 5, result.stderr)
        else:
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(list(map(int, result.stdout.split())), expected)

    def test_default_wiring(self):
        design = (ROOT / "docs/architecture/design.md").read_text()
        pins = {name: int(number) for name, number in
                re.findall(r"^\| `(\w+)` \| (\d+) \|", design, re.M)}
        groups = dict(mode_a="NET_MODE_A", mode_b="NET_MODE_B", pwrkey="MODEM_PWRKEY_DRV",
                      rfid_reset="RFID_RST_N", pcf_int="PCF8574_INT_N",
                      sd_detect="SD_EXT_CD_N", rfid_irq="RFID_IRQ")
        default = []
        for param, signal in groups.items():
            group = "/gpio/box1-" + param.replace("_", "-")
            self.assertEqual(self.cells(group, "brcm,pins"), [pins[signal]])
            handle = self.cells(group, "phandle")
            if param in ("mode_a", "mode_b", "pwrkey"):
                default.extend(handle)
            raw = run("fdtget", "-t", "bx", self.tmp / "box1-gpio.dtbo", "/__overrides__", param)
            override = bytes(int(x, 16) for x in raw.split())
            self.assertEqual(override[4:], b"brcm,pins:0\0")
            target = self.tmp / "box1-gpio.dtbo"
            label = run("fdtget", target, "/__symbols__", "box1_" + param)
            self.assertEqual(int.from_bytes(override[:4], "big"), int(run("fdtget", target, label, "phandle")))
        self.assertEqual(self.cells("/gpio", "pinctrl-0"), default)
        self.read_selector([pins["NET_MODE_A"], pins["NET_MODE_B"]])
        self.assertEqual(self.cells("/spi", "cs-gpios")[1], pins["SD_EXT_CS_N"])
        self.assertEqual(self.cells("/gpio/box1-sd-cs-pin", "brcm,pins"), [pins["SD_EXT_CS_N"]])
        self.assertEqual(self.cells("/gpio/box1-sd-data-pins", "brcm,pins"),
                         [pins["SD_EXT_" + n] for n in ("MISO", "MOSI", "SCLK")])

    def test_sd_override_updates_both_chip_select_references(self):
        sd = self.tmp / "box1-sd-spi.dtbo"
        pin = run("fdtget", sd, "/__symbols__", "box1_sd_cs_pin")
        bus = "/fragment@2/__overlay__"
        first, second = (int(run("fdtget", sd, node, "phandle")) for node in (pin, bus))
        raw = run("fdtget", "-t", "bx", sd, "/__overrides__", "cs_pin")
        expected = (struct.pack(">I", first) + b"brcm,pins:0\0" +
                    struct.pack(">I", second) + b"cs-gpios:4\0")
        self.assertEqual(bytes(int(x, 16) for x in raw.split()), expected)

    def test_remap_and_invalid_cells(self):
        a = self.node / "box1-mode-a/brcm,pins"
        b = self.node / "box1-mode-b/brcm,pins"
        a.write_bytes(struct.pack(">I", 13))
        b.write_bytes(struct.pack(">I", 12))
        self.read_selector([13, 12])
        for bad in (b"", b"\0", a.read_bytes(), a.read_bytes() * 2,
                    (self.node / "box1-pwrkey/brcm,pins").read_bytes(), struct.pack(">I", 54)):
            b.write_bytes(bad)
            self.read_selector(None)
        b.unlink()
        self.read_selector(None)
        b.write_bytes(struct.pack(">I", 12))
        (b.parent / "brcm,function").write_bytes(struct.pack(">I", 1))
        self.read_selector(None)


if __name__ == "__main__":
    unittest.main()
