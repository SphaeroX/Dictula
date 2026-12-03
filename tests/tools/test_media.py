"""Ogg-Opus-Verpackung, Frame-Strom und ADPCM-Dekoder des CLI."""

import io
import json
import struct
from pathlib import Path

import pytest
from mutagen.ogg import OggPage
from mutagen.oggopus import OggOpus

from dictula_cli.media import (
    adpcm_decode_frames,
    ogg_crc,
    split_frame_stream,
    write_ogg_opus,
)

VEC = Path(__file__).resolve().parents[1] / "vectors"


def stream_of(packets: list[bytes]) -> bytes:
    return b"".join(struct.pack("<H", len(p)) + p for p in packets)


def fake_packets(n: int) -> list[bytes]:
    # Opus-TOC 0x78 = SILK WB 20 ms, mono, ein Frame; Rest beliebig
    return [bytes([0x78]) + bytes((i * 7 + k) & 0xFF for k in range(20 + i % 50)) for i in range(n)]


def test_split_frame_stream_roundtrip() -> None:
    pk = fake_packets(10)
    assert split_frame_stream(stream_of(pk)) == pk


def test_split_rejects_truncated_stream() -> None:
    with pytest.raises(ValueError):
        split_frame_stream(stream_of(fake_packets(3))[:-1])


def bitwise_ogg_crc(data: bytes) -> int:
    """Referenz direkt aus der Ogg-Spezifikation: Polynom 0x04C11DB7, Init 0, MSB zuerst."""
    crc = 0
    for b in data:
        crc ^= b << 24
        for _ in range(8):
            crc = ((crc << 1) ^ 0x04C11DB7) if crc & 0x80000000 else crc << 1
            crc &= 0xFFFFFFFF
    return crc


def test_ogg_crc_matches_bitwise_reference() -> None:
    data = bytes(range(256)) * 3
    assert ogg_crc(data) == bitwise_ogg_crc(data)


def test_ogg_opus_file_is_valid(tmp_path) -> None:
    pk = fake_packets(700)  # 14 s, mehrere Seiten
    path = tmp_path / "x.opus"
    write_ogg_opus(path, pk, preskip=312, serial=0x1234, tags={"DICTULA_REC_ID": "7"})
    raw = path.read_bytes()
    # Jede Seite parst mit mutagen und ergibt beim erneuten Schreiben dieselben Bytes (inkl. CRC)
    f = io.BytesIO(raw)
    pages = []
    while f.tell() < len(raw):
        pages.append(OggPage(f))
    assert b"".join(p.write() for p in pages) == raw
    assert pages[0].first and pages[0].position == 0
    assert pages[-1].last
    assert pages[1].position == 0
    # Granule in 48-kHz-Einheiten: 960 je 20-ms-Paket
    assert pages[-1].position == 700 * 960
    assert all(a.position <= b.position for a, b in zip(pages[2:], pages[3:], strict=False))
    # Pakete kommen unverändert zurück
    packets = OggPage.to_packets(pages[2:])
    assert packets == pk
    info = OggOpus(str(path))
    assert info.info.channels == 1
    assert abs(info.info.length - (700 * 960 - 312) / 48000) < 1e-6
    head = OggPage.to_packets(pages[:1])[0]
    assert head[:8] == b"OpusHead" and head[8] == 1 and head[9] == 1
    assert struct.unpack_from("<HIhB", head, 10) == (312, 16000, 0, 0)
    assert info.tags["DICTULA_REC_ID"] == ["7"]


def test_adpcm_decoder_matches_reference() -> None:
    ref = json.loads((VEC / "audio/ima_adpcm_ref.json").read_text("utf-8"))
    codes = ref["codes"]
    n = 320
    frames = []
    pred, index = 0, 0
    # Frames wie die Firmware bauen: Header mit Zustand vor dem Frame, low nibble zuerst
    from dictula_cli.media import _adpcm_step  # Zustand mitführen

    for f0 in range(0, len(codes) - n + 1, n):
        hdr = struct.pack("<hBB", pred, index, 0)
        body = bytes(codes[f0 + i] | (codes[f0 + i + 1] << 4) for i in range(0, n, 2))
        frames.append(hdr + body)
        for c in codes[f0 : f0 + n]:
            pred, index = _adpcm_step(pred, index, c)
    pcm = adpcm_decode_frames(frames)
    count = len(frames) * n
    assert list(struct.unpack(f"<{count}h", pcm)) == ref["decoded"][:count]


def test_ogg_opus_matches_shared_reference(tmp_path) -> None:
    """Gemeinsamer Vektor für CLI und App (tools/scripts/gen_ogg_vectors.py)."""
    ref = json.loads((VEC / "audio/ogg_opus_ref.json").read_text("utf-8"))
    packets = split_frame_stream(bytes.fromhex(ref["frame_stream"]))
    out = tmp_path / "x.opus"
    write_ogg_opus(out, packets, ref["preskip"], ref["serial"], dict(ref["tags"]))
    assert out.read_bytes() == bytes.fromhex(ref["ogg"])
