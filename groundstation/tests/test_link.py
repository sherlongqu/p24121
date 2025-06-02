import queue
import time
import unittest

from depthstation import protocol as p
from depthstation.link import LinkManager


class FakeTransport:
    name = "fake://test"

    def __init__(self):
        self.input: queue.Queue[bytes] = queue.Queue()
        self.writes: list[bytes] = []
        self.opened = False

    def open(self):
        self.opened = True

    def close(self):
        self.opened = False

    def read(self, timeout=0.2):
        try:
            return self.input.get(timeout=timeout)
        except queue.Empty:
            return b""

    def write(self, data):
        self.writes.append(data)


class LinkTest(unittest.TestCase):
    def test_command_ack(self):
        transport = FakeTransport()
        link = LinkManager()
        link.connect(transport)
        self.assertTrue(transport.opened)
        seq = link.send_command(p.Command.START_MISSION, 2.0, 1.0)
        self.assertEqual(len(transport.writes), 1)
        sent = p.decode_frame(transport.writes[0][:-1])
        self.assertEqual(sent.type, p.MessageType.COMMAND)
        self.assertEqual(sent.seq, seq)
        transport.input.put(p.encode_message(p.Ack(seq, p.AckResult.OK), 0))
        deadline = time.time() + 2.0
        outcomes = []
        while time.time() < deadline and not outcomes:
            outcomes = link.poll_outcomes()
            time.sleep(0.02)
        self.assertEqual(len(outcomes), 1)
        self.assertEqual(outcomes[0].result, p.AckResult.OK)
        link.disconnect()

    def test_command_retry_then_timeout(self):
        transport = FakeTransport()
        link = LinkManager()
        link.connect(transport)
        link.send_command(p.Command.STOP_MISSION)
        self.assertEqual(len(transport.writes), 1)
        now = time.monotonic()
        for _ in range(link.MAX_ATTEMPTS):
            now += link.RETRY_INTERVAL_S + 0.01
            link.tick(now)
        outcomes = link.poll_outcomes()
        self.assertEqual(len(outcomes), 1)
        self.assertEqual(outcomes[0].result, p.AckResult.TIMEOUT)
        self.assertEqual(len(transport.writes), link.MAX_ATTEMPTS)
        self.assertEqual(link.stats.retries, link.MAX_ATTEMPTS - 1)
        link.disconnect()

    def test_decoder_counts_errors(self):
        transport = FakeTransport()
        link = LinkManager()
        link.connect(transport)
        transport.input.put(b"\x01\x02\x00" + p.encode_message(
            p.Heartbeat(10, 1, 24000, -60), 1))
        deadline = time.time() + 1.0
        while time.time() < deadline and not link.frames.qsize():
            time.sleep(0.02)
        self.assertGreaterEqual(link.stats.rx_frames, 1)
        self.assertGreaterEqual(link._decoder.error_count, 1)
        link.disconnect()

    def test_send_requires_connection(self):
        link = LinkManager()
        with self.assertRaises(ConnectionError):
            link.send_message(p.CommandMessage(p.Command.STOP_MISSION), 0)


if __name__ == "__main__":
    unittest.main()
