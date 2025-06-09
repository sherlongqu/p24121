"""Custom QPainter depth/time plot (no pyqtgraph dependency)."""

from __future__ import annotations

from collections import deque

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import QColor, QFont, QPainter, QPainterPath, QPen
from PyQt6.QtWidgets import QSizePolicy, QWidget

from .theme import ACCENT, BACKGROUND, BORDER, GRID, MUTED, TEXT, WARNING


