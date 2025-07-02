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


