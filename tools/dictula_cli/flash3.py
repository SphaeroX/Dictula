"""Leser für Flash-Format 3 (SD-NAND der Hardware V2, docs/flash-format.md, Version 3).

Nur lesend: liest ein Kartenabbild (z. B. mit dd gezogen) wie der Start der Firmware, aber ohne
etwas zu reparieren. Ein Segment ohne Status wird aus seinen Datenblöcken rekonstruiert und als
`open` gemeldet.
"""

import struct
import zlib
from dataclasses import dataclass, field

BLOCK = 512
SEG_BLOCKS = 128
RING_BASE = 128
DATA_BLOCK0 = 3
DATA_BLOCKS = SEG_BLOCKS - DATA_BLOCK0
BLOCK_DATA = 504
MAX_FRAME = 1024

HDR_MAGIC = 0x33474C44
STATUS_MAGIC = 0x33534C44
CP_MAGIC = 0x33434C44
VERSION = 3

F_CLOSED, F_SYNCED, F_DISCARDED, F_NOTE_END = 1, 2, 4, 8


@dataclass
class Header:
    codec: int
    seg_seq: int
    rec_id: int
    chunk_idx: int
    note_off: int
    boot_id: int
    rtc_ms: int
    unix_est: int
    time_flags: int


@dataclass
class SegStatus:
    seg_seq: int
    counter: int
    flags: int
    payload_bytes: int
    frame_count: int


@dataclass
class Checkpoint:
    counter: int
    tail_seq: int
    next_seq: int
    next_rec: int
    nseg: int


def _crc_ok(blk: bytes, n: int) -> bool:
    return struct.unpack_from("<I", blk, n)[0] == zlib.crc32(blk[:n])


def parse_header(blk: bytes) -> Header | None:
    magic, ver = struct.unpack_from("<IB", blk)
    if magic != HDR_MAGIC or ver != VERSION or not _crc_ok(blk, 36):
        return None
    codec, _, seq, rec, chunk, off, boot, rtc, unix, tf = struct.unpack_from("<BHIIHHIIIB", blk, 5)
    return Header(codec, seq, rec, chunk, off, boot, rtc, unix, tf)


def parse_status(blk: bytes) -> SegStatus | None:
    if struct.unpack_from("<I", blk)[0] != STATUS_MAGIC or not _crc_ok(blk, 24):
        return None
    seq, counter, flags = struct.unpack_from("<IIB", blk, 4)
    nbytes, frames = struct.unpack_from("<II", blk, 16)
    return SegStatus(seq, counter, flags, nbytes, frames)


def parse_checkpoint(blk: bytes) -> Checkpoint | None:
    magic, ver = struct.unpack_from("<IB", blk)
    if magic != CP_MAGIC or ver != VERSION or not _crc_ok(blk, 28):
        return None
    return Checkpoint(*struct.unpack_from("<IIIII", blk, 8))


def data_fill(blk: bytes, seg_seq: int, index: int) -> int | None:
    """Belegte Bytes eines Datenblocks oder None (falsche CRC, Position oder Durchlauf)."""
    fill, idx, crc = struct.unpack_from("<HHI", blk, BLOCK_DATA)
    if not 1 <= fill <= BLOCK_DATA or idx != index:
        return None
    if crc != zlib.crc32(struct.pack("<IHH", seg_seq, index, fill) + blk[:fill]):
        return None
    return fill


@dataclass
class Recording:
    rec_id: int
    first_seq: int
    note_off: int
    codec: int
    boot_id: int
    rtc_ms: int
    unix_est: int
    time_flags: int
    segments: list[tuple[int, int]] = field(default_factory=list)  # (seq, Bytes)
    frames: int = 0
    flags: int = 0
    open: bool = False

    @property
    def chunks(self) -> int:
        return len(self.segments)

    @property
    def bytes(self) -> int:
        return sum(n for _, n in self.segments)

    @property
    def synced(self) -> bool:
        return bool(self.flags & F_SYNCED)

    @property
    def discarded(self) -> bool:
        return bool(self.flags & F_DISCARDED)

    @property
    def note_end(self) -> bool:
        return bool(self.flags & F_NOTE_END)

    @property
    def note_id(self) -> int:
        return self.rec_id - self.note_off if self.note_off <= self.rec_id else self.rec_id

    @property
    def done(self) -> bool:
        return self.synced or self.discarded or self.bytes == 0


@dataclass
class Log:
    nseg: int
    from_checkpoint: bool
    next_seq: int
    next_rec: int
    recordings: list[Recording]

    def pending(self) -> list[Recording]:
        return [r for r in self.recordings if not r.done]


