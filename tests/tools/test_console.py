from dictula_cli.console import LineWatcher


def test_lines_split_across_chunks_and_match() -> None:
    w = LineWatcher(r"NORTEST done .* (OK|FAIL)")
    assert w.feed(b"I (1) storage: NORTEST wri") == []
    assert w.feed(b"te 50 %\r\nI (2) storage: NORTEST done x=1 O") == [
        "I (1) storage: NORTEST write 50 %"
    ]
    assert not w.matched
    w.feed(b"K\r\n")
    assert w.matched
    assert w.match_line == "I (2) storage: NORTEST done x=1 OK"


def test_binary_garbage_does_not_break_decoding() -> None:
    w = LineWatcher("READY")
    lines = w.feed(b"DPCM\xff\xfe\x00junk\nI (5) dictula: READY hold=1000 ms\n")
    assert w.matched
    assert len(lines) == 2
