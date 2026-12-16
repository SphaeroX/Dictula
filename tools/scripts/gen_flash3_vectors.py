"""Erzeugt die Testvektoren für Flash-Format 3 (SD-NAND, docs/flash-format.md, Version 3).

Bewusst unabhängig von tools/dictula_cli und dictula_core: Blöcke werden direkt nach der
Spezifikation mit struct und zlib gebaut. Die Funktionen dienen auch den Python-Tests als
Orakel (Kartenabbilder bauen).
Aufruf: uv run python tools/scripts/gen_flash3_vectors.py
Ausgabe: tests/vectors/flash/format3.json und format3.h
"""

import json
import struct
import zlib
from pathlib import Path

BLOCK = 512
SEG_BLOCKS = 128
RING_BASE = 128
DATA_BLOCKS = 125
BLOCK_DATA = 504
SEG_DATA = DATA_BLOCKS * BLOCK_DATA

HDR_MAGIC = 0x33474C44  # "DLG3"
STATUS_MAGIC = 0x33534C44  # "DLS3"
CP_MAGIC = 0x33434C44  # "DLC3"
VERSION = 3

F_CLOSED, F_SYNCED, F_DISCARDED, F_NOTE_END = 1, 2, 4, 8


def _pad(b: bytes) -> bytes:
    return b + bytes(BLOCK - len(b))


def header(f: dict) -> bytes:
    body = struct.pack(
        "<IBBHIIHHIIIB3x",
        HDR_MAGIC,
        VERSION,
        f["codec"],
        40,
        f["seg_seq"],
        f["rec_id"],
        f["chunk_idx"],
        f["note_off"],
        f["boot_id"],
        f["rtc_ms"],
        f["unix_est"],
        f["time_flags"],
    )
    return _pad(body + struct.pack("<I", zlib.crc32(body)))


def status(f: dict) -> bytes:
    body = struct.pack(
        "<IIIB3xII",
        STATUS_MAGIC,
        f["seg_seq"],
        f["counter"],
        f["flags"],
        f["payload_bytes"],
        f["frame_count"],
    )
    return _pad(body + struct.pack("<I", zlib.crc32(body)))


def checkpoint(f: dict) -> bytes:
    body = struct.pack(
        "<IB3xIIIII",
        CP_MAGIC,
        VERSION,
        f["counter"],
        f["tail_seq"],
        f["next_seq"],
        f["next_rec"],
        f["nseg"],
    )
    return _pad(body + struct.pack("<I", zlib.crc32(body)))


def data_block(seg_seq: int, index: int, data: bytes) -> bytes:
    fill = len(data)
    assert 1 <= fill <= BLOCK_DATA
    crc = zlib.crc32(struct.pack("<IHH", seg_seq, index, fill) + data)
    return data + bytes(BLOCK_DATA - fill) + struct.pack("<HHI", fill, index, crc)


def frame_stream(frames: list[bytes]) -> bytes:
    return b"".join(struct.pack("<H", len(f)) + f for f in frames)


def segment_data_blocks(seg_seq: int, stream: bytes) -> list[bytes]:
    return [
        data_block(seg_seq, i, stream[o : o + BLOCK_DATA])
        for i, o in enumerate(range(0, len(stream), BLOCK_DATA))
    ]


