# SPDX-License-Identifier: MIT
import bz2
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/release"))
import firmware as fw


class FirmwareTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.deploy = Path(temp.name)
        self.bundle = self.deploy / "output"
        self.commit = "a" * 40
        stem = f"{fw.TARGET}-{fw.MACHINE}.rootfs-v{fw.version()}-{self.commit}"
        self.files = {ext: self.deploy / f"{stem}.{ext}" for ext in fw.EXTENSIONS}
        self.files["wic.bz2"].write_bytes(bz2.compress(b"fixture"))
        self.files["wic.bmap"].write_text("<bmap><ImageSize>7</ImageSize></bmap>")
        self.files["manifest"].write_text("".join(f"box1-{r} arm 1.0\n" for r in fw.ROLES))
        self.files["spdx.json"].write_text('{"@graph":[{"type":"SpdxDocument"}]}')

    def pack(self):
        fw.package(self.deploy, self.bundle, self.commit)

    def test_valid_package_and_tamper(self):
        self.pack()
        fw.verify(self.bundle, self.commit)
        with self.assertRaises(ValueError):
            self.pack()
        with self.assertRaises(ValueError):
            fw.verify(self.bundle, "b" * 40)
        (self.bundle / "build-info.json").write_text("{}")
        with self.assertRaisesRegex(ValueError, "Checksum"):
            fw.verify(self.bundle, self.commit)

    def test_wrong_revision_or_missing_artifact(self):
        with self.assertRaises(ValueError):
            fw.package(self.deploy, self.bundle, "b" * 40)
        self.files["spdx.json"].unlink()
        with self.assertRaises(ValueError):
            self.pack()
        self.assertFalse(self.bundle.exists())

    def test_reject_debug_and_incomplete_manifests(self):
        manifest = self.files["manifest"]
        for contents in [manifest.read_text() + "gdb arm 1.0\n", "box1-status arm 1.0\n"]:
            manifest.write_text(contents)
            with self.assertRaises(ValueError):
                self.pack()

    def test_wrong_image_size(self):
        self.files["wic.bz2"].write_bytes(bz2.compress(b"bad"))
        with self.assertRaisesRegex(ValueError, "size"):
            self.pack()

    def test_version_and_changelog(self):
        self.assertTrue(fw.notes(fw.version()))
        with self.assertRaises(ValueError):
            fw.revision("v-not-a-version")


if __name__ == "__main__":
    unittest.main()
