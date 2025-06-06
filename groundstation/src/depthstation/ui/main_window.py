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


class MainWindow(QMainWindow):
    def __init__(self) -> None:
        super().__init__()
        self.setWindowTitle("AeroDepth — UAV Bathymetry Ground Station")
        self.resize(1420, 880)

        self.link = LinkManager()
        self.session = MissionSession()
        self.recorder: Recorder | None = None
        self._connected = False
        self._live = False
        self._transport_name = ""
        self._last_state = 0
        self._unknown_types: set[int] = set()

        self._build_actions()
        self._build_toolbar()
        self._build_central()
        self._build_statusbar()

        self._timer = QTimer(self)
        self._timer.timeout.connect(self._tick)
        self._timer.start(100)

        self._set_connected(False)
        self._log("AeroDepth ground station ready. Connect to a payload or open a replay.")

    # ------------------------------------------------------------------ UI
    def _build_actions(self) -> None:
        self.action_connect = QAction("Connect", self)
        self.action_connect.setShortcut(QKeySequence("Ctrl+K"))
        self.action_connect.triggered.connect(self._on_connect)

        self.action_disconnect = QAction("Disconnect", self)
        self.action_disconnect.setShortcut(QKeySequence("Ctrl+Shift+K"))
        self.action_disconnect.triggered.connect(self._on_disconnect)

        self.action_start = QAction("Start mission", self)
        self.action_start.setShortcut(QKeySequence("F5"))
        self.action_start.triggered.connect(self._on_start)

        self.action_stop = QAction("Stop / retract", self)
        self.action_stop.setShortcut(QKeySequence("Shift+F5"))
        self.action_stop.triggered.connect(self._on_stop)

        self.action_abort = QAction("Abort", self)
        self.action_abort.triggered.connect(self._on_abort)

        self.action_export_csv = QAction("Export CSV", self)
        self.action_export_csv.setShortcut(QKeySequence("Ctrl+E"))
        self.action_export_csv.triggered.connect(lambda: self._export("csv"))

        self.action_export_geojson = QAction("Export GeoJSON", self)
        self.action_export_geojson.triggered.connect(lambda: self._export("geojson"))

        self.action_clear = QAction("Clear", self)
        self.action_clear.triggered.connect(self._on_clear)

    def _build_toolbar(self) -> None:
        toolbar = QToolBar("Main")
        toolbar.setMovable(False)
        self.addToolBar(toolbar)
        toolbar.addAction(self.action_connect)
        toolbar.addAction(self.action_disconnect)
        toolbar.addSeparator()
        toolbar.addAction(self.action_start)
        toolbar.addAction(self.action_stop)
        toolbar.addAction(self.action_abort)
        toolbar.addSeparator()
        toolbar.addAction(self.action_export_csv)
        toolbar.addAction(self.action_export_geojson)
        toolbar.addSeparator()
        toolbar.addAction(self.action_clear)

    def _build_central(self) -> None:
        central = QWidget()
        layout = QHBoxLayout(central)
        layout.setContentsMargins(10, 10, 10, 10)
        layout.setSpacing(10)

        layout.addWidget(self._build_side_panel())

        splitter = QSplitter(Qt.Orientation.Vertical)
        top = QSplitter(Qt.Orientation.Horizontal)
        self.plot = DepthPlot()
        self.map = TrackMap()
        top.addWidget(self.plot)
        top.addWidget(self.map)
        top.setSizes([780, 460])
        top.setStretchFactor(0, 3)
        top.setStretchFactor(1, 2)

        tabs = QTabWidget()
        self.table = QTableWidget(0, 8)
        self.table.setHorizontalHeaderLabels(
            ["UTC", "Depth m", "Temp °C", "Q", "Latitude", "Longitude", "Fix", "Stable"])
        self.table.verticalHeader().setVisible(False)
        self.table.setAlternatingRowColors(True)
        self.table.setEditTriggers(QTableWidget.EditTrigger.NoEditTriggers)
        self.table.horizontalHeader().setStretchLastSection(True)
        self.table.setColumnWidth(0, 106)
        self.table.setColumnWidth(1, 74)
        self.table.setColumnWidth(2, 68)
        self.table.setColumnWidth(3, 44)
        self.table.setColumnWidth(4, 92)
        self.table.setColumnWidth(5, 92)
        self.table.setColumnWidth(6, 72)

        self.event_log = QPlainTextEdit()
        self.event_log.setReadOnly(True)
        self.event_log.setMaximumBlockCount(1000)

        self.summary_view = QPlainTextEdit()
        self.summary_view.setReadOnly(True)
        self.summary_view.setMaximumBlockCount(200)

        tabs.addTab(self.table, "Soundings")
        tabs.addTab(self.event_log, "Event log")
        tabs.addTab(self.summary_view, "Mission summary")

        splitter.addWidget(top)
        splitter.addWidget(tabs)
        splitter.setSizes([540, 260])
        layout.addWidget(splitter, 1)

        self.setCentralWidget(central)

    def _build_side_panel(self) -> QWidget:
        panel = QFrame()
        panel.setObjectName("panel")
        panel.setMinimumWidth(340)

        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setFrameShape(QFrame.Shape.NoFrame)
        scroll.setFixedWidth(382)
        scroll.setWidget(panel)

        layout = QVBoxLayout(panel)
        layout.setContentsMargins(16, 14, 16, 14)
        layout.setSpacing(8)

        layout.addWidget(self._section("LIVE DEPTH"))
        depth_row = QHBoxLayout()
        self.depth_value = QLabel("—")
        self.depth_value.setObjectName("bigDepth")
        unit = QLabel("m")
        unit.setObjectName("bigUnit")
        depth_row.addWidget(self.depth_value)
        depth_row.addWidget(unit, 0, Qt.AlignmentFlag.AlignBottom)
        depth_row.addStretch(1)
        layout.addLayout(depth_row)

        self.quality_bar = QProgressBar()
        self.quality_bar.setRange(0, 100)
        self.quality_bar.setValue(0)
        self.quality_bar.setFormat("quality %p%")
        layout.addWidget(self.quality_bar)

        live_grid = QGridLayout()
        live_grid.setHorizontalSpacing(10)
        live_grid.setVerticalSpacing(4)
        self.temp_value = self._value_label("—")
        self.position_value = self._value_label("—")
        self.fix_value = self._value_label("—")
        self.line_value = self._value_label("—")
        self.battery_value = self._value_label("—")
        live_grid.addWidget(QLabel("Water temp"), 0, 0)
        live_grid.addWidget(self.temp_value, 0, 1)
        live_grid.addWidget(QLabel("Position"), 1, 0)
        live_grid.addWidget(self.position_value, 1, 1)
        live_grid.addWidget(QLabel("Fix"), 2, 0)
        live_grid.addWidget(self.fix_value, 2, 1)
        live_grid.addWidget(QLabel("Winch line"), 3, 0)
        live_grid.addWidget(self.line_value, 3, 1)
        live_grid.addWidget(QLabel("Battery"), 4, 0)
        live_grid.addWidget(self.battery_value, 4, 1)
        for label in live_grid.findChildren(QLabel):
            label.setObjectName("muted" if label.text() in {
                "Water temp", "Position", "Fix", "Winch line", "Battery"} else "value")
        layout.addLayout(live_grid)

        layout.addWidget(self._separator())
        layout.addWidget(self._section("MISSION"))
        form = QFormLayout()
        form.setLabelAlignment(Qt.AlignmentFlag.AlignLeft)
        form.setHorizontalSpacing(10)
        form.setVerticalSpacing(6)

        self.target_input = QDoubleSpinBox()
        self.target_input.setRange(0.5, 29.5)
        self.target_input.setSingleStep(0.5)
        self.target_input.setValue(12.0)
        self.target_input.setSuffix(" m")
        form.addRow("Target line", self.target_input)

        self.measure_input = QSpinBox()
        self.measure_input.setRange(1, 60)
        self.measure_input.setValue(5)
        self.measure_input.setSuffix(" s")
        form.addRow("Measure", self.measure_input)

        self.salinity_input = QDoubleSpinBox()
        self.salinity_input.setRange(0.0, 40.0)
        self.salinity_input.setSingleStep(0.5)
        self.salinity_input.setValue(0.0)
        self.salinity_input.setSuffix(" ppt")
        form.addRow("Salinity", self.salinity_input)
        layout.addLayout(form)

        buttons = QGridLayout()
        buttons.setSpacing(6)
        self.start_button = QPushButton("Start mission")
        self.start_button.setObjectName("primary")
        self.start_button.clicked.connect(self._on_start)
        self.stop_button = QPushButton("Stop")
        self.stop_button.setToolTip("Stop and retract the sonde")
        self.stop_button.setObjectName("warning")
        self.stop_button.clicked.connect(self._on_stop)
        self.abort_button = QPushButton("Abort")
        self.abort_button.setObjectName("danger")
        self.abort_button.clicked.connect(self._on_abort)
        self.zero_button = QPushButton("Zero")
        self.zero_button.setToolTip("Zero depth at the current surface reading")
        self.zero_button.clicked.connect(self._on_zero)
        self.apply_button = QPushButton("Apply configuration")
        self.apply_button.clicked.connect(self._on_apply_config)
        buttons.addWidget(self.start_button, 0, 0)
        buttons.addWidget(self.stop_button, 0, 1)
        buttons.addWidget(self.abort_button, 1, 0)
        buttons.addWidget(self.zero_button, 1, 1)
        buttons.addWidget(self.apply_button, 2, 0, 1, 2)
        layout.addLayout(buttons)

        layout.addWidget(self._separator())
        layout.addWidget(self._section("LINK"))
        link_grid = QGridLayout()
        link_grid.setHorizontalSpacing(10)
        link_grid.setVerticalSpacing(4)
        self.state_value = QLabel("IDLE")
        self.state_value.setObjectName("stateIdle")
        self.transport_value = self._muted_label("not connected")
        self.transport_value.setWordWrap(True)
        self.position_value.setWordWrap(True)
        self.position_value.setStyleSheet("font-size: 12px;")
        self.transport_value.setStyleSheet("font-size: 11px;")
        self.rx_value = self._muted_label("0")
        self.tx_value = self._muted_label("0")
        self.error_value = self._muted_label("0")
        link_grid.addWidget(QLabel("State"), 0, 0)
        link_grid.addWidget(self.state_value, 0, 1)
        link_grid.addWidget(QLabel("Transport"), 1, 0)
        link_grid.addWidget(self.transport_value, 1, 1)
        link_grid.addWidget(QLabel("RX / TX"), 2, 0)
        link_grid.addWidget(self.rx_value, 2, 1)
        link_grid.addWidget(QLabel("CRC / retry"), 3, 0)
        link_grid.addWidget(self.error_value, 3, 1)
        for label in link_grid.findChildren(QLabel):
            if label.text() in {"State", "Transport", "RX / TX", "CRC / retry"}:
                label.setObjectName("muted")
        layout.addLayout(link_grid)
        layout.addStretch(1)

        return scroll

    def _build_statusbar(self) -> None:
        status = QStatusBar()
        self.setStatusBar(status)
        self.status_link = QLabel("DISCONNECTED")
        self.status_link.setStyleSheet(f"color: {MUTED}; font-weight: 700;")
        self.status_stats = QLabel("0 soundings")
        self.status_record = QLabel("no recording")
        status.addWidget(self.status_link)
        status.addPermanentWidget(self.status_stats)
        status.addPermanentWidget(self.status_record)

    @staticmethod
    def _section(text: str) -> QLabel:
        label = QLabel(text)
        label.setObjectName("section")
        return label

    @staticmethod
    def _value_label(text: str) -> QLabel:
        label = QLabel(text)
        label.setObjectName("value")
        return label

    @staticmethod
    def _muted_label(text: str) -> QLabel:
        label = QLabel(text)
        label.setObjectName("muted")
        return label

    @staticmethod
    def _separator() -> QFrame:
        line = QFrame()
        line.setFrameShape(QFrame.Shape.HLine)
        line.setStyleSheet("color: #22334f;")
        return line

    # ------------------------------------------------------------- lifecycle
    def connect_tcp(self, host: str, port: int) -> None:
        self.connect_transport(TcpTransport(host, port))

    def connect_replay(self, path: str, speed: float = 1.0) -> None:
        try:
            transport = ReplayTransport(path, speed)
        except Exception as exc:
            QMessageBox.critical(self, "Replay", f"Cannot open recording:\n{exc}")
            return
        self.connect_transport(transport)

    def connect_transport(self, transport) -> None:
        try:
            self.link.connect(transport)
        except Exception as exc:
            QMessageBox.critical(self, "Connection failed", str(exc))
            return

        self._connected = True
        self._live = not isinstance(transport, ReplayTransport)
        self._transport_name = transport.name
        if isinstance(transport, ReplayTransport):
            self.transport_value.setText(transport.path.name)
        else:
            self.transport_value.setText(transport.name)
        self.transport_value.setToolTip(transport.name)

        if self._live:
            self._start_recorder()
        else:
            self._stop_recorder()
            self._log(f"Replay opened: {transport.path}")

        self._set_connected(True)
        self._log(f"Connected: {transport.name}")

    def _start_recorder(self) -> None:
        self._stop_recorder()
        folder = Path("recordings")
        path = folder / f"{self.session.default_filename('mission')}.dslog"
        try:
            self.recorder = Recorder(path)
            self.session.recording_path = path
            self.status_record.setText(f"recording {path.name}")
            self._log(f"Recording to {path}")
        except OSError as exc:
            self.recorder = None
            self._log(f"Recording disabled: {exc}")

    def _stop_recorder(self) -> None:
        if self.recorder is not None:
            self.recorder.close()
            self.recorder = None
            self.session.recording_path = None
            self.status_record.setText("no recording")

    def _on_connect(self) -> None:
        dialog = ConnectionDialog(self)
        if dialog.exec() == QDialog.DialogCode.Accepted:
            self.connect_transport(dialog.transport())

    def _on_disconnect(self) -> None:
        self.link.disconnect()
        self._stop_recorder()
        self._connected = False
        self._set_connected(False)
        self._log("Disconnected")

    def closeEvent(self, event) -> None:  # noqa: N802
        self._timer.stop()
        self.link.disconnect()
        self._stop_recorder()
        super().closeEvent(event)

    def _set_connected(self, connected: bool) -> None:
        self.action_connect.setEnabled(not connected)
        self.action_disconnect.setEnabled(connected)
        self.action_start.setEnabled(connected and self._live)
        self.action_stop.setEnabled(connected and self._live)
        self.action_abort.setEnabled(connected and self._live)
        for widget in (self.start_button, self.stop_button, self.abort_button,
                       self.zero_button, self.apply_button):
            widget.setEnabled(connected and self._live)
        if connected:
            color = ACCENT if self._live else WARNING
            text = "LIVE" if self._live else "REPLAY"
            self.status_link.setText(f"{text} · {self._transport_name}")
            self.status_link.setStyleSheet(f"color: {color}; font-weight: 700;")
        else:
            self.status_link.setText("DISCONNECTED")
            self.status_link.setStyleSheet(f"color: {MUTED}; font-weight: 700;")
            self.transport_value.setText("not connected")

    # ------------------------------------------------------------------ data
    def _tick(self) -> None:
        if self._connected:
            for frame in self.link.poll_frames():
                if self.recorder is not None:
                    encoded = p.encode_frame(frame.type, frame.seq, frame.payload,
                                             frame.flags)
                    self.recorder.write_frame(encoded, "rx")
                self._handle_frame(frame)
            for outcome in self.link.poll_outcomes():
                name = ACK_NAMES.get(outcome.result, f"result {outcome.result}")
                self._log(f"Command seq {outcome.seq}: {name} "
                          f"({outcome.attempts} attempt(s))")
                if outcome.result != p.AckResult.OK:
                    self.statusBar().showMessage(
                        f"Command {outcome.seq} failed: {name}", 4000)
            self.link.tick()
            if not self.link.connected and self._connected:
                self.status_link.setText("LINK LOST")
                self.status_link.setStyleSheet(f"color: {DANGER}; font-weight: 700;")
        self._update_link_stats()

    def _handle_frame(self, frame: p.Frame) -> None:
        try:
            message = p.unpack_message(frame)
        except p.ProtocolError as exc:
            if frame.type not in self._unknown_types:
                self._unknown_types.add(frame.type)
                self._log(f"Ignoring frame type 0x{frame.type:02X}: {exc}")
            return

        if isinstance(message, p.Hello):
            self.session.add_hello(message)
            self._log(f"HELLO: firmware {message.version >> 8}."
                      f"{message.version & 0xFF}.{message.build}, "
                      f"device 0x{message.device_id:08X}")
        elif isinstance(message, p.Heartbeat):
            self._apply_state(message.mission_state)
            self._set_battery(message.battery_mv)
        elif isinstance(message, p.DepthSample):
            sounding = self.session.add_depth(message)
            self.plot.add_sample(message.timestamp_us, message.depth_m,
                                 sounding.stable)
            self._insert_sounding(sounding)
            self._update_live(message, sounding)
            self._update_summary()
        elif isinstance(message, p.GnssFix):
            self.session.add_gnss(message)
            self.map.add_point(message.latitude_deg, message.longitude_deg,
                               self.session.last_sounding.depth_m
                               if self.session.last_sounding else 0.0)
            self.position_value.setText(f"{message.latitude_deg:.6f}\n"
                                        f"{message.longitude_deg:.6f}")
            self.fix_value.setText(FIX_NAMES.get(message.fix_type,
                                                 str(message.fix_type)))
        elif isinstance(message, p.Status):
            self.session.add_status(message)
            self._apply_state(message.mission_state)
            self._set_battery(message.battery_mv)
            self.line_value.setText(f"{message.winch_line_m:.2f} m")
            errors = [name for bit, name in ERROR_BITS
                      if message.error_flags & bit]
            if errors:
                self._log("Payload errors: " + ", ".join(errors))
        elif isinstance(message, p.Event):
            self.session.add_event(message.timestamp_us, message)
            name = EVENT_NAMES.get(message.code, f"event {message.code}")
            tag = {0: "INFO", 1: "WARN", 2: "ERROR"}.get(message.severity, "INFO")
            self._log(f"{tag}: {name} ({message.argument:.3f})")
            if message.code in (p.EventCode.MISSION_COMPLETE,
                                p.EventCode.MISSION_ABORTED,
                                p.EventCode.WINCH_STALL):
                self.statusBar().showMessage(f"{tag}: {name}", 5000)
        elif isinstance(message, p.Ack):
            pass

    def _insert_sounding(self, sounding) -> None:
        self.table.insertRow(0)
        timestamp = datetime.fromtimestamp(sounding.timestamp_us / 1e6,
                                           tz=timezone.utc).strftime("%H:%M:%S.%f")[:-3]
        values = [
            timestamp,
            f"{sounding.depth_m:.3f}",
            f"{sounding.water_temp_c:.2f}",
            f"{sounding.quality:.2f}",
            "" if sounding.latitude_deg is None else f"{sounding.latitude_deg:.7f}",
            "" if sounding.longitude_deg is None else f"{sounding.longitude_deg:.7f}",
            FIX_NAMES.get(sounding.fix_type, str(sounding.fix_type)),
            "yes" if sounding.stable else "no",
        ]
        for column, text in enumerate(values):
            item = QTableWidgetItem(text)
            if column in (1, 2, 3):
                item.setTextAlignment(Qt.AlignmentFlag.AlignRight
                                      | Qt.AlignmentFlag.AlignVCenter)
            self.table.setItem(0, column, item)
        while self.table.rowCount() > 400:
            self.table.removeRow(self.table.rowCount() - 1)

    def _update_live(self, sample: p.DepthSample, sounding) -> None:
        self.depth_value.setText(f"{sample.depth_m:.3f}")
        self.temp_value.setText(f"{sample.water_temp_c:.2f} °C")
        self.quality_bar.setValue(int(max(0.0, min(1.0, sample.quality)) * 100))
        self.action_start.setEnabled(self._connected and self._live)

    def _apply_state(self, state: int) -> None:
        self._last_state = state
        name = STATE_NAMES.get(state, str(state))
        self.state_value.setText(name)
        if state == 7:
            style = "stateFault"
        elif state == 6:
            style = "stateGood"
        elif state in (2, 3, 4, 5):
            style = "stateActive"
        else:
            style = "stateIdle"
        self.state_value.setObjectName(style)
        self.state_value.style().unpolish(self.state_value)
        self.state_value.style().polish(self.state_value)

    def _set_battery(self, millivolts: int) -> None:
        volts = millivolts / 1000.0
        self.battery_value.setText(f"{volts:.2f} V")
        color = DANGER if millivolts and millivolts < 21000 else None
        self.battery_value.setStyleSheet(f"color: {color};" if color else "")

    def _update_summary(self) -> None:
        summary = self.session.summary()
        lines = [f"{key}: {value}" for key, value in summary.items()]
        if self.session.recording_path:
            lines.append(f"recording: {self.session.recording_path}")
        self.summary_view.setPlainText("\n".join(lines))
        self.status_stats.setText(f"{summary['samples']} soundings · "
                                  f"{summary['max_depth_m']:.2f} m max")

    def _update_link_stats(self) -> None:
        stats = self.link.stats
        self.rx_value.setText(f"{stats.rx_frames} / {stats.tx_frames}")
        self.error_value.setText(f"{stats.errors} / {stats.retries}")
        if self._connected:
            label = "LIVE" if self._live else "REPLAY"
            age = stats.last_rx_age_s
            if not self._live:
                self.status_link.setText(f"REPLAY · {stats.transport}")
                self.status_link.setStyleSheet(f"color: {WARNING}; font-weight: 700;")
            elif age < 3:
                self.status_link.setText(f"{label} · {stats.transport}")
                self.status_link.setStyleSheet(f"color: {ACCENT}; font-weight: 700;")
            else:
                self.status_link.setText(f"LINK IDLE · {age:.0f}s")
                self.status_link.setStyleSheet(f"color: {WARNING}; font-weight: 700;")

    # -------------------------------------------------------------- commands
    def _send_command(self, command: p.Command, arg0: float = 0.0,
                      arg1: float = 0.0, description: str = "") -> None:
        if not (self._connected and self._live):
            self._log("Command ignored: link is not a live payload connection")
            return
        try:
            seq = self.link.send_command(command, arg0, arg1)
        except Exception as exc:
            self._log(f"Command failed: {exc}")
            return
        self._log(f"TX {description or command.name} seq={seq} "
                  f"arg0={arg0:.3f} arg1={arg1:.3f}")

    def _on_start(self) -> None:
        self._send_command(p.Command.START_MISSION, self.target_input.value(),
                           float(self.measure_input.value()), "START_MISSION")

    def _on_stop(self) -> None:
        self._send_command(p.Command.STOP_MISSION, description="STOP_MISSION")

    def _on_abort(self) -> None:
        result = QMessageBox.question(
            self, "Abort mission",
            "Stop the winch immediately and latch a fault?",
            QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No)
        if result == QMessageBox.StandardButton.Yes:
            self._send_command(p.Command.ABORT, description="ABORT")

    def _on_zero(self) -> None:
        self._send_command(p.Command.ZERO_CALIBRATE, 0.0, 0.0, "ZERO_CALIBRATE")

    def _on_apply_config(self) -> None:
        self._send_command(p.Command.SET_SALINITY, self.salinity_input.value(),
                           0.0, "SET_SALINITY")
        self._send_command(p.Command.SET_TARGET_LINE, self.target_input.value(),
                           0.0, "SET_TARGET_LINE")
        self._send_command(p.Command.SET_MEASURE_TIME,
                           float(self.measure_input.value()), 0.0,
                           "SET_MEASURE_TIME")

    # ---------------------------------------------------------------- export
    def _export(self, kind: str) -> None:
        if not self.session.samples:
            QMessageBox.information(self, "Export", "No soundings to export yet.")
            return
        suffix = ".csv" if kind == "csv" else ".geojson"
        default = self.session.default_filename() + suffix
        filters = "CSV (*.csv)" if kind == "csv" else "GeoJSON (*.geojson)"
        path, _ = QFileDialog.getSaveFileName(self, f"Export {kind.upper()}",
                                              default, filters)
        if not path:
            return
        try:
            if kind == "csv":
                written = self.session.to_csv(path)
            else:
                written = self.session.to_geojson(path)
        except OSError as exc:
            QMessageBox.critical(self, "Export failed", str(exc))
            return
        self._log(f"Exported {written}")
        self.statusBar().showMessage(f"Exported {written}", 5000)

    def _on_clear(self) -> None:
        if self.session.samples:
            result = QMessageBox.question(
                self, "Clear session",
                "Discard the current session data? Recordings on disk are kept.",
                QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No)
            if result != QMessageBox.StandardButton.Yes:
                return
        self.session.clear()
        self.plot.clear()
        self.map.clear()
        self.table.setRowCount(0)
        self.event_log.clear()
        self.summary_view.clear()
        self.depth_value.setText("—")
        self.temp_value.setText("—")
        self.quality_bar.setValue(0)
        self.status_stats.setText("0 soundings")
        self._log("Session cleared")

    def _log(self, text: str) -> None:
        stamp = datetime.now(tz=timezone.utc).strftime("%H:%M:%S")
        self.event_log.appendPlainText(f"{stamp}  {text}")
