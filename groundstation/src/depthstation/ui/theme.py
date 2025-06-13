"""Dark console theme for the ground station."""

from __future__ import annotations

from PyQt6.QtGui import QColor, QPalette
from PyQt6.QtWidgets import QApplication

BACKGROUND = "#08101d"
SURFACE = "#0f1a2b"
SURFACE_ALT = "#142238"
BORDER = "#22334f"
TEXT = "#e6edf7"
MUTED = "#8ea3c0"
ACCENT = "#22d3ee"
ACCENT_DARK = "#0e7490"
GOOD = "#34d399"
WARNING = "#fbbf24"
DANGER = "#f87171"
GRID = "#1b2a42"

STYLESHEET = f"""
QWidget {{
    background-color: {BACKGROUND};
    color: {TEXT};
    font-family: "Inter", "DejaVu Sans", "Segoe UI", sans-serif;
    font-size: 13px;
}}
QMainWindow, QDialog {{
    background-color: {BACKGROUND};
}}
QFrame#panel {{
    background-color: {SURFACE};
    border: 1px solid {BORDER};
    border-radius: 8px;
}}
QLabel#section {{
    color: {MUTED};
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 2px;
}}
QLabel#bigDepth {{
    color: {ACCENT};
    font-size: 46px;
    font-weight: 700;
}}
QLabel#bigUnit {{
    color: {MUTED};
    font-size: 16px;
}}
QLabel#value {{
    color: {TEXT};
    font-size: 14px;
    font-weight: 600;
}}
QLabel#muted {{
    color: {MUTED};
}}
QLabel#stateIdle {{ color: {MUTED}; font-weight: 700; }}
QLabel#stateActive {{ color: {ACCENT}; font-weight: 700; }}
QLabel#stateGood {{ color: {GOOD}; font-weight: 700; }}
QLabel#stateWarn {{ color: {WARNING}; font-weight: 700; }}
QLabel#stateFault {{ color: {DANGER}; font-weight: 700; }}
QToolBar {{
    background-color: {SURFACE};
    border: none;
    border-bottom: 1px solid {BORDER};
    spacing: 6px;
    padding: 6px;
}}
QToolButton, QPushButton {{
    background-color: {SURFACE_ALT};
    border: 1px solid {BORDER};
    border-radius: 6px;
    padding: 7px 12px;
    color: {TEXT};
}}
QToolButton:hover, QPushButton:hover {{
    border-color: {ACCENT_DARK};
    background-color: #1a2c46;
}}
QToolButton:pressed, QPushButton:pressed {{
    background-color: #0c1726;
}}
QPushButton#primary {{
    background-color: {ACCENT_DARK};
    border-color: {ACCENT};
    color: #ecfeff;
    font-weight: 700;
}}
QPushButton#warning {{
    background-color: #78350f;
    border-color: {WARNING};
    color: #fffbeb;
}}
QPushButton#danger {{
    background-color: #7f1d1d;
    border-color: {DANGER};
    color: #fef2f2;
}}
QPushButton:disabled {{
    color: #53657f;
    background-color: #0c1522;
    border-color: #1b2a42;
}}
QLineEdit, QDoubleSpinBox, QSpinBox, QComboBox {{
    background-color: #0b1524;
    border: 1px solid {BORDER};
    border-radius: 5px;
    padding: 5px 7px;
    selection-background-color: {ACCENT_DARK};
}}
QComboBox QAbstractItemView {{
    background-color: {SURFACE};
    border: 1px solid {BORDER};
    selection-background-color: {ACCENT_DARK};
}}
QProgressBar {{
    background-color: #0b1524;
    border: 1px solid {BORDER};
    border-radius: 4px;
    text-align: center;
    color: {TEXT};
    height: 12px;
}}
QProgressBar::chunk {{
    background-color: {ACCENT};
    border-radius: 3px;
}}
QTableWidget {{
    background-color: {SURFACE};
    alternate-background-color: #0c1727;
    gridline-color: {GRID};
    border: 1px solid {BORDER};
    border-radius: 6px;
    selection-background-color: #164e63;
}}
QHeaderView::section {{
    background-color: {SURFACE_ALT};
    color: {MUTED};
    border: none;
    border-bottom: 1px solid {BORDER};
    padding: 5px;
    font-size: 11px;
    font-weight: 700;
}}
QPlainTextEdit {{
    background-color: {SURFACE};
    border: 1px solid {BORDER};
    border-radius: 6px;
    color: #c7d5e8;
    font-family: "DejaVu Sans Mono", "Consolas", monospace;
    font-size: 12px;
}}
QTabWidget::pane {{
    border: 1px solid {BORDER};
    border-radius: 6px;
    top: -1px;
}}
QTabBar::tab {{
    background-color: {SURFACE};
    color: {MUTED};
    padding: 7px 14px;
    border: 1px solid {BORDER};
    border-bottom: none;
    border-top-left-radius: 6px;
    border-top-right-radius: 6px;
}}
QTabBar::tab:selected {{
    color: {ACCENT};
    background-color: {SURFACE_ALT};
}}
QStatusBar {{
    background-color: {SURFACE};
    border-top: 1px solid {BORDER};
    color: {MUTED};
}}
QSplitter::handle {{
    background-color: {BACKGROUND};
    width: 4px;
    height: 4px;
}}
QScrollBar:vertical {{
    background: {BACKGROUND};
    width: 10px;
}}
QScrollBar::handle:vertical {{
    background: {BORDER};
    border-radius: 5px;
    min-height: 24px;
}}
QScrollBar::add-line, QScrollBar::sub-line {{
    height: 0;
}}
QToolTip {{
    background-color: {SURFACE_ALT};
    color: {TEXT};
    border: 1px solid {BORDER};
    padding: 4px;
}}
"""


def apply_theme(app: QApplication) -> None:
    app.setStyle("Fusion")
    palette = QPalette()
    palette.setColor(QPalette.ColorRole.Window, QColor(BACKGROUND))
    palette.setColor(QPalette.ColorRole.WindowText, QColor(TEXT))
    palette.setColor(QPalette.ColorRole.Base, QColor(SURFACE))
    palette.setColor(QPalette.ColorRole.AlternateBase, QColor(SURFACE_ALT))
    palette.setColor(QPalette.ColorRole.Text, QColor(TEXT))
    palette.setColor(QPalette.ColorRole.Button, QColor(SURFACE))
    palette.setColor(QPalette.ColorRole.ButtonText, QColor(TEXT))
    palette.setColor(QPalette.ColorRole.Highlight, QColor(ACCENT_DARK))
    palette.setColor(QPalette.ColorRole.HighlightedText, QColor("#ecfeff"))
    app.setPalette(palette)
    app.setStyleSheet(STYLESHEET)
