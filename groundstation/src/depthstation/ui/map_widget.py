"""Minimal local-ENU track map drawn with QPainter."""

from __future__ import annotations

import math

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import QColor, QFont, QPainter, QPainterPath, QPen
from PyQt6.QtWidgets import QSizePolicy, QWidget

from ..geo import LocalFrame
from .theme import ACCENT, BACKGROUND, BORDER, GRID, MUTED, TEXT, WARNING


class TrackMap(QWidget):
    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self.origin: LocalFrame | None = None
        self.points: list[tuple[float, float, float]] = []
        self.setMinimumSize(260, 240)
        self.setSizePolicy(QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Expanding)

    def clear(self) -> None:
        self.origin = None
        self.points.clear()
        self.update()

    def add_point(self, latitude_deg: float, longitude_deg: float, depth_m: float) -> None:
        if self.origin is None:
            self.origin = LocalFrame(latitude_deg, longitude_deg)
        east, north = self.origin.to_local(latitude_deg, longitude_deg)
        self.points.append((east, north, depth_m))
        if len(self.points) > 6000:
            self.points = self.points[-6000:]
        self.update()

    def _bounds(self) -> tuple[float, float, float, float]:
        east = [point[0] for point in self.points]
        north = [point[1] for point in self.points]
        return min(east), max(east), min(north), max(north)

    def paintEvent(self, event) -> None:  # noqa: N802
        painter = QPainter(self)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing, True)
        painter.fillRect(self.rect(), QColor(BACKGROUND))
        painter.setPen(QPen(QColor(BORDER), 1))
        painter.drawRoundedRect(self.rect().adjusted(1, 1, -1, -1), 8, 8)

        title_font = QFont(self.font())
        title_font.setPointSize(10)
        title_font.setBold(True)
        painter.setFont(title_font)
        painter.setPen(QColor(TEXT))
        painter.drawText(QRectF(18, 8, self.width() - 36, 18),
                         Qt.AlignmentFlag.AlignLeft, "SURVEY TRACK")

        area = QRectF(self.rect()).adjusted(34, 32, -30, -46)
        if not self.points:
            painter.setPen(QColor(MUTED))
            painter.drawText(area, Qt.AlignmentFlag.AlignCenter,
                             "Waiting for GNSS fixes…")
            return

        min_e, max_e, min_n, max_n = self._bounds()
        span = max(max_e - min_e, max_n - min_n, 5.0) * 1.25
        center_e = (min_e + max_e) / 2
        center_n = (min_n + max_n) / 2
        scale = min(area.width(), area.height()) / span

        def to_screen(east: float, north: float) -> QPointF:
            x = area.center().x() + (east - center_e) * scale
            y = area.center().y() - (north - center_n) * scale
            return QPointF(x, y)

        # Grid with a 1/2/5 x 10^n step.
        raw_step = span / 5.0
        magnitude = 10 ** math.floor(math.log10(raw_step)) if raw_step > 0 else 1
        step = magnitude
        for candidate in (1, 2, 5, 10):
            if candidate * magnitude >= raw_step:
                step = candidate * magnitude
                break

        painter.setFont(QFont(self.font().family(), 8))
        start_e = math.floor((center_e - span / 2) / step) * step
        east = start_e
        while east <= center_e + span / 2:
            x = to_screen(east, 0).x()
            painter.setPen(QPen(QColor(GRID), 1))
            painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()))
            painter.setPen(QColor(MUTED))
            painter.drawText(QRectF(x - 20, area.bottom() + 4, 40, 14),
                             Qt.AlignmentFlag.AlignCenter, f"{east:.0f}")
            east += step
        start_n = math.floor((center_n - span / 2) / step) * step
        north = start_n
        while north <= center_n + span / 2:
            y = to_screen(0, north).y()
            painter.setPen(QPen(QColor(GRID), 1))
            painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y))
            painter.setPen(QColor(MUTED))
            painter.drawText(QRectF(2, y - 7, 28, 14),
                             Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter,
                             f"{north:.0f}")
            north += step

        painter.setPen(QPen(QColor(BORDER), 1))
        painter.drawRect(area)

        path = QPainterPath()
        for index, (east, north, _depth) in enumerate(self.points):
            point = to_screen(east, north)
            if index == 0:
                path.moveTo(point)
            else:
                path.lineTo(point)
        painter.setPen(QPen(QColor(ACCENT), 2.0))
        painter.drawPath(path)

        for index, (east, north, depth) in enumerate(self.points):
            if index % max(1, len(self.points) // 80) != 0:
                continue
            point = to_screen(east, north)
            color = QColor(ACCENT)
            color.setAlpha(150)
            painter.setBrush(color)
            painter.setPen(Qt.PenStyle.NoPen)
            painter.drawEllipse(point, 2.2, 2.2)

        last = to_screen(self.points[-1][0], self.points[-1][1])
        painter.setBrush(QColor(WARNING))
        painter.setPen(QPen(QColor(BACKGROUND), 2))
        painter.drawEllipse(last, 5, 5)

        # North arrow and scale bar.
        painter.setPen(QPen(QColor(MUTED), 1.4))
        painter.drawLine(QPointF(area.right() - 20, area.top() + 18),
                         QPointF(area.right() - 20, area.top() + 4))
        painter.setBrush(QColor(MUTED))
        painter.drawPolygon(QPointF(area.right() - 20, area.top() + 2),
                            QPointF(area.right() - 24, area.top() + 10),
                            QPointF(area.right() - 16, area.top() + 10))
        painter.drawText(QRectF(area.right() - 30, area.top() + 20, 20, 12),
                         Qt.AlignmentFlag.AlignCenter, "N")

        bar_m = step
        bar_px = bar_m * scale
        painter.setPen(QPen(QColor(MUTED), 2))
        y = area.bottom() - 10
        painter.drawLine(QPointF(area.left() + 4, y), QPointF(area.left() + 4 + bar_px, y))
        painter.drawText(QRectF(area.left(), y - 16, bar_px + 10, 14),
                         Qt.AlignmentFlag.AlignLeft, f"{bar_m:.0f} m")
