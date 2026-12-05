"""KiCad reconstruction of the Dictula PCB (docs/hardware/kicad/, Task_25).

Coordinates: KiCad x = case x + 100, KiCad y = 100 - case y (case coordinates as in
docs/hardware/README.md: x along the device, USB at -x, z up).
"""

import math
import os
import re
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
KICAD_DIR = ROOT / "docs" / "hardware" / "kicad"
PCB = KICAD_DIR / "dictula.kicad_pcb"
SCH = KICAD_DIR / "dictula.kicad_sch"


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


def to_case(x, y):
    return x - 100.0, 100.0 - y


@pytest.fixture(scope="module")
def board():
    return parse_sexpr(PCB.read_text(encoding="utf-8"))


def footprints(board):
    result = {}
    for fp in children(board, "footprint"):
        ref = next(p[2] for p in children(fp, "property") if p[1] == "Reference")
        result[ref] = fp
    return result


def fp_transform(fp):
    at = child(fp, "at")
    x, y = float(at[1]), float(at[2])
    rot = float(at[3]) if len(at) > 3 else 0.0
    a = math.radians(rot)

    def tf(lx, ly):
        return (x + lx * math.cos(a) + ly * math.sin(a), y - lx * math.sin(a) + ly * math.cos(a))

    return tf


def pads(fp):
    tf = fp_transform(fp)
    for pad in children(fp, "pad"):
        at = child(pad, "at")
        net = child(pad, "net")
        name = None
        if net is not None:
            name = net[-1] if len(net) > 1 else None
        yield pad[1], pad[2], tf(float(at[1]), float(at[2])), name, pad


def courtyard_bbox(fp, layers=("F.CrtYd", "B.CrtYd")):
    tf = fp_transform(fp)
    pts = []
    for kind in ("fp_line", "fp_rect", "fp_poly", "fp_circle", "fp_arc"):
        for g in children(fp, kind):
            layer = child(g, "layer")
            if layer is None or layer[1] not in layers:
                continue
            if kind == "fp_circle":
                c, e = child(g, "center"), child(g, "end")
                cx, cy = float(c[1]), float(c[2])
                r = math.hypot(float(e[1]) - cx, float(e[2]) - cy)
                pts += [
                    tf(cx - r, cy - r),
                    tf(cx + r, cy + r),
                    tf(cx - r, cy + r),
                    tf(cx + r, cy - r),
                ]
                continue
            for key in ("start", "end", "mid", "center"):
                p = child(g, key)
                if p is not None:
                    pts.append(tf(float(p[1]), float(p[2])))
            pts_node = child(g, "pts")
            if pts_node is not None:
                pts += [tf(float(p[1]), float(p[2])) for p in children(pts_node, "xy")]
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    return min(xs), min(ys), max(xs), max(ys)


def test_outline_matches_scan_and_enclosure(board):
    pts = []
    for kind in ("gr_line", "gr_rect", "gr_arc"):
        for g in children(board, kind):
            if child(g, "layer")[1] != "Edge.Cuts":
                continue
            for key in ("start", "end", "mid"):
                p = child(g, key)
                if p is not None:
                    pts.append(to_case(float(p[1]), float(p[2])))
    assert pts, "kein Platinenumriss"
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    assert min(xs) == pytest.approx(-20.8, abs=0.01)
    assert max(xs) == pytest.approx(16.2, abs=0.01)
    assert min(ys) == pytest.approx(-10.4, abs=0.01)
    assert max(ys) == pytest.approx(12.4, abs=0.01)


# docs/architecture.md, Pinout (ESP32-C3-MINI-1 module pin -> net)
MODULE_PINS = {
    "3": "3V3",
    "5": "I2S_SCK",  # IO2
    "6": "I2S_WS",  # IO3
    "8": "EN",
    "12": "SPI2_CLK",  # IO0
    "13": "SPI2_MISO",  # IO1
    "16": "LED_R",  # IO10
    "18": "I2S_SD",  # IO4
    "19": "IMU_INT",  # IO5
    "20": "I2C_SDA",  # IO6
    "21": "I2C_SCL",  # IO7
    "22": "LED_G",  # IO8
    "23": "BTN",  # IO9
    "26": "USB_DN",  # IO18
    "27": "USB_DP",  # IO19
    "30": "SPI2_MOSI",  # RXD0/IO20
    "31": "SPI2_CS",  # TXD0/IO21
    "1": "GND",
    "49": "GND",
}


def test_module_pins_follow_architecture_pinout(board):
    u1 = footprints(board)["U1"]
    nets = {}
    for num, _kind, _pos, net, _ in pads(u1):
        nets.setdefault(num, set()).add(net)
    for pin, net in MODULE_PINS.items():
        assert nets.get(pin) == {net}, f"U1 Pin {pin}: {nets.get(pin)} statt {net}"


def test_every_copper_pad_has_a_net(board):
    # Review A1: die Eck-GND-Pads 50-53 des Moduls hatten kein Netz.
    for ref, fp in footprints(board).items():
        for num, kind, _pos, net, _ in pads(fp):
            if kind == "np_thru_hole":
                continue
            assert net, f"{ref} Pad {num} ohne Netz"


def test_decoupling_caps_sit_at_their_supply_pins(board):
    # Review A6: 100 nF direkt an Modul-Pin 3 und an der VDD des rechten Mikrofons.
    fps = footprints(board)

    def pad_pos(ref, net, num=None):
        return [p for n, _k, p, nn, _ in pads(fps[ref]) if nn == net and (num is None or n == num)]

    for cap, ref, pin, limit in (("C6", "U1", "3", 2.5), ("C10", "U5", "5", 3.0)):
        (cx, cy), (px, py) = pad_pos(cap, "3V3")[0], pad_pos(ref, "3V3", pin)[0]
        dist = math.hypot(cx - px, cy - py)
        assert dist <= limit, f"{cap} 3V3-Pad {dist:.1f} mm von {ref} Pin {pin}"


