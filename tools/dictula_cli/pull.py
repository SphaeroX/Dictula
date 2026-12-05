"""Aufnahmen vom Gerät holen (docs/protocol.md, Ablauf dictula pull)."""

import json
import os
import zlib
from dataclasses import dataclass
from datetime import UTC, datetime
from pathlib import Path
from typing import Protocol

from dictula_cli.media import adpcm_decode_frames, split_frame_stream, write_ogg_opus
from dictula_cli.proto import ST_NOT_FOUND, ST_OK, ListEntry
from dictula_cli.wav import write_wav

TIME_NAMES = {0: "unknown", 1: "estimated", 2: "synced"}


class DeviceApi(Protocol):
    def set_time(self, unix_ms: int) -> int: ...
    def list_all(self) -> list[ListEntry]: ...
    def read(self, rec_id: int, offset: int, length: int) -> bytes: ...
    def commit(self, rec_id: int, crc: int) -> int: ...


@dataclass
class PullResult:
    pulled: int = 0
    committed: int = 0
    skipped: int = 0
    bytes_read: int = 0


def _write_atomic(path: Path, writer) -> None:
    tmp = path.with_suffix(path.suffix + ".tmp")
    writer(tmp)
    os.replace(tmp, path)


def _export(e: ListEntry, data: bytes, base: Path) -> Path:
    if e.codec == 0xEE:  # Testmuster (DLOGFILL): Frame-Strom unverändert
        out = base.with_suffix(".bin")
        _write_atomic(out, lambda p: p.write_bytes(data))
        return out
    packets = split_frame_stream(data)
    if e.codec == 0:
        out = base.with_suffix(".opus")
        tags = {"DICTULA_REC_ID": str(e.rec_id), "DICTULA_BOOT_ID": str(e.boot_id)}
        if e.unix_s:
            tags["DATE"] = datetime.fromtimestamp(e.unix_s, UTC).isoformat()
        _write_atomic(out, lambda p: write_ogg_opus(p, packets, e.preskip, e.rec_id, tags))
    else:
        out = base.with_suffix(".wav")
        pcm = adpcm_decode_frames(packets)
        _write_atomic(out, lambda p: write_wav(p, pcm, 16000, 1))
    return out


def group_notes(entries: list[ListEntry]) -> list[list[ListEntry]]:
    """Segmente einer Notiz (gleiche note_id = rec_id - note_off) in rec_id-Reihenfolge."""
    notes: dict[int, list[ListEntry]] = {}
    for e in sorted(entries, key=lambda x: x.rec_id):
        notes.setdefault(e.note_id, []).append(e)
    return [notes[k] for k in sorted(notes)]


def _read_note(dev: DeviceApi, segs: list[ListEntry], part: Path, chunk: int, res: PullResult):
    """Liest den verketteten Frame-Strom aller Segmente in .part (fortsetzbar)."""
    total = sum(e.bytes for e in segs)
    data = part.read_bytes() if part.exists() else b""
    if len(data) > total:
        data = b""
    with part.open("ab" if data else "wb") as f:
        start = 0
        for e in segs:
            have = min(max(len(data) - start, 0), e.bytes)
            if hasattr(dev, "read_pipelined") and have < e.bytes:
                blocks = (b for _, b in dev.read_pipelined(e.rec_id, have, e.bytes, chunk))
            else:
                blocks = None
            while have < e.bytes:
                if blocks is not None:
                    blk = next(blocks)
                else:
                    blk = dev.read(e.rec_id, have, min(chunk, e.bytes - have))
                if not blk:
                    raise OSError(f"rec {e.rec_id}: Gerät lieferte keine Daten bei {have}")
                f.write(blk)
                f.flush()
                res.bytes_read += len(blk)
                data += blk
                have += len(blk)
            start += e.bytes
    return data


