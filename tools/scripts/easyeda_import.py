r"""Convert JLCPCB/EasyEDA footprints (by LCSC number) into KiCad footprints for hardware V2.

JLCPCB assembles from its own (EasyEDA) land patterns; converting them keeps pads and the
placement origin identical to what the JLCPCB assembly preview shows (Task_32).

    python tools/scripts/easyeda_import.py            # uses the cache, fetches what is missing
    python tools/scripts/easyeda_import.py --refresh  # fetch everything again

Cache (not committed): docs/hardware/v2/kicad/build/easyeda/<LCSC>.json
Output (committed):     docs/hardware/v2/kicad/DictulaV2.pretty/<name>.kicad_mod

EasyEDA units are 10 mil (0.254 mm), y grows downwards as in KiCad. Rectangular pads take
their size from the pad's corner points, so the rotation field is not needed; polygon pads
become KiCad custom pads; NPTH holes (e.g. the microphone sound port) are kept.
"""

import argparse
import json
import math
import os
import sys
import urllib.request

sys.path.insert(0, os.path.dirname(__file__))
import kicad_sexpr as S  # noqa: E402
from kicad_sexpr import Q  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
V2 = os.path.join(ROOT, "docs", "hardware", "v2", "kicad")
CACHE = os.path.join(V2, "build", "easyeda")
PRETTY = os.path.join(V2, "DictulaV2.pretty")
API = "https://easyeda.com/api/products/{}/components?version=6.4.19.5"
U = 0.254  # mm per EasyEDA unit

# LCSC number -> KiCad footprint name
PARTS = {
    "C5563886": "IM73D122V01",
    "C5440134": "SDNAND_LGA8_6.2x8",
    "C19725033": "BQ25185DLH_WSON10",
    "C841192": "RT9080_TSOT23-5",
    "C2906289": "USB_C_16P_CB0.8",
    "C15999": "USBLC6-2P6_SOT666",
    "C965840": "LED_RGB_XL-1615RGBC-RF",
    "C569760": "SW_EVPAKE31A",
    "C97606": "Crystal_SC-32S_3.2x1.5",
    "C15127": "SOT-23_AO3401A",
    "C20917": "SOT-23_AO3400A",
    "C191023": "D_SOD-323_1N5819WS",
}


def fetch(lcsc, refresh=False):
    os.makedirs(CACHE, exist_ok=True)
    path = os.path.join(CACHE, lcsc + ".json")
    if refresh or not os.path.exists(path):
        req = urllib.request.Request(API.format(lcsc), headers={"User-Agent": "dictula-kicad"})
        with urllib.request.urlopen(req, timeout=30) as r:
            data = r.read()
        with open(path, "wb") as f:
            f.write(data)
    with open(path, encoding="utf-8") as f:
        d = json.load(f)
    if not d.get("success"):
        raise SystemExit(f"{lcsc}: EasyEDA lieferte keine Daten")
    return d["result"]


def _pts(text):
    v = [float(x) for x in text.split()]
    return list(zip(v[0::2], v[1::2], strict=False))


def _inside(pt, poly):
    x, y = pt
    inside = False
    for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1], strict=False):
        if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
            inside = not inside
    return inside


def _edge_distance(pt, poly):
    best = float("inf")
    for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1], strict=False):
        dx, dy = x2 - x1, y2 - y1
        t = (
            0.0
            if dx == dy == 0
            else max(0.0, min(1.0, ((pt[0] - x1) * dx + (pt[1] - y1) * dy) / (dx * dx + dy * dy)))
        )
        best = min(best, math.hypot(pt[0] - x1 - t * dx, pt[1] - y1 - t * dy))
    return best


def anchor_point(poly, centre, margin=0.12):
    """A point inside the copper of a custom pad for its 0.2 mm anchor.

    EasyEDA places polygon pads at their centre, which for a ring (microphone sound port)
    lies in the hole: the anchor would then be copper inside the sound port.
    """
    if _inside(centre, poly) and _edge_distance(centre, poly) >= margin:
        return centre
    candidates = []
    for vx, vy in poly:
        for f in (0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9):
            candidates.append((centre[0] + (vx - centre[0]) * f, centre[1] + (vy - centre[1]) * f))
    inside = [c for c in candidates if _inside(c, poly)]
    if not inside:
        raise SystemExit("Polygon-Pad ohne Platz für den Anker")
    return max(inside, key=lambda c: (round(_edge_distance(c, poly), 3), -c[1], c[0]))


