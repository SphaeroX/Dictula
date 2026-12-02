"""Gerät über USB-Serial-JTAG ansprechen (Protokoll v1, docs/protocol.md)."""

import struct
import time

from dictula_cli import proto
from dictula_cli.proto import FrameParser, Hello, ListEntry, Status, encode_frame


class ProtocolError(Exception):
    pass


class UsbDevice:
    def __init__(self, port: str, timeout: float = 3.0, retries: int = 3) -> None:
        from dictula_cli.cli import open_port

        self.ser = open_port(port)
        self.timeout = timeout
        self.retries = retries
        self.parser = FrameParser()
        self.seq = 0

    def close(self) -> None:
        self.ser.close()

    def __enter__(self) -> "UsbDevice":
        return self

    def __exit__(self, *exc: object) -> None:
        self.close()

    def request(self, ftype: int, payload: bytes = b"", timeout: float | None = None) -> bytes:
        """Schickt einen Befehl und liefert die Antwort-Nutzdaten (erstes Byte = Status)."""
        for _ in range(self.retries):
            self.seq = (self.seq + 1) & 0xFFFF
            self.ser.write(encode_frame(ftype, self.seq, payload))
            deadline = time.time() + (timeout or self.timeout)
            while time.time() < deadline:
                for f in self.parser.feed(self.ser.read(4096)):
                    if f.seq == self.seq and f.type == (ftype | proto.RESP):
                        return f.payload
        raise ProtocolError(f"keine Antwort auf Befehl 0x{ftype:02x}")

    # ---------- Befehle ----------

    def hello(self) -> Hello:
        p = self.request(proto.HELLO)
        self._ok(p)
        return Hello.from_payload(p)

    def set_time(self, unix_ms: int) -> int:
        p = self.request(proto.SET_TIME, struct.pack("<Q", unix_ms))
        self._ok(p)
        return p[1]

    def status(self) -> Status:
        p = self.request(proto.STATUS)
        self._ok(p)
        return Status.from_payload(p)

    def list_all(self) -> list[ListEntry]:
        out: list[ListEntry] = []
        after = 0
        while True:
            p = self.request(proto.LIST, struct.pack("<IB", after, 64))
            self._ok(p)
            n = p[1]
            if n == 0:
                return out
            for i in range(n):
                out.append(ListEntry.from_bytes(p[2 + i * ListEntry.SIZE :]))
            after = out[-1].rec_id

    def read(self, rec_id: int, offset: int, length: int) -> bytes:
        p = self.request(proto.READ, struct.pack("<IIH", rec_id, offset, length))
        self._ok(p)
        rid, off = struct.unpack_from("<II", p, 1)
        if rid != rec_id or off != offset:
            raise ProtocolError("READ-Antwort passt nicht zur Anfrage")
        return p[9:]

    def commit(self, rec_id: int, crc: int) -> int:
        return self.request(proto.COMMIT, struct.pack("<II", rec_id, crc), timeout=15)[0]

    def discard(self, rec_id: int) -> int:
        return self.request(proto.DISCARD, struct.pack("<I", rec_id))[0]

    def config(self, key: int, value: int | None = None) -> int:
        if value is None:
            p = self.request(proto.CONFIG_GET, struct.pack("<H", key))
        else:
            p = self.request(proto.CONFIG_SET, struct.pack("<Hi", key, value))
        self._ok(p)
        return struct.unpack_from("<i", p, 3)[0]

    @staticmethod
    def _ok(p: bytes) -> None:
        if not p or p[0] != proto.ST_OK:
            name = proto.STATUS_NAMES.get(p[0], "?") if p else "leer"
            raise ProtocolError(f"Gerät meldet {name}")
