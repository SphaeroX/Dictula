"""Erzeugt app/lib/ui/theme/tokens.g.dart aus docs/design/tokens.json (abgenommenes Design).

Aufruf: uv run python tools/scripts/gen_design_tokens.py
"""

import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "docs" / "design" / "tokens.json"
DST = ROOT / "app" / "lib" / "ui" / "theme" / "tokens.g.dart"


def camel(name: str) -> str:
    parts = re.split(r"[-_]", name)
    return parts[0] + "".join(p[:1].upper() + p[1:] for p in parts[1:])


def argb(v: str) -> int:
    """'#RRGGBB' oder 'rgba(r, g, b, a)' als 0xAARRGGBB."""
    m = re.fullmatch(r"rgba\((\d+),\s*(\d+),\s*(\d+),\s*([\d.]+)\)", v.strip())
    if m:
        r, g, b = (int(x) for x in m.groups()[:3])
        return (round(float(m.group(4)) * 255) << 24) | (r << 16) | (g << 8) | b
    return 0xFF000000 | int(v.lstrip("#"), 16)


def px(v: str) -> str:
    return str(float(v.replace("px", "")))


def main() -> None:
    t = json.loads(SRC.read_text(encoding="utf-8"))
    out = [
        "// GENERIERT von tools/scripts/gen_design_tokens.py aus docs/design/tokens.json",
        "// – nicht von Hand ändern.",
        "// ignore_for_file: constant_identifier_names",
        "library;",
        "",
        "import 'package:flutter/painting.dart';",
        "",
    ]
    for mode in ("light", "dark"):
        out.append(f"const Map<String, Color> tokenColors{mode.capitalize()} = {{")
        for c in t["color"]["tokens"]:
            out.append(f"  '{c['name']}': Color(0x{argb(c['value'][mode]):08X}),")
        out.append("};")
        out.append("")
    out.append("class TokenTextStyle {")
    out.append(
        "  const TokenTextStyle(this.size, this.lineHeight, this.weight, this.letterSpacing);"
    )
    out.append("  final double size, lineHeight, letterSpacing;")
    out.append("  final int weight;")
    out.append("}")
    out.append("")
    out.append("const Map<String, TokenTextStyle> tokenType = {")
    for s in t["type"]["groups"][0]["styles"]:
        ls = px(s.get("letterSpacing", "0px"))
        args = f"{px(s['fontSize'])}, {px(s['lineHeight'])}, {s['fontWeight']}, {ls}"
        out.append(f"  '{s['name']}': TokenTextStyle({args}),")
    out.append("};")
    out.append("")
    for fam in ("spacing", "radius"):
        for tok in t[fam]["tokens"]:
            n = camel(tok["name"])
            out.append(f"const double token{n[0].upper() + n[1:]} = {px(tok['value'])};")
    out.append("")
    for tok in t["opacity"]["tokens"]:
        n = camel(tok["name"])
        out.append(f"const double token{n[0].upper() + n[1:]} = {tok['value']};")
    DST.parent.mkdir(parents=True, exist_ok=True)
    DST.write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")
    print(f"geschrieben: {DST.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
