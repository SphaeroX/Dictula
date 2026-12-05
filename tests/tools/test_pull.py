"""dictula pull gegen ein simuliertes Gerät: vollständig, fortsetzbar, ohne Duplikate."""

import json
import struct
import zlib

import pytest
from mutagen.oggopus import OggOpus

from dictula_cli.proto import ST_CRC_MISMATCH, ST_NOT_FOUND, ST_OK, ListEntry
from dictula_cli.pull import pull


class Abort(Exception):
    pass


class FakeDevice:
    def __init__(self, recs: dict[int, bytes], codec: int = 0, fail_after_reads: int = -1):
        self.recs = recs
        self.codec = codec
        self.synced: set[int] = set()
        self.reads = 0
        self.fail_after_reads = fail_after_reads
        self.time_set = None
        self.read_log: list[tuple[int, int]] = []

    def set_time(self, unix_ms: int) -> int:
        self.time_set = unix_ms
        return 2

    def list_all(self) -> list[ListEntry]:
        out = []
        for rid, data in sorted(self.recs.items()):
            if rid in self.synced:
                continue
            n = 0
            pos = 0
            while pos < len(data):
                pos += 2 + struct.unpack_from("<H", data, pos)[0]
                n += 1
            out.append(
                ListEntry(
                    rid,
                    len(data),
                    n,
                    3,
                    1000 * rid,
                    1796241600 + rid,
                    self.codec,
                    2,
                    312 if self.codec == 0 else 0,
                    1,
                )
            )
        return out

    def read(self, rec_id: int, offset: int, length: int) -> bytes:
        if self.fail_after_reads >= 0 and self.reads >= self.fail_after_reads:
            raise Abort()
        self.reads += 1
        self.read_log.append((rec_id, offset))
        return self.recs[rec_id][offset : offset + length]

    def commit(self, rec_id: int, crc: int) -> int:
        if rec_id in self.synced:
            return ST_NOT_FOUND
        if zlib.crc32(self.recs[rec_id]) != crc:
            return ST_CRC_MISMATCH
        self.synced.add(rec_id)
        return ST_OK


def stream(n: int, seed: int) -> bytes:
    out = b""
    for i in range(n):
        p = bytes([0x78]) + bytes((seed + i * 3 + k) & 0xFF for k in range(30 + (i * 7) % 40))
        out += struct.pack("<H", len(p)) + p
    return out


def test_pull_all_and_commit(tmp_path) -> None:
    dev = FakeDevice({1: stream(200, 1), 4: stream(50, 2)})
    res = pull(dev, tmp_path, now_ms=1796241700000)
    assert res.pulled == 2 and res.committed == 2
    assert dev.synced == {1, 4}
    assert dev.time_set == 1796241700000
    files = sorted(p.name for p in tmp_path.iterdir())
    assert files == [
        "dictula_r000001.json",
        "dictula_r000001.opus",
        "dictula_r000004.json",
        "dictula_r000004.opus",
    ]
    meta = json.loads((tmp_path / "dictula_r000001.json").read_text("utf-8"))
    assert meta["rec_id"] == 1
    assert meta["crc32"] == zlib.crc32(dev.recs[1])
    assert meta["unix_s"] == 1796241601
    assert meta["time"] == "synced"
    assert (
        abs(OggOpus(str(tmp_path / "dictula_r000001.opus")).info.length - (200 * 960 - 312) / 48000)
        < 1e-6
    )


def test_interrupted_pull_resumes_without_duplicates(tmp_path) -> None:
    data = {1: stream(400, 5)}
    dev = FakeDevice(data, fail_after_reads=3)
    with pytest.raises(Abort):
        pull(dev, tmp_path, now_ms=0, chunk=1024)
    assert (tmp_path / "dictula_r000001.part").stat().st_size == 3 * 1024
    assert not (tmp_path / "dictula_r000001.opus").exists()
    dev.fail_after_reads = -1
    res = pull(dev, tmp_path, now_ms=0, chunk=1024)
    assert res.committed == 1
    # zweiter Lauf beginnt bei Offset 3072, kein Byte doppelt
    offsets = [o for r, o in dev.read_log]
    assert offsets[3] == 3072
    assert len(offsets) == len(set(offsets))
    assert not (tmp_path / "dictula_r000001.part").exists()
    meta = json.loads((tmp_path / "dictula_r000001.json").read_text("utf-8"))
    assert meta["crc32"] == zlib.crc32(data[1])


def test_file_written_but_commit_lost_only_commits(tmp_path) -> None:
    dev = FakeDevice({2: stream(30, 9)})
    pull(dev, tmp_path, now_ms=0)
    dev.synced.clear()  # COMMIT ging verloren
    reads = dev.reads
    res = pull(dev, tmp_path, now_ms=0)
    assert dev.reads == reads  # nichts erneut gelesen
    assert res.committed == 1 and dev.synced == {2}


def test_no_commit_option_keeps_device_state(tmp_path) -> None:
    dev = FakeDevice({2: stream(30, 9)})
    res = pull(dev, tmp_path, now_ms=0, commit=False)
    assert res.pulled == 1 and res.committed == 0 and dev.synced == set()


