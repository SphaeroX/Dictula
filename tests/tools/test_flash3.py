"""Flash-Format 3 (SD-NAND): CLI-Leser gegen die Vektoren und gegen Kartenabbilder des
unabhängigen Generators (tools/scripts/gen_flash3_vectors.py)."""

import importlib.util
import json
from pathlib import Path

from dictula_cli import flash3
from dictula_cli.cli import main

ROOT = Path(__file__).resolve().parents[2]
VEC = json.loads((ROOT / "tests/vectors/flash/format3.json").read_text("utf-8"))
_spec = importlib.util.spec_from_file_location(
    "gen_flash3_vectors", ROOT / "tools/scripts/gen_flash3_vectors.py"
)
gen = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gen)


def test_vectors_match_generator() -> None:
    assert gen.vectors() == VEC


def test_parse_blocks() -> None:
    h = flash3.parse_header(bytes.fromhex(VEC["header"]["block"]))
    assert h is not None and h.__dict__ == VEC["header"]["fields"]
    for name in ("status_a", "status_b"):
        s = flash3.parse_status(bytes.fromhex(VEC[name]["block"]))
        assert s is not None and s.__dict__ == VEC[name]["fields"]
    c = flash3.parse_checkpoint(bytes.fromhex(VEC["checkpoint"]["block"]))
    assert c is not None and c.__dict__ == VEC["checkpoint"]["fields"]
    for name in ("data_full", "data_part"):
        v = VEC[name]
        blk = bytes.fromhex(v["block"])
        assert flash3.data_fill(blk, v["seg_seq"], v["index"]) == v["fill"]
        assert flash3.data_fill(blk, v["seg_seq"] + 1, v["index"]) is None
    bad = bytearray(bytes.fromhex(VEC["header"]["block"]))
    bad[13] ^= 1
    assert flash3.parse_header(bytes(bad)) is None
    assert flash3.parse_checkpoint(bytes(512)) is None


def _frames(tag: int, n: int) -> list[bytes]:
    return [
        bytes((tag * 31 + i * 7 + k) & 0xFF for k in range(20 + (i * 37) % 61)) for i in range(n)
    ]


def test_scan_image_with_checkpoint() -> None:
    recs = [
        dict(rec_id=1, frames=_frames(1, 50), flags=gen.F_SYNCED),
        dict(rec_id=2, frames=_frames(2, 1500), rtc_ms=4000),  # zwei Segmente
        dict(rec_id=3, frames=_frames(3, 10), note_off=1, flags=gen.F_NOTE_END),
        dict(rec_id=4, frames=_frames(4, 7), open=True),  # Abriss vor dem Schließen
    ]
    img = gen.build_image(6, recs, dict(counter=3, tail_seq=0, next_seq=4, next_rec=5))
    log = flash3.scan(bytes(img))
    assert log.nseg == 6 and log.from_checkpoint
    by_id = {r.rec_id: r for r in log.recordings}
    assert by_id[1].synced and not by_id[2].synced
    assert by_id[2].chunks == 2 and by_id[2].frames == 1500 and by_id[2].rtc_ms == 4000
    assert by_id[3].note_id == 2 and by_id[3].note_end
    assert by_id[4].open and by_id[4].frames == 7  # aus den Datenblöcken rekonstruiert
    stream = flash3.read_stream(bytes(img), log, 2)
    assert stream == gen.frame_stream(_frames(2, 1500))
    assert [r.rec_id for r in log.pending()] == [2, 3, 4]


def test_scan_image_without_checkpoint_wrapped() -> None:
    recs = [dict(rec_id=10 + k, frames=_frames(k, 30), flags=gen.F_SYNCED) for k in range(8)]
    recs.append(dict(rec_id=30, frames=_frames(9, 40)))
    img = gen.build_image(6, recs, None)  # 9 Segmente auf 6 Positionen: Umlauf
    log = flash3.scan(bytes(img))
    assert not log.from_checkpoint
    assert log.next_seq == 9
    assert [r.rec_id for r in log.recordings] == [13, 14, 15, 16, 17, 30]
    assert [r.rec_id for r in log.pending()] == [30]
    assert flash3.read_stream(bytes(img), log, 30) == gen.frame_stream(_frames(9, 40))


def test_scan_fresh_card() -> None:
    log = flash3.scan(bytes(512 * (128 + 4 * 128)))
    assert log.recordings == [] and log.next_seq == 0


def test_cli_flash_inspect(tmp_path, capsys) -> None:
    img = gen.build_image(
        4,
        [dict(rec_id=5, frames=_frames(5, 12))],
        dict(counter=1, tail_seq=0, next_seq=1, next_rec=6),
    )
    p = tmp_path / "karte.img"
    p.write_bytes(bytes(img))
    out_dir = tmp_path / "frames"
    assert main(["flash-inspect", str(p), "--export", str(out_dir)]) == 0
    text = capsys.readouterr().out
    assert "Segmente 4" in text and "rec 5" in text and "12 Frames" in text
    assert (out_dir / "rec_5.frames").read_bytes() == gen.frame_stream(_frames(5, 12))
