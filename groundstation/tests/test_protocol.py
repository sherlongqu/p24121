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


class FrameTest(unittest.TestCase):
    def sample(self):
        return p.DepthSample(
            timestamp_us=1735689600000000,
            depth_m=12.345,
            raw_depth_m=12.401,
            pressure_mbar=2224.0,
            air_pressure_mbar=1013.2,
            water_temp_c=17.25,
            quality=0.94,
            flags=0x0001,
        )

    def test_golden_frame_matches_firmware(self):
        encoded = p.encode_message(self.sample(), 0x1234, p.FLAG_ACK_REQUIRED)
        self.assertEqual(encoded, p.GOLDEN_DEPTH_FRAME)
        frame = p.decode_frame(encoded[:-1])
        self.assertEqual(frame.type, p.MessageType.DEPTH)
        self.assertEqual(frame.seq, 0x1234)
        self.assertEqual(frame.flags, p.FLAG_ACK_REQUIRED)
        unpacked = p.unpack_message(frame)
        self.assertEqual(p.pack_message(unpacked), p.pack_message(self.sample()))

    def test_payload_sizes(self):
        cases = [
            (p.Hello(0x0100, 42, 0x24121001, 0x1F), 12),
            (p.Heartbeat(1000, 3, 24600, -63), 9),
            (self.sample(), 34),
            (p.GnssFix(1735689600000000, 31.230416, 121.473701, 4.5, 0.021,
                       0.034, 4, 28), 40),
            (p.Status(1000, 4, 24600, -63, 44, 5000, 12, 12.4, 0x40), 28),
            (p.Event(1735689600000000, p.EventCode.MISSION_COMPLETE, 0, 12.4), 16),
            (p.CommandMessage(p.Command.START_MISSION, 12.0, 5.0), 9),
            (p.Ack(0x1234, p.AckResult.OK), 4),
            (p.ConfigMessage(1, 35.0), 6),
        ]
        seq = 1
        for message, expected_size in cases:
            encoded = p.encode_message(message, seq)
            frame = p.decode_frame(encoded[:-1])
            self.assertEqual(len(frame.payload), expected_size)
            self.assertEqual(p.pack_message(p.unpack_message(frame)),
                             p.pack_message(message))
            seq += 1

    def test_crc_corruption_rejected(self):
        encoded = bytearray(p.encode_message(self.sample(), 1))
        encoded[12] ^= 0x01
        with self.assertRaises(p.ProtocolError):
            p.decode_frame(bytes(encoded[:-1]))

    def test_truncated_frame_rejected(self):
        encoded = p.encode_message(self.sample(), 1)
        with self.assertRaises(p.ProtocolError):
            p.decode_frame(encoded[:-3])

    def test_decoder_resynchronises(self):
        encoded = p.encode_message(self.sample(), 7)
        decoder = p.FrameDecoder()
        frames = decoder.feed(b"\x11\x22\x00" + encoded + b"\x33\x00" + encoded)
        self.assertEqual(len(frames), 2)
        self.assertEqual(frames[0].seq, 7)
        self.assertGreaterEqual(decoder.error_count, 2)

    def test_decoder_byte_at_a_time(self):
        encoded = p.encode_message(p.CommandMessage(p.Command.START_MISSION, 2.0, 1.0), 3)
        decoder = p.FrameDecoder()
        frames = []
        for byte in encoded:
            frames.extend(decoder.feed(bytes([byte])))
        self.assertEqual(len(frames), 1)
        self.assertEqual(p.unpack_message(frames[0]).command_id,
                         p.Command.START_MISSION)


class StructLayoutTest(unittest.TestCase):
    def test_sizes(self):
        self.assertEqual(struct.calcsize("<QffffffH"), 34)
        self.assertEqual(struct.calcsize("<QddfffBBH"), 40)
        self.assertEqual(struct.calcsize("<IBHbbIIfI3s"), 28)
        self.assertEqual(struct.calcsize("<QHBBf"), 16)


if __name__ == "__main__":
    unittest.main()
