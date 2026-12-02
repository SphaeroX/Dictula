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


def pull(
    dev: DeviceApi,
    out_dir: str | Path,
    now_ms: int,
    commit: bool = True,
    chunk: int = 2048,
    log=lambda msg: None,
) -> PullResult:
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    res = PullResult()
    if now_ms:
        dev.set_time(now_ms)
    for e in dev.list_all():
        base = out_dir / f"dictula_r{e.rec_id:06d}"
        meta_path = base.with_suffix(".json")
        part = base.with_suffix(".part")
        meta = None
        if meta_path.exists():
            meta = json.loads(meta_path.read_text("utf-8"))
            if meta.get("bytes") != e.bytes or not (out_dir / meta.get("file", "")).exists():
                meta = None
        if meta is None:
            data = part.read_bytes() if part.exists() else b""
            if len(data) > e.bytes:
                data = b""
            with part.open("ab" if data else "wb") as f:
                if hasattr(dev, "read_pipelined") and len(data) < e.bytes:
                    blocks = (b for _, b in dev.read_pipelined(e.rec_id, len(data), e.bytes, chunk))
                else:
                    blocks = None
                while len(data) < e.bytes:
                    if blocks is not None:
                        blk = next(blocks)
                    else:
                        blk = dev.read(e.rec_id, len(data), min(chunk, e.bytes - len(data)))
                    if not blk:
                        raise OSError(f"rec {e.rec_id}: Gerät lieferte keine Daten bei {len(data)}")
                    f.write(blk)
                    f.flush()
                    res.bytes_read += len(blk)
                    data += blk
            out = _export(e, data, base)
            meta = dict(
                rec_id=e.rec_id,
                file=out.name,
                boot_id=e.boot_id,
                rtc_ms=e.rtc_ms,
                unix_s=e.unix_s or None,
                date_utc=datetime.fromtimestamp(e.unix_s, UTC).isoformat() if e.unix_s else None,
                time=TIME_NAMES.get(e.time_flags, "unknown"),
                codec={0: "opus", 1: "ima-adpcm", 0xEE: "test"}.get(e.codec, str(e.codec)),
                frames=e.frames,
                duration_s=round(e.frames * 0.02, 2),
                bytes=e.bytes,
                crc32=zlib.crc32(data),
            )
            text = json.dumps(meta, indent=1, ensure_ascii=False)
            _write_atomic(meta_path, lambda p, t=text: p.write_text(t, "utf-8"))
            part.unlink(missing_ok=True)
            res.pulled += 1
            log(f"{out.name}: {meta['duration_s']} s, Zeit {meta['time']}")
        else:
            res.skipped += 1
        if commit:
            st = dev.commit(e.rec_id, meta["crc32"])
            if st in (ST_OK, ST_NOT_FOUND):
                res.committed += 1
            else:
                log(f"rec {e.rec_id}: COMMIT abgelehnt (Status {st}), bleibt auf dem Gerät")
    return res
