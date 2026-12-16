"""Erzeugt die gemeinsamen Protokoll-Testvektoren (docs/protocol.md, Version 1; note_off: Task_26).

Bewusst unabhängig von tools/dictula_cli: Bytes werden direkt nach der Spezifikation mit
struct und zlib gebaut. Aufruf: uv run python tools/scripts/gen_proto_vectors.py
Ausgabe: tests/vectors/protocol/frames.json und frames.h
"""

import hashlib
import json
import struct
import zlib
from pathlib import Path

MAGIC = b"\xd1\xc7"


def frame(ftype: int, seq: int, payload: bytes, version: int = 1) -> bytes:
    body = struct.pack("<BBHH", version, ftype, seq, len(payload)) + payload
    return MAGIC + body + struct.pack("<I", zlib.crc32(body))


def list_entry(f: dict) -> bytes:
    return struct.pack(
        "<IIIIIIBBHHH",
        f["rec_id"],
        f["bytes"],
        f["frames"],
        f["boot_id"],
        f["rtc_ms"],
        f["unix_s"],
        f["codec"],
        f["time_flags"],
        f["preskip"],
        f["chunks"],
        f["note_off"],
    )


ENTRY_A = dict(
    rec_id=7,
    bytes=108982,
    frames=3057,
    boot_id=3,
    rtc_ms=61234,
    unix_s=1796241600,
    codec=0,
    time_flags=2,
    preskip=312,
    chunks=30,
    note_off=0,
)
ENTRY_B = dict(
    rec_id=12,
    bytes=40,
    frames=1,
    boot_id=4,
    rtc_ms=0,
    unix_s=0,
    codec=1,
    time_flags=0,
    preskip=0,
    chunks=1,
    note_off=0,
)
# Task_26: Segment 3 einer Notiz, die mit rec_id 18 begann (note_id = rec_id - note_off)
ENTRY_C = dict(
    rec_id=21,
    bytes=5000,
    frames=180,
    boot_id=5,
    rtc_ms=90000,
    unix_s=1796241700,
    codec=0,
    time_flags=2,
    preskip=312,
    chunks=2,
    note_off=3,
)
HELLO = dict(
    status=0,
    proto=1,
    fw=8,
    boot_id=4,
    rtc_ms=123456,
    time_state=2,
    codec=0,
    max_payload=4096,
    hw=0,  # Task_35: 0 = Hardware V1, 1 = V2; fehlt bei älterer Firmware (dann 0)
)
HELLO_V2 = dict(HELLO, fw=20, hw=1)
STATUS = dict(
    status=0,
    sectors_total=4096,
    sectors_used=171,
    sectors_free=3925,
    recs=15,
    recording=0,
    battery_pct=255,
    uptime_s=3600,
    flags=0x05,
    sleep_mode=1,
)


# CONFIG_SET: (key, Eingabe, erwarteter Status, gespeicherter Wert) – docs/protocol.md
CONFIG_CASES = [
    (1, 1500, 0, 1500),
    (1, 100, 0, 500),
    (1, 9000, 0, 2000),
    (2, 0, 0, 0),
    (2, 1, 0, 1),
    (2, 2, 2, 0),
    (3, 0, 0, 0),
    (3, 2, 0, 2),
    (3, 3, 2, 0),
    (3, -1, 2, 0),
    (4, 0, 0, 0),
    (4, 1, 2, 0),
    (5, 60, 0, 60),
    (5, 5, 0, 15),
    (5, 3600, 0, 600),
    (6, 10, 0, 10),
    (6, 0, 0, 0),  # 0 = automatischer Abschluss aus
    (6, -5, 0, 0),
    (6, 999, 0, 60),
    (7, 24, 0, 24),  # Task_35: opus_kbps, nur 16/24/32
    (7, 16, 0, 16),
    (7, 32, 0, 32),
    (7, 20, 2, 0),
    (99, 1, 2, 0),
]


