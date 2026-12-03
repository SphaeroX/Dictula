"""Erzeugt den Ogg-Opus-Referenzvektor tests/vectors/audio/ogg_opus_ref.json.

Die Referenz schreibt das CLI (tools/dictula_cli/media.py, mit mutagen als Orakel geprüft);
die App muss daraus byte-gleiche Dateien erzeugen (Task_13). Pakete sind synthetisch
(Pseudo-Zufallsbytes, keine echte Aufnahme) mit Längen, die Lacing-Grenzen (255, 510) und
Seitenumbrüche (4000 B je Seite) abdecken.

Aufruf: uv run python tools/scripts/gen_ogg_vectors.py
"""

import json
import struct
import tempfile
from pathlib import Path

from dictula_cli.media import write_ogg_opus

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tests" / "vectors" / "audio" / "ogg_opus_ref.json"


def packets() -> list[bytes]:
    sizes = [1, 40, 254, 255, 256, 509, 510, 511, 600] + [37 + (i * 53) % 90 for i in range(140)]
    rng = 4242
    out = []
    for n in sizes:
        b = bytearray()
        for _ in range(n):
            rng = (rng * 1103515245 + 12345) & 0x7FFFFFFF
            b.append((rng >> 16) & 0xFF)
        out.append(bytes(b))
    return out


def main() -> None:
    pk = packets()
    stream = b"".join(struct.pack("<H", len(p)) + p for p in pk)
    tags = {"DICTULA_REC_ID": "7", "DICTULA_BOOT_ID": "3", "DATE": "2026-12-03T08:14:00+00:00"}
    with tempfile.TemporaryDirectory() as d:
        f = Path(d) / "ref.opus"
        write_ogg_opus(f, pk, 312, 7, tags)
        ogg = f.read_bytes()
    OUT.write_text(
        json.dumps(
            {
                "source": "tools/dictula_cli/media.py write_ogg_opus (gen_ogg_vectors.py)",
                "preskip": 312,
                "serial": 7,
                "tags": [[k, v] for k, v in tags.items()],
                "frame_stream": stream.hex(),
                "ogg": ogg.hex(),
            },
            indent=1,
        )
        + "\n",
        encoding="utf-8",
        newline="\n",
    )
    print(f"{OUT.relative_to(ROOT)}: {len(pk)} Pakete, Ogg {len(ogg)} B")


if __name__ == "__main__":
    main()
