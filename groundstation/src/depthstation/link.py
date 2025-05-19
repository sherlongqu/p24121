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