def _export_note(segs: list[ListEntry], data: bytes, base: Path) -> Path:
    """Mehrere Segmente: Frame-Ströme verkettet, Zeit und Pre-Skip vom ersten Segment."""
    first = segs[0]
    ids = ",".join(str(e.rec_id) for e in segs)
    if first.codec == 0:
        out = base.with_suffix(".opus")
        tags = {
            "DICTULA_REC_ID": str(first.note_id),
            "DICTULA_SEGMENTS": ids,
            "DICTULA_BOOT_ID": str(first.boot_id),
        }
        if first.unix_s:
            tags["DATE"] = datetime.fromtimestamp(first.unix_s, UTC).isoformat()
        packets = split_frame_stream(data)
        _write_atomic(out, lambda p: write_ogg_opus(p, packets, first.preskip, first.note_id, tags))
        return out
    return _export(first, data, base)


def pull(
    dev: DeviceApi,
    out_dir: str | Path,
    now_ms: int,
    commit: bool = True,
    chunk: int = 2048,
    log=lambda msg: None,
    close_note: bool = True,
) -> PullResult:
    """Holt alle abgeschlossenen Notizen; Segmente einer Notiz werden eine Datei (Task_26).

    close_note: offene Notiz vorher abschließen (manueller Sync; ältere Firmware: UNSUPPORTED).
    """
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    res = PullResult()
    if now_ms:
        dev.set_time(now_ms)
    if close_note and hasattr(dev, "note_close"):
        st = dev.note_close()
        if st != 0:
            log(f"Notiz nicht abgeschlossen (Status {st})")
    for segs in group_notes(dev.list_all()):
        first = segs[0]
        note_id = first.note_id
        total = sum(e.bytes for e in segs)
        base = out_dir / f"dictula_r{note_id:06d}"
        meta_path = base.with_suffix(".json")
        part = base.with_suffix(".part")
        meta = None
        if meta_path.exists():
            meta = json.loads(meta_path.read_text("utf-8"))
            known = {s["rec_id"] for s in meta.get("segments", [{"rec_id": meta.get("rec_id")}])}
            same = meta.get("bytes") == total or {e.rec_id for e in segs} < known
            if not same or not (out_dir / meta.get("file", "")).exists():
                meta = None
        if meta is None:
            data = _read_note(dev, segs, part, chunk, res)
            e = first
            out = _export(e, data, base) if len(segs) == 1 else _export_note(segs, data, base)
            frames = sum(x.frames for x in segs)
            segments, pos = [], 0
            for x in segs:
                segments.append(
                    dict(
                        rec_id=x.rec_id,
                        bytes=x.bytes,
                        frames=x.frames,
                        crc32=zlib.crc32(data[pos : pos + x.bytes]),
                    )
                )
                pos += x.bytes
            meta = dict(
                rec_id=note_id,
                file=out.name,
                boot_id=e.boot_id,
                rtc_ms=e.rtc_ms,
                unix_s=e.unix_s or None,
                date_utc=datetime.fromtimestamp(e.unix_s, UTC).isoformat() if e.unix_s else None,
                time=TIME_NAMES.get(e.time_flags, "unknown"),
                codec={0: "opus", 1: "ima-adpcm", 0xEE: "test"}.get(e.codec, str(e.codec)),
                frames=frames,
                duration_s=round(frames * 0.02, 2),
                bytes=total,
                crc32=zlib.crc32(data),
                segments=segments,
            )
            text = json.dumps(meta, indent=1, ensure_ascii=False)
            _write_atomic(meta_path, lambda p, t=text: p.write_text(t, "utf-8"))
            part.unlink(missing_ok=True)
            res.pulled += 1
            n = f", {len(segs)} Segmente" if len(segs) > 1 else ""
            log(f"{out.name}: {meta['duration_s']} s, Zeit {meta['time']}{n}")
        else:
            res.skipped += 1
        if commit:
            crcs = {s["rec_id"]: s["crc32"] for s in meta.get("segments", [])}
            for e in segs:
                st = dev.commit(e.rec_id, crcs.get(e.rec_id, meta["crc32"]))
                if st in (ST_OK, ST_NOT_FOUND):
                    res.committed += 1
                else:
                    log(f"rec {e.rec_id}: COMMIT abgelehnt (Status {st}), bleibt auf dem Gerät")
    return res
