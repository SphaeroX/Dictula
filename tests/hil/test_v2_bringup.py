"""Task_37: per USB prüfbare Punkte der V2-Inbetriebnahme (docs/hardware/v2/bring-up.md).

Nur lesend bzw. mit Aufnahmen, die der Nutzer vorher am Gerät gemacht hat; nichts wird gelöscht.
"""

import pytest

from dictula_cli.proto import Hello, Status

pytestmark = pytest.mark.hil

SD_BLOCKS_MIN = 7_000_000  # 4-GB-SD-NAND, ~7,5 Mio. Blöcke à 512 B
SEG_BLOCKS = 128


def test_meldet_hardware_v2(device):
    assert device.hello().hw == Hello.HW_V2


def test_sd_nand_gemountet(device):
    """Status zählt Segmente à 64 KB (docs/protocol.md); Ring ab Block 128."""
    s = device.status()
    assert s.sectors_total >= (SD_BLOCKS_MIN - 128) // SEG_BLOCKS
    assert s.sectors_used + s.sectors_free == s.sectors_total


def test_akkustand_gemessen(device):
    s = device.status()
    assert 0 <= s.battery_pct <= 100, "255 hieße: Messung fehlt"


def test_ladeanzeige_mit_usb(device):
    """Am USB ohne vollen Akku lädt das Gerät; voll ist auch richtig (dann battery_pct 100)."""
    s = device.status()
    assert s.flags & Status.FLAG_CHARGING or s.battery_pct == 100


def test_bitrate_einstellbar(device):
    assert device.config(7) in (16, 24, 32)


def test_aufnahmen_vollstaendig_lesbar(device):
    """Vorher am Gerät 1–3 Aufnahmen machen. Jede liest sich ganz, Frames gehen genau auf."""
    entries = device.list_all()
    if not entries:
        pytest.skip("keine Aufnahme auf dem Gerät")
    for e in entries:
        data = b"".join(d for _, d in device.read_pipelined(e.rec_id, 0, e.bytes))
        assert len(data) == e.bytes
        pos = frames = 0
        while pos < len(data):
            n = int.from_bytes(data[pos : pos + 2], "little")
            assert 0 < n <= 400, f"rec {e.rec_id}: Framelänge {n} an {pos}"
            pos += 2 + n
            frames += 1
        assert pos == len(data)
        assert frames == e.frames
