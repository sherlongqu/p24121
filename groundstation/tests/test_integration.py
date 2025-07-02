"""End-to-end test: firmware simulator -> TCP -> Python protocol decoder."""

from __future__ import annotations

import os
import socket
import subprocess
import time
import unittest
from pathlib import Path

from depthstation import protocol as p

ROOT = Path(__file__).resolve().parents[2]
SIM_BIN = ROOT / "firmware" / "build" / "aerodepth-sim"


def free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


@unittest.skipUnless(SIM_BIN.exists(), "firmware simulator not built")
class SimulatorIntegrationTest(unittest.TestCase):
    def test_start_mission_and_receive_complete(self):
        port = free_port()
        env = dict(os.environ)
        env["AERODEPTH_PORT"] = str(port)
        process = subprocess.Popen(
            [str(SIM_BIN), "--duration", "30"],
            cwd=str(ROOT), env=env,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            sock.settimeout(0.5)
            deadline = time.time() + 5.0
            while True:
                try:
                    sock.connect(("127.0.0.1", port))
                    break
                except OSError:
                    if time.time() > deadline:
                        self.fail("simulator did not open its TCP port")
                    time.sleep(0.05)

            command = p.CommandMessage(p.Command.START_MISSION, 2.0, 1.0)
            sock.sendall(p.encode_message(command, 1, p.FLAG_ACK_REQUIRED))

            decoder = p.FrameDecoder()
            events: list[int] = []
            depths: list[float] = []
            ack_ok = False
            complete = False
            deadline = time.time() + 20.0
            while time.time() < deadline and not complete:
                try:
                    data = sock.recv(4096)
                except socket.timeout:
                    continue
                if not data:
                    break
                for frame in decoder.feed(data):
                    message = p.unpack_message(frame)
                    if isinstance(message, p.Ack):
                        ack_ok = ack_ok or message.result == p.AckResult.OK
                    elif isinstance(message, p.DepthSample):
                        depths.append(message.depth_m)
                    elif isinstance(message, p.Event):
                        events.append(message.code)
                        if message.code == p.EventCode.MISSION_COMPLETE:
                            complete = True

            self.assertTrue(ack_ok, "no successful command ACK")
            self.assertTrue(complete, f"mission did not complete; events={events}")
            self.assertGreaterEqual(len(depths), 10)
            self.assertGreater(max(depths), 1.5)
            self.assertIn(p.EventCode.DEPLOY_STARTED, events)
            self.assertIn(p.EventCode.BOTTOM_REACHED, events)
            sock.close()
        finally:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=3)
            for stream in (process.stdout, process.stderr):
                if stream is not None:
                    stream.close()


if __name__ == "__main__":
    unittest.main()
