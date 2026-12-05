"""Gerät über USB-Serial-JTAG oder BLE ansprechen (Protokoll v1, docs/protocol.md)."""

import struct
import time

from dictula_cli import proto
from dictula_cli.proto import FrameParser, Hello, ListEntry, Status, encode_frame


class ProtocolError(Exception):
    pass


class SerialTransport:
    """USB-Serial-JTAG: ein Bytestrom, Rahmen zwischen Logzeilen."""

    max_write = 4096

    def __init__(self, port: str) -> None:
        from dictula_cli.cli import open_port

        self.ser = open_port(port)

    def write(self, data: bytes) -> None:
        self.ser.write(data)

    def read(self, timeout: float) -> bytes:
        self.ser.timeout = timeout
        return self.ser.read(4096)

    def close(self) -> None:
        self.ser.close()


class Device:
    """Protokoll-Client über einen beliebigen Bytestrom-Transport (write/read/max_write)."""

    def __init__(self, transport, timeout: float = 3.0, retries: int = 3) -> None:
        self.t = transport
        self.timeout = timeout
        self.retries = retries
        self.parser = FrameParser()
        self.seq = 0

    def close(self) -> None:
        self.t.close()

    def __enter__(self) -> "Device":
        return self

    def __exit__(self, *exc: object) -> None:
        self.close()

    def request(self, ftype: int, payload: bytes = b"", timeout: float | None = None) -> bytes:
        """Schickt einen Befehl und liefert die Antwort-Nutzdaten (erstes Byte = Status)."""
        for _ in range(self.retries):
            self.seq = (self.seq + 1) & 0xFFFF
            frame = encode_frame(ftype, self.seq, payload)
            step = self.t.max_write
            for i in range(0, len(frame), step):
                self.t.write(frame[i : i + step])
            deadline = time.time() + (timeout or self.timeout)
            while time.time() < deadline:
                for f in self.parser.feed(self.t.read(0.02)):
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

    def read_pipelined(self, rec_id: int, start: int, end: int, chunk: int = 2048, window: int = 6):
        """Liest [start, end) mit bis zu `window` READ-Anfragen gleichzeitig (BLE: verdeckt die
        Round-Trip-Zeit). Liefert (offset, daten) in Reihenfolge; verlorene Antworten werden
        nach Timeout erneut angefragt."""
        pending: dict[int, tuple[int, int, float, int]] = {}  # seq -> (off, len, t, versuche)
        results: dict[int, bytes] = {}
        next_off = start
        deliver = start

        def send(off: int, ln: int, tries: int) -> None:
            self.seq = (self.seq + 1) & 0xFFFF
            frame = encode_frame(proto.READ, self.seq, struct.pack("<IIH", rec_id, off, ln))
            for i in range(0, len(frame), self.t.max_write):
                self.t.write(frame[i : i + self.t.max_write])
            pending[self.seq] = (off, ln, time.time(), tries)

        while deliver < end:
            while len(pending) < window and next_off < end:
                ln = min(chunk, end - next_off)
                send(next_off, ln, 0)
                next_off += ln
            for f in self.parser.feed(self.t.read(0.02)):
                if f.type != (proto.READ | proto.RESP) or f.seq not in pending:
                    continue
                off, _, _, _ = pending.pop(f.seq)
                self._ok(f.payload)
                results[off] = f.payload[9:]
            while deliver in results:
                blk = results.pop(deliver)
                if not blk:
                    raise ProtocolError(f"READ lieferte bei {deliver} keine Daten")
                yield deliver, blk
                deliver += len(blk)
            now = time.time()
            for seq, (off, ln, t0, tries) in list(pending.items()):
                if now - t0 > self.timeout:
                    if tries + 1 >= self.retries:
                        raise ProtocolError(f"READ bei {off} ohne Antwort")
                    del pending[seq]
                    send(off, ln, tries + 1)

    def commit(self, rec_id: int, crc: int) -> int:
        return self.request(proto.COMMIT, struct.pack("<II", rec_id, crc), timeout=15)[0]

    def discard(self, rec_id: int) -> int:
        return self.request(proto.DISCARD, struct.pack("<I", rec_id))[0]

    def ota(
        self, image: bytes, chunk: int = proto.OTA_DATA_MAX, progress=lambda done: None
    ) -> None:
        """Spielt ein Firmware-Image ein (OTA_BEGIN/DATA/END). Bei gleichem Image setzt das Gerät
        nach einem Abbruch fort. Nach OK startet das Gerät neu (ca. 0,5 s)."""
        import hashlib

        sha = hashlib.sha256(image).digest()
        # BEGIN löscht den Ziel-Slot (bis ~10 s)
        st, off = proto.parse_ota_offset(
            self.request(proto.OTA_BEGIN, proto.ota_begin_payload(len(image), sha), timeout=30)
        )
        if st != proto.ST_OK:
            raise ProtocolError(f"OTA_BEGIN: {proto.STATUS_NAMES.get(st, st)}")
        progress(off)
        while off < len(image):
            blk = image[off : off + chunk]
            st, nxt = proto.parse_ota_offset(
                self.request(proto.OTA_DATA, proto.ota_data_payload(off, blk), timeout=10)
            )
            if st == proto.ST_BAD_ARG and nxt <= len(image):
                off = nxt  # Gerät erwartet einen anderen Offset (z. B. nach Wiederholung)
                continue
            if st != proto.ST_OK:
                raise ProtocolError(f"OTA_DATA bei {off}: {proto.STATUS_NAMES.get(st, st)}")
            off = nxt
            progress(off)
        st = self.request(proto.OTA_END, b"", timeout=30)[0]
        if st != proto.ST_OK:
            raise ProtocolError(f"OTA_END: {proto.STATUS_NAMES.get(st, st)}")

    def battery_full(self) -> int:
        """Akkuschätzung auf 100 % setzen (nach vollem Laden); liefert den neuen Stand."""
        st, pct = proto.parse_battery_full(self.request(proto.BATTERY_FULL))
        if st != proto.ST_OK:
            raise ProtocolError(f"BATTERY_FULL: {proto.STATUS_NAMES.get(st, st)}")
        return pct

    def unpair(self) -> None:
        """Alle Bonds auf dem Gerät löschen; das Gerät trennt danach die Verbindung."""
        self._ok(self.request(proto.UNPAIR))

    def note_close(self) -> int:
        """Offene Notiz abschließen (Task_26). Status: OK, BUSY (Segment läuft), UNSUPPORTED."""
        return self.request(proto.NOTE_CLOSE)[0]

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


def UsbDevice(port: str, timeout: float = 3.0, retries: int = 3) -> Device:  # noqa: N802
    return Device(SerialTransport(port), timeout, retries)