def main() -> None:
    hello_resp = struct.pack("<BBIIIBBHB", *HELLO.values())
    hello_v2 = struct.pack("<BBIIIBBHB", *HELLO_V2.values())
    status_resp = struct.pack("<BHHHHBBIBB", *STATUS.values())
    list_resp = struct.pack("<BB", 0, 2) + list_entry(ENTRY_A) + list_entry(ENTRY_B)
    read_resp = struct.pack("<BII", 0, 7, 2048) + bytes(range(16))
    valid = [
        ("hello_req", 0x01, 1, b""),
        ("hello_resp", 0x81, 1, hello_resp),
        ("set_time_req", 0x02, 2, struct.pack("<Q", 1796241600123)),
        ("status_req", 0x03, 3, b""),
        ("status_resp", 0x83, 3, status_resp),
        ("list_req", 0x04, 4, struct.pack("<IB", 0, 16)),
        ("list_resp", 0x84, 4, list_resp),
        ("read_req", 0x05, 5, struct.pack("<IIH", 7, 2048, 2048)),
        ("read_resp", 0x85, 5, read_resp),
        ("commit_req", 0x06, 6, struct.pack("<II", 7, 0xCBF43926)),
        ("commit_crc_mismatch_resp", 0x86, 6, bytes([4])),
        ("discard_req", 0x07, 7, struct.pack("<I", 12)),
        ("config_set_req", 0x09, 8, struct.pack("<Hi", 1, 1500)),
        ("unknown_cmd_resp", 0xD5, 9, bytes([1])),
        ("seq_max", 0x03, 0xFFFF, b""),
        # Firmware-Update (Task_19): Image 1 000 000 B, SHA-256 von b"dictula"
        (
            "ota_begin_req",
            0x10,
            20,
            struct.pack("<I", 1000000) + hashlib.sha256(b"dictula").digest(),
        ),
        ("ota_begin_resume_resp", 0x90, 20, struct.pack("<BI", 0, 8192)),
        ("ota_data_req", 0x11, 21, struct.pack("<I", 8192) + bytes(range(16))),
        ("ota_data_resp", 0x91, 21, struct.pack("<BI", 0, 8208)),
        ("ota_data_bad_offset_resp", 0x91, 22, struct.pack("<BI", 2, 8208)),
        ("ota_end_req", 0x12, 23, b""),
        ("ota_end_crc_mismatch_resp", 0x92, 23, bytes([4])),
        ("ota_abort_req", 0x13, 24, b""),
        # Task_16: Akku-Schätzung auf voll setzen, Kopplung auf dem Gerät löschen
        ("battery_full_req", 0x0A, 25, b""),
        ("battery_full_resp", 0x8A, 25, bytes([0, 100])),
        ("unpair_req", 0x0B, 26, b""),
        ("unpair_resp", 0x8B, 26, bytes([0])),
        # Task_26: offene Notiz abschließen (manueller Sync); BUSY = Segment wird aufgenommen
        ("note_close_req", 0x0C, 27, b""),
        ("note_close_resp", 0x8C, 27, bytes([0])),
        ("note_close_busy_resp", 0x8C, 27, bytes([5])),
    ]
    cases = []
    for name, t, seq, pl in valid:
        cases.append(
            dict(
                name=name,
                valid=True,
                type=t,
                seq=seq,
                payload=pl.hex(),
                bytes=frame(t, seq, pl).hex(),
            )
        )
    good = frame(0x03, 42, b"")
    bad_crc = bytearray(frame(0x05, 10, struct.pack("<IIH", 7, 0, 64)))
    bad_crc[-1] ^= 0x01
    bad_ver = frame(0x01, 11, b"", version=2)
    too_long = bytearray(frame(0x01, 12, b""))
    too_long[6:8] = struct.pack("<H", 4097)
    invalid = [
        ("bad_crc", bytes(bad_crc)),
        ("bad_version", bad_ver),
        ("len_over_max", bytes(too_long)),
        ("truncated", frame(0x01, 13, b"abc")[:-2]),
    ]
    for name, b in invalid:
        cases.append(dict(name=name, valid=False, bytes=b.hex()))
    # Strom: Logtext, ungültiger Rahmen, gültiger Rahmen, Rest -> genau ein Rahmen (seq 42)
    stream = (
        b"I (12) dictula: READY\r\n" + bytes(bad_crc) + b"\xd1noise\xd1\xc7" + good + b"W (1) x\n"
    )
    out_dir = Path(__file__).resolve().parents[2] / "tests/vectors/protocol"
    out_dir.mkdir(parents=True, exist_ok=True)
    data = dict(
        spec="docs/protocol.md version 1",
        cases=cases,
        stream=dict(bytes=stream.hex(), frames=[dict(type=0x03, seq=42, payload="")]),
        list_entries=[
            dict(fields=ENTRY_A, bytes=list_entry(ENTRY_A).hex()),
            dict(fields=ENTRY_B, bytes=list_entry(ENTRY_B).hex()),
            dict(fields=ENTRY_C, bytes=list_entry(ENTRY_C).hex()),
        ],
        hello=dict(fields=HELLO, bytes=hello_resp.hex()),
        hello_v2=dict(fields=HELLO_V2, bytes=hello_v2.hex()),
        status=dict(fields=STATUS, bytes=status_resp.hex()),
        config=[
            dict(
                key=k,
                value=v,
                status=st,
                stored=out,
                request=frame(0x09, 100 + i, struct.pack("<Hi", k, v)).hex(),
                response=frame(
                    0x89, 100 + i, bytes([st]) + (struct.pack("<Hi", k, out) if st == 0 else b"")
                ).hex(),
            )
            for i, (k, v, st, out) in enumerate(CONFIG_CASES)
        ],
    )
    (out_dir / "frames.json").write_text(json.dumps(data, indent=1), encoding="utf-8")

    def carr(name: str, b: bytes) -> str:
        return f"static const uint8_t {name}[] = {{{','.join(str(x) for x in b) or '0'}}};\n"

    h = [
        "/* Erzeugt von tools/scripts/gen_proto_vectors.py – nicht von Hand ändern. */\n",
        "#pragma once\n#include <stddef.h>\n#include <stdint.h>\n#include <stdbool.h>\n",
        "typedef struct { const char *name; bool valid; uint8_t type; uint16_t seq;\n"
        "  const uint8_t *bytes; size_t len; const uint8_t *payload; size_t plen; } proto_vec_t;\n",
    ]
    for c in cases:
        h.append(carr(f"pv_{c['name']}", bytes.fromhex(c["bytes"])))
        if c["valid"]:
            h.append(carr(f"pv_{c['name']}_pl", bytes.fromhex(c["payload"])))
    h.append("static const proto_vec_t proto_vectors[] = {\n")
    for c in cases:
        n = c["name"]
        blen = len(bytes.fromhex(c["bytes"]))
        if c["valid"]:
            plen = len(bytes.fromhex(c["payload"]))
            h.append(
                f' {{"{n}", true, {c["type"]}, {c["seq"]}, pv_{n}, {blen}, pv_{n}_pl, {plen}}},\n'
            )
        else:
            h.append(f' {{"{n}", false, 0, 0, pv_{n}, {blen}, NULL, 0}},\n')
    h.append("};\n#define PROTO_VECTOR_COUNT (sizeof proto_vectors / sizeof proto_vectors[0])\n")
    h.append(carr("pv_stream", stream))
    h.append("#define PV_STREAM_FRAME_SEQ 42\n")
    for i, e in enumerate([ENTRY_A, ENTRY_B, ENTRY_C]):
        h.append(carr(f"pv_entry{i}", list_entry(e)))
        h.append(
            f"#define PV_ENTRY{i}_INIT {{" + ", ".join(f".{k} = {v}u" for k, v in e.items()) + "}\n"
        )
    h.append(carr("pv_hello", hello_resp))
    h.append(carr("pv_hello_v2", hello_v2))
    h.append(carr("pv_status", status_resp))
    h.append(
        "typedef struct { uint16_t key; int32_t value; uint8_t status; int32_t stored; }"
        " pv_config_t;\n"
    )
    h.append("static const pv_config_t pv_config[] = {\n")
    for k, v, st, out in CONFIG_CASES:
        h.append(f" {{{k}, {v}, {st}, {out}}},\n")
    h.append("};\n#define PV_CONFIG_COUNT (sizeof pv_config / sizeof pv_config[0])\n")
    (out_dir / "frames.h").write_text("".join(h), encoding="utf-8")
    print(out_dir, len(cases))


if __name__ == "__main__":
    main()
