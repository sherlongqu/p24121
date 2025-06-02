import struct
import unittest

from depthstation import protocol as p


class CrcCobsTest(unittest.TestCase):
    def test_crc_known_vector(self):
        self.assertEqual(p.crc16(b"123456789"), 0x29B1)
        self.assertEqual(p.crc16(b""), 0xFFFF)

    def test_cobs_known_vectors(self):
        self.assertEqual(p.cobs_encode(b"\x00"), b"\x01\x01")
        self.assertEqual(p.cobs_encode(b"\x00\x00"), b"\x01\x01\x01")
        self.assertEqual(p.cobs_encode(b""), b"\x01")
        self.assertEqual(p.cobs_decode(b"\x01\x01"), b"\x00")

    def test_cobs_roundtrip(self):
        samples = [b"", b"a", b"a\x00b", bytes(range(256)), b"\x00" * 600,
                   bytes((i * 37) & 0xFF for i in range(600))]
        for raw in samples:
            encoded = p.cobs_encode(raw)
            self.assertNotIn(0, encoded)
            self.assertEqual(p.cobs_decode(encoded), raw)

    def test_cobs_rejects_bad_block(self):
        with self.assertRaises(p.ProtocolError):
            p.cobs_decode(b"\x00")
        with self.assertRaises(p.ProtocolError):
            p.cobs_decode(b"\x03\x01")