def build_image(nseg: int, recordings: list[dict], cp: dict | None) -> bytearray:
    """Kartenabbild: recordings = [{rec_id, frames, flags, note_off, ...}] ab seq 0, je eine
    Aufnahme pro Segment-Folge (Frames werden auf Segmente verteilt, nie über Segmentgrenzen)."""
    img = bytearray(BLOCK * (RING_BASE + nseg * SEG_BLOCKS))

    def put(block: int, b: bytes) -> None:
        img[block * BLOCK : (block + len(b) // BLOCK) * BLOCK] = b

    seq = recordings[0].get("first_seq", 0) if recordings else 0
    for rec in recordings:
        chunks: list[list[bytes]] = [[]]
        used = 0
        for fr in rec["frames"]:
            if used + 2 + len(fr) > SEG_DATA:
                chunks.append([])
                used = 0
            chunks[-1].append(fr)
            used += 2 + len(fr)
        for ci, frs in enumerate(chunks):
            base = RING_BASE + (seq % nseg) * SEG_BLOCKS
            hf = dict(
                codec=rec.get("codec", 0),
                seg_seq=seq,
                rec_id=rec["rec_id"],
                chunk_idx=ci,
                note_off=rec.get("note_off", 0),
                boot_id=rec.get("boot_id", 1),
                rtc_ms=rec.get("rtc_ms", 0),
                unix_est=rec.get("unix_est", 0),
                time_flags=rec.get("time_flags", 0),
            )
            put(base, header(hf))
            stream = frame_stream(frs)
            flags = F_CLOSED | (rec.get("flags", 0) if ci == 0 else 0)
            if rec.get("open") and ci == len(chunks) - 1:
                flags = None  # kein Status: Abriss vor dem Schließen
            if flags is not None:
                put(
                    base + 1,
                    status(
                        dict(
                            seg_seq=seq,
                            counter=1,
                            flags=flags,
                            payload_bytes=len(stream),
                            frame_count=len(frs),
                        )
                    ),
                )
            for i, blk in enumerate(segment_data_blocks(seq, stream)):
                put(base + 3 + i, blk)
            seq += 1
    if cp is not None:
        put(cp["counter"] % 2, checkpoint(dict(cp, nseg=nseg)))
    return img


HEADER_A = dict(
    codec=0,
    seg_seq=70000,
    rec_id=4242,
    chunk_idx=3,
    note_off=2,
    boot_id=17,
    rtc_ms=123456,
    unix_est=1765800000,
    time_flags=1,
)
STATUS_A = dict(seg_seq=70000, counter=1, flags=F_CLOSED, payload_bytes=62998, frame_count=1023)
STATUS_B = dict(
    seg_seq=70000,
    counter=2,
    flags=F_CLOSED | F_SYNCED | F_NOTE_END,
    payload_bytes=62998,
    frame_count=1023,
)
CHECKPOINT_A = dict(counter=5, tail_seq=69990, next_seq=70001, next_rec=4243, nseg=61424)
DATA_FULL = bytes((i * 7 + 3) & 0xFF for i in range(BLOCK_DATA))
DATA_PART = frame_stream([b"\x01\x02\x03", bytes(range(30))])


def vectors() -> dict:
    return {
        "header": {"fields": HEADER_A, "block": header(HEADER_A).hex()},
        "status_a": {"fields": STATUS_A, "block": status(STATUS_A).hex()},
        "status_b": {"fields": STATUS_B, "block": status(STATUS_B).hex()},
        "checkpoint": {"fields": CHECKPOINT_A, "block": checkpoint(CHECKPOINT_A).hex()},
        "data_full": {
            "seg_seq": 70000,
            "index": 0,
            "fill": len(DATA_FULL),
            "block": data_block(70000, 0, DATA_FULL).hex(),
        },
        "data_part": {
            "seg_seq": 70000,
            "index": 124,
            "fill": len(DATA_PART),
            "block": data_block(70000, 124, DATA_PART).hex(),
        },
    }


def main() -> None:
    root = Path(__file__).resolve().parents[2]
    out = root / "tests" / "vectors" / "flash"
    out.mkdir(parents=True, exist_ok=True)
    v = vectors()
    (out / "format3.json").write_text(json.dumps(v, indent=1) + "\n", encoding="utf-8")
    h = [
        "/* Erzeugt von tools/scripts/gen_flash3_vectors.py - nicht von Hand ändern. */\n",
        "#pragma once\n#include <stdint.h>\n\n",
    ]
    for name, e in v.items():
        b = bytes.fromhex(e["block"])
        h.append(f"static const uint8_t f3_{name}[{len(b)}] = {{\n")
        for o in range(0, len(b), 16):
            h.append("    " + ", ".join(f"0x{x:02x}" for x in b[o : o + 16]) + ",\n")
        h.append("};\n\n")
    (out / "format3.h").write_text("".join(h), encoding="utf-8")


if __name__ == "__main__":
    main()
