"""Custom QPainter depth/time plot (no pyqtgraph dependency)."""

from __future__ import annotations

from collections import deque

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import QColor, QFont, QPainter, QPainterPath, QPen
from PyQt6.QtWidgets import QSizePolicy, QWidget

from .theme import ACCENT, BACKGROUND, BORDER, GRID, MUTED, TEXT, WARNING


class DepthPlot(QWidget):
    MAX_POINTS = 4000
    WINDOW_S = 120.0

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self.samples: deque[tuple[float, float, bool]] = deque(maxlen=self.MAX_POINTS)
        self._start_us: int | None = None
        self.setMinimumSize(360, 240)
        self.setSizePolicy(QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Expanding)

    def clear(self) -> None:
        self.samples.clear()
        self._start_us = None
        self.update()

    def add_sample(self, timestamp_us: int, depth_m: float, stable: bool) -> None:
        if self._start_us is None:
            self._start_us = timestamp_us
        self.samples.append(((timestamp_us - self._start_us) / 1e6, depth_m, stable))
        self.update()

    def paintEvent(self, event) -> None:  # noqa: N802
        painter = QPainter(self)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing, True)
        painter.fillRect(self.rect(), QColor(BACKGROUND))
        painter.setPen(QPen(QColor(BORDER), 1))
        painter.drawRoundedRect(self.rect().adjusted(1, 1, -1, -1), 8, 8)

        area = QRectF(self.rect()).adjusted(58, 26, -22, -42)
        title_font = QFont(self.font())
        title_font.setPointSize(10)
        title_font.setBold(True)
        painter.setFont(title_font)
        painter.setPen(QColor(TEXT))
        painter.drawText(QRectF(18, 8, self.width() - 36, 18),
                         Qt.AlignmentFlag.AlignLeft, "DEPTH PROFILE")

        if not self.samples:
            painter.setPen(QColor(MUTED))
            painter.drawText(area, Qt.AlignmentFlag.AlignCenter,
                             "Waiting for DEPTH frames…")
            return

        last_t = self.samples[-1][0]
        x_min = max(0.0, last_t - self.WINDOW_S)
        x_max = max(x_min + 10.0, last_t)
        max_depth = max(1.0, max(sample[1] for sample in self.samples) * 1.15)

        def x_for(t: float) -> float:
            return area.left() + (t - x_min) / (x_max - x_min) * area.width()

        def y_for(d: float) -> float:
            return area.top() + (d / max_depth) * area.height()

        painter.setFont(QFont(self.font().family(), 8))
        # Horizontal grid and depth labels.
        for step in range(0, 6):
            depth = max_depth * step / 5.0
            y = y_for(depth)
            painter.setPen(QPen(QColor(GRID), 1))
            painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y))
            painter.setPen(QColor(MUTED))
            painter.drawText(QRectF(4, y - 8, 48, 16),
                             Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter,
                             f"{depth:.1f}")

        # Vertical grid and time labels.
        for step in range(0, 7):
            t = x_min + (x_max - x_min) * step / 6.0
            x = x_for(t)
            painter.setPen(QPen(QColor(GRID), 1))
            painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()))
            painter.setPen(QColor(MUTED))
            painter.drawText(QRectF(x - 22, area.bottom() + 6, 44, 16),
                             Qt.AlignmentFlag.AlignCenter, f"{t:.0f}s")

        painter.setPen(QPen(QColor(BORDER), 1))
        painter.drawRect(area)

        path = QPainterPath()
        for index, (t, depth, _stable) in enumerate(self.samples):
            point = QPointF(x_for(t), y_for(depth))
            if index == 0:
                path.moveTo(point)
            else:
                path.lineTo(point)
        painter.setPen(QPen(QColor(ACCENT), 2.0))
        painter.drawPath(path)

        t, depth, stable = self.samples[-1]
        point = QPointF(x_for(t), y_for(depth))
        painter.setBrush(QColor(ACCENT if stable else WARNING))
        painter.setPen(QPen(QColor(BACKGROUND), 2))
        painter.drawEllipse(point, 4.5, 4.5)

        painter.setPen(QColor(TEXT))
        label = f"{depth:.3f} m"
        painter.drawText(QRectF(point.x() - 70, point.y() - 28, 140, 20),
                         Qt.AlignmentFlag.AlignCenter, label)

        painter.setPen(QColor(MUTED))
        painter.drawText(QRectF(area.left(), self.height() - 22, 80, 16),
                         Qt.AlignmentFlag.AlignLeft, "elapsed")
        painter.save()
        painter.translate(14, area.center().y())
        painter.rotate(-90)
        painter.drawText(QRectF(-60, -14, 120, 16),
                         Qt.AlignmentFlag.AlignCenter, "depth (m)")
        painter.restore()
