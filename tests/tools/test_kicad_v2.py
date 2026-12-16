"""Hardware V2 KiCad project (docs/hardware/v2/kicad/, Task_32).

The netlist comes from `kicad-cli sch export netlist`; tests that need it are skipped
when KiCad 10 is not installed. The module pin table in docs/hardware/v2/README.md is the
reference for the pin assignment.
"""

import csv
import json
import math
import os
import re
import shutil
import subprocess
import zipfile
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
V2 = ROOT / "docs" / "hardware" / "v2"
KICAD_DIR = V2 / "kicad"
SCH = KICAD_DIR / "dictula_v2.kicad_sch"
README = V2 / "README.md"
KICAD_CLI = shutil.which("kicad-cli") or os.path.join(
    os.environ.get("KICAD_DIR", r"C:\Program Files\KiCad\10.0"), "bin", "kicad-cli.exe"
)
HAS_KICAD = os.path.exists(KICAD_CLI)

STRAPS = {"8", "9", "15"}  # GPIO8/9 boot mode, GPIO15 JTAG source
LP_GPIOS = {str(n) for n in range(8)}


def parse_sexpr(text: str):
    tokens = re.findall(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+', text)
    stack: list[list] = [[]]
    for tok in tokens:
        if tok == "(":
            stack.append([])
        elif tok == ")":
            done = stack.pop()
            stack[-1].append(done)
        else:
            stack[-1].append(tok[1:-1] if tok.startswith('"') else tok)
    return stack[0][0]


def children(node, name):
    return [c for c in node if isinstance(c, list) and c and c[0] == name]


def child(node, name):
    found = children(node, name)
    return found[0] if found else None


def symbols():
    sch = parse_sexpr(SCH.read_text(encoding="utf-8"))
    out = {}
    for sym in children(sch, "symbol"):
        props = {p[1]: p[2] for p in children(sym, "property")}
        ref = props["Reference"]
        if ref.startswith("#"):
            continue
        out[ref] = (sym, props)
    return out


@pytest.fixture(scope="module")
def netlist(tmp_path_factory):
    if not HAS_KICAD:
        pytest.skip("KiCad 10 (kicad-cli) nicht installiert")
    out = tmp_path_factory.mktemp("net") / "v2.net"
    subprocess.run(
        [KICAD_CLI, "sch", "export", "netlist", "--format", "kicadsexpr", "-o", str(out), str(SCH)],
        check=True,
        capture_output=True,
    )
    tree = parse_sexpr(out.read_text(encoding="utf-8"))
    pins = {}
    for net in children(child(tree, "nets"), "net"):
        name = child(net, "name")[1].lstrip("/")
        for node in children(net, "node"):
            pins[(child(node, "ref")[1], child(node, "pin")[1])] = name
    return pins


def readme_module_pins():
    """| Modulpin | GPIO | Netz | ... rows of docs/hardware/v2/README.md."""
    rows = {}
    for line in README.read_text(encoding="utf-8").splitlines():
        m = re.match(r"\|\s*(\d+)\s*\|\s*(GPIO\d+|EN|3V3|GND)\s*\|\s*`([A-Z0-9_]+)`", line)
        if m:
            rows[m.group(1)] = (m.group(2), m.group(3))
    return rows


def test_every_assembled_part_has_lcsc_number():
    missing = [
        ref
        for ref, (sym, props) in symbols().items()
        if child(sym, "in_bom")[1] == "yes" and not props.get("LCSC", "").startswith("C")
    ]
    assert not missing, f"ohne LCSC-Nummer: {missing}"


def test_test_pads_are_not_in_bom():
    for ref, (sym, _props) in symbols().items():
        if ref.startswith(("TP", "BT")):
            assert child(sym, "in_bom")[1] == "no", ref


def test_k1_fallback_resistor_is_dnp():
    syms = symbols()
    assert child(syms["R13"][0], "dnp")[1] == "yes"
    assert child(syms["R12"][0], "dnp")[1] == "no"


def test_readme_lists_all_used_module_pins():
    rows = readme_module_pins()
    for gpio_pin in (
        "5",
        "6",
        "9",
        "10",
        "12",
        "13",
        "15",
        "16",
        "17",
        "18",
        "19",
        "20",
        "22",
        "23",
    ):
        assert gpio_pin in rows, f"Modulpin {gpio_pin} fehlt in der Pintabelle"


def test_module_pins_match_readme(netlist):
    for pin, (_gpio, net) in readme_module_pins().items():
        assert netlist.get(("U1", pin)) == net, f"U1 Pin {pin}"


def test_button_on_lp_gpio_and_not_on_strap(netlist):
    rows = readme_module_pins()
    btn = [g for _p, (g, n) in rows.items() if n == "BTN"]
    assert len(btn) == 1
    num = btn[0].removeprefix("GPIO")
    assert num in LP_GPIOS and num not in STRAPS


def test_strap_pins_are_pulled_up_and_drive_no_load(netlist):
    rows = readme_module_pins()
    for pin, (gpio, net) in rows.items():
        if gpio.removeprefix("GPIO") not in {"8", "9"}:
            continue
        on_net = {ref for (ref, _p), n in netlist.items() if n == net}
        pullups = [
            r
            for r in on_net
            if r.startswith("R") and {netlist.get((r, "1")), netlist.get((r, "2"))} == {net, "3V3"}
        ]
        assert pullups, f"{gpio} ohne Pull-up"
        assert not {r for r in on_net if r.startswith(("D", "MK", "M"))}, f"{gpio} treibt Last"
        assert pin in rows


def test_mics_share_clock_and_select_opposite_slots(netlist):
    assert netlist[("MK1", "3")] == netlist[("MK2", "3")] == "PDM_CLK"
    assert netlist[("MK1", "4")] == "GND" and netlist[("MK2", "4")] == "3V3"
    assert netlist[("MK1", "1")] == "PDM_DAT"


def test_charger_settings(netlist):
    assert netlist[("U3", "4")] == "GND"  # CE: charging enabled
    assert netlist[("U3", "10")] == "VBUS" and netlist[("U3", "1")] == "SYS"
    assert netlist[("R5", "1")] == "ISET" and netlist[("R6", "1")] == "ILIM"


def test_sd_power_switch_off_in_reset(netlist):
    # R14 pulls the P-FET gate to 3V3 -> SD-NAND unpowered until firmware drives GPIO14 low
    assert {netlist[("R14", "1")], netlist[("R14", "2")]} == {"3V3", "SD_GATE"}
    assert netlist[("U5", "8")] == "SD_VCC"


@pytest.mark.skipif(not HAS_KICAD, reason="KiCad 10 (kicad-cli) nicht installiert")
def test_erc_clean(tmp_path):
    rpt = tmp_path / "erc.json"
    subprocess.run(
        [KICAD_CLI, "sch", "erc", "--format", "json", "--severity-all", "-o", str(rpt), str(SCH)],
        check=True,
        capture_output=True,
    )
    data = json.loads(rpt.read_text(encoding="utf-8"))
    viol = [v for s in data.get("sheets", []) for v in s.get("violations", [])]
    errors = [v for v in viol if v["severity"] == "error"]
    assert not errors, [(v["type"], v["description"]) for v in errors]


def test_project_footprints_exist_and_cover_symbol_pins(netlist):
    """Every DictulaV2 footprint is in the project library and has a pad for each connected pin."""
    pretty = KICAD_DIR / "DictulaV2.pretty"
    for ref, (_sym, props) in symbols().items():
        lib, _, name = props["Footprint"].partition(":")
        if lib != "DictulaV2":
            continue
        path = pretty / f"{name}.kicad_mod"
        assert path.exists(), f"{ref}: {path.name} fehlt"
        pads = {p[1] for p in children(parse_sexpr(path.read_text(encoding="utf-8")), "pad")}
        used = {pin for (r, pin) in netlist if r == ref}
        assert used <= pads, f"{ref}: Pins ohne Pad {sorted(used - pads)}"


def test_mic_footprint_has_sound_hole_inside_ground_ring():
    fp = parse_sexpr(
        (KICAD_DIR / "DictulaV2.pretty" / "IM73D122V01.kicad_mod").read_text(encoding="utf-8")
    )
    pads = children(fp, "pad")
    hole = [p for p in pads if p[2] == "np_thru_hole"]
    assert len(hole) == 1
    size = child(hole[0], "drill")[1]
    assert float(size) == pytest.approx(0.8, abs=0.05)
    ring = [p for p in pads if p[1] == "5"]
    assert ring
    hx, hy = (float(v) for v in child(hole[0], "at")[1:3])
    rx, ry = (float(v) for v in child(ring[0], "at")[1:3])
    # the ring encloses the hole, but its pad anchor (0.2 mm copper) must sit in the ring copper
    xy = [
        (float(p[1]) + rx, float(p[2]) + ry)
        for p in children(child(child(child(ring[0], "primitives"), "gr_poly"), "pts"), "xy")
    ]
    radii = [((x - hx) ** 2 + (y - hy) ** 2) ** 0.5 for x, y in xy]
    assert min(radii) == pytest.approx(0.6, abs=0.02) and max(radii) == pytest.approx(1.0, abs=0.02)
    anchor_r = ((rx - hx) ** 2 + (ry - hy) ** 2) ** 0.5
    assert 0.6 + 0.1 <= anchor_r <= 1.0 - 0.1, f"Anker bei r = {anchor_r:.2f} mm"


def test_motor_is_a_wired_coin_motor_on_solder_pads(netlist):
    """Under the battery there are 3.0 mm for parts; the SMD ERM Z3OC1T8219731 is 4.6 mm high
    (datasheet outline drawing). The coin motor LCM0720A3134F (7 x 2.1 mm, leads) is soldered
    to two pads by hand like the battery and is not part of the JLCPCB assembly."""
    syms = symbols()
    assert "M1" not in syms
    for ref, net in (("MT1", "SYS"), ("MT2", "MOT_N")):
        sym, props = syms[ref]
        assert child(sym, "in_bom")[1] == "no"
        assert netlist[(ref, "1")] == net
        assert "C2895081" in props.get("Note", "")
    assert netlist[("D2", "1")] == "SYS" and netlist[("D2", "2")] == "MOT_N"


def _bbox(points):
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    return min(xs), min(ys), max(xs), max(ys)


@pytest.mark.parametrize("path", sorted((KICAD_DIR / "DictulaV2.pretty").glob("*.kicad_mod")))
def test_converted_courtyard_hugs_the_pads(path):
    """EasyEDA bodies (3D-model boxes) are sometimes far off the land pattern; the courtyard
    may then not follow them (placement would treat the part as hundreds of mm big)."""
    if path.stem == "ESP32-C6-MINI-1":
        pytest.skip("KiCad-Bibliotheks-Footprint")
    fp = parse_sexpr(path.read_text(encoding="utf-8"))
    pads = []
    for p in children(fp, "pad"):
        at, size = child(p, "at"), child(p, "size")
        x, y, w, h = float(at[1]), float(at[2]), float(size[1]), float(size[2])
        if len(at) > 3 and round(float(at[3])) % 180 == 90:
            w, h = h, w
        pads += [(x - w / 2, y - h / 2), (x + w / 2, y + h / 2)]
    px0, py0, px1, py1 = _bbox(pads)
    crt = [g for g in children(fp, "fp_rect") if child(g, "layer")[1] == "F.CrtYd"]
    assert len(crt) == 1
    s, e = child(crt[0], "start"), child(crt[0], "end")
    cx0, cy0, cx1, cy1 = float(s[1]), float(s[2]), float(e[1]), float(e[2])
    assert cx0 <= px0 and cy0 <= py0 and cx1 >= px1 and cy1 >= py1, "Courtyard schneidet Pads"
    assert px0 - cx0 <= 1.5 and py0 - cy0 <= 1.5 and cx1 - px1 <= 1.5 and cy1 - py1 <= 1.5


def test_sd_supply_ramps_slowly_and_is_discharged(netlist):
    """Review R1/R2: SD_VCC rise >= 0.1 ms (gate RC 10 k x 100 nF = 1 ms) and a bleed
    resistor pulls SD_VCC below 0.5 V after switch-off (4.7 uF x 10 k: ~0.1 s)."""
    syms = symbols()
    assert syms["C13"][1]["Value"] == "100nF"
    bleed = [
        r
        for r in syms
        if r.startswith("R") and {netlist.get((r, "1")), netlist.get((r, "2"))} == {"SD_VCC", "GND"}
    ]
    assert len(bleed) == 1 and syms[bleed[0]][1]["Value"] == "10k"


# ---------------------------------------------------------------------------
# Board (Task_33). Coordinates: KiCad view of the battery side (F.Cu), origin at the
# board's top-left corner = (100, 100) mm; x to the right, y down. The front (B.Cu) is
# seen mirrored: front x = 22 - x.
# ---------------------------------------------------------------------------

PCB = KICAD_DIR / "dictula_v2.kicad_pcb"
W, H = 22.0, 33.0
LOW_PARTS_MAX_MM = 0.6  # front side: only parts at most this high (LED 0.6, 0402, test pads)
FRONT_ALLOWED = ("D1", "R", "C", "TP")


@pytest.fixture(scope="module")
def board():
    if not PCB.exists():
        pytest.fail("Platine fehlt: tools/scripts/kicad_build_v2.py ausführen")
    return parse_sexpr(PCB.read_text(encoding="utf-8"))


def footprints(board):
    out = {}
    for fp in children(board, "footprint"):
        ref = next(p[2] for p in children(fp, "property") if p[1] == "Reference")
        out[ref] = fp
    return out


def fp_xy(fp):
    at = child(fp, "at")
    return float(at[1]) - 100.0, float(at[2]) - 100.0


def test_board_outline_and_layers(board):
    pts = []
    for kind in ("gr_line", "gr_rect", "gr_poly"):
        for g in children(board, kind):
            if child(g, "layer")[1] != "Edge.Cuts":
                continue
            for key in ("start", "end"):
                p = child(g, key)
                if p is not None:
                    pts.append((float(p[1]) - 100.0, float(p[2]) - 100.0))
            if child(g, "pts") is not None:
                pts += [
                    (float(p[1]) - 100, float(p[2]) - 100) for p in children(child(g, "pts"), "xy")
                ]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    assert (min(xs), min(ys), max(xs), max(ys)) == pytest.approx((0, 0, W, H), abs=0.01)
    layers = [c for c in child(board, "layers")[1:] if c[1].endswith(".Cu")]
    assert len(layers) == 4
    assert float(child(child(board, "general"), "thickness")[1]) == pytest.approx(0.8)


def test_usb_c_sits_in_the_edge_notch(board):
    x, y = fp_xy(footprints(board)["J1"])
    assert x == pytest.approx(W / 2, abs=0.01)
    assert y + 4.69 == pytest.approx(H, abs=0.05)  # connector front flush with the bottom edge


def test_sides(board):
    for ref, fp in footprints(board).items():
        side = child(fp, "layer")[1]
        if side == "B.Cu":
            assert ref.startswith(FRONT_ALLOWED), f"{ref} auf der Front"
        elif ref.startswith(("D1", "TP")):
            pytest.fail(f"{ref} gehört auf die Front")
    assert child(footprints(board)["D1"], "layer")[1] == "B.Cu"
    x, y = fp_xy(footprints(board)["D1"])
    assert (x, y) == pytest.approx((W / 2, 22.5), abs=0.3)


def test_mic_sound_holes_at_concept_position(board):
    fps = footprints(board)
    holes = []
    for ref in ("MK1", "MK2"):
        fp = fps[ref]
        x, y = fp_xy(fp)
        rot = float(child(fp, "at")[3]) if len(child(fp, "at")) > 3 else 0.0
        hole = next(p for p in children(fp, "pad") if p[2] == "np_thru_hole")
        hx, hy = float(child(hole, "at")[1]), float(child(hole, "at")[2])
        a = math.radians(rot)
        holes.append(
            (x + hx * math.cos(a) + hy * math.sin(a), y - hx * math.sin(a) + hy * math.cos(a))
        )
    holes.sort()
    assert holes[0] == pytest.approx((2.4, 7.5), abs=0.15)
    assert holes[1] == pytest.approx((19.6, 7.5), abs=0.15)


def test_antenna_strip_is_free(board):
    """Nothing but the module itself in the strip above the module pads (y < 5.6 mm)."""
    for ref, fp in footprints(board).items():
        if ref == "U1":
            continue
        x, y = fp_xy(fp)
        assert y > 5.6, f"{ref} im Antennenbereich"
    for kind in ("segment", "via"):
        for t in children(board, kind):
            for key in ("start", "at"):
                p = child(t, key)
                if p is not None:
                    assert float(p[2]) - 100.0 > 5.4, f"{kind} im Antennenbereich"


def test_button_at_the_side_edge(board):
    x, y = fp_xy(footprints(board)["SW1"])
    assert x < 3.0 and 14.0 <= y <= 17.0


@pytest.mark.skipif(not HAS_KICAD, reason="KiCad 10 (kicad-cli) nicht installiert")
def test_drc_clean(tmp_path):
    rpt = tmp_path / "drc.json"
    subprocess.run(
        [
            KICAD_CLI,
            "pcb",
            "drc",
            "--format",
            "json",
            "--severity-error",
            "--schematic-parity",
            "-o",
            str(rpt),
            str(PCB),
        ],
        check=True,
        capture_output=True,
    )
    data = json.loads(rpt.read_text(encoding="utf-8"))
    errors = (
        data.get("violations", [])
        + data.get("unconnected_items", [])
        + data.get("schematic_parity", [])
    )
    assert not errors, [(v["type"], v["description"]) for v in errors][:20]


@pytest.mark.skipif(not HAS_KICAD, reason="KiCad 10 fehlt")
def test_drc_no_warnings(tmp_path):
    """Warnings too: no dangling via or track left over from the routing (stubs act as
    small antennas, e.g. on the PDM clock)."""
    rpt = tmp_path / "drc.json"
    subprocess.run(
        [KICAD_CLI, "pcb", "drc", "--format", "json", "-o", str(rpt), str(PCB)],
        check=True,
        capture_output=True,
    )
    data = json.loads(rpt.read_text(encoding="utf-8"))
    assert not data.get("violations", []), [
        (v["type"], v["description"]) for v in data["violations"]
    ][:20]


# --- Fabrication data (JLCPCB, Task_33) ---------------------------------------------------

FAB = KICAD_DIR / "fab"


def _csv(name):
    path = FAB / name
    if not path.exists():
        pytest.fail(f"{name} fehlt: tools/scripts/kicad_build_v2.py ausführen")
    with path.open(encoding="utf-8-sig", newline="") as fh:
        return list(csv.DictReader(fh))


def test_fab_bom_is_jlc_ready():
    rows = _csv("dictula_v2_bom.csv")
    assert set(rows[0]) >= {"Comment", "Designator", "Footprint", "LCSC Part #"}
    refs = set()
    for row in rows:
        assert row["LCSC Part #"].startswith("C"), row
        refs |= {r.strip() for r in row["Designator"].split(",")}
    assert not {r for r in refs if r.startswith(("TP", "BT", "MT"))}
    assert "R13" not in refs  # DNP
    assert {"U1", "U5", "D1", "MK1", "MK2", "J1", "SW1"} <= refs


def test_fab_cpl_has_both_sides_and_matches_bom():
    rows = _csv("dictula_v2_cpl.csv")
    assert list(rows[0]) == ["Designator", "Mid X", "Mid Y", "Layer", "Rotation"]
    sides = {r["Designator"]: r["Layer"] for r in rows}
    assert sides["D1"] == "Bottom" and sides["U1"] == "Top"
    bom = {d.strip() for row in _csv("dictula_v2_bom.csv") for d in row["Designator"].split(",")}
    assert set(sides) == bom


def test_fab_gerbers_have_four_copper_layers():
    with zipfile.ZipFile(FAB / "dictula_v2_gerber.zip") as z:
        names = z.namelist()
    for layer in ("F_Cu", "In1_Cu", "In2_Cu", "B_Cu", "Edge_Cuts"):
        assert any(layer in n for n in names), layer
    assert any(n.endswith(".drl") for n in names)


# Body height above the board per footprint (mm). Sources: EasyEDA package names of the
# LCSC parts (H…), datasheets; "~" values are estimates to be checked on the first sample.
HEIGHT_MM = {
    "ESP32-C6-MINI-1": 2.4,  # datasheet 13.2 x 16.6 x 2.4
    "IM73D122V01": 1.2,  # MIC-SMD_5P-L4.0-W3.0-H1.2
    "BQ25185DLH_WSON10": 0.8,
    "RT9080_TSOT23-5": 1.0,  # TSOT-23-5 H1.00
    "SDNAND_LGA8_6.2x8": 0.8,  # ~ LGA-8 H0.8 (CSNP family); + coin motor 2.1 glued on top
    "USB_C_16P_CB0.8": 2.5,  # ~ mid-mount, 0.8 mm below the top surface
    "USBLC6-2P6_SOT666": 0.6,
    "SW_EVPAKE31A": 2.0,  # ~ side switch, sits in the case wall
    "Crystal_SC-32S_3.2x1.5": 0.8,
    "SOT-23_AO3401A": 1.0,
    "SOT-23_AO3400A": 1.0,
    "D_SOD-323_1N5819WS": 1.0,
    "C_0402_1005Metric": 0.5,
    "R_0402_1005Metric": 0.4,
    "C_0603_1608Metric": 0.9,
    "R_0603_1608Metric": 0.5,
    "LED_RGB_XL-1615RGBC-RF": 0.6,
}
UNDER_BATTERY_MM = 3.0  # layer between board and foam pad (README, Schichtfolge)
COIN_MOTOR_MM = 2.1


def test_parts_fit_their_layer(board):
    for ref, fp in footprints(board).items():
        name = fp[1].split(":")[1]
        if ref.startswith(("TP", "BT", "MT")):
            continue
        assert name in HEIGHT_MM, f"Bauhöhe für {name} ({ref}) fehlt"
        limit = UNDER_BATTERY_MM if child(fp, "layer")[1] == "F.Cu" else LOW_PARTS_MAX_MM
        assert HEIGHT_MM[name] <= limit, f"{ref} {name} zu hoch"
    assert HEIGHT_MM["SDNAND_LGA8_6.2x8"] + COIN_MOTOR_MM <= UNDER_BATTERY_MM


# --- Layout review (REVIEW_LAYOUT.md) -------------------------------------------------------


def pads_abs(board):
    """(ref, number, net, x, y, w, h, angle) of every pad, board coordinates as above."""
    out = []
    for ref, fp in footprints(board).items():
        at = child(fp, "at")
        fx, fy = float(at[1]) - 100.0, float(at[2]) - 100.0
        rot = float(at[3]) if len(at) > 3 else 0.0
        a = math.radians(rot)
        for p in children(fp, "pad"):
            pat, size = child(p, "at"), child(p, "size")
            px, py = float(pat[1]), float(pat[2])
            net = child(p, "net")
            out.append(
                (
                    ref,
                    p[1],
                    net[-1] if net is not None else "",
                    fx + px * math.cos(a) + py * math.sin(a),
                    fy - px * math.sin(a) + py * math.cos(a),
                    float(size[1]),
                    float(size[2]),
                    float(pat[3]) if len(pat) > 3 else rot,
                )
            )
    return out


def _rect_gap(px, py, w, h, angle, x, y):
    a = math.radians(angle)
    dx, dy = x - px, y - py
    lx = dx * math.cos(a) - dy * math.sin(a)
    ly = dx * math.sin(a) + dy * math.cos(a)
    return math.hypot(max(abs(lx) - w / 2, 0), max(abs(ly) - h / 2, 0))


def test_3v3_bulk_cap_next_to_module_pin(board):
    """Review F1: 10 uF directly at the module's 3V3 pin, not only at the LDO."""
    syms = symbols()
    pads = pads_abs(board)
    pin = next(p for p in pads if p[0] == "U1" and p[1] == "3")
    near = [
        p
        for p in pads
        if p[0].startswith("C")
        and p[2] == "3V3"
        and syms[p[0]][1]["Value"] == "10uF"
        and math.hypot(p[3] - pin[3], p[4] - pin[4]) <= 4.0
    ]
    assert near


def test_supply_trunks_are_wide(board):
    """Review F1: SYS and 3V3 reach LDO and module over >= 0.4 mm tracks."""
    for net in ("3V3", "SYS"):
        widths = [
            float(child(t, "width")[1])
            for t in children(board, "segment")
            if child(t, "net")[-1] == net
        ]
        assert max(widths) >= 0.4, net


def test_in1_is_an_unbroken_gnd_plane(board):
    """Review R1: no tracks on In1, one GND fill without islands."""
    assert not [t for t in children(board, "segment") if child(t, "layer")[1] == "In1.Cu"]
    zone = next(
        z
        for z in children(board, "zone")
        if child(z, "layer") is not None and child(z, "layer")[1] == "In1.Cu"
    )
    assert len(children(zone, "filled_polygon")) == 1


def test_no_via_in_pad(board):
    """Review R5: unfilled vias must not touch a pad of their own net (solder wicking);
    vias near pads of other nets are the DRC's business (clearance)."""
    pads = pads_abs(board)
    for v in children(board, "via"):
        vnet = child(v, "net")[-1]
        at = child(v, "at")
        x, y, r = float(at[1]) - 100.0, float(at[2]) - 100.0, float(child(v, "size")[1]) / 2
        for p in (p for p in pads if p[2] == vnet):
            if p[5] == p[6] and p[0].startswith("TP"):  # round test pads
                gap = math.hypot(x - p[3], y - p[4]) - p[5] / 2
            else:
                gap = _rect_gap(p[3], p[4], p[5], p[6], p[7], x, y)
            assert gap >= r + 0.05, (p[:2], x, y)


def test_motor_freewheel_diode_at_the_motor_pads(board):
    """Review R4: D2 within a few mm of MT1/MT2."""
    pads = {(p[0], p[1]): p for p in pads_abs(board)}
    for mt in ("MT1", "MT2"):
        d = min(
            math.hypot(
                pads[(mt, "1")][3] - pads[("D2", n)][3], pads[(mt, "1")][4] - pads[("D2", n)][4]
            )
            for n in "12"
        )
        assert d <= 5.0, mt


def test_polarity_marks_and_legible_silk(board):
    """Review R6 / H: + and - next to battery and motor pads, text >= 1 mm high."""
    texts = []
    for t in children(board, "gr_text"):
        at = child(t, "at")
        size = child(child(child(t, "effects"), "font"), "size")
        texts.append((t[1], float(at[1]) - 100.0, float(at[2]) - 100.0, float(size[1])))
        assert float(size[1]) >= 1.0, t[1]
    pads = {(p[0]): p for p in pads_abs(board) if p[1] == "1"}
    for ref, sign in (("BT1", "+"), ("BT2", "-"), ("MT1", "+"), ("MT2", "-")):
        assert any(
            s == sign and math.hypot(x - pads[ref][3], y - pads[ref][4]) <= 2.0
            for s, x, y, _ in texts
        ), ref
