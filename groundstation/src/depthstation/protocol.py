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
