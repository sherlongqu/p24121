"""AeroLink protocol implementation.

This module is a byte-for-byte mirror of ``firmware/src/telemetry.c``. The C and
Python test suites share a golden frame so a protocol change cannot silently
diverge between the payload and the ground station.

No Qt or serial imports live here; the module is safe to use headless and in
unit tests.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass
from enum import IntEnum
from typing import Iterable

MAGIC = b"\xa5\x5a"
VERSION = 1
HEADER_SIZE = 9
CRC_SIZE = 2
MAX_PAYLOAD = 512
MAX_FRAME = HEADER_SIZE + MAX_PAYLOAD + CRC_SIZE
MAX_ENCODED = MAX_FRAME + MAX_FRAME // 254 + 1
STREAM_LIMIT = 600

FLAG_ACK_REQUIRED = 0x01
FLAG_RETRANSMIT = 0x02
FLAG_PRIORITY = 0x04
FLAG_SIMULATED = 0x08


class MessageType(IntEnum):
    HELLO = 0x01
    HEARTBEAT = 0x02
    DEPTH = 0x03
    GNSS = 0x04
    STATUS = 0x05
    EVENT = 0x06
    COMMAND = 0x10
    ACK = 0x11
    CONFIG = 0x12
    CONFIG_ACK = 0x13
    LOG = 0x20
    RTCM = 0x21


class Command(IntEnum):
    START_MISSION = 1
    STOP_MISSION = 2
    DEPLOY = 3
    RETRACT = 4
    ZERO_CALIBRATE = 5
    SET_SALINITY = 6
    REQUEST_STATUS = 7
    ABORT = 8
    CLEAR_FAULT = 9
    SET_TARGET_LINE = 10
    SET_MEASURE_TIME = 11
    SET_SETTLE_TIME = 12


class AckResult(IntEnum):
    OK = 0
    UNKNOWN_COMMAND = 1
    INVALID_ARGUMENT = 2
    BUSY = 3
    HARDWARE_FAULT = 4
    TIMEOUT = 255


class MissionState(IntEnum):
    IDLE = 0
    ARMED = 1
    DEPLOYING = 2
    SETTLING = 3
    MEASURING = 4
    RETRACTING = 5
    COMPLETE = 6
    FAULT = 7


class EventCode(IntEnum):
    MISSION_STARTED = 1
    DEPLOY_STARTED = 2
    BOTTOM_REACHED = 3
    DEPTH_STABLE = 4
    MEASURE_COMPLETE = 5
    RETRACT_STARTED = 6
    MISSION_COMPLETE = 7
    MISSION_ABORTED = 8
    WINCH_STALL = 9
    TIMEOUT = 10
    LOW_BATTERY = 11
    SENSOR_FAULT = 12
    ZERO_CALIBRATED = 13
    LINK_RESTORED = 14


class FixType(IntEnum):
    NONE = 0
    GPS = 1
    DGPS = 2
    PPS = 3
    RTK_FIXED = 4
    RTK_FLOAT = 5


class DepthFlag(IntEnum):
    STABLE = 0x0001
    CALIBRATED = 0x0002
    SENSOR_FAULT = 0x0004
    OUTLIER_REJECTED = 0x0008
    SIMULATED = 0x0010


class ProtocolError(ValueError):
    """Raised when a frame or payload is malformed."""


@dataclass(frozen=True)
class Frame:
    type: int
    flags: int
    seq: int
    payload: bytes


@dataclass(frozen=True)
class Hello:
    version: int
    build: int
    device_id: int
    capabilities: int


@dataclass(frozen=True)
class Heartbeat:
    uptime_ms: int
    mission_state: int
    battery_mv: int
    rssi_dbm: int


@dataclass(frozen=True)
class DepthSample:
    timestamp_us: int
    depth_m: float
    raw_depth_m: float
    pressure_mbar: float
    air_pressure_mbar: float
    water_temp_c: float
    quality: float
    flags: int


@dataclass(frozen=True)
class GnssFix:
    timestamp_us: int
    latitude_deg: float
    longitude_deg: float
    altitude_msl_m: float
    horizontal_accuracy_m: float
    vertical_accuracy_m: float
    fix_type: int
    satellites: int


@dataclass(frozen=True)
class Status:
    uptime_ms: int
    mission_state: int
    battery_mv: int
    rssi_dbm: int
    cpu_temp_c: int
    samples: int
    rejected: int
    winch_line_m: float
    error_flags: int


@dataclass(frozen=True)
class Event:
    timestamp_us: int
    code: int
    severity: int
    argument: float


@dataclass(frozen=True)
class CommandMessage:
    command_id: int
    arg0: float = 0.0
    arg1: float = 0.0


@dataclass(frozen=True)
class Ack:
    acked_seq: int
    result: int


@dataclass(frozen=True)
class ConfigMessage:
    key: int
    value: float


def crc16(data: bytes) -> int:
    """CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF)."""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def cobs_encode(data: bytes) -> bytes:
    output = bytearray([0])
    code_index = 0
    code = 1
    for byte in data:
        if byte == 0:
            output[code_index] = code
            code = 1
            code_index = len(output)
            output.append(0)
        else:
            output.append(byte)
            code += 1
            if code == 0xFF:
                output[code_index] = code
                code = 1
                code_index = len(output)
                output.append(0)
    output[code_index] = code
    return bytes(output)

def cobs_decode(data: bytes) -> bytes:
    output = bytearray()
    index = 0
    length = len(data)
    while index < length:
        code = data[index]
        index += 1
        if code == 0:
            raise ProtocolError("zero code byte in COBS block")
        end = index + code - 1
        if end > length:
            raise ProtocolError("truncated COBS block")
        output.extend(data[index:end])
        index = end
        if code < 0xFF and index < length:
            output.append(0)
    return bytes(output)


def encode_frame(msg_type: int, seq: int, payload: bytes, flags: int = 0) -> bytes:
    if len(payload) > MAX_PAYLOAD:
        raise ProtocolError("payload too large")
    header = struct.pack("<2sBBBHH", MAGIC, VERSION, int(msg_type), flags & 0xFF,
                         seq & 0xFFFF, len(payload))
    body = header + payload
    body += struct.pack("<H", crc16(body))
    return cobs_encode(body) + b"\x00"


def decode_frame(encoded: bytes) -> Frame:
    """Decode one COBS block (without the trailing 0x00)."""
    try:
        raw = cobs_decode(encoded)
    except ProtocolError:
        raise
    if len(raw) < HEADER_SIZE + CRC_SIZE:
        raise ProtocolError("frame too short")
    if raw[:2] != MAGIC:
        raise ProtocolError("bad magic")
    if raw[2] != VERSION:
        raise ProtocolError(f"unsupported version {raw[2]}")
    msg_type, flags, seq, payload_len = struct.unpack_from("<BBHH", raw, 3)
    if payload_len > MAX_PAYLOAD:
        raise ProtocolError("payload length out of range")
    expected = HEADER_SIZE + payload_len + CRC_SIZE
    if len(raw) != expected:
        raise ProtocolError("length mismatch")
    received = struct.unpack_from("<H", raw, HEADER_SIZE + payload_len)[0]
    expected_crc = crc16(raw[:HEADER_SIZE + payload_len])
    if received != expected_crc:
        raise ProtocolError("CRC mismatch")
    return Frame(type=msg_type, flags=flags, seq=seq,
                 payload=raw[HEADER_SIZE:HEADER_SIZE + payload_len])


class FrameDecoder:
    """Incremental 0x00-delimited frame decoder with resynchronisation."""

    def __init__(self) -> None:
        self._buffer = bytearray()
        self.frame_count = 0
        self.error_count = 0

    def reset(self) -> None:
        self._buffer.clear()

    def feed(self, data: bytes) -> list[Frame]:
        frames: list[Frame] = []
        for byte in data:
            if byte == 0:
                if not self._buffer:
                    continue
                block = bytes(self._buffer)
                self._buffer.clear()
                try:
                    frame = decode_frame(block)
                except ProtocolError:
                    self.error_count += 1
                    continue
                self.frame_count += 1
                frames.append(frame)
            else:
                self._buffer.append(byte)
                if len(self._buffer) > STREAM_LIMIT:
                    self._buffer.clear()
                    self.error_count += 1
        return frames


def pack_message(message: object) -> tuple[int, bytes]:
    if isinstance(message, Hello):
        return MessageType.HELLO, struct.pack("<HHII", message.version, message.build,
                                              message.device_id, message.capabilities)
    if isinstance(message, Heartbeat):
        return MessageType.HEARTBEAT, struct.pack("<IBHbB", message.uptime_ms,
                                                  message.mission_state,
                                                  message.battery_mv,
                                                  message.rssi_dbm, 0)
    if isinstance(message, DepthSample):
        return MessageType.DEPTH, struct.pack(
            "<QffffffH", message.timestamp_us, message.depth_m, message.raw_depth_m,
            message.pressure_mbar, message.air_pressure_mbar,
            message.water_temp_c, message.quality, message.flags)
    if isinstance(message, GnssFix):
        return MessageType.GNSS, struct.pack(
            "<QddfffBBH", message.timestamp_us, message.latitude_deg,
            message.longitude_deg, message.altitude_msl_m,
            message.horizontal_accuracy_m, message.vertical_accuracy_m,
            message.fix_type, message.satellites, 0)
    if isinstance(message, Status):
        return MessageType.STATUS, struct.pack(
            "<IBHbbIIfI3s", message.uptime_ms, message.mission_state,
            message.battery_mv, message.rssi_dbm, message.cpu_temp_c,
            message.samples, message.rejected, message.winch_line_m,
            message.error_flags, b"\x00\x00\x00")
    if isinstance(message, Event):
        return MessageType.EVENT, struct.pack(
            "<QHBBf", message.timestamp_us, message.code, message.severity, 0,
            message.argument)
    if isinstance(message, CommandMessage):
        return MessageType.COMMAND, struct.pack("<Bff", int(message.command_id),
                                                message.arg0, message.arg1)
    if isinstance(message, Ack):
        return MessageType.ACK, struct.pack("<HBB", message.acked_seq,
                                            message.result, 0)
    if isinstance(message, ConfigMessage):
        return MessageType.CONFIG, struct.pack("<BBf", message.key, 0, message.value)
    raise TypeError(f"cannot pack {type(message).__name__}")


def encode_message(message: object, seq: int, flags: int = 0) -> bytes:
    msg_type, payload = pack_message(message)
    return encode_frame(msg_type, seq, payload, flags)


def unpack_message(frame: Frame) -> object:
    payload = frame.payload
    if frame.type == MessageType.HELLO:
        if len(payload) != 12:
            raise ProtocolError("bad HELLO length")
        return Hello(*struct.unpack("<HHII", payload))
    if frame.type == MessageType.HEARTBEAT:
        if len(payload) != 9:
            raise ProtocolError("bad HEARTBEAT length")
        uptime, state, battery, rssi, _ = struct.unpack("<IBHbB", payload)
        return Heartbeat(uptime, state, battery, rssi)
    if frame.type == MessageType.DEPTH:
        if len(payload) != 34:
            raise ProtocolError("bad DEPTH length")
        return DepthSample(*struct.unpack("<QffffffH", payload))
    if frame.type == MessageType.GNSS:
        if len(payload) != 40:
            raise ProtocolError("bad GNSS length")
        values = list(struct.unpack("<QddfffBBH", payload))
        values.pop()  # reserved
        return GnssFix(*values)
    if frame.type == MessageType.STATUS:
        if len(payload) != 28:
            raise ProtocolError("bad STATUS length")
        values = list(struct.unpack("<IBHbbIIfI3s", payload))
        values.pop()  # reserved
        return Status(*values)
    if frame.type == MessageType.EVENT:
        if len(payload) != 16:
            raise ProtocolError("bad EVENT length")
        timestamp, code, severity, _reserved, argument = struct.unpack("<QHBBf", payload)
        return Event(timestamp, code, severity, argument)
    if frame.type == MessageType.COMMAND:
        if len(payload) != 9:
            raise ProtocolError("bad COMMAND length")
        return CommandMessage(*struct.unpack("<Bff", payload))
    if frame.type == MessageType.ACK:
        if len(payload) != 4:
            raise ProtocolError("bad ACK length")
        acked, result, _reserved = struct.unpack("<HBB", payload)
        return Ack(acked, result)
    if frame.type == MessageType.CONFIG:
        if len(payload) != 6:
            raise ProtocolError("bad CONFIG length")
        key, _reserved, value = struct.unpack("<BBf", payload)
        return ConfigMessage(key, value)
    raise ProtocolError(f"unknown message type 0x{frame.type:02X}")


def iter_frames(data: bytes) -> Iterable[Frame]:
    yield from FrameDecoder().feed(data)


GOLDEN_DEPTH_FRAME = bytes.fromhex(
    "09 A5 5A 01 03 01 34 12 22 01 07 60 0C BA 99 2A 06 09 1F 85 "
    "45 41 7F 6A 46 41 01 07 0B 45 CD 4C 7D 44 01 08 8A 41 D7 A3 "
    "70 3F 01 03 16 78 00"
)
