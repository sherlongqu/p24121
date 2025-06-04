"""AeroDepth ground-station main window."""

from __future__ import annotations

import json
from datetime import datetime, timezone
from pathlib import Path

from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtGui import QAction, QColor, QFont, QKeySequence
from PyQt6.QtWidgets import (
    QComboBox,
    QDialog,
    QDoubleSpinBox,
    QFileDialog,
    QFormLayout,
    QFrame,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QMainWindow,
    QMessageBox,
    QPlainTextEdit,
    QProgressBar,
    QPushButton,
    QRadioButton,
    QScrollArea,
    QSpinBox,
    QSplitter,
    QStatusBar,
    QTableWidget,
    QTableWidgetItem,
    QTabWidget,
    QToolBar,
    QVBoxLayout,
    QWidget,
)

from .. import protocol as p
from ..link import LinkManager, SerialTransport, TcpTransport
from ..session import MissionSession, ReplayTransport, Recorder, utc_iso
from .map_widget import TrackMap
from .plot_widget import DepthPlot
from .theme import ACCENT, DANGER, GOOD, MUTED, WARNING

STATE_NAMES = {
    0: "IDLE", 1: "ARMED", 2: "DEPLOYING", 3: "SETTLING",
    4: "MEASURING", 5: "RETRACTING", 6: "COMPLETE", 7: "FAULT",
}
EVENT_NAMES = {
    1: "mission started", 2: "deploy started", 3: "bottom reached",
    4: "depth stable", 5: "measurement complete", 6: "retract started",
    7: "mission complete", 8: "mission aborted", 9: "winch stall",
    10: "timeout", 11: "low battery", 12: "sensor fault",
    13: "zero calibrated", 14: "link restored",
}
FIX_NAMES = {0: "NO FIX", 1: "GPS", 2: "DGPS", 3: "PPS", 4: "RTK FIXED",
             5: "RTK FLOAT"}
ACK_NAMES = {0: "OK", 1: "unknown command", 2: "invalid argument", 3: "busy",
             4: "hardware fault", 255: "timeout"}
ERROR_BITS = [
    (0x0001, "water sensor"), (0x0002, "air sensor"), (0x0004, "winch stall"),
    (0x0008, "winch encoder"), (0x0010, "RTK"), (0x0020, "radio"),
    (0x0040, "low battery"), (0x0080, "watchdog"), (0x0100, "calibration"),
]


