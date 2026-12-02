"""Entwicklungskonsole: Befehl an die Firmware schicken und das Log bis zu einer Zeile mitlesen."""

import re


class LineWatcher:
    """Zerlegt den seriellen Bytestrom in Zeilen und merkt sich die erste passende Zeile."""

    def __init__(self, until: str) -> None:
        self._re = re.compile(until)
        self._buf = b""
        self.matched = False
        self.match_line = ""

    def feed(self, data: bytes) -> list[str]:
        self._buf += data
        *complete, self._buf = self._buf.split(b"\n")
        lines = [c.decode("utf-8", "replace").rstrip("\r") for c in complete]
        for line in lines:
            if not self.matched and self._re.search(line):
                self.matched = True
                self.match_line = line
        return lines
