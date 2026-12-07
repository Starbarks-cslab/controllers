"""Lists the serial ports and the controller connected to each one.

Run with `make ports`. Each board is asked for its chip type with esptool,
which resets it.
"""

import re
import subprocess
import sys

from serial.tools import list_ports

ESPRESSIF_VID = 0x303A
CONTROLLERS = {
    "ESP32-S3": "main-controller",
    "ESP32-C3": "module-controller",
}


def probe(port):
    """Returns (chip, mac) of the board on the port, or (None, None)."""
    try:
        result = subprocess.run(
            [sys.executable, "-m", "esptool", "--port", port, "chip-id"],
            capture_output=True, text=True, timeout=30,
        )
    except subprocess.TimeoutExpired:
        return None, None
    chip = re.search(r"Chip type:\s+(ESP32[-\w]*)", result.stdout)
    mac = re.search(r"MAC:\s+([0-9a-f:]{17})", result.stdout)
    return (chip.group(1) if chip else None, mac.group(1) if mac else None)


def main():
    rows = []
    for port in sorted(list_ports.comports(), key=lambda p: (len(p.device), p.device)):
        if port.vid is None:
            continue  # not a USB port, so not one of the boards
        chip, mac = probe(port.device)
        connector = "native USB" if port.vid == ESPRESSIF_VID else "UART bridge"
        rows.append((
            port.device,
            chip or "no answer",
            CONTROLLERS.get(chip, "-"),
            connector,
            mac or "-",
        ))

    if not rows:
        print("No USB serial ports found.")
        return

    header = ("Port", "Chip", "Controller", "Connector", "MAC")
    widths = [max(len(row[i]) for row in rows + [header]) for i in range(len(header))]
    for row in [header] + rows:
        print("  ".join(cell.ljust(width) for cell, width in zip(row, widths)).rstrip())


if __name__ == "__main__":
    main()
