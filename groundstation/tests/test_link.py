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


