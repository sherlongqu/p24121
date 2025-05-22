"""Transport and reliable command layer for the ground station."""

from __future__ import annotations

import queue
import socket
import threading
import time
from dataclasses import dataclass
from typing import Protocol

from . import protocol as p
from .session import ReplayTransport


class Transport(Protocol):
    name: str

    def open(self) -> None: ...
    def close(self) -> None: ...
    def read(self, timeout: float = 0.2) -> bytes: ...
    def write(self, data: bytes) -> None: ...


class TcpTransport:
    def __init__(self, host: str, port: int, connect_timeout: float = 2.0) -> None:
        self.host = host
        self.port = port
        self.connect_timeout = connect_timeout
        self.name = f"tcp://{host}:{port}"
        self._socket: socket.socket | None = None

    def open(self) -> None:
        self._socket = socket.create_connection((self.host, self.port),
                                                timeout=self.connect_timeout)
        self._socket.settimeout(0.2)
        self._socket.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)

    def close(self) -> None:
        if self._socket is not None:
            try:
                self._socket.close()
            finally:
                self._socket = None

    def read(self, timeout: float = 0.2) -> bytes:
        if self._socket is None:
            return b""
        try:
            return self._socket.recv(4096)
        except socket.timeout:
            return b""
        except OSError as exc:
            raise ConnectionError(str(exc)) from exc

    def write(self, data: bytes) -> None:
        if self._socket is None:
            raise ConnectionError("not connected")
        self._socket.sendall(data)


class SerialTransport:
    def __init__(self, port: str, baud: int = 115200) -> None:
        self.port = port
        self.baud = baud
        self.name = f"serial://{port}@{baud}"
        self._serial = None

    def open(self) -> None:
        try:
            import serial  # type: ignore
        except ImportError as exc:
            raise RuntimeError("pyserial is required for serial links") from exc
        self._serial = serial.Serial(self.port, self.baud, timeout=0.2)

    def close(self) -> None:
        if self._serial is not None:
            try:
                self._serial.close()
            finally:
                self._serial = None

    def read(self, timeout: float = 0.2) -> bytes:
        if self._serial is None:
            return b""
        return self._serial.read(4096)

    def write(self, data: bytes) -> None:
        if self._serial is None:
            raise ConnectionError("not connected")
        self._serial.write(data)


@dataclass
class LinkStats:
    transport: str = ""
    rx_frames: int = 0
    tx_frames: int = 0
    errors: int = 0
    retries: int = 0
    last_rx_us: int = 0
    connected: bool = False

    @property
    def last_rx_age_s(self) -> float:
        if self.last_rx_us == 0:
            return float("inf")
        return time.time() - self.last_rx_us / 1e6


@dataclass
class CommandOutcome:
    seq: int
    result: int
    attempts: int


@dataclass
class _Pending:
    msg_type: int
    payload: bytes
    seq: int
    attempts: int
    next_retry: float