def test_peripheral_nets(board):
    fps = footprints(board)

    def net(ref, pin):
        return {n for num, _k, _p, n, _ in pads(fps[ref]) if num == pin}

    # Flash W25Q128 SOIC-8: 1 /CS, 2 DO, 5 DI, 6 CLK, 3 /WP + 7 /HOLD high
    assert net("U2", "1") == {"SPI2_CS"}
    assert net("U2", "2") == {"SPI2_MISO"}
    assert net("U2", "5") == {"SPI2_MOSI"}
    assert net("U2", "6") == {"SPI2_CLK"}
    assert net("U2", "3") == net("U2", "7") == net("U2", "8") == {"3V3"}
    # LSM6DSL: SA0 low (0x6A), CS high (I2C), INT1 -> GPIO5
    assert net("U3", "1") == {"GND"}
    assert net("U3", "12") == {"3V3"}
    assert net("U3", "4") == {"IMU_INT"}
    assert net("U3", "13") == {"I2C_SCL"}
    assert net("U3", "14") == {"I2C_SDA"}
    # Charger and LDO: LDO EN on BAT
    assert net("U7", "1") == net("U7", "3") == {"BAT"}
    assert net("U7", "5") == {"3V3"}
    assert net("U6", "4") == {"VBUS"}
    assert net("U6", "3") == {"BAT"}
    # Solder pads for battery and button (THT, drill 1.0 mm)
    assert [net("J2", p) for p in "1234"] == [{"BAT"}, {"GND"}, {"GND"}, {"BTN"}]
    drills = {float(child(pad, "drill")[1]) for *_x, pad in pads(fps["J2"])}
    assert drills == {1.0}


def test_microphone_ports_sit_over_enclosure_slits(board):
    fps = footprints(board)
    slits = {"U4": (-18.65, -14.75), "U5": (12.15, 16.05)}
    for ref, (lo, hi) in slits.items():
        holes = [p for num, kind, p, _n, _ in pads(fps[ref]) if kind == "np_thru_hole"]
        assert len(holes) == 1, ref
        x, y = to_case(*holes[0])
        assert lo + 0.8 <= x <= hi - 0.8, f"{ref} Schallloch x={x:.2f}"
        assert y < -3.0, f"{ref} Schallloch muss an der Seite -y liegen (y={y:.2f})"


def test_usb_connector_centered_on_cutout(board):
    j1 = footprints(board)["J1"]
    x0, y0, x1, y1 = courtyard_bbox(j1, layers=("F.Fab",))  # Gehäuse der Buchse
    (cx0, cy0), (_cx1, cy1) = to_case(x0, y1), to_case(x1, y0)
    assert (cy0 + cy1) / 2 == pytest.approx(7.0, abs=0.3)
    assert cy0 > 2.3 and cy1 < 11.7, "USB-C passt nicht in den Gehäuseausschnitt"
    assert cx0 < -20.8, "USB-C muss über die Platinenkante ragen"


# Deckel-Niederhalter (Unterkante 0,15 mm über der Platine) und Platinenauflagen (Unterseite)
HOLD_DOWNS = {
    "Niederhalter_B": (-11.0, 11.15, -8.0, 12.4),
    "Niederhalter_C": (13.0, 11.15, 16.0, 12.4),
    "Niederhalter_USB_Seite": (-20.8, -10.4, -19.55, 1.6),
}


def test_no_parts_under_lid_hold_downs(board):
    for ref, fp in footprints(board).items():
        x0, y0, x1, y1 = courtyard_bbox(fp)
        (ax0, ay0), (ax1, ay1) = to_case(x0, y1), to_case(x1, y0)
        for name, (hx0, hy0, hx1, hy1) in HOLD_DOWNS.items():
            if ref == "J1" and name == "Niederhalter_USB_Seite":
                continue
            overlap = ax0 < hx1 and ax1 > hx0 and ay0 < hy1 and ay1 > hy0
            assert not overlap, f"{ref} liegt unter {name}"


def test_all_parts_on_top_side(board):
    for ref, fp in footprints(board).items():
        assert child(fp, "layer")[1] == "F.Cu", f"{ref} auf der Unterseite (dort liegt der Akku)"


def kicad_cli():
    found = shutil.which("kicad-cli")
    if found:
        return found
    default = r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"
    return default if os.path.exists(default) else None


@pytest.mark.skipif(kicad_cli() is None, reason="KiCad (kicad-cli) nicht installiert")
def test_erc_clean(tmp_path):
    out = tmp_path / "erc.json"
    res = subprocess.run(
        [
            kicad_cli(),
            "sch",
            "erc",
            "--format",
            "json",
            "--severity-error",
            "--exit-code-violations",
            "-o",
            str(out),
            str(SCH),
        ],
        capture_output=True,
        text=True,
    )
    assert res.returncode == 0, out.read_text(encoding="utf-8") if out.exists() else res.stderr


@pytest.mark.skipif(kicad_cli() is None, reason="KiCad (kicad-cli) nicht installiert")
def test_drc_clean_and_matches_schematic(tmp_path):
    out = tmp_path / "drc.json"
    res = subprocess.run(
        [
            kicad_cli(),
            "pcb",
            "drc",
            "--format",
            "json",
            "--severity-error",
            "--schematic-parity",
            "--exit-code-violations",
            "-o",
            str(out),
            str(PCB),
        ],
        capture_output=True,
        text=True,
    )
    assert res.returncode == 0, out.read_text(encoding="utf-8") if out.exists() else res.stderr
