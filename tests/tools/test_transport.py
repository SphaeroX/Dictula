"""Device-Client über einen simulierten BLE-Transport (Notifications in MTU-Stücken)."""

import json
from pathlib import Path

from dictula_cli.client import Device
from dictula_cli.proto import FrameParser, encode_frame

VEC = json.loads(
    (Path(__file__).resolve().parents[1] / "vectors/protocol/frames.json").read_text("utf-8")
)
CASES = {c["name"]: c for c in VEC["cases"]}


class FakeBleTransport:
    """Antwortet auf Anfragen mit den Vektor-Antworten, zerlegt in Notifications."""

    def __init__(self, mtu_payload: int = 20, drop_first_chunk_of: int = -1) -> None:
        self.mtu_payload = mtu_payload
        self.parser = FrameParser()
        self.rx = bytearray()
        self.writes: list[bytes] = []
        self.requests = 0
        self.drop = drop_first_chunk_of

    def write(self, data: bytes) -> None:
        # Host schreibt in Stücken <= MTU-3
        assert len(data) <= self.mtu_payload
        self.writes.append(data)
        for f in self.parser.feed(data):
            self.requests += 1
            resp = {1: "hello_resp", 3: "status_resp", 4: "list_resp"}[f.type]
            payload = bytes.fromhex(CASES[resp]["payload"])
            frame = encode_frame(f.type | 0x80, f.seq, payload)
            chunks = [
                frame[i : i + self.mtu_payload] for i in range(0, len(frame), self.mtu_payload)
            ]
            if self.requests == self.drop:
                chunks = chunks[1:]  # eine Notification geht verloren
            for c in chunks:
                self.rx += c

    def read(self, timeout: float) -> bytes:
        out = bytes(self.rx)
        self.rx.clear()
        return out

    @property
    def max_write(self) -> int:
        return self.mtu_payload

    def close(self) -> None:
        pass


def test_hello_over_chunked_transport() -> None:
    t = FakeBleTransport()
    dev = Device(t, timeout=0.05)
    h = dev.hello()
    assert h.fw == VEC["hello"]["fields"]["fw"]
    assert all(len(w) <= 20 for w in t.writes)


def test_status_and_list() -> None:
    dev = Device(FakeBleTransport(mtu_payload=244), timeout=0.05)
    assert dev.status().recs == 15
    # list_resp enthält 2 Einträge; der Fake liefert ihn bei jeder LIST-Anfrage
    p = dev.request(4, bytes(5))
    assert p[1] == 2


def test_lost_notification_is_retried() -> None:
    t = FakeBleTransport(drop_first_chunk_of=1)
    dev = Device(t, timeout=0.05, retries=3)
    assert dev.status().sectors_total == 4096
    assert t.requests == 2  # erste Antwort unvollständig -> CRC/Timeout -> Wiederholung


class FakeReadTransport:
    """Simuliertes Gerät für READ: antwortet auf jede Anfrage (Pipelining erlaubt)."""

    max_write = 244

    def __init__(self, data: bytes, drop_seq_once: int | None = None) -> None:
        import struct

        self.struct = struct
        self.data = data
        self.parser = FrameParser()
        self.rx = bytearray()
        self.in_flight_max = 0
        self.pending = 0
        self.drop = drop_seq_once
        self.offsets: list[int] = []

    def write(self, data: bytes) -> None:
        for f in self.parser.feed(data):
            rec, off, ln = self.struct.unpack("<IIH", f.payload)
            self.offsets.append(off)
            blk = self.data[off : off + ln]
            if f.seq == self.drop:
                self.drop = None
                continue  # Antwort geht verloren
            resp = bytes([0]) + self.struct.pack("<II", rec, off) + blk
            self.pending += 1
            self.in_flight_max = max(self.in_flight_max, self.pending)
            self.rx += encode_frame(0x85, f.seq, resp)

    def read(self, timeout: float) -> bytes:
        self.pending = 0
        out = bytes(self.rx)
        self.rx.clear()
        return out

    def close(self) -> None:
        pass


def test_pipelined_read_returns_data_in_order() -> None:
    data = bytes((i * 7) & 0xFF for i in range(50_000))
    t = FakeReadTransport(data)
    dev = Device(t, timeout=0.05)
    out = b"".join(blk for _, blk in dev.read_pipelined(1, 0, len(data), chunk=2048, window=6))
    assert out == data
    assert t.in_flight_max > 1


def test_pipelined_read_recovers_lost_response() -> None:
    data = bytes(range(256)) * 100
    t = FakeReadTransport(data, drop_seq_once=3)
    dev = Device(t, timeout=0.05)
    out = b"".join(blk for _, blk in dev.read_pipelined(1, 0, len(data), chunk=1000, window=4))
    assert out == data
