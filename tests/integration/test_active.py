# SPDX-License-Identifier: MIT
"""Local-only hardware substitutes. No access to physical devices or production data."""
import hashlib
import json
import os
import pty
import select
import socket
import ssl
import sqlite3
import subprocess
import time
import unittest
from test_ipc import Services


def packet(conn):
    def exact(n):
        buf = bytearray()
        while len(buf) < n:
            part = conn.recv(n - len(buf))
            if not part:
                raise EOFError("client disconnected")
            buf.extend(part)
        return bytes(buf)
    kind = exact(1)[0]
    length = 0
    for shift in range(0, 28, 7):
        b = exact(1)[0]
        length += (b & 127) << shift
        if b < 128:
            return kind, exact(length)
    raise ValueError("MQTT length")


class UsbServices(Services):
    def setUp(self):
        super().setUp()
        (self.root / "data").mkdir()
        (self.root / "dev").mkdir()
        self.ids = [f"{i:024X}" for i in range(10, 14)]
        (self.config / "boxes.json").write_text(json.dumps(
            {f"box{i+2}": uid for i, uid in enumerate(self.ids)}))

    def tty(self, name):
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        node = self.root / "dev" / name
        node.parent.mkdir(exist_ok=True, parents=True)
        node.symlink_to(os.ttyname(slave))
        return master

    def plug(self, index):
        name = f"ttyACM{3-index}"
        port = self.root / "sys/class/tty" / name
        port.mkdir(parents=True)
        dev = self.root / "hub" / str(index)
        (dev / "if").mkdir(parents=True)
        (dev / "serial").write_text(self.ids[index])
        (dev / "idVendor").write_text("0483")
        (port / "device").symlink_to(dev / "if")
        return self.tty(name)

    def rpc(self, role, **request):
        with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as s:
            s.settimeout(2)
            s.connect(str(self.root / f"run/box1-{role}/api.sock"))
            s.sendall(json.dumps(request).encode())
            return json.loads(s.recv(32768))

    def frame(self, index, seq=None, **overrides):
        data = dict(v=1, uid=self.ids[index], session="boot1", type="hello")
        if seq is not None:
            data.update(type="sample", seq=seq, timestamp_ms=seq*500, length=3000, payload="x"*3000)
        data.update(overrides)
        return (json.dumps(data)+"\n").encode()


