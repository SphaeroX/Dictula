import struct
import wave
import zlib

from dictula_cli.pcm_stream import (
    FRAME_END,
    FRAME_MONO16,
    FRAME_STEREO16,
    PcmFrame,
    PcmStreamParser,
    collect_pcm,
    encode_frame,
)
from dictula_cli.wav import write_wav


def frame(ftype: int, seq: int, dropped: int, payload: bytes) -> bytes:
    body = struct.pack("<BIIH", ftype, seq, dropped, len(payload)) + payload
    return b"DPCM" + body + struct.pack("<I", zlib.crc32(body))


def test_encode_matches_reference_layout() -> None:
    assert encode_frame(FRAME_MONO16, 7, 1, b"\x01\x02") == frame(FRAME_MONO16, 7, 1, b"\x01\x02")


def test_parses_single_frame() -> None:
    p = PcmStreamParser()
    out = list(p.feed(frame(FRAME_MONO16, 0, 0, b"\x10\x00\x20\x00")))
    assert out == [PcmFrame(FRAME_MONO16, 0, 0, b"\x10\x00\x20\x00")]


def test_skips_log_text_between_frames() -> None:
    data = (
        b"I (123) dictula: hello\r\n"
        + frame(FRAME_MONO16, 0, 0, b"\x01\x00")
        + b"W (130) x: DPC noise\n"
        + frame(FRAME_MONO16, 1, 0, b"\x02\x00")
    )
    out = list(PcmStreamParser().feed(data))
    assert [f.seq for f in out] == [0, 1]
    assert PcmStreamParser().bad_crc == 0


def test_frame_split_across_feeds() -> None:
    data = frame(FRAME_MONO16, 3, 0, bytes(range(200)))
    p = PcmStreamParser()
    out = []
    for i in range(0, len(data), 7):
        out += list(p.feed(data[i : i + 7]))
    assert len(out) == 1
    assert out[0].payload == bytes(range(200))


def test_corrupt_frame_is_counted_and_skipped() -> None:
    bad = bytearray(frame(FRAME_MONO16, 0, 0, b"\x01\x00\x02\x00"))
    bad[-6] ^= 0xFF  # flip a payload byte
    good = frame(FRAME_MONO16, 1, 0, b"\x03\x00")
    p = PcmStreamParser()
    out = list(p.feed(bytes(bad) + good))
    assert [f.seq for f in out] == [1]
    assert p.bad_crc == 1


def test_collect_detects_sequence_gaps_and_end() -> None:
    frames = [
        PcmFrame(FRAME_MONO16, 0, 0, b"\x01\x00"),
        PcmFrame(FRAME_MONO16, 2, 0, b"\x02\x00"),
        PcmFrame(FRAME_END, 3, 5, b""),
    ]
    res = collect_pcm(frames)
    assert res.pcm == b"\x01\x00\x02\x00"
    assert res.channels == 1
    assert res.missing_frames == 1
    assert res.device_dropped == 5
    assert res.complete


def test_collect_stereo() -> None:
    res = collect_pcm(
        [PcmFrame(FRAME_STEREO16, 0, 0, b"\x01\x00\x02\x00"), PcmFrame(FRAME_END, 1, 0, b"")]
    )
    assert res.channels == 2


def test_write_wav_roundtrip(tmp_path) -> None:
    pcm = struct.pack("<4h", 0, 1000, -1000, 32767)
    path = tmp_path / "x.wav"
    write_wav(path, pcm, rate=16000, channels=1)
    with wave.open(str(path), "rb") as w:
        assert w.getframerate() == 16000
        assert w.getnchannels() == 1
        assert w.getsampwidth() == 2
        assert w.readframes(4) == pcm