class _Image:
    def __init__(self, img: bytes) -> None:
        self.img = img
        self.nseg = (len(img) // BLOCK - RING_BASE) // SEG_BLOCKS
        if self.nseg < 2:
            raise ValueError("Abbild zu klein für Format 3")

    def block(self, lba: int) -> bytes:
        return self.img[lba * BLOCK : (lba + 1) * BLOCK]

    def seg_base(self, seq: int) -> int:
        return RING_BASE + (seq % self.nseg) * SEG_BLOCKS

    def header(self, seq: int) -> Header | None:
        h = parse_header(self.block(self.seg_base(seq)))
        return h if h and h.seg_seq == seq else None

    def status(self, seq: int) -> SegStatus | None:
        best = None
        for k in (1, 2):
            s = parse_status(self.block(self.seg_base(seq) + k))
            if s and s.seg_seq == seq and (best is None or s.counter > best.counter):
                best = s
        return best

    def pass_at(self, pos: int) -> int | None:
        h = parse_header(self.block(RING_BASE + pos * SEG_BLOCKS))
        return h.seg_seq // self.nseg if h and h.seg_seq % self.nseg == pos else None

    def recover(self, seq: int) -> tuple[int, int]:
        """(Bytes vollständiger Frames, Frames) aus den Datenblöcken eines offenen Segments."""
        stream = bytearray()
        for i in range(DATA_BLOCKS):
            blk = self.block(self.seg_base(seq) + DATA_BLOCK0 + i)
            fill = data_fill(blk, seq, i)
            if fill is None:
                break
            stream += blk[:fill]
            if fill < BLOCK_DATA:
                break
        pos = frames = 0
        while pos + 2 <= len(stream):
            n = struct.unpack_from("<H", stream, pos)[0]
            if not 1 <= n <= MAX_FRAME or pos + 2 + n > len(stream):
                break
            pos += 2 + n
            frames += 1
        return pos, frames


def scan(img: bytes) -> Log:
    """Liest Checkpoint und Ring wie sdlog_mount (docs/flash-format.md, Start)."""
    im = _Image(img)
    cps = [parse_checkpoint(im.block(k)) for k in (0, 1)]
    cps = [c for c in cps if c and c.nseg == im.nseg]
    cp = max(cps, key=lambda c: c.counter) if cps else None
    next_rec = 1
    if cp:
        start, known_end, next_rec = cp.tail_seq, cp.next_seq, max(1, cp.next_rec)
    else:
        p0 = im.pass_at(0)
        if p0 is None:
            pl = im.pass_at(im.nseg - 1)
            head = None if pl is None else pl * im.nseg + im.nseg - 1
        else:
            lo, hi = 0, im.nseg
            while hi - lo > 1:
                mid = (lo + hi) // 2
                if im.pass_at(mid) == p0:
                    lo = mid
                else:
                    hi = mid
            head = p0 * im.nseg + lo
        known_end = 0 if head is None else head + 1
        start = max(0, known_end - im.nseg)
    end = known_end
    recs: list[Recording] = []
    for s in range(start, start + im.nseg):
        h = im.header(s)
        if h is None:
            if s >= known_end:
                break
            continue
        st = im.status(s)
        is_open = st is None
        if st is None:
            nbytes, frames = im.recover(s)
            st = SegStatus(s, 0, F_CLOSED, nbytes, frames)
        if not recs or recs[-1].rec_id != h.rec_id:
            recs.append(
                Recording(
                    h.rec_id, s, h.note_off, h.codec, h.boot_id, h.rtc_ms, h.unix_est, h.time_flags
                )
            )
        r = recs[-1]
        r.segments.append((s, st.payload_bytes))
        r.frames += st.frame_count
        r.flags |= st.flags
        r.open = r.open or is_open
        next_rec = max(next_rec, h.rec_id + 1)
        end = max(end, s + 1)
    return Log(im.nseg, cp is not None, end, next_rec, recs)


def read_stream(img: bytes, log: Log, rec_id: int) -> bytes:
    """Frame-Strom einer Aufnahme; prüft jede Datenblock-CRC."""
    im = _Image(img)
    rec = next(r for r in log.recordings if r.rec_id == rec_id)
    out = bytearray()
    for seq, nbytes in rec.segments:
        seg = bytearray()
        for i in range((nbytes + BLOCK_DATA - 1) // BLOCK_DATA):
            blk = im.block(im.seg_base(seq) + DATA_BLOCK0 + i)
            fill = data_fill(blk, seq, i)
            if fill is None:
                raise ValueError(f"CRC-Fehler: rec {rec_id}, Segment {seq}, Block {i}")
            seg += blk[:fill]
        out += seg[:nbytes]
    return bytes(out)
