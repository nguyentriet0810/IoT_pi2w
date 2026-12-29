# SPDX-License-Identifier: MIT
"""Run only native binaries against a private runtime and simulated sysfs."""
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time
import unittest

BUILD = Path(os.environ.get("BOX1_BUILD", Path(__file__).resolve().parents[2] / "build/host-debug"))
ROLES = "status network modem collector rfid qr display input storage mqtt auth controller".split()


class Services(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.config = self.root / "config"
        shutil.copytree(BUILD / "etc/box1", self.config)
        for role in ROLES:
            self.configure(role, mode="observe", interval_ms=150)
        self.children = {}
        self.addCleanup(self.shutdown)

    def configure(self, role, **values):
        path = self.config / f"{role}.json"
        data = json.loads(path.read_text())
        data.update(values)
        path.write_text(json.dumps(data))

    def active(self, role, **values):
        self.configure(role, mode="active", interval_ms=50, **values)
        self.start(role)

    def command(self, role, action):
        return [BUILD / f"box1-{role}", action, "--run-dir", self.root / "run",
                "--config-dir", self.config, "--root", self.root]

    def start(self, role, notify=None):
        env = os.environ.copy()
        env.pop("NOTIFY_SOCKET", None)
        if notify:
            env["NOTIFY_SOCKET"] = str(notify)
        self.children[role] = subprocess.Popen(self.command(role, "--serve"), env=env)
        self.wait_for(role, lambda _: True)

    def wait_for(self, role, predicate):
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            self.assertIsNone(self.children[role].poll(), f"{role} exited prematurely")
            proc = subprocess.run(self.command(role, "--query"), capture_output=True, timeout=1)
            if proc.returncode == 0:
                msg = json.loads(proc.stdout)
                self.assertEqual(msg["version"], 1)
                self.assertEqual(msg["service"], role)
                if predicate(msg["data"]):
                    return msg["data"]
            time.sleep(0.025)
        self.fail(f"{role} did not reach requested state")

    def shutdown(self):
        for p in self.children.values():
            p.terminate()
        for p in self.children.values():
            try:
                p.wait(timeout=2)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()


class IpcTests(Services):
    def test_group_disconnect_and_restart(self):
        for name in ROLES:
            self.start(name)
        def aggregate(count):
            return self.wait_for("controller", lambda d: d["responding"] == count)
        data = aggregate(11)
        self.assertFalse(data["commands_enabled"])
        self.assertEqual(data["services"]["auth"]["data"]["default_decision"], "deny")
        report = self.root / "run/box1/status.json"
        self.assertIn("usb", json.loads(report.read_text()))
        self.children["modem"].kill()
        self.children["modem"].wait(timeout=2)
        self.assertFalse(aggregate(10)["services"]["modem"]["reachable"])
        self.start("modem")
        self.assertTrue(aggregate(11)["services"]["modem"]["reachable"])

    def test_single_owner_and_graceful_exit(self):
        self.start("network")
        second = subprocess.run(self.command("network", "--serve"), capture_output=True, timeout=2)
        self.assertNotEqual(second.returncode, 0)
        self.wait_for("network", lambda d: not d["route_control"])
        p = self.children["network"]
        p.terminate()
        self.assertEqual(p.wait(timeout=2), 0)
        self.assertFalse((self.root / "run/box1-network/ipc.sock").exists())

    def test_watchdog(self):
        path = self.root / "notify.sock"
        with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as receiver:
            receiver.bind(str(path))
            receiver.settimeout(2)
            self.start("auth", path)
            self.assertEqual(receiver.recv(128), b"READY=1")
            self.assertEqual(receiver.recv(128), b"WATCHDOG=1")


if __name__ == "__main__":
    unittest.main()
