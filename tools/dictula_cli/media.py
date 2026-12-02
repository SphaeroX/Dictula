"""Frame-Strom des Geräts in Dateien umwandeln: Ogg Opus (RFC 7845) bzw. WAV aus IMA-ADPCM."""

import struct
from pathlib import Path

# ---------- Frame-Strom ----------


def split_frame_stream(data: bytes) -> list[bytes]:
    """[len u16][paket]... -> Liste der Pakete (docs/flash-format.md)."""
    out = []
    pos = 0
    while pos < len(data):
        if pos + 2 > len(data):
            raise ValueError("truncated frame header")
        (n,) = struct.unpack_from("<H", data, pos)
        if n == 0 or pos + 2 + n > len(data):
            raise ValueError("truncated or invalid frame")
        out.append(data[pos + 2 : pos + 2 + n])
        pos += 2 + n
    return out


# ---------- Ogg ----------

_OGG_TABLE = []
for _i in range(256):
    _r = _i << 24
    for _ in range(8):
        _r = ((_r << 1) ^ 0x04C11DB7) if _r & 0x80000000 else _r << 1
    _OGG_TABLE.append(_r & 0xFFFFFFFF)


def ogg_crc(data: bytes) -> int:
    """Ogg-CRC: Polynom 0x04C11DB7, Init 0, nicht reflektiert, kein Final-XOR (RFC 3533)."""
    crc = 0
    for b in data:
        crc = ((crc << 8) & 0xFFFFFFFF) ^ _OGG_TABLE[((crc >> 24) ^ b) & 0xFF]
    return crc


def _page(serial: int, seq: int, granule: int, flags: int, packets: list[bytes]) -> bytes:
    lacing = bytearray()
    for p in packets:
        n = len(p)
        lacing += b"\xff" * (n // 255) + bytes([n % 255])
    if len(lacing) > 255:
        raise ValueError("too many segments")
    hdr = struct.pack("<4sBBqIIIB", b"OggS", 0, flags, granule, serial, seq, 0, len(lacing))
    page = bytearray(hdr + lacing + b"".join(packets))
    struct.pack_into("<I", page, 22, ogg_crc(bytes(page)))
    return bytes(page)


def write_ogg_opus(
    path: str | Path,
    packets: list[bytes],
    preskip: int,
    serial: int,
    tags: dict[str, str] | None = None,
    samples_per_packet_48k: int = 960,
) -> None:
    """Schreibt Opus-Pakete (20 ms, mono, 16 kHz Eingang) verlustfrei als Ogg-Opus-Datei."""
    head = struct.pack("<8sBBHIhB", b"OpusHead", 1, 1, preskip, 16000, 0, 0)
    vendor = b"dictula"
    comments = [f"{k}={v}".encode() for k, v in (tags or {}).items()]
    opus_tags = (
        b"OpusTags"
        + struct.pack("<I", len(vendor))
        + vendor
        + struct.pack("<I", len(comments))
        + b"".join(struct.pack("<I", len(c)) + c for c in comments)
    )
    out = bytearray()
    seq = 0
    out += _page(serial, seq, 0, 0x02, [head])
    seq += 1
    out += _page(serial, seq, 0, 0, [opus_tags])
    seq += 1
    granule = 0
    i = 0
    while i < len(packets) or seq == 2:
        batch = []
        segs = 0
        size = 0
        while i < len(packets):
            p = packets[i]
            need = len(p) // 255 + 1
            if batch and (segs + need > 255 or size + len(p) > 4000):
                break
            batch.append(p)
            segs += need
            size += len(p)
            i += 1
        granule += samples_per_packet_48k * len(batch)
        last = i >= len(packets)
        out += _page(serial, seq, granule, 0x04 if last else 0, batch)
        seq += 1
    Path(path).write_bytes(bytes(out))


# ---------- IMA-ADPCM ----------

_INDEX = [-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8]
_STEP = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
    73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
    449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767,
]  # fmt: skip


def _adpcm_step(pred: int, index: int, code: int) -> tuple[int, int]:
    step = _STEP[index]
    diff = step >> 3
    if code & 4:
        diff += step
    if code & 2:
        diff += step >> 1
    if code & 1:
        diff += step >> 2
    pred = pred - diff if code & 8 else pred + diff
    pred = max(-32768, min(32767, pred))
    index = max(0, min(88, index + _INDEX[code]))
    return pred, index


def adpcm_decode_frames(frames: list[bytes]) -> bytes:
    """Dekodiert Dictula-ADPCM-Frames (Header + 320 Codes) zu 16-Bit-PCM."""
    out = []
    for f in frames:
        if len(f) != 164 or f[2] > 88:
            raise ValueError("invalid ADPCM frame")
        pred, index = struct.unpack_from("<hB", f, 0)
        for b in f[4:]:
            for code in (b & 0x0F, b >> 4):
                pred, index = _adpcm_step(pred, index, code)
                out.append(pred)
    return struct.pack(f"<{len(out)}h", *out)
