"""PCM-Debugstream der Firmware (Task_05), getrennt vom späteren Sync-Protokoll.

Rahmen (Little Endian), eingebettet zwischen normalen Logzeilen auf USB-Serial-JTAG:
    "DPCM" | type u8 | seq u32 | dropped u32 | len u16 | payload[len] | crc32 u32
CRC-32/ISO-HDLC über type..payload. type: 0 = mono int16, 1 = stereo int16 (L,R), 2 = Ende.
"""

import struct
import zlib
from collections.abc import Iterable, Iterator
from dataclasses import dataclass

MAGIC = b"DPCM"
FRAME_MONO16 = 0
FRAME_STEREO16 = 1
FRAME_END = 2
_HDR = struct.Struct("<BIIH")
MAX_PAYLOAD = 4096


@dataclass(frozen=True)
class PcmFrame:
    ftype: int
    seq: int
    dropped: int
    payload: bytes


def encode_frame(ftype: int, seq: int, dropped: int, payload: bytes) -> bytes:
    body = _HDR.pack(ftype, seq, dropped, len(payload)) + payload
    return MAGIC + body + struct.pack("<I", zlib.crc32(body))


class PcmStreamParser:
    """Sucht Rahmen in einem Bytestrom, überspringt Logtext und verwirft Rahmen mit falscher CRC."""

    def __init__(self) -> None:
        self._buf = bytearray()
        self.bad_crc = 0

    def feed(self, data: bytes) -> Iterator[PcmFrame]:
        self._buf += data
        while True:
            i = self._buf.find(MAGIC)
            if i < 0:
                # Ein angefangenes Magic am Ende behalten.
                del self._buf[: max(0, len(self._buf) - (len(MAGIC) - 1))]
                return
            del self._buf[:i]
            if len(self._buf) < len(MAGIC) + _HDR.size:
                return
            ftype, seq, dropped, length = _HDR.unpack_from(self._buf, len(MAGIC))
            if length > MAX_PAYLOAD or ftype > FRAME_END:
                del self._buf[:1]
                continue
            total = len(MAGIC) + _HDR.size + length + 4
            if len(self._buf) < total:
                return
            body = bytes(self._buf[len(MAGIC) : total - 4])
            (crc,) = struct.unpack_from("<I", self._buf, total - 4)
            if zlib.crc32(body) != crc:
                self.bad_crc += 1
                del self._buf[:1]
                continue
            del self._buf[:total]
            yield PcmFrame(ftype, seq, dropped, body[_HDR.size :])


@dataclass
class PcmResult:
    pcm: bytes
    channels: int
    missing_frames: int
    device_dropped: int
    complete: bool


def collect_pcm(frames: Iterable[PcmFrame]) -> PcmResult:
    pcm = bytearray()
    channels = 1
    expected = None
    missing = 0
    dropped = 0
    complete = False
    for f in frames:
        if expected is not None and f.seq != expected:
            missing += (f.seq - expected) & 0xFFFFFFFF
        expected = (f.seq + 1) & 0xFFFFFFFF
        dropped = f.dropped
        if f.ftype == FRAME_END:
            complete = True
            break
        channels = 2 if f.ftype == FRAME_STEREO16 else 1
        pcm += f.payload
    return PcmResult(bytes(pcm), channels, missing, dropped, complete)
