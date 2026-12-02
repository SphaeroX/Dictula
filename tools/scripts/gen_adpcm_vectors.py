"""Erzeugt Referenz-Testvektoren für IMA-ADPCM mit audioop (Intel/DVI-Referenzimplementierung).

audioop existiert nur bis Python 3.12, daher:
    uv run --python 3.12 --no-project python tools/scripts/gen_adpcm_vectors.py
Ausgabe: tests/vectors/audio/ima_adpcm_ref.json (synthetisches Signal, keine echte Aufnahme).
"""

import audioop
import json
import math
import struct
from pathlib import Path


def signal(n: int) -> list[int]:
    """Deterministisches Testsignal: Chirp + Sprünge + Rauschen + Sättigung."""
    out = []
    rng = 12345
    for i in range(n):
        rng = (rng * 1103515245 + 12345) & 0x7FFFFFFF
        noise = (rng >> 16) % 2001 - 1000
        f = 100 + 3000 * i / n
        v = 12000 * math.sin(2 * math.pi * f * i / 16000) + noise
        if 600 <= i < 700:
            v = 32767 if (i // 10) % 2 else -32768
        if 900 <= i < 950:
            v = 0
        out.append(max(-32768, min(32767, int(v))))
    return out


def main() -> None:
    samples = signal(2000)
    pcm = struct.pack(f"<{len(samples)}h", *samples)
    packed, (pred, index) = audioop.lin2adpcm(pcm, 2, None)
    codes = []
    for b in packed:  # audioop: erstes Sample im oberen Nibble
        codes += [b >> 4, b & 0x0F]
    codes = codes[: len(samples)]
    dec, _ = audioop.adpcm2lin(packed, 2, None)
    decoded = list(struct.unpack(f"<{len(dec) // 2}h", dec))[: len(samples)]
    out = Path(__file__).resolve().parents[2] / "tests/vectors/audio/ima_adpcm_ref.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(
        json.dumps(
            {
                "source": "audioop.lin2adpcm (Python 3.12), initial state pred=0 index=0",
                "samples": samples,
                "codes": codes,
                "decoded": decoded,
                "final_pred": pred,
                "final_index": index,
            }
        ),
        encoding="utf-8",
    )
    hdr = out.with_suffix(".h")

    def arr(name: str, ctype: str, vals: list[int]) -> str:
        body = ",".join(str(v) for v in vals)
        return f"static const {ctype} {name}[{len(vals)}] = {{{body}}};\n"

    hdr.write_text(
        "/* Erzeugt von tools/scripts/gen_adpcm_vectors.py – nicht von Hand ändern. */\n"
        "#pragma once\n#include <stdint.h>\n"
        f"#define ADPCM_REF_N {len(samples)}\n"
        f"#define ADPCM_REF_FINAL_PRED {pred}\n#define ADPCM_REF_FINAL_INDEX {index}\n"
        + arr("adpcm_ref_samples", "int16_t", samples)
        + arr("adpcm_ref_codes", "uint8_t", codes)
        + arr("adpcm_ref_decoded", "int16_t", decoded),
        encoding="utf-8",
    )
    print(out, len(samples), pred, index)


if __name__ == "__main__":
    main()