class Active(UsbServices):
    def test_four_devices_at_two_hz(self):
        ports = [self.plug(i) for i in range(4)]
        self.active("storage",test_directory=True)
        self.active("collector")
        self.wait_for("collector",lambda d:all(port["open"] for port in d["ports"].values()))
        for i,fd in enumerate(ports):
            os.write(fd,self.frame(i))
        start=time.monotonic()
        for seq in range(10):
            time.sleep(max(0,start+seq*0.5-time.monotonic()))
            for i,fd in enumerate(ports):
                data=self.frame(i,seq)
                self.assertEqual(os.write(fd,data),len(data))
        self.wait_for("storage",lambda d:d.get("pending")==40)
        result=self.wait_for("collector",lambda d:all(p["stored"]==10 for p in d["ports"].values()))
        for item in result["ports"].values():
            for counter in ("invalid","duplicates","missing","dropped","pending"):
                self.assertEqual(item[counter],0)
        with sqlite3.connect(f"file:{self.root}/data/events.db?mode=ro",uri=True) as db:
            events=[json.loads(row[0]) for row in db.execute("SELECT body FROM pending")]
        for i,uid in enumerate(self.ids):
            selected=[e for e in events if e["box"]==f"box{i+2}"]
            self.assertEqual(sorted(e["seq"] for e in selected),list(range(10)))
            self.assertTrue(all(e["uid"]==uid and len(e["payload"])==3000 for e in selected))

    def test_replug_requires_hello_and_preserves_sequence(self):
        first, second = self.plug(0), self.plug(1)
        self.active("storage", test_directory=True)
        self.active("collector")
        self.wait_for("collector", lambda d: all(d["ports"][key]["open"]
                                                  for key in ("box2", "box3")))
        os.write(first, self.frame(0) + self.frame(0, 0))
        os.write(second, self.frame(1) + self.frame(1, 0))
        self.wait_for("storage", lambda d: d["pending"] == 2)

        # The first USB device disappears, leaving the second one running.
        sysfs = self.root / "sys/class/tty"
        detached = self.root / "detached"
        (sysfs / "ttyACM3").rename(detached)
        self.wait_for("collector", lambda d: not d["ports"]["box2"]["open"])
        os.write(second, self.frame(1, 1))
        self.wait_for("collector", lambda d: d["ports"]["box3"]["stored"] == 2)

        # Same UID on a new tty. Reject early data and spot a lost sample and a replay.
        replacement = self.tty("ttyACM7")
        detached.rename(sysfs / "ttyACM7")
        self.wait_for("collector", lambda d: d["ports"]["box2"]["open"])
        os.write(replacement, self.frame(0, 1))
        self.wait_for("collector", lambda d: d["ports"]["box2"]["invalid"] == 1)
        os.write(replacement, self.frame(0) + self.frame(0, 0) + self.frame(0, 2))
        state = self.wait_for("collector", lambda d: d["ports"]["box2"]["stored"] == 2)
        port = state["ports"]["box2"]
        self.assertEqual((port["missing"], port["duplicates"]), (1, 1))
        self.assertEqual(state["usb"]["boxes"]["box2"]["port"], "ttyACM7")

        # A real reboot starts a new sequence, even on the same port.
        os.write(replacement, self.frame(0, session="boot2") +
                 self.frame(0, 0, session="boot2"))
        self.wait_for("collector", lambda d: d["ports"]["box2"]["stored"] == 3)
        self.wait_for("storage", lambda d: d["pending"] == 5)

    def test_four_devices_fragmentation_and_restart(self):
        ports = [self.plug(i) for i in range(4)]
        self.active("collector")
        self.wait_for("collector", lambda d: all(p["open"] for p in d["ports"].values()))
        for i, fd in enumerate(ports):
            sample = self.frame(i, 0)
            os.write(fd, self.frame(i) + sample[:200])
            time.sleep(0.06)
            os.write(fd, sample[200:] + sample + self.frame(i, 2))
        os.write(ports[0], b"x"*8500+b"\n"+self.frame(1, 3)+self.frame(0, 3, length=1))
        self.wait_for("collector", lambda d: d["ports"]["box2"]["invalid"] == 3)
        self.active("storage", test_directory=True)
        state = self.wait_for("storage", lambda d: d.get("pending") == 8)
        self.assertTrue(state["durable_queue"])
        for p in self.wait_for("collector", lambda d: all(p["stored"] == 2 for p in d["ports"].values()))["ports"].values():
            self.assertEqual((p["duplicates"], p["missing"]), (1, 1))
        self.children["storage"].kill()
        self.children["storage"].wait(timeout=3)
        self.start("storage")
        self.wait_for("storage", lambda d: d.get("pending") == 8)
        first = self.rpc("storage", op="peek")["event"]
        self.assertEqual(len(first["payload"]), 3000)
        self.assertTrue(self.rpc("storage", op="push", event=first)["duplicate"])
        self.assertFalse(self.rpc("storage", op="ack", id="wrong")["ok"])
        self.assertEqual(first, self.rpc("storage", op="peek")["event"])

    def test_missing_storage_no_fallback(self):
        self.active("storage", uuid="")
        self.wait_for("storage", lambda d: not d["writing"])
        self.assertFalse(self.rpc("storage", op="peek")["ok"])
        self.assertFalse(list(self.root.rglob("*.db")))

    def test_access_and_replay(self):
        self.active("storage", test_directory=True)
        self.active("auth")
        token = "test-scanner-code"
        rule = {"sha256": hashlib.sha256(("qr:"+token).encode()).hexdigest(),
                "action": "view_status", "user": "test", "from": 0, "until": int(time.time())+3600}
        policy = self.config / "policy.json"
        policy.write_text(json.dumps([rule]))
        req = dict(source="qr", id="1"*36, token=token)
        self.assertTrue(self.rpc("auth", **req)["granted"])
        self.assertFalse(self.rpc("auth", **req)["granted"])
        reader = self.tty("serial/by-id/usb-qr")
        self.active("qr", device="/dev/serial/by-id/usb-qr")
        os.write(reader, (token+"\r\n").encode())
        self.wait_for("qr", lambda d: d["scans"] == 1 and d["rejected"] == 0)
        rule["until"] = int(time.time())-1
        policy.write_text(json.dumps([rule]))
        os.write(reader, (token+"\n").encode())
        self.wait_for("qr", lambda d: d["rejected"] == 1)
        self.assertNotIn(token.encode(), (self.root/"data/events.db").read_bytes())

    def test_uart_only_after_baud_verification(self):
        modem = self.tty("serial0")
        self.configure("modem", mode="active", baudrate=115200)
        refused = subprocess.run(self.command("modem","--serve"),capture_output=True,timeout=2)
        self.assertNotEqual(refused.returncode, 0)
        self.assertFalse(select.select([modem],[],[],0)[0])
        self.configure("hardware",modem={"device":"/dev/serial0","model":"SIM7600",
                                         "baudrate_verified":True,"ppp_verified":False})
        self.active("modem", baudrate=115200)
        for command, response in [(b"AT\r",b"\r\nOK\r\n"),
                                  (b"AT+CSQ\r",b"\r\n+CSQ: 19,99\r\n\r\nOK\r\n")]:
            self.assertTrue(select.select([modem],[],[],2)[0])
            self.assertEqual(os.read(modem,128),command)
            os.write(modem,response)
        data = self.wait_for("modem",lambda d:d["at_ready"])
        self.assertEqual(data["csq"],19)
        self.assertFalse(data["ppp_handoff"])
        self.assertFalse(data["pwrkey_control"])

    def test_auth_controller_input_and_oled(self):
        self.configure("hardware",i2c={"bus":1,"sh1106_address":"0x3C","pcf8574_address":"0x20"})
        inputs, oled = self.root/"i2c-32", self.root/"i2c-60"
        inputs.write_bytes(b"\xff")
        oled.touch()
        self.active("input", mask=3, test_i2c=True)
        self.wait_for("input", lambda d:d["buttons"] == 0)
        self.active("storage",test_directory=True)
        self.active("auth")
        self.active("controller",message_ms=1700)
        self.active("display",test_i2c=True)
        self.wait_for("display", lambda d:d["probed"])
        self.assertGreater(len(oled.read_bytes()),1024)
        rule = {"sha256":hashlib.sha256(b"rfid:AABBCCDD").hexdigest(),
                "user":"operator","action":"view_status","from":0,"until":int(time.time())+10}
        (self.config/"policy.json").write_text(json.dumps([rule]))
        self.assertTrue(self.rpc("auth",source="rfid",token="AABBCCDD",id="a"*36)["granted"])
        self.wait_for("controller",lambda d:d["detail_allowed"] and "QUEUE 0" in d["screen"])
        inputs.write_bytes(b"\xfe")
        self.wait_for("controller", lambda d: "box2 LOST 0" in d["screen"])
        self.wait_for("controller",lambda d:not d["detail_allowed"])
        self.assertEqual(self.wait_for("input",lambda _:True)["press_count"],1)

    def test_backpressure_and_card_loss(self):
        self.active("storage",test_directory=True,max_events=1)
        fd=self.plug(0)
        self.active("collector")
        self.wait_for("collector",lambda d:d["ports"]["box2"]["open"])
        os.write(fd,self.frame(0)+self.frame(0,0)+self.frame(0,1))
        self.wait_for("storage",lambda d:d["full"])
        first=self.rpc("storage",op="peek")["event"]
        self.assertEqual(first["seq"],0)
        self.wait_for("collector",lambda d:d["ports"]["box2"]["pending"]==1)
        self.assertTrue(self.rpc("storage",op="ack",id=first["id"])["ok"])
        self.wait_for("collector",lambda d:d["ports"]["box2"]["stored"]==2)
        (self.root/"data").rename(self.root/"detached")
        self.wait_for("storage",lambda d:not d["writing"])
        self.assertFalse((self.root/"data").exists())
        (self.root/"detached").rename(self.root/"data")
        self.wait_for("storage",lambda d:d.get("pending")==1)
        self.assertEqual(self.rpc("storage",op="peek")["event"]["seq"],1)

    def test_wifi_failure_and_forced_wifi(self):
        probe = socket.create_server(("127.0.0.1", 0))
        self.addCleanup(probe.close)
        cfg = dict(wifi="no-device",cellular="lo",probe_ipv4="127.0.0.1",
                   probe_port=probe.getsockname()[1])
        self.active("network",selector="auto",**cfg)
        self.wait_for("network",lambda d:d["selected"]=="lo")
        self.children["network"].terminate()
        self.children["network"].wait(timeout=2)
        self.active("network",selector="wifi",**cfg)
        data=self.wait_for("network",lambda d:d.get("requested")=="wifi")
        self.assertFalse(data["server_reachable"])
        self.assertEqual(data["selected"],"")

    def test_tls_disconnect_before_puback(self):
        self.tls_delivery(valid=True)

    def test_wrong_tls_identity(self):
        self.tls_delivery(valid=False)

    def tls_delivery(self,valid):
        cert, key = self.root/"cert.pem", self.root/"key.pem"
        subprocess.run(["openssl","req","-new","-x509","-nodes","-newkey","rsa:2048",
                        "-subj","/CN=localhost","-addext","subjectAltName=IP:127.0.0.1" if valid else "subjectAltName=IP:127.0.0.2",
                        "-days","1","-out",cert,"-keyout",key], check=True, stderr=subprocess.PIPE)
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(cert, key)
        probe = socket.create_server(("127.0.0.1", 0), backlog=256)
        self.addCleanup(probe.close)
        server = socket.create_server(("127.0.0.1", 0))
        self.addCleanup(server.close)
        server.settimeout(8)
        self.active("storage", test_directory=True)
        fd = self.plug(0)
        self.active("collector")
        self.wait_for("collector", lambda d: d["ports"]["box2"]["open"])
        os.write(fd, self.frame(0)+self.frame(0,1))
        self.wait_for("storage", lambda d: d.get("pending")==1)
        self.active("network", selector="auto", wifi="lo", probe_ipv4="127.0.0.1",
                    probe_port=probe.getsockname()[1])
        self.wait_for("network", lambda d: d["selected"]=="lo")
        self.active("mqtt", host="127.0.0.1", port=server.getsockname()[1], ca=str(cert),
                    client_id="box1-test", topic="test/events")
        if not valid:
            raw,_=server.accept()
            raw.settimeout(3)
            try:
                with tls.wrap_socket(raw,server_side=True) as peer:
                    self.assertEqual(peer.recv(1),b"")
            except (ssl.SSLError, ConnectionResetError):
                pass
            self.assertFalse(self.wait_for("mqtt",lambda _:True)["connected"])
            self.assertEqual(self.rpc("storage",op="peek")["event"]["seq"],1)
            return
        seen = []
        for acknowledge in (False, True):
            try:
                raw, _ = server.accept()
            except TimeoutError:
                self.fail(str((seen,self.wait_for("mqtt", lambda _:True), self.wait_for("network",lambda _:True))))
            raw.settimeout(4)
            with tls.wrap_socket(raw, server_side=True) as peer:
                self.assertEqual(packet(peer)[0], 0x10)
                peer.sendall(bytes.fromhex("20020000"))
                kind, data = packet(peer)
                self.assertEqual(kind & 0xf7, 0x32)
                end = int.from_bytes(data[:2],"big")+2
                self.assertEqual(data[2:end], b"test/events")
                seen.append(json.loads(data[end+2:])["id"])
                self.assertEqual(self.rpc("storage", op="peek")["event"]["id"],seen[-1])
                if acknowledge:
                    peer.sendall(b"\x40\x02"+data[end:end+2])
                    self.wait_for("storage", lambda d: d["pending"]==0)
        self.assertEqual(seen[0],seen[1])


if __name__ == "__main__":
    unittest.main()
