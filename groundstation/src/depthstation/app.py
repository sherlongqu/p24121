"""AeroDepth ground-station entry point."""

from __future__ import annotations

import argparse
import sys

def _run_gui(args: argparse.Namespace) -> int:
    try:
        from PyQt6.QtCore import QTimer
        from PyQt6.QtWidgets import QApplication
    except ImportError:
        print("PyQt6 is required for the GUI. Install with: "
              "pip install -e 'groundstation[gui]'", file=sys.stderr)
        return 2

    from .ui.main_window import MainWindow
    from .ui.theme import apply_theme

    app = QApplication([sys.argv[0]])
    app.setApplicationName("AeroDepth")
    app.setOrganizationName("sherlongqu")
    apply_theme(app)

    window = MainWindow()
    window.show()

    if args.tcp:
        host, _, port_text = args.tcp.partition(":")
        if not host or not port_text.isdigit():
            print("--tcp must be HOST:PORT", file=sys.stderr)
            return 2
        QTimer.singleShot(150, lambda: window.connect_tcp(host, int(port_text)))
    elif args.serial:
        from .link import SerialTransport
        QTimer.singleShot(150, lambda: window.connect_transport(
            SerialTransport(args.serial, args.baud)))
    elif args.replay:
        QTimer.singleShot(150, lambda: window.connect_replay(args.replay, args.speed))

    return app.exec()


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="depthstation",
        description="AeroDepth UAV bathymetry ground station",
    )
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--tcp", metavar="HOST:PORT",
                        help="connect to the payload simulator or a TCP radio bridge")
    source.add_argument("--serial", metavar="PORT",
                        help="connect to a serial radio dongle, e.g. /dev/ttyUSB0")
    source.add_argument("--replay", metavar="FILE",
                        help="replay a .dslog recording")
    parser.add_argument("--baud", type=int, default=115200,
                        help="serial baud rate (default 115200)")
    parser.add_argument("--speed", type=float, default=1.0,
                        help="replay speed multiplier (0 = as fast as possible)")
    parser.add_argument("--version", action="version", version="AeroDepth 1.0.0")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    return _run_gui(args)

if __name__ == "__main__":
    raise SystemExit(main())
