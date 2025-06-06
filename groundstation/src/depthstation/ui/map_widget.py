"""Minimal local-ENU track map drawn with QPainter."""

from __future__ import annotations

import math

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import QColor, QFont, QPainter, QPainterPath, QPen
from PyQt6.QtWidgets import QSizePolicy, QWidget

from ..geo import LocalFrame
from .theme import ACCENT, BACKGROUND, BORDER, GRID, MUTED, TEXT, WARNING