def convert(lcsc, name, result):
    pkg = result["packageDetail"]["dataStr"]
    ox, oy = float(pkg["head"]["x"]), float(pkg["head"]["y"])

    def mm(x, y):
        return round((float(x) - ox) * U, 4), round((float(y) - oy) * U, 4)

    pads, gfx = [], []
    xs, ys = [], []
    body = None
    for shape in pkg["shape"]:
        f = shape.split("~")
        kind = f[0]
        if kind == "PAD":
            ptype, cx, cy, w, h, layer, num = f[1], f[2], f[3], float(f[4]), float(f[5]), f[6], f[8]
            hole_r = float(f[9] or 0)
            x, y = mm(cx, cy)
            tht = layer == "11"
            layers = [Q("*.Cu"), Q("*.Mask")] if tht else [Q("F.Cu"), Q("F.Paste"), Q("F.Mask")]
            node = None
            if ptype == "RECT":
                p = [mm(a, b) for a, b in _pts(f[10])]
                pw = max(a for a, _ in p) - min(a for a, _ in p)
                ph = max(b for _, b in p) - min(b for _, b in p)
                x = (max(a for a, _ in p) + min(a for a, _ in p)) / 2
                y = (max(b for _, b in p) + min(b for _, b in p)) / 2
                node = [
                    "pad",
                    Q(num),
                    "thru_hole" if tht else "smd",
                    "rect",
                    ["at", x, y],
                    ["size", round(pw, 4), round(ph, 4)],
                ]
                xs += [x - pw / 2, x + pw / 2]
                ys += [y - ph / 2, y + ph / 2]
            elif ptype in ("OVAL", "ELLIPSE"):
                pw, ph = w * U, h * U
                shape_name = "oval" if ptype == "OVAL" else "circle"
                node = [
                    "pad",
                    Q(num),
                    "thru_hole" if tht else "smd",
                    shape_name,
                    ["at", x, y],
                    ["size", round(pw, 4), round(ph, 4)],
                ]
                xs += [x - pw / 2, x + pw / 2]
                ys += [y - ph / 2, y + ph / 2]
            elif ptype == "POLYGON":
                p = [mm(a, b) for a, b in _pts(f[10])]
                x, y = (round(v, 4) for v in anchor_point(p, (x, y)))
                rel = [(round(a - x, 4), round(b - y, 4)) for a, b in p]
                node = [
                    "pad",
                    Q(num),
                    "smd",
                    "custom",
                    ["at", x, y],
                    ["size", 0.2, 0.2],
                    ["options", ["clearance", "outline"], ["anchor", "circle"]],
                    [
                        "primitives",
                        [
                            "gr_poly",
                            ["pts", *[["xy", a, b] for a, b in rel]],
                            ["width", 0],
                            ["fill", "yes"],
                        ],
                    ],
                ]
                xs += [a for a, _ in p]
                ys += [b for _, b in p]
            if node is None:
                raise SystemExit(f"{lcsc}: Pad-Form {ptype} nicht unterstützt")
            if tht and hole_r:
                slot = float(f[13] or 0) * U if len(f) > 13 and f[13] else 0.0
                d = round(2 * hole_r * U, 4)
                if slot > d:
                    vertical = h >= w
                    node.append(["drill", "oval", d if vertical else slot, slot if vertical else d])
                else:
                    node.append(["drill", d])
            node.append(["layers", *layers])
            pads.append(node)
        elif kind == "HOLE":
            x, y = mm(f[1], f[2])
            d = round(2 * float(f[3]) * U, 4)
            pads.append(
                [
                    "pad",
                    Q(""),
                    "np_thru_hole",
                    "circle",
                    ["at", x, y],
                    ["size", d, d],
                    ["drill", d],
                    ["layers", Q("*.Cu"), Q("*.Mask")],
                ]
            )
        elif kind == "TRACK" and f[2] in ("3", "13"):
            width = max(float(f[1]) * U, 0.1)
            layer = "F.SilkS" if f[2] == "3" else "F.Fab"
            p = [mm(a, b) for a, b in _pts(f[4])]
            for (a, b), (c, d) in zip(p, p[1:], strict=False):
                gfx.append(
                    [
                        "fp_line",
                        ["start", a, b],
                        ["end", c, d],
                        ["stroke", ["width", round(width, 3)], ["type", "solid"]],
                        ["layer", Q(layer)],
                    ]
                )
        elif kind == "CIRCLE" and f[5] in ("3", "13"):
            x, y = mm(f[1], f[2])
            r = float(f[3]) * U
            width = max(float(f[4]) * U, 0.1)
            layer = "F.SilkS" if f[5] == "3" else "F.Fab"
            gfx.append(
                [
                    "fp_circle",
                    ["center", x, y],
                    ["end", round(x + r, 4), y],
                    ["stroke", ["width", round(width, 3)], ["type", "solid"]],
                    ["fill", "no"],
                    ["layer", Q(layer)],
                ]
            )
        elif kind == "SVGNODE":
            attrs = json.loads(shape.split("~", 1)[1])["attrs"]
            bx, by = (float(v) for v in attrs["c_origin"].split(","))
            bw, bh = float(attrs["c_width"]) * U, float(attrs["c_height"]) * U
            cx, cy = mm(bx, by)
            body = (cx - bw / 2, cy - bh / 2, cx + bw / 2, cy + bh / 2)
    if body and xs:
        # EasyEDA's 3D-model box is sometimes far off the land pattern (AO3400A: ~860 mm,
        # RT9080: 3.6 mm): only use it when it is centred on the pads.
        pcx, pcy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
        bcx, bcy = (body[0] + body[2]) / 2, (body[1] + body[3]) / 2
        if math.hypot(bcx - pcx, bcy - pcy) > 1.0:
            print(f"{lcsc}: Bauteilkörper aus EasyEDA liegt neben den Pads, ignoriert")
            body = None
    if body:
        xs += [body[0], body[2]]
        ys += [body[1], body[3]]
        gfx.append(
            [
                "fp_rect",
                ["start", round(body[0], 4), round(body[1], 4)],
                ["end", round(body[2], 4), round(body[3], 4)],
                ["stroke", ["width", 0.1], ["type", "solid"]],
                ["fill", "no"],
                ["layer", Q("F.Fab")],
            ]
        )
    m = 0.15
    crt = (
        round(min(xs) - m, 2),
        round(min(ys) - m, 2),
        round(max(xs) + m, 2),
        round(max(ys) + m, 2),
    )
    gfx.append(
        [
            "fp_rect",
            ["start", crt[0], crt[1]],
            ["end", crt[2], crt[3]],
            ["stroke", ["width", 0.05], ["type", "solid"]],
            ["fill", "no"],
            ["layer", Q("F.CrtYd")],
        ]
    )
    smd = all(p[2] in ("smd", "np_thru_hole") for p in pads)
    fp = [
        "footprint",
        Q(name),
        ["version", "20241229"],
        ["generator", Q("dictula_easyeda_import")],
        ["layer", Q("F.Cu")],
        [
            "descr",
            Q(
                f"{result['title']} ({lcsc}), JLCPCB/EasyEDA land pattern "
                f"{result['packageDetail']['title']}, converted by tools/scripts/easyeda_import.py"
            ),
        ],
        [
            "property",
            Q("Reference"),
            Q("REF**"),
            ["at", 0, round(crt[1] - 0.8, 2), 0],
            ["layer", Q("F.SilkS")],
            ["effects", ["font", ["size", 0.6, 0.6], ["thickness", 0.1]]],
        ],
        [
            "property",
            Q("Value"),
            Q(name),
            ["at", 0, round(crt[3] + 0.8, 2), 0],
            ["layer", Q("F.Fab")],
            ["effects", ["font", ["size", 0.6, 0.6], ["thickness", 0.1]]],
        ],
        [
            "property",
            Q("LCSC"),
            Q(lcsc),
            ["at", 0, 0, 0],
            ["layer", Q("F.Fab")],
            ["hide", "yes"],
            ["effects", ["font", ["size", 0.6, 0.6], ["thickness", 0.1]]],
        ],
        ["attr", "smd" if smd else "through_hole"],
        *gfx,
        *pads,
    ]
    return fp


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--refresh", action="store_true")
    args = ap.parse_args()
    os.makedirs(PRETTY, exist_ok=True)
    for lcsc, name in PARTS.items():
        fp = convert(lcsc, name, fetch(lcsc, args.refresh))
        with open(
            os.path.join(PRETTY, name + ".kicad_mod"), "w", encoding="utf-8", newline="\n"
        ) as f:
            f.write(S.dump(fp) + "\n")
        print(lcsc, "->", name)


if __name__ == "__main__":
    main()
