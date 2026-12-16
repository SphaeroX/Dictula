"""Python-Gegenseite des Protokolls gegen die gemeinsamen Testvektoren (tests/vectors/protocol)."""

import json
from pathlib import Path

import pytest

from dictula_cli.proto import (
    FrameParser,
    Hello,
    ListEntry,
    Status,
    encode_frame,
)

VEC = json.loads(
    (Path(__file__).resolve().parents[1] / "vectors/protocol/frames.json").read_text("utf-8")
)
VALID = [c for c in VEC["cases"] if c["valid"]]
INVALID = [c for c in VEC["cases"] if not c["valid"]]


@pytest.mark.parametrize("case", VALID, ids=[c["name"] for c in VALID])
def test_encode_matches_vector(case) -> None:
    out = encode_frame(case["type"], case["seq"], bytes.fromhex(case["payload"]))
    assert out.hex() == case["bytes"]


@pytest.mark.parametrize("case", VALID, ids=[c["name"] for c in VALID])
def test_decode_vector(case) -> None:
    frames = list(FrameParser().feed(bytes.fromhex(case["bytes"])))
    assert len(frames) == 1
    f = frames[0]
    assert (f.type, f.seq, f.payload.hex()) == (case["type"], case["seq"], case["payload"])


@pytest.mark.parametrize("case", INVALID, ids=[c["name"] for c in INVALID])
def test_invalid_vector_is_rejected(case) -> None:
    assert list(FrameParser().feed(bytes.fromhex(case["bytes"]))) == []


def test_stream_vector() -> None:
    p = FrameParser()
    data = bytes.fromhex(VEC["stream"]["bytes"])
    frames = []
    for i in range(0, len(data), 5):  # in Stücken wie über USB
        frames += list(p.feed(data[i : i + 5]))
    assert [(f.type, f.seq) for f in frames] == [(3, 42)]
    assert p.rejected >= 1


def test_list_entries() -> None:
    for e in VEC["list_entries"]:
        entry = ListEntry.from_bytes(bytes.fromhex(e["bytes"]))
        assert entry.__dict__ == e["fields"]
        assert entry.to_bytes().hex() == e["bytes"]


def test_hello_and_status() -> None:
    h = Hello.from_payload(bytes.fromhex(VEC["hello"]["bytes"]))
    f = dict(VEC["hello"]["fields"])
    f.pop("status")
    assert h.__dict__ == f
    s = Status.from_payload(bytes.fromhex(VEC["status"]["bytes"]))
    f = dict(VEC["status"]["fields"])
    f.pop("status")
    assert s.__dict__ == f


@pytest.mark.parametrize("case", VEC["config"], ids=lambda c: f"key{c['key']}={c['value']}")
def test_config_set_vectors(case) -> None:
    from dictula_cli.proto import CONFIG_SET, config_set_payload, parse_config_response

    req = encode_frame(CONFIG_SET, 0, config_set_payload(case["key"], case["value"]))
    expected = bytes.fromhex(case["request"])
    # seq unterscheidet sich (Vektor nutzt 100+i): Nutzdaten vergleichen
    assert req[8:-4] == expected[8:-4]
    frames = list(FrameParser().feed(bytes.fromhex(case["response"])))
    status, value = parse_config_response(frames[0].payload)
    assert status == case["status"]
    if status == 0:
        assert value == case["stored"]


def test_ota_payloads_match_vectors() -> None:
    import hashlib

    from dictula_cli import proto

    v = {c["name"]: c for c in VEC["cases"]}
    sha = hashlib.sha256(b"dictula").digest()
    assert proto.ota_begin_payload(1000000, sha).hex() == v["ota_begin_req"]["payload"]
    assert proto.ota_data_payload(8192, bytes(range(16))).hex() == v["ota_data_req"]["payload"]
    assert proto.parse_ota_offset(bytes.fromhex(v["ota_begin_resume_resp"]["payload"])) == (0, 8192)
    assert proto.parse_ota_offset(bytes.fromhex(v["ota_data_bad_offset_resp"]["payload"])) == (
        2,
        8208,
    )
    assert (proto.OTA_BEGIN, proto.OTA_DATA, proto.OTA_END, proto.OTA_ABORT) == (
        0x10,
        0x11,
        0x12,
        0x13,
    )


def test_maintenance_commands_match_vectors() -> None:
    from dictula_cli import proto

    v = {c["name"]: c for c in VEC["cases"]}
    assert (proto.BATTERY_FULL, proto.UNPAIR) == (0x0A, 0x0B)
    assert v["battery_full_req"]["type"] == proto.BATTERY_FULL
    assert proto.parse_battery_full(bytes.fromhex(v["battery_full_resp"]["payload"])) == (0, 100)


def test_note_fields_task26() -> None:
    from dictula_cli.proto import CONFIG_KEYS, Status

    assert CONFIG_KEYS["note_timeout_min"] == 6
    assert Status.FLAG_NOTE_OPEN == 0x08
    c = ListEntry.from_bytes(bytes.fromhex(VEC["list_entries"][2]["bytes"]))
    assert c.note_off == 3 and c.note_id == 18


def test_note_close_command_task26() -> None:
    from dictula_cli import proto

    v = {c["name"]: c for c in VEC["cases"]}
    assert proto.NOTE_CLOSE == 0x0C == v["note_close_req"]["type"]
    assert v["note_close_busy_resp"]["payload"] == "05"


def test_hello_hardware_version() -> None:
    """Task_35: hw am Ende von HELLO; ältere Firmware schickt es nicht (dann V1)."""
    h = Hello.from_payload(bytes.fromhex(VEC["hello_v2"]["bytes"]))
    f = dict(VEC["hello_v2"]["fields"])
    f.pop("status")
    assert h.__dict__ == f
    assert h.hw == Hello.HW_V2
    old = bytes.fromhex(VEC["hello"]["bytes"])[:-1]
    assert Hello.from_payload(old).hw == Hello.HW_V1
    assert Status.FLAG_CHARGING == 0x10


def test_cli_hardware_texts_task35() -> None:
    """Task_35: CLI nennt die Hardware und unterscheidet Schätzung (V1) von Messung (V2)."""
    from dictula_cli.cli import battery_text, hardware_name
    from dictula_cli.proto import CONFIG_KEYS

    assert CONFIG_KEYS["opus_kbps"] == 7
    assert hardware_name(Hello.HW_V1) == "V1" and hardware_name(Hello.HW_V2) == "V2"
    s = Status.from_payload(bytes.fromhex(VEC["status"]["bytes"]))
    assert battery_text(s, Hello.HW_V1) == "unbekannt"
    s.battery_pct = 80
    assert battery_text(s, Hello.HW_V1) == "80 % (geschätzt)"
    assert battery_text(s, Hello.HW_V2) == "80 % (gemessen)"
    s.flags |= Status.FLAG_CHARGING
    assert battery_text(s, Hello.HW_V2) == "80 % (gemessen), lädt"
