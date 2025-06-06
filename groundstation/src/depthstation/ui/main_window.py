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


class ConnectionDialog(QDialog):
    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self.setWindowTitle("Connect to payload")
        self.setModal(True)
        self.setMinimumWidth(430)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(18, 18, 18, 18)
        layout.setSpacing(12)

        self.tcp_radio = QRadioButton("TCP / simulator")
        self.serial_radio = QRadioButton("Serial radio dongle")
        self.tcp_radio.setChecked(True)
        layout.addWidget(self.tcp_radio)

        tcp_row = QHBoxLayout()
        self.host = QLineEdit("127.0.0.1")
        self.port = QSpinBox()
        self.port.setRange(1, 65535)
        self.port.setValue(4353)
        tcp_row.addWidget(QLabel("Host"))
        tcp_row.addWidget(self.host, 1)
        tcp_row.addWidget(QLabel("Port"))
        tcp_row.addWidget(self.port)
        layout.addLayout(tcp_row)

        layout.addWidget(self.serial_radio)
        serial_row = QHBoxLayout()
        self.serial_port = QComboBox()
        self.serial_port.setEditable(True)
        self.serial_port.addItem("/dev/ttyUSB0")
        try:
            from serial.tools import list_ports  # type: ignore
            for info in list_ports.comports():
                self.serial_port.addItem(f"{info.device} — {info.description}",
                                         info.device)
        except Exception:
            pass
        self.baud = QComboBox()
        self.baud.addItems(["115200", "921600", "460800"])
        serial_row.addWidget(QLabel("Port"))
        serial_row.addWidget(self.serial_port, 1)
        serial_row.addWidget(QLabel("Baud"))
        serial_row.addWidget(self.baud)
        layout.addLayout(serial_row)

        buttons = QHBoxLayout()
        buttons.addStretch(1)
        cancel = QPushButton("Cancel")
        cancel.clicked.connect(self.reject)
        connect = QPushButton("Connect")
        connect.setObjectName("primary")
        connect.clicked.connect(self.accept)
        buttons.addWidget(cancel)
        buttons.addWidget(connect)
        layout.addLayout(buttons)

        self.tcp_radio.toggled.connect(self._update_enabled)
        self._update_enabled()

    def _update_enabled(self) -> None:
        tcp = self.tcp_radio.isChecked()
        self.host.setEnabled(tcp)
        self.port.setEnabled(tcp)
        self.serial_port.setEnabled(not tcp)
        self.baud.setEnabled(not tcp)

    def transport(self):
        if self.tcp_radio.isChecked():
            return TcpTransport(self.host.text().strip(), self.port.value())
        port = self.serial_port.currentData() or self.serial_port.currentText()
        port = str(port).split(" — ")[0]
        return SerialTransport(port, int(self.baud.currentText()))


