"""Liest die USB-Serial-JTAG-Konsole für eine feste Zeit mit (optional nach Reset).

Aufruf: python tools/scripts/serial_capture.py COM5 [sekunden] [--reset]
Nicht interaktiv, damit Agenten Boot-Logs in Tests und Bring-up auswerten können.
"""

import sys
import time

import serial


def main() -> None:
    port = sys.argv[1]
    secs = float(sys.argv[2]) if len(sys.argv) > 2 and not sys.argv[2].startswith("--") else 8.0
    s = serial.Serial(port, 115200, timeout=0.1)
    if "--reset" in sys.argv:
        # USB-Serial-JTAG: RTS-Puls löst einen Chip-Reset aus (wie esptool hard-reset).
        s.dtr = False
        s.rts = True
        time.sleep(0.1)
        s.rts = False
    end = time.time() + secs
    while time.time() < end:
        data = s.read(4096)
        if data:
            sys.stdout.write(data.decode("utf-8", "replace"))
            sys.stdout.flush()
    s.close()


if __name__ == "__main__":
    main()