class LinkManager:
    RETRY_INTERVAL_S = 0.25
    MAX_ATTEMPTS = 4

    def __init__(self) -> None:
        self.stats = LinkStats()
        self.frames: queue.Queue[p.Frame] = queue.Queue()
        self.outcomes: queue.Queue[CommandOutcome] = queue.Queue()
        self._transport: Transport | None = None
        self._thread: threading.Thread | None = None
        self._stop = threading.Event()
        self._write_lock = threading.Lock()
        self._decoder = p.FrameDecoder()
        self._seq: dict[int, int] = {}
        self._pending: dict[int, _Pending] = {}

    def connect(self, transport: Transport) -> None:
        self.disconnect()
        transport.open()
        self._transport = transport
        self._decoder = p.FrameDecoder()
        self._stop.clear()
        self.stats = LinkStats(transport=transport.name, connected=True)
        self._thread = threading.Thread(target=self._reader, name="aerolink-reader",
                                        daemon=True)
        self._thread.start()

    def disconnect(self) -> None:
        self._stop.set()
        transport = self._transport
        if transport is not None:
            try:
                transport.close()
            except OSError:
                pass
        if self._thread is not None and self._thread is not threading.current_thread():
            self._thread.join(timeout=1.0)
        self._thread = None
        self._transport = None
        self.stats.connected = False
        self._pending.clear()

    @property
    def connected(self) -> bool:
        return (self._transport is not None and self.stats.connected
                and not self._stop.is_set())

    def _next_seq(self, msg_type: int) -> int:
        value = self._seq.get(msg_type, 0)
        self._seq[msg_type] = (value + 1) & 0xFFFF
        return value

    def _reader(self) -> None:
        while not self._stop.is_set():
            transport = self._transport
            if transport is None:
                break
            try:
                data = transport.read(0.2)
            except (ConnectionError, OSError):
                break
            except Exception:
                self.stats.errors += 1
                break
            if not data:
                continue
            self.stats.last_rx_us = int(time.time() * 1e6)
            for frame in self._decoder.feed(data):
                self.stats.rx_frames += 1
                if frame.type == p.MessageType.ACK:
                    self._handle_ack(frame)
                self.frames.put(frame)
        self.stats.connected = False

    def _handle_ack(self, frame: p.Frame) -> None:
        try:
            ack = p.unpack_message(frame)
        except p.ProtocolError:
            self.stats.errors += 1
            return
        assert isinstance(ack, p.Ack)
        pending = self._pending.pop(ack.acked_seq, None)
        if pending is not None:
            self.outcomes.put(CommandOutcome(ack.acked_seq, ack.result,
                                             pending.attempts))

    def send_message(self, message: object, flags: int = 0,
                     expect_ack: bool = False) -> int:
        transport = self._transport
        if transport is None:
            raise ConnectionError("link not connected")
        msg_type, payload = p.pack_message(message)
        seq = self._next_seq(msg_type)
        encoded = p.encode_frame(msg_type, seq, payload, flags)
        with self._write_lock:
            transport.write(encoded)
        self.stats.tx_frames += 1
        if expect_ack:
            self._pending[seq] = _Pending(
                msg_type=msg_type, payload=payload, seq=seq, attempts=1,
                next_retry=time.monotonic() + self.RETRY_INTERVAL_S)
        return seq

    def send_command(self, command: p.Command, arg0: float = 0.0,
                     arg1: float = 0.0) -> int:
        return self.send_message(
            p.CommandMessage(int(command), float(arg0), float(arg1)),
            flags=p.FLAG_ACK_REQUIRED, expect_ack=True)

    def tick(self, now: float | None = None) -> None:
        if now is None:
            now = time.monotonic()
        for seq, pending in list(self._pending.items()):
            if now < pending.next_retry:
                continue
            if pending.attempts >= self.MAX_ATTEMPTS:
                self._pending.pop(seq, None)
                self.outcomes.put(CommandOutcome(seq, p.AckResult.TIMEOUT,
                                                 pending.attempts))
                continue
            encoded = p.encode_frame(pending.msg_type, pending.seq, pending.payload,
                                     p.FLAG_ACK_REQUIRED | p.FLAG_RETRANSMIT)
            transport = self._transport
            if transport is None:
                self._pending.pop(seq, None)
                self.outcomes.put(CommandOutcome(seq, p.AckResult.TIMEOUT,
                                                 pending.attempts))
                continue
            try:
                with self._write_lock:
                    transport.write(encoded)
            except (ConnectionError, OSError):
                self._pending.pop(seq, None)
                self.outcomes.put(CommandOutcome(seq, p.AckResult.TIMEOUT,
                                                 pending.attempts))
                continue
            pending.attempts += 1
            pending.next_retry = now + self.RETRY_INTERVAL_S
            self.stats.retries += 1
            self.stats.tx_frames += 1

    def poll_frames(self, limit: int = 200) -> list[p.Frame]:
        result = []
        for _ in range(limit):
            try:
                result.append(self.frames.get_nowait())
            except queue.Empty:
                break
        return result

    def poll_outcomes(self) -> list[CommandOutcome]:
        result = []
        while True:
            try:
                result.append(self.outcomes.get_nowait())
            except queue.Empty:
                break
        return result
