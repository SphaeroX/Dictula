"""Erzeugt die FIR-Koeffizienten des PDM-Dezimierers (Task_35).

Entwurf und Begründung: docs/research/Task_35-pdm-dezimierung.md. Nur Standardbibliothek
(Kaiser-Fenster mit eigener Bessel-Reihe), damit kein numpy nötig ist.

Aufruf: uv run python tools/scripts/gen_pdm_filters.py
Schreibt firmware/components/dictula_core/src/pdm_filters.c (nicht von Hand ändern).
"""

from __future__ import annotations

import math
from pathlib import Path

OUT = Path(__file__).resolve().parents[2] / "firmware/components/dictula_core/src/pdm_filters.c"

# Stufe 1: auf dem Bitstrom, Ausgang 48 kHz. (Name, Taps, Bitrate, Grenzfrequenz, Dämpfung dB)
STAGE1 = [
    ("pdm_h1_768k", 128, 768_000, 24_000.0, 80.0),
    ("pdm_h1_1536k", 256, 1_536_000, 24_000.0, 80.0),
]
STAGE1_SUM = 1 << 23  # Dauer-Eins (+1) ergibt +2^23 (24 Bit Vollaussteuerung)
# Stufe 2: 48 kHz -> 16 kHz
STAGE2 = ("pdm_h2", 96, 48_000, 7_750.0, 70.0)
STAGE2_SUM = 1 << 15


def bessel_i0(x: float) -> float:
    s, term, k = 1.0, 1.0, 1
    while term > 1e-17 * s:
        term *= (x / (2 * k)) ** 2
        s += term
        k += 1
    return s


def kaiser_beta(atten_db: float) -> float:
    if atten_db > 50:
        return 0.1102 * (atten_db - 8.7)
    if atten_db >= 21:
        return 0.5842 * (atten_db - 21) ** 0.4 + 0.07886 * (atten_db - 21)
    return 0.0


def lowpass(taps: int, fs: float, fc: float, atten_db: float) -> list[float]:
    beta = kaiser_beta(atten_db)
    m = taps - 1
    wc = fc / fs
    h = []
    for n in range(taps):
        t = n - m / 2
        sinc = 2 * wc if t == 0 else math.sin(2 * math.pi * wc * t) / (math.pi * t)
        w = bessel_i0(beta * math.sqrt(1 - (2 * n / m - 1) ** 2)) / bessel_i0(beta)
        h.append(sinc * w)
    return h


def quantize(h: list[float], total: int) -> list[int]:
    s = sum(h)
    q = [round(x * total / s) for x in h]
    q[len(q) // 2] += total - sum(q)  # Rundungsrest auf den Mittelabgriff: Summe exakt
    return q


def response_db(h: list[float], fs: float, f: float) -> float:
    re = sum(x * math.cos(2 * math.pi * f / fs * n) for n, x in enumerate(h))
    im = sum(x * math.sin(2 * math.pi * f / fs * n) for n, x in enumerate(h))
    return 20 * math.log10(max(math.hypot(re, im) / sum(h), 1e-30))


def filters() -> dict[str, list[int]]:
    out = {}
    for name, taps, fs, fc, att in STAGE1:
        out[name] = quantize(lowpass(taps, fs, fc, att), STAGE1_SUM)
    name, taps, fs, fc, att = STAGE2
    out[name] = quantize(lowpass(taps, fs, fc, att), STAGE2_SUM)
    return out


def render() -> str:
    f = filters()
    lines = [
        "/* Erzeugt von tools/scripts/gen_pdm_filters.py – nicht von Hand ändern.\n"
        " * Entwurf: docs/research/Task_35-pdm-dezimierung.md */\n",
        '#include "pdm_filters.h"\n',
        "\n/* clang-format off */\n",
    ]
    for name, h in f.items():
        ctype = "int16_t" if name == STAGE2[0] else "int32_t"
        lines.append(f"\nconst {ctype} {name}[{len(h)}] = {{\n")
        for i in range(0, len(h), 8):
            lines.append("    " + ", ".join(str(x) for x in h[i : i + 8]) + ",\n")
        lines.append("};\n")
    lines.append("/* clang-format on */\n")
    return "".join(lines)


def main() -> None:
    OUT.write_text(render(), encoding="utf-8", newline="\n")
    print(OUT)


if __name__ == "__main__":
    main()
