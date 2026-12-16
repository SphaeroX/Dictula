"""Sync-Protokoll v1 (docs/protocol.md): Rahmen und Payloads."""

import struct
import zlib
from collections.abc import Iterator
from dataclasses import dataclass
from typing import ClassVar

MAGIC = b"\xd1\xc7"
VERSION = 1
MAX_PAYLOAD = 4096
RESP = 0x80

HELLO, SET_TIME, STATUS, LIST, READ, COMMIT, DISCARD, CONFIG_GET, CONFIG_SET = range(1, 10)
BATTERY_FULL, UNPAIR = 0x0A, 0x0B
NOTE_CLOSE = 0x0C  # Task_26: offene Notiz abschließen (manueller Sync)
OTA_BEGIN, OTA_DATA, OTA_END, OTA_ABORT = 0x10, 0x11, 0x12, 0x13
OTA_DATA_MAX = MAX_PAYLOAD - 4

ST_OK, ST_UNKNOWN_CMD, ST_BAD_ARG, ST_NOT_FOUND, ST_CRC_MISMATCH = 0, 1, 2, 3, 4
ST_BUSY, ST_IO_ERROR, ST_UNSUPPORTED = 5, 6, 7
STATUS_NAMES = {
    0: "OK",
    1: "UNKNOWN_CMD",
    2: "BAD_ARG",
    3: "NOT_FOUND",
    4: "CRC_MISMATCH",
    5: "BUSY",
    6: "IO_ERROR",
    7: "UNSUPPORTED",
}

_HDR = struct.Struct("<BBHH")


@dataclass(frozen=True)
class Frame:
    type: int
    seq: int
    payload: bytes


def encode_frame(ftype: int, seq: int, payload: bytes = b"") -> bytes:
    if len(payload) > MAX_PAYLOAD:
        raise ValueError("payload too long")
    body = _HDR.pack(VERSION, ftype, seq & 0xFFFF, len(payload)) + payload
    return MAGIC + body + struct.pack("<I", zlib.crc32(body))


class FrameParser:
    """Findet Rahmen in einem Bytestrom mit Logtext dazwischen."""

    def __init__(self) -> None:
        self._buf = bytearray()
        self.rejected = 0

    def feed(self, data: bytes) -> Iterator[Frame]:
        self._buf += data
        while True:
            i = self._buf.find(MAGIC[:1])
            if i < 0:
                self._buf.clear()
                return
            del self._buf[:i]
            if len(self._buf) >= 2 and self._buf[1] != MAGIC[1]:
                del self._buf[:1]
                continue
            if len(self._buf) < 8:
                return
            version, ftype, seq, length = _HDR.unpack_from(self._buf, 2)
            if version != VERSION or length > MAX_PAYLOAD:
                self.rejected += 1
                del self._buf[:1]
                continue
            total = 12 + length
            if len(self._buf) < total:
                return
            body = bytes(self._buf[2 : 8 + length])
            (crc,) = struct.unpack_from("<I", self._buf, 8 + length)
            if zlib.crc32(body) != crc:
                self.rejected += 1
                del self._buf[:1]
                continue
            del self._buf[:total]
            yield Frame(ftype, seq, body[6:])


CONFIG_KEYS = {
    "hold_ms": 1,
    "sleep_mode": 2,
    "imu_wake_threshold": 3,
    "imu_wake_source": 4,
    "awake_window_s": 5,
    "note_timeout_min": 6,
    "opus_kbps": 7,  # Task_35: 16, 24 oder 32
}
SLEEP_MODES = {"LIGHT_BUTTON": 0, "DEEP_IMU": 1}


def ota_begin_payload(size: int, sha256: bytes) -> bytes:
    if len(sha256) != 32:
        raise ValueError("sha256 muss 32 Byte lang sein")
    return struct.pack("<I", size) + sha256


def ota_data_payload(offset: int, data: bytes) -> bytes:
    return struct.pack("<I", offset) + data


def parse_battery_full(p: bytes) -> tuple[int, int]:
    """Antwort auf BATTERY_FULL: (Status, Akkustand in %)."""
    return p[0], (p[1] if len(p) >= 2 else 0)


def parse_ota_offset(p: bytes) -> tuple[int, int]:
    """Antwort auf OTA_BEGIN/OTA_DATA: (Status, Offset bzw. nächster erwarteter Offset)."""
    return p[0], (struct.unpack_from("<I", p, 1)[0] if len(p) >= 5 else 0)


def config_set_payload(key: int, value: int) -> bytes:
    return struct.pack("<Hi", key, value)


def parse_config_response(p: bytes) -> tuple[int, int | None]:
    """(Status, gespeicherter Wert oder None)."""
    if p[0] != ST_OK:
        return p[0], None
    return p[0], struct.unpack_from("<i", p, 3)[0]


_ENTRY = struct.Struct("<IIIIIIBBHHH")


@dataclass
class ListEntry:
    rec_id: int
    bytes: int
    frames: int
    boot_id: int
    rtc_ms: int
    unix_s: int
    codec: int
    time_flags: int
    preskip: int
    chunks: int
    note_off: int = 0  # Task_26: Notiz = rec_id - note_off

    SIZE = 32

    @property
    def note_id(self) -> int:
        return self.rec_id - self.note_off

    @classmethod
    def from_bytes(cls, b: bytes) -> "ListEntry":
        return cls(*_ENTRY.unpack_from(b))

    def to_bytes(self) -> bytes:
        return _ENTRY.pack(*self.__dict__.values())


@dataclass
class Hello:
    proto: int
    fw: int
    boot_id: int
    rtc_ms: int
    time_state: int
    codec: int
    max_payload: int
    hw: int = 0  # Task_35: 0 = Hardware V1, 1 = V2; ältere Firmware schickt es nicht

    HW_V1: ClassVar[int] = 0
    HW_V2: ClassVar[int] = 1

    @classmethod
    def from_payload(cls, p: bytes) -> "Hello":
        hw = p[18] if len(p) > 18 else cls.HW_V1
        return cls(*struct.unpack_from("<BIIIBBH", p, 1), hw)


@dataclass
class Status:
    sectors_total: int
    sectors_used: int
    sectors_free: int
    recs: int
    recording: int
    battery_pct: int
    uptime_s: int
    flags: int
    sleep_mode: int

    FLAG_IMU_FALLBACK = 0x01
    FLAG_BATTERY_LOW = 0x02
    FLAG_TIME_SYNCED = 0x04
    FLAG_NOTE_OPEN = 0x08
    FLAG_CHARGING = 0x10  # Task_35: Hardware V2 lädt

    @classmethod
    def from_payload(cls, p: bytes) -> "Status":
        return cls(*struct.unpack_from("<HHHHBBIBB", p, 1))
