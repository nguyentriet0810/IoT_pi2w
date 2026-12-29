# SPDX-License-Identifier: MIT
"""Check that native service binaries agree with the shipped Yocto configuration."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
BUILD = Path(os.environ["BOX1_BUILD"])
LAYER = ROOT / "meta-box1"


class ServiceContracts(unittest.TestCase):
    def test_default_observe_and_image_inventory(self):
        names = {f"box1-{p.stem}" for p in (ROOT / "configs/defaults").glob("*.json")}
        self.assertEqual(len(names), 12)
        target = (LAYER / "recipes-box1/box1-controller/files/box1.target").read_text()
        wants = next(s[6:] for s in target.splitlines() if s.startswith("Wants="))
        self.assertEqual(set(wants.split()), {n + ".service" for n in names})
        groups = LAYER / "recipes-core/packagegroups"
        packages = set(" ".join((groups / f"packagegroup-box1-{g}.bb").read_text()
                                for g in ("base", "apps")).split())
        with tempfile.TemporaryDirectory() as tmp:
            for name in sorted(names):
                with self.subTest(service=name):
                    self.assertIn(name, packages)
                    unit, = LAYER.glob(f"recipes-*/{name}/files/{name}.service")
                    self.assertIn(f"ExecStart=/usr/bin/{name} --serve", unit.read_text())
                    config = BUILD / "etc/box1"
                    self.assertEqual(json.loads((config / (name[5:] + ".json")).read_text())["mode"],
                                     "observe")
                    out = subprocess.check_output([BUILD / name, "--once", "--root", tmp,
                                                   "--config-dir", config], timeout=3)
                    self.assertIsInstance(json.loads(out), dict)


if __name__ == "__main__":
    unittest.main()
