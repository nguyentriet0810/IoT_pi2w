# SPDX-License-Identifier: MIT
import json
from pathlib import Path
import re
import os
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
BUILD = Path(os.environ.get("BOX1_BUILD", ROOT / "build/host-debug"))
HW = json.loads((ROOT / "configs/hardware/hardware.json").read_text())
UIDS = [f"{i:024X}" for i in range(10, 14)]


class HardwareTests(unittest.TestCase):
    def test_unique_design_pins_and_no_json_pin_numbers(self):
        design = (ROOT / "docs/architecture/design.md").read_text()
        pins = {}
        for name, bcm, pin in re.findall(r"^\| `(\w+)` \| (\d+) \| (\d+) \|", design, re.M):
            pins[name] = (int(bcm), int(pin))
        self.assertEqual(len(pins), 19)
        self.assertEqual(len({pin[0] for pin in pins.values()}), len(pins))
        self.assertEqual(len({pin[1] for pin in pins.values()}), len(pins))
        for field in ("bcm", "header_pin"):
            self.assertNotIn(f'"{field}"', json.dumps(HW))


class InventoryTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.tty = self.root / "sys/class/tty"
        self.tty.mkdir(parents=True)
        self.config = self.root / "config"
        shutil.copytree(BUILD / "etc/box1", self.config)
        self.mapping = self.config / "boxes.json"
        self.roles = dict(zip(("box2", "box3", "box4", "box5"), UIDS))
        self.mapping.write_text(json.dumps(self.roles))

    def snapshot(self, role="status"):
        cmd = [BUILD / f"box1-{role}", "--config-dir", self.config, "--root", self.root]
        return json.loads(subprocess.check_output(cmd, stderr=subprocess.PIPE, timeout=3))

    def plug(self, index, uid):
        port = self.tty / f"ttyACM{index}"
        port.mkdir(exist_ok=True)
        dev = self.root / "hub" / f"device{index}"
        interface = dev / "interface"
        interface.mkdir(parents=True, exist_ok=True)
        (dev / "idVendor").write_text("0483")
        if uid is not None:
            (dev / "serial").write_text(uid + "\n")
        (port / "device").symlink_to(interface)

    def test_unprovisioned(self):
        shutil.copyfile(BUILD / "etc/box1/boxes.json", self.mapping)
        boxes = self.snapshot()["usb"]["boxes"]
        self.assertTrue(all(b["state"] == "unassigned" for b in boxes.values()))

    def test_bad_configuration(self):
        for bad in ("A" * 23, "A" * 25, "Z" * 24, UIDS[1].lower(), 1234):
            self.mapping.write_text(json.dumps(dict(self.roles, box2=bad)))
            with self.assertRaises(subprocess.CalledProcessError):
                self.snapshot()

    def test_four_boxes_and_replug(self):
        for i, uid in enumerate(reversed(UIDS)):
            self.plug(i, uid.lower())
        def current():
            return self.snapshot("collector")["usb"]["boxes"]
        self.assertEqual([b["port"] for b in current().values()],
                         ["ttyACM3", "ttyACM2", "ttyACM1", "ttyACM0"])
        (self.tty / "ttyACM3/device").unlink()
        (self.tty / "ttyACM3").rmdir()
        self.assertEqual(current()["box2"], {"state": "missing"})
        self.plug(7, UIDS[0])
        self.assertEqual(current()["box2"]["port"], "ttyACM7")

    def test_duplicate_and_unknown(self):
        self.plug(0, UIDS[0])
        self.plug(1, UIDS[0].lower())
        self.plug(2, "A" * 24)
        usb = self.snapshot("collector")["usb"]
        self.assertEqual(usb["boxes"]["box2"], {"state": "duplicate"})
        self.assertEqual(usb["duplicate_ports"], ["ttyACM0", "ttyACM1"])
        self.assertEqual(usb["unassigned_ports"], ["ttyACM2"])

    def test_missing_or_invalid_serial_never_uses_hub(self):
        self.plug(0, None)
        self.plug(1, "qr-scanner")
        (self.root / "hub/idVendor").write_text("1234")
        (self.root / "hub/serial").write_text(UIDS[0])
        usb = self.snapshot("collector")["usb"]
        self.assertEqual(usb["invalid_serial"], ["ttyACM0", "ttyACM1"])
        self.assertEqual(usb["boxes"]["box2"]["state"], "missing")

    def test_spi_card_not_identified_by_number(self):
        blocks = self.root / "sys/class/block"
        for name, driver in (("mmcblk0", "mmc_spi"), ("mmcblk0p1", "mmc_spi"),
                             ("mmcblk1", "sdhci")):
            slot = self.root / "slots" / name
            (slot / "card").mkdir(parents=True)
            (slot / "driver").symlink_to(self.root / driver)
            (blocks / name).mkdir(parents=True)
            (blocks / name / "device").symlink_to(slot / "card")
        self.assertEqual(self.snapshot("storage")["spi_mmc"], ["mmcblk0"])

    def test_runtime_report(self):
        (self.root / "proc").mkdir()
        (self.root / "proc/cmdline").write_text("console=tty1 root=/dev/mmcblk0p2")
        link = self.root / "sys/class/net/wlan0"
        link.mkdir(parents=True)
        (link / "operstate").write_text("up\n")
        data = self.snapshot()
        self.assertEqual(data["links"], {"wlan0": "up"})
        self.assertEqual(data["consoles"], ["tty1"])
        self.assertNotIn("network_selector", data)

    def test_observe_only(self):
        (self.config / "network.json").write_text('{"mode":"active","interval_ms":1000}')
        with self.assertRaises(subprocess.CalledProcessError):
            self.snapshot("network")
        self.assertEqual(self.snapshot("auth")["default_decision"], "deny")
        self.assertFalse(self.snapshot("modem")["pwrkey_control"])
        self.assertFalse(self.snapshot("mqtt")["connected"])

    def test_passive_bus_and_usb_detection(self):
        events = self.root / "sys/class/input/event3/device/id"
        events.mkdir(parents=True)
        (events / "bustype").write_text("0003")
        (self.root / "dev").mkdir()
        (self.root / "dev/i2c-1").touch()
        self.assertEqual(self.snapshot("qr")["usb_input_candidates"], ["event3"])
        for role in ("input", "display"):
            self.assertTrue(self.snapshot(role)["bus_present"])
            self.assertFalse(self.snapshot(role)["probed"])
        self.assertFalse(self.snapshot("rfid")["reading"])


if __name__ == "__main__":
    unittest.main()
