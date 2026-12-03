"""Firmware-Update über das Protokoll (Task_19): Client-Ablauf gegen ein simuliertes Gerät,
das die OTA-Regeln aus docs/protocol.md umsetzt (Reihenfolge, Fortsetzen, SHA-256)."""

import hashlib
import struct

import pytest

from dictula_cli import proto
from dictula_cli.client import Device, ProtocolError
from dictula_cli.proto import FrameParser, encode_frame


class FakeOtaTransport:
    max_write = 4096

    def __init__(self, drop_after_data: int = -1, corrupt: bool = False) -> None:
        self.parser = FrameParser()
        self.rx = bytearray()
        self.size = 0
        self.sha = b""
        self.image = bytearray()
        self.data_frames = 0
        self.drop_after = drop_after_data
        self.corrupt = corrupt
        self.ended = False
        self.begins: list[int] = []

    def _resp(self, f, payload: bytes) -> None:
        self.rx += encode_frame(f.type | 0x80, f.seq, payload)

    def write(self, data: bytes) -> None:
        for f in self.parser.feed(data):
            p = f.payload
            if f.type == proto.OTA_BEGIN:
                size, sha = struct.unpack_from("<I", p)[0], p[4:36]
                if not (size == self.size and sha == self.sha):
                    self.size, self.sha, self.image = size, sha, bytearray()
                self.begins.append(len(self.image))
                self._resp(f, struct.pack("<BI", 0, len(self.image)))
            elif f.type == proto.OTA_DATA:
                off = struct.unpack_from("<I", p)[0]
                chunk = p[4:]
                self.data_frames += 1
                if self.data_frames == self.drop_after:
                    raise OSError("Verbindung weg")
                if off != len(self.image):
                    self._resp(f, struct.pack("<BI", 2, len(self.image)))
                    continue
                self.image += bytes(b ^ 1 for b in chunk) if self.corrupt else chunk
                self._resp(f, struct.pack("<BI", 0, len(self.image)))
            elif f.type == proto.OTA_END:
                ok = (
                    len(self.image) == self.size and hashlib.sha256(self.image).digest() == self.sha
                )
                self.ended = ok
                self._resp(f, bytes([0 if ok else proto.ST_CRC_MISMATCH]))

    def read(self, timeout: float) -> bytes:
        out = bytes(self.rx)
        self.rx.clear()
        return out

    def close(self) -> None:
        pass


IMAGE = bytes((i * 31 + 7) & 0xFF for i in range(50_000))


def test_update_sends_whole_image_and_ends() -> None:
    t = FakeOtaTransport()
    progress = []
    Device(t, timeout=0.2).ota(IMAGE, chunk=4092, progress=progress.append)
    assert bytes(t.image) == IMAGE
    assert t.ended
    assert progress[-1] == len(IMAGE)


def test_resume_after_disconnect_continues_at_offset() -> None:
    t = FakeOtaTransport(drop_after_data=5)
    with pytest.raises(OSError):
        Device(t, timeout=0.2).ota(IMAGE, chunk=4092)
    t.drop_after = -1
    Device(t, timeout=0.2).ota(IMAGE, chunk=4092)
    assert t.begins == [0, 4 * 4092]
    assert bytes(t.image) == IMAGE
    assert t.ended


def test_wrong_hash_is_reported() -> None:
    t = FakeOtaTransport(corrupt=True)
    with pytest.raises(ProtocolError, match="CRC_MISMATCH"):
        Device(t, timeout=0.2).ota(IMAGE, chunk=4092)


def test_image_must_look_like_esp_app() -> None:
    from dictula_cli.ota import check_image

    with pytest.raises(ValueError):
        check_image(b"\x00" * 100)
    good = bytes([0xE9]) + bytes(300)
    check_image(good)
