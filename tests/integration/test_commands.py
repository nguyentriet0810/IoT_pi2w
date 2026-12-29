# SPDX-License-Identifier: MIT
"""Exercise both directions of the Pi command path with pseudo-terminals."""
import json
import os
import select
import subprocess
import time
import unittest
import uuid

from test_active import UsbServices
from test_ipc import BUILD


class Commands(UsbServices):
    def connect(self, count=1, hello=True, **settings):
        self.ports = [self.plug(i) for i in range(count)]
        self.buffers = {fd: b"" for fd in self.ports}
        self.active("collector", **{"commands_enabled": True, **settings})
        self.active("controller")
        self.wait_for("collector", lambda d: sum(p["open"] for p in d["ports"].values()) == count)
        if hello:
            for i, port in enumerate(self.ports):
                os.write(port, self.frame(i))
            self.wait_for("collector", lambda d: sum(p["identified"] for p in d["ports"].values()) == count)

    def send(self, box="box2", name="ping", **kw):
        args = dict(op="command", id=str(uuid.uuid4()), box=box, name=name, args={})
        return self.rpc("controller", **{**args, **kw})

    def result(self, ticket, state):
        end = time.monotonic() + 2
        while True:
            result = self.rpc("controller", op="result", id=ticket["id"])
            if result.get("state") == state or time.monotonic() > end:
                self.assertEqual(result.get("state"), state, result)
                return result
            time.sleep(0.02)

    def read_command(self, i=0):
        port = self.ports[i]
        while b"\n" not in self.buffers[port]:
            self.assertTrue(select.select([port], [], [], 1.5)[0], "command not received")
            self.buffers[port] += os.read(port, 4096)
        raw, self.buffers[port] = self.buffers[port].split(b"\n", 1)
        msg = json.loads(raw)
        self.assertEqual(msg["type"], "command")
        self.assertEqual(msg["v"], 1)
        self.assertEqual(msg["uid"], self.ids[i])
        self.assertEqual(msg["session"], "boot1")
        return msg

    def ack(self, ticket, i=0, **kw):
        return self.frame(i, **{"type": "ack", "id": ticket["id"], "ok": True, **kw})

    def assert_quiet(self, delay=0.12):
        self.assertFalse(any(self.buffers.values()))
        self.assertFalse(select.select(self.ports, [], [], delay)[0])

    def test_cli_ack_and_query(self):
        self.connect()
        cli = [BUILD / "box1-controller"]
        runtime = ["--run-dir", self.root / "run"]
        with subprocess.Popen(cli + ["--command", "box2", "get_status"] + runtime,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as proc:
            msg = self.read_command()
            self.assertEqual(msg["name"], "get_status")
            self.assertEqual(msg["args"], {})
            os.write(self.ports[0], self.ack(msg, result="ready"))
            out, err = proc.communicate(timeout=3)
            self.assertEqual(proc.returncode, 0, (out, err))
        self.assertIn(msg["id"], err.decode())
        result = json.loads(out)
        self.assertEqual((result["state"], result["result"]), ("acked", "ready"))
        again = subprocess.check_output(cli + ["--result", msg["id"]] + runtime, timeout=2)
        self.assertEqual(json.loads(again), result)
        self.wait_for("controller", lambda d: d["commands_enabled"])
        self.assert_quiet()

    def test_ack_correlation_and_concurrent_telemetry(self):
        self.active("storage", test_directory=True)
        self.connect(4)
        tickets = [self.send(f"box{i+2}") for i in range(4)]
        for i, ticket in enumerate(tickets):
            self.assertEqual(self.read_command(i)["id"], ticket["id"])
            os.write(self.ports[i], self.frame(i, 0))
        self.assertEqual(self.send()["error"], "busy")
        a, b, c, d = tickets
        os.write(self.ports[0], self.ack(a, uid=self.ids[1]) + self.ack(b) +
                 self.ack(a, session="boot0") + self.ack(a, ok="true") +
                 self.ack(a, result="x"*513))
        self.wait_for("collector", lambda d: d["ports"]["box2"]["invalid"] == 4)
        self.assertFalse(self.result(a, "waiting_ack")["done"])
        response = self.ack(a, result="pong")
        os.write(self.ports[0], response[:15])
        time.sleep(0.08)
        os.write(self.ports[0], response[15:] + self.ack(a, ok=False))
        os.write(self.ports[1], self.ack(b, 1, ok=False, result="unsupported"))
        os.write(self.ports[2], self.ack(c, 2))
        os.write(self.ports[3], self.ack(d, 3))
        self.assertEqual(self.result(a, "acked")["result"], "pong")
        failure = self.result(b, "nacked")
        self.assertFalse(failure["ok"])
        self.assertEqual(failure["result"], "unsupported")
        for ticket in (c, d):
            self.assertTrue(self.result(ticket, "acked")["done"])
        self.wait_for("collector", lambda d: d["ports"]["box2"]["ignored_acks"] == 2)
        self.wait_for("storage", lambda d: d["pending"] == 4)
        self.assertEqual(self.send(id=a["id"])["error"], "duplicate_id")
        self.assert_quiet()

    def test_lost_and_late_ack(self):
        self.connect(ack_timeout_ms=250, max_retries=1)
        ticket = self.send()
        self.assertEqual(self.read_command(), self.read_command())
        self.assertEqual(self.result(ticket, "timeout")["attempts"], 2)
        another = self.send()
        self.assertEqual(self.read_command()["id"], another["id"])
        os.write(self.ports[0], self.ack(ticket))
        self.wait_for("collector", lambda d: d["ports"]["box2"]["ignored_acks"] == 1)
        self.assertEqual(self.read_command()["id"], another["id"])
        os.write(self.ports[0], self.ack(another))
        self.assertEqual(self.result(another, "acked")["attempts"], 2)
        self.assertTrue(self.result(ticket, "timeout")["done"])
        self.assert_quiet()

    def test_no_replay_for_custom_commands(self):
        self.connect(command_allowlist=["set_period"], ack_timeout_ms=200, max_retries=3)
        self.assertEqual(self.send()["error"], "not_allowed")
        ticket = self.send(name="set_period", args={"ms": 500})
        self.assertEqual(self.read_command()["args"], {"ms": 500})
        self.assertEqual(self.result(ticket, "timeout")["attempts"], 1)
        self.assert_quiet(0.3)

    def test_cancel_on_reboot_and_unplug(self):
        self.connect(2)
        a, b = self.send(), self.send("box3")
        self.read_command()
        self.read_command(1)
        os.write(self.ports[0], self.frame(0, session="boot2") + self.ack(a))
        (self.root / "sys/class/tty/ttyACM2").rename(self.root / "detached")
        self.result(a, "session_changed")
        self.result(b, "disconnected")
        self.assertEqual(self.send("box3")["error"], "offline")
        (self.root / "detached").rename(self.root / "sys/class/tty/ttyACM2")
        self.wait_for("collector", lambda d: d["ports"]["box3"]["open"])
        os.write(self.ports[1], self.frame(1))
        self.wait_for("collector", lambda d: d["ports"]["box3"]["identified"])
        self.assert_quiet(0.85)

    def test_reject_unready_bad_request(self):
        self.connect(hello=False)
        self.assertEqual(self.send()["error"], "offline")
        os.write(self.ports[0], self.frame(0))
        self.wait_for("collector", lambda d: d["collecting"])
        self.assertEqual(self.send("box6")["error"], "invalid_box")
        self.assertEqual(self.send(name="reset")["error"], "not_allowed")
        self.assertEqual(self.send(args={"extra": True})["error"], "invalid_args")
        self.assertEqual(self.send(id="123")["error"], "invalid_id")
        self.assert_quiet()

    def test_collector_restart_never_replays(self):
        self.connect(ack_timeout_ms=300)
        ticket = self.send()
        self.assertEqual(self.read_command()["id"], ticket["id"])
        self.children["collector"].kill()
        self.children["collector"].wait(timeout=2)
        self.start("collector")
        self.wait_for("collector", lambda d: d["ports"]["box2"]["open"])
        os.write(self.ports[0], self.frame(0) + self.ack(ticket))
        self.wait_for("collector", lambda d: d["ports"]["box2"]["ignored_acks"] == 1)
        lost = self.rpc("controller", op="result", id=ticket["id"])
        self.assertEqual(lost["error"], "unknown_id")
        self.assert_quiet(0.4)

    def test_disabled(self):
        self.connect(commands_enabled=False)
        self.assertEqual(self.send()["error"], "disabled")
        self.assert_quiet()


if __name__ == "__main__":
    unittest.main()