def test_adpcm_recording_becomes_wav(tmp_path) -> None:
    frame = struct.pack("<hBB", 0, 0, 0) + bytes(160)
    data = b"".join(struct.pack("<H", len(frame)) + frame for _ in range(5))
    dev = FakeDevice({3: data}, codec=1)
    pull(dev, tmp_path, now_ms=0)
    wav = tmp_path / "dictula_r000003.wav"
    assert wav.exists()
    import wave

    with wave.open(str(wav)) as w:
        assert w.getnframes() == 5 * 320 and w.getframerate() == 16000


def test_test_pattern_is_exported_raw(tmp_path) -> None:
    dev = FakeDevice({5: stream(10, 1)}, codec=0xEE)
    pull(dev, tmp_path, now_ms=0)
    assert (tmp_path / "dictula_r000005.bin").read_bytes() == dev.recs[5]


# ---------- Task_26: Notiz aus mehreren Segmenten ----------


class NoteDevice(FakeDevice):
    """Wie FakeDevice, meldet aber note_off je Aufnahme (Notiz = rec_id - note_off)."""

    def __init__(self, recs: dict[int, bytes], note_off: dict[int, int], **kw):
        super().__init__(recs, **kw)
        self.note_off = note_off

    def list_all(self) -> list[ListEntry]:
        out = super().list_all()
        for e in out:
            e.note_off = self.note_off.get(e.rec_id, 0)
        return out


def note_device(**kw) -> NoteDevice:
    recs = {5: stream(100, 1), 6: stream(40, 2), 8: stream(60, 3), 9: stream(20, 4)}
    return NoteDevice(recs, {5: 0, 6: 1, 8: 3, 9: 0}, **kw)


def test_note_segments_become_one_file(tmp_path) -> None:
    dev = note_device()
    res = pull(dev, tmp_path, now_ms=0)
    assert dev.synced == {5, 6, 8, 9}
    assert res.pulled == 2 and res.committed == 4
    files = sorted(p.name for p in tmp_path.iterdir())
    assert files == [
        "dictula_r000005.json",
        "dictula_r000005.opus",
        "dictula_r000009.json",
        "dictula_r000009.opus",
    ]
    meta = json.loads((tmp_path / "dictula_r000005.json").read_text("utf-8"))
    joined = dev.recs[5] + dev.recs[6] + dev.recs[8]
    assert meta["rec_id"] == 5
    assert meta["bytes"] == len(joined)
    assert meta["crc32"] == zlib.crc32(joined)
    assert meta["frames"] == 200
    assert [s["rec_id"] for s in meta["segments"]] == [5, 6, 8]
    assert meta["segments"][1]["crc32"] == zlib.crc32(dev.recs[6])
    length = OggOpus(str(tmp_path / "dictula_r000005.opus")).info.length
    assert abs(length - (200 * 960 - 312) / 48000) < 1e-6


def test_note_resumes_across_segments(tmp_path) -> None:
    dev = note_device(fail_after_reads=2)
    with pytest.raises(Abort):
        pull(dev, tmp_path, now_ms=0, chunk=1024)
    dev.fail_after_reads = -1
    res = pull(dev, tmp_path, now_ms=0, chunk=1024)
    assert res.committed == 4
    assert len(dev.read_log) == len(set(dev.read_log))  # kein Block doppelt
    meta = json.loads((tmp_path / "dictula_r000005.json").read_text("utf-8"))
    assert meta["crc32"] == zlib.crc32(dev.recs[5] + dev.recs[6] + dev.recs[8])


def test_note_partially_committed_only_commits_rest(tmp_path) -> None:
    dev = note_device()
    pull(dev, tmp_path, now_ms=0)
    before = (tmp_path / "dictula_r000005.opus").read_bytes()
    dev.synced = {5, 9}  # COMMIT für 6 und 8 ging verloren
    reads = dev.reads
    res = pull(dev, tmp_path, now_ms=0)
    assert dev.reads == reads
    assert dev.synced == {5, 6, 8, 9} and res.committed == 2
    assert (tmp_path / "dictula_r000005.opus").read_bytes() == before


class OpenNoteDevice(NoteDevice):
    """Notiz 8/9 ist offen: LIST verschweigt sie, bis NOTE_CLOSE kommt (manueller Sync)."""

    def __init__(self, **kw):
        recs = {5: stream(100, 1), 8: stream(60, 3), 9: stream(20, 4)}
        super().__init__(recs, {5: 0, 8: 0, 9: 1}, **kw)
        self.open_note = {8, 9}
        self.close_calls = 0

    def note_close(self) -> int:
        self.close_calls += 1
        self.open_note = set()
        return 0

    def list_all(self) -> list[ListEntry]:
        return [e for e in super().list_all() if e.rec_id not in self.open_note]


def test_pull_closes_open_note_first(tmp_path) -> None:
    dev = OpenNoteDevice()
    res = pull(dev, tmp_path, now_ms=0)
    assert dev.close_calls == 1
    assert dev.synced == {5, 8, 9}
    assert res.pulled == 2


def test_pull_can_leave_note_open(tmp_path) -> None:
    dev = OpenNoteDevice()
    pull(dev, tmp_path, now_ms=0, close_note=False)
    assert dev.close_calls == 0
    assert dev.synced == {5}
