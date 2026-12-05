r"""Rebuild the KiCad project of the Dictula PCB ("Diktiergeraet V3") in docs/hardware/kicad/.

The original EasyEDA files are lost (Task_25). This script is the single source of the
reconstruction: netlist (from docs/hardware/schematic.png), part values, footprints and the
placement measured from the PCB scan and the enclosure V2 CAD.

Run with the Python that ships with KiCad 10 (it brings pcbnew):

    & "C:\Program Files\KiCad\10.0\bin\python.exe" tools\scripts\kicad_build.py [--no-route]

Steps: schematic (labels on every pin) -> board (footprints, nets, outline, zones) ->
Freerouting (DSN/SES) -> zone fill -> save. Check: `uv run pytest tests/tools/test_kicad_board.py`.

Coordinates: KiCad x = case x + 100, KiCad y = 100 - case y (case coordinates as in
docs/hardware/README.md: USB at -x, button at +x).
"""

# ruff: noqa: E501  (netlist, placement and notes are data; long lines stay readable)
import argparse
import json
import math
import os
import shutil
import subprocess
import sys
import uuid

sys.path.insert(0, os.path.dirname(__file__))
import kicad_sexpr as S  # noqa: E402
from kicad_sexpr import Q  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "docs", "hardware", "kicad")
KICAD = os.environ.get("KICAD_DIR", r"C:\Program Files\KiCad\10.0")
SYMDIR = os.path.join(KICAD, "share", "kicad", "symbols")
FPDIR = os.path.join(KICAD, "share", "kicad", "footprints")
FREEROUTING = os.environ.get(
    "FREEROUTING", os.path.expandvars(r"%LOCALAPPDATA%\Freerouting\freerouting.exe")
)
NAME = "dictula"
NS = uuid.UUID("7d1c4a52-0b7e-4a39-9f0c-1d1c7a5e2b10")


def uid(*parts):
    return str(uuid.uuid5(NS, "/".join(str(p) for p in parts)))


# ---------------------------------------------------------------------------
# Netlist (docs/hardware/schematic.png, docs/architecture.md)
# ---------------------------------------------------------------------------

R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
LED0603 = "LED_SMD:LED_0603_1608Metric"
BOARD_ONLY = {"J2"}  # not in BOM / position files
NC = None  # no-connect marker

# ref: (lib_id, value, footprint, {pin: net}, extra fields)
PARTS = {
    "U1": (
        "Dictula:ESP32-C3-MINI-1",
        "ESP32-C3-MINI-1-N4",
        "Dictula:ESP32-C3-MINI-1",
        {
            **{p: "GND" for p in ("1", "2", "11", "14", "49", *[str(n) for n in range(36, 49)])},
            "3": "3V3",
            "5": "I2S_SCK",
            "6": "I2S_WS",
            "8": "EN",
            "12": "SPI2_CLK",
            "13": "SPI2_MISO",
            "16": "LED_R",
            "18": "I2S_SD",
            "19": "IMU_INT",
            "20": "I2C_SDA",
            "21": "I2C_SCL",
            "22": "LED_G",
            "23": "BTN",
            "26": "USB_DN",
            "27": "USB_DP",
            "30": "SPI2_MOSI",
            "31": "SPI2_CS",
            **{
                p: NC
                for p in (
                    "4",
                    "7",
                    "9",
                    "10",
                    "15",
                    "17",
                    "24",
                    "25",
                    "28",
                    "29",
                    "32",
                    "33",
                    "34",
                    "35",
                )
            },
        },
        {"LCSC": "C2838502"},
    ),
    "C1": ("Device:C", "10uF", C0603, {"1": "3V3", "2": "GND"}, {}),
    "C11": ("Device:C", "1uF", C0603, {"1": "EN", "2": "GND"}, {}),
    "R5": ("Device:R", "10k", R0603, {"1": "3V3", "2": "EN"}, {}),
    "J1": (
        "Connector:USB_C_Receptacle_USB2.0_16P",
        "GT-USB-7010ASV",
        "Connector_USB:USB_C_Receptacle_G-Switch_GT-USB-7010ASV",
        {
            **{p: "GND" for p in ("A1", "A12", "B1", "B12", "SH")},
            **{p: "VBUS" for p in ("A4", "A9", "B4", "B9")},
            "A5": "CC1",
            "B5": "CC2",
            "A6": "USB_DP",
            "B6": "USB_DP",
            "A7": "USB_DN",
            "B7": "USB_DN",
            "A8": NC,
            "B8": NC,
        },
        {},
    ),
    "R7": ("Device:R", "5.1k", R0603, {"1": "CC1", "2": "GND"}, {}),
    "R8": ("Device:R", "5.1k", R0603, {"1": "CC2", "2": "GND"}, {}),
    "U6": (
        "Dictula:TP4054",
        "TP4054",
        "Package_TO_SOT_SMD:SOT-23-5",
        {"1": NC, "2": "GND", "3": "BAT", "4": "VBUS", "5": "PROG"},
        {},
    ),
    "R9": (
        "Device:R",
        "10k",
        R0603,
        {"1": "PROG", "2": "GND"},
        {
            "Note": "I_CHG = 1000 V / R_PROG; 10 k = 100 mA ist ANNAHME, Wert am Board ablesen/messen (REVIEW.md A2)"
        },
    ),
    "C3": ("Device:C", "10uF", C0603, {"1": "VBUS", "2": "GND"}, {}),
    "C4": ("Device:C", "10uF", C0603, {"1": "BAT", "2": "GND"}, {}),
    "U7": (
        "Regulator_Linear:AP2112K-3.3",
        "AP2112K-3.3 / ME6211C33",
        "Package_TO_SOT_SMD:SOT-23-5",
        {"1": "BAT", "2": "GND", "3": "BAT", "4": NC, "5": "3V3"},
        {"Note": "Typ nicht verifiziert: Aufdruck am Board ablesen (REVIEW.md A3)"},
    ),
    "C5": ("Device:C", "10uF", C0603, {"1": "3V3", "2": "GND"}, {}),
    "C6": ("Device:C", "100nF", C0603, {"1": "3V3", "2": "GND"}, {}),
    "J2": (
        "Connector_Generic:Conn_01x04",
        "Pads BAT+ BAT- BTN_GND BTN",
        "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical",
        {"1": "BAT", "2": "GND", "3": "GND", "4": "BTN"},
        {"Note": "Lötpads (Bohrung 1,0 mm) für LiPo-Litzen und Taster TS6, kein Stecker"},
    ),
    "D1": ("Device:LED", "red (KT-0603R)", LED0603, {"1": "D1_K", "2": "3V3"}, {}),
    "D2": ("Device:LED", "green (LTST-C190GKT)", LED0603, {"1": "D2_K", "2": "3V3"}, {}),
    "R4": ("Device:R", "330", R0603, {"1": "D1_K", "2": "LED_R"}, {}),
    "R6": ("Device:R", "330", R0603, {"1": "D2_K", "2": "LED_G"}, {}),
    "U4": (
        "Dictula:ICS-43434",
        "ICS-43434",
        "Sensor_Audio:InvenSense_ICS-43434-6_3.5x2.65mm",
        {"1": "I2S_WS", "2": "GND", "3": "GND", "4": "I2S_SCK", "5": "3V3", "6": "I2S_SD"},
        {"Note": "links (L/R = GND)"},
    ),
    "U5": (
        "Dictula:ICS-43434",
        "ICS-43434",
        "Sensor_Audio:InvenSense_ICS-43434-6_3.5x2.65mm",
        {"1": "I2S_WS", "2": "3V3", "3": "GND", "4": "I2S_SCK", "5": "3V3", "6": "I2S_SD"},
        {"Note": "rechts (L/R = 3V3)"},
    ),
    "C9": ("Device:C", "100nF", C0603, {"1": "3V3", "2": "GND"}, {}),
    "C10": ("Device:C", "100nF", C0603, {"1": "3V3", "2": "GND"}, {}),
    "R10": ("Device:R", "100k", R0603, {"1": "I2S_SD", "2": "GND"}, {}),
    "U3": (
        "Sensor_Motion:LSM6DSL",
        "LSM6DSLTR",
        "Package_LGA:LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y",
        {
            "1": "GND",
            "2": NC,
            "3": NC,
            "4": "IMU_INT",
            "5": "3V3",
            "6": "GND",
            "7": "GND",
            "8": "3V3",
            "9": NC,
            "10": NC,
            "11": NC,
            "12": "3V3",
            "13": "I2C_SCL",
            "14": "I2C_SDA",
        },
        {},
    ),
    "C8": ("Device:C", "100nF", C0603, {"1": "3V3", "2": "GND"}, {}),
    "R2": ("Device:R", "4.7k", R0603, {"1": "3V3", "2": "I2C_SDA"}, {}),
    "R3": ("Device:R", "4.7k", R0603, {"1": "3V3", "2": "I2C_SCL"}, {}),
    "U2": (
        "Memory_Flash:W25Q128JVS",
        "W25Q128JVSIQ",
        "Package_SO:SOIC-8_5.3x5.3mm_P1.27mm",
        {
            "1": "SPI2_CS",
            "2": "SPI2_MISO",
            "3": "3V3",
            "4": "GND",
            "5": "SPI2_MOSI",
            "6": "SPI2_CLK",
            "7": "3V3",
            "8": "3V3",
        },
        {},
    ),
    "C7": ("Device:C", "100nF", C0603, {"1": "3V3", "2": "GND"}, {}),
}

# Capacitor values are not known from the original (REVIEW.md A4): mark them in the BOM.
for _ref, (_lib, _val, _fp, _pins, _extra) in PARTS.items():
    if _lib == "Device:C":
        _extra.setdefault("Note", "Wert angenommen (Original nicht bekannt)")

# Power flags (ERC): nets that are only fed by passive pins.
PWR_FLAGS = ["GND", "VBUS"]

# ---------------------------------------------------------------------------
# Placement (case coordinates x, y in mm; KiCad rotation in degrees)
# Measured from the PCB scan (platine.stl.scanruler) and enclosure V2 (Gehaeuse_V2.sc).
# ---------------------------------------------------------------------------

BOARD = (-20.8, -10.4, 16.2, 12.4)  # x0, y0, x1, y1
PLACE = {
    "J1": (-17.415, 7.0, 270),  # mating face 0.4 mm over the edge, centred on the case cut-out
    "U1": (-0.9, 3.2, 90),  # body x -11.9 .. 4.7, antenna end towards USB (scan)
    "R7": (-18.6, 0.0, 90),
    "R8": (-17.0, 0.0, 90),
    "C3": (-15.4, 0.0, 90),
    "C4": (-13.8, 0.0, 90),
    "U6": (-16.0, -3.3, 0),
    "R9": (-13.2, -3.3, 90),
    "U4": (-16.7, -8.3, 0),  # sound port over slit Mikro1 (x -18.65 .. -14.75)
    "C9": (-13.6, -8.3, 90),
    "U7": (-9.5, -6.0, 0),
    "C5": (-6.5, -6.0, 270),
    "C6": (-3.3, -5.3, 270),  # 100 nF right at module pin 3 (3V3)
    "C1": (-4.9, -5.6, 270),
    "R5": (-1.7, -5.6, 90),
    "C11": (-0.1, -5.6, 270),
    "R10": (-9.0, -8.8, 0),
    "R4": (-5.5, -8.8, 0),
    "D1": (-1.7, -8.8, 0),
    "D2": (1.6, -8.8, 0),
    "R6": (4.9, -8.8, 0),
    "U5": (14.1, -8.3, 0),  # sound port over slit Mikro2 (x 12.15 .. 16.05)
    "C10": (14.0, -5.2, 180),  # between J2 and U5, 3V3 pad next to U5 VDD (pin 5)
    "U2": (8.6, 0.7, 90),
    "C7": (8.6, 6.9, 0),
    "U3": (8.0, 10.0, 0),
    "C8": (11.5, 10.0, 90),
    "R2": (13.1, 9.0, 90),
    "R3": (14.7, 9.0, 90),
    "J2": (
        14.4,
        5.4,
        0,
    ),  # pads 1..4 from y 5.4 downwards (position assumed), wires leave towards the battery and button
}


def kxy(x, y):
    return x + 100.0, 100.0 - y


# ---------------------------------------------------------------------------
# Symbols
# ---------------------------------------------------------------------------

_libs = {}


def lib_symbols(lib):
    if lib not in _libs:
        with open(os.path.join(SYMDIR, lib + ".kicad_sym"), encoding="utf-8") as f:
            root = S.parse(f.read())[0]
        _libs[lib] = {c[1]: c for c in S.children(root, "symbol")}
    return _libs[lib]


def flatten(lib, name):
    """Return a copy of a library symbol with `extends` resolved (as the schematic needs it)."""
    syms = lib_symbols(lib)
    sym = syms[name]
    ext = S.child(sym, "extends")
    if not ext:
        return _copy(sym)
    base = flatten(lib, ext[1])
    out = [x for x in _copy(base) if not (isinstance(x, list) and x[0] == "property")]
    out[1] = Q(name)
    props = [_copy(p) for p in S.children(sym, "property")]
    body = []
    for item in out[2:]:
        if isinstance(item, list) and item[0] == "symbol":
            item = _copy(item)
            item[1] = Q(item[1].replace(ext[1], name, 1))
        body.append(item)
    head = [x for x in body if not (isinstance(x, list) and x[0] == "symbol")]
    units = [x for x in body if isinstance(x, list) and x[0] == "symbol"]
    return ["symbol", Q(name), *head, *props, *units]


def _copy(node):
    if isinstance(node, list):
        return [_copy(c) for c in node]
    return Q(node) if isinstance(node, Q) else node


def font(size=1.27):
    return ["effects", ["font", ["size", size, size]]]


def pin(kind, x, y, ang, name, number, hidden=False, length=2.54):
    p = ["pin", kind, "line", ["at", x, y, ang], ["length", length]]
    if hidden:
        p.append(["hide", "yes"])
    p += [["name", Q(name), font()], ["number", Q(number), font()]]
    return p


def prop(key, value, x=0.0, y=0.0, hidden=False):
    eff = font()
    if hidden:
        eff.append(["hide", "yes"])
    return ["property", Q(key), Q(value), ["at", x, y, 0], eff]


def esp32_c3_mini_symbol():
    left = [("3", "3V3", "power_in"), ("8", "EN", "input")] + [
        (n, f"IO{io}", "bidirectional")
        for n, io in (
            ("12", 0),
            ("13", 1),
            ("5", 2),
            ("6", 3),
            ("18", 4),
            ("19", 5),
            ("20", 6),
            ("21", 7),
            ("22", 8),
            ("23", 9),
            ("16", 10),
        )
    ]
    right = [("26", "IO18/USB_D-"), ("27", "IO19/USB_D+"), ("30", "RXD0/IO20"), ("31", "TXD0/IO21")]
    ncs = ["4", "7", "9", "10", "15", "17", "24", "25", "28", "29", "32", "33", "34", "35"]
    gnds = ["1", "2", "11", "14", *[str(n) for n in range(36, 50)]]
    h = 2.54 * (len(left) + 1)
    top = 2.54 * (len(left) // 2 + 1)
    pins = []
    for i, (num, name, kind) in enumerate(left):
        pins.append(pin(kind, -15.24, top - 2.54 * (i + 1), 0, name, num))
    for i, (num, name) in enumerate(right):
        pins.append(pin("bidirectional", 15.24, top - 2.54 * (i + 1), 180, name, num))
    for i, num in enumerate(ncs):
        pins.append(pin("no_connect", 15.24, top - 2.54 * (i + 6), 180, "NC", num))
    bottom = top - h - 2.54 * 6
    for num in gnds:
        pins.append(pin("power_in", 0, bottom - 2.54, 90, "GND", num))  # stacked
    rect = [
        "rectangle",
        ["start", -12.7, top],
        ["end", 12.7, bottom],
        ["stroke", ["width", 0.254], ["type", "default"]],
        ["fill", ["type", "background"]],
    ]
    return [
        "symbol",
        Q("ESP32-C3-MINI-1"),
        ["exclude_from_sim", "no"],
        ["in_bom", "yes"],
        ["on_board", "yes"],
        prop("Reference", "U", 0, top + 1.27),
        prop("Value", "ESP32-C3-MINI-1", 0, bottom - 5.08),
        prop("Footprint", "Dictula:ESP32-C3-MINI-1", 0, 0, True),
        prop(
            "Datasheet",
            "https://www.espressif.com/sites/default/files/documentation/esp32-c3-mini-1_datasheet_en.pdf",
            0,
            0,
            True,
        ),
        prop(
            "Description",
            "ESP32-C3 module, 4 MB flash, PCB antenna; pads 49-53 (GND) as EP 49",
            0,
            0,
            True,
        ),
        ["symbol", Q("ESP32-C3-MINI-1_0_1"), rect],
        ["symbol", Q("ESP32-C3-MINI-1_1_1"), *pins],
    ]


def tp4054_symbol():
    sym = _copy(lib_symbols("Battery_Management")["MCP73831-2-OT"])
    rename = {
        "STAT": ("~{CHRG}", "open_collector"),
        "V_{SS}": ("GND", None),
        "V_{BAT}": ("BAT", None),
        "V_{DD}": ("VCC", None),
    }

    def walk(node):
        if isinstance(node, list):
            if node and node[0] == "pin":
                nm = S.child(node, "name")
                if nm[1] in rename:
                    new, kind = rename[nm[1]]
                    nm[1] = Q(new)
                    if kind:
                        node[1] = kind
            for c in node:
                walk(c)

    walk(sym)
    sym[1] = Q("TP4054")
    for item in sym:
        if isinstance(item, list) and item[0] == "symbol":
            item[1] = Q(item[1].replace("MCP73831-2-OT", "TP4054"))
        if isinstance(item, list) and item[0] == "property":
            if item[1] == "Value":
                item[2] = Q("TP4054")
            elif item[1] == "Datasheet":
                item[2] = Q(
                    "https://www.lcsc.com/datasheet/lcsc_datasheet_1810262210_TPOWER-TP4054_C32574.pdf"
                )
            elif item[1] == "Description":
                item[2] = Q("Li-Ion linear charger 4.2 V, SOT-23-5 (pinout as MCP73831)")
            elif item[1] == "ki_keywords":
                item[2] = Q("charger lithium")
    return sym


def ics43434_symbol():
    """KiCad's ICS-43434 with SD as tri-state: both mics share SD, each drives only its slot."""
    sym = _copy(lib_symbols("Sensor_Audio")["ICS-43434"])

    def walk(node):
        if isinstance(node, list):
            if node and node[0] == "pin" and S.child(node, "name")[1] == "SD":
                node[1] = "tri_state"
            for c in node:
                walk(c)

    walk(sym)
    return sym


def get_symbol(lib_id):
    lib, name = lib_id.split(":")
    if lib == "Dictula":
        return {
            "ESP32-C3-MINI-1": esp32_c3_mini_symbol,
            "TP4054": tp4054_symbol,
            "ICS-43434": ics43434_symbol,
        }[name]()
    return flatten(lib, name)


def symbol_pins(sym):
    """pin number -> (x, y, angle) in library coordinates (y up)."""
    result = {}
    for unit in S.children(sym, "symbol"):
        for p in S.children(unit, "pin"):
            at = S.child(p, "at")
            result.setdefault(S.child(p, "number")[1], (float(at[1]), float(at[2]), float(at[3])))
    return result


def write_project_libs():
    lib = [
        "kicad_symbol_lib",
        ["version", "20251024"],
        ["generator", Q("dictula_kicad_build")],
        ["generator_version", Q("10.0")],
    ]
    lib += [esp32_c3_mini_symbol(), tp4054_symbol(), ics43434_symbol()]
    with open(os.path.join(OUT, "Dictula.kicad_sym"), "w", encoding="utf-8", newline="\n") as f:
        f.write(S.dump(lib) + "\n")
    pretty = os.path.join(OUT, "Dictula.pretty")
    os.makedirs(pretty, exist_ok=True)
    with open(
        os.path.join(FPDIR, "RF_Module.pretty", "ESP32-C6-MINI-1.kicad_mod"), encoding="utf-8"
    ) as f:
        src = f.read()
    fp = S.parse(src)[0]
    fp[1] = Q("ESP32-C3-MINI-1")
    # The library courtyard/keepout includes Espressif's recommended 15 mm antenna clearance
    # beyond the module. The real board does not have it (USB-C sits next to the antenna), so
    # the courtyard is the module body and the copper keepout covers the antenna part of the module.
    fp[:] = [
        item
        for item in fp
        if not (
            isinstance(item, list)
            and item[0] == "fp_line"
            and S.child(item, "layer")[1] == "F.CrtYd"
        )
    ]
    fp.append(
        [
            "fp_rect",
            ["start", -6.85, -11.0],
            ["end", 6.85, 6.1],
            ["stroke", ["width", 0.05], ["type", "solid"]],
            ["fill", "no"],
            ["layer", Q("F.CrtYd")],
            ["uuid", Q(uid("fp", "c3mini", "crtyd"))],
        ]
    )
    for zone in S.children(fp, "zone"):
        zone[:] = [
            ["layers", Q("F.Cu"), Q("B.Cu")] if isinstance(z, list) and z[0] == "layers" else z
            for z in zone
        ]
        poly = S.child(S.child(zone, "polygon"), "pts")
        poly[1:] = [
            ["xy", 6.6, -5.6],
            ["xy", -6.6, -5.6],
            ["xy", -6.6, -10.75],
            ["xy", 6.6, -10.75],
        ]
        keep = S.child(zone, "keepout")
        for rule in keep[1:]:
            if rule[0] in ("footprints", "pads"):
                rule[1] = "allowed"
    # Datasheet: pads 49-53 are all GND. Number the four corner pads 49 too, so they get the
    # GND net of the symbol's pin 49 (review finding A1).
    for pad in S.children(fp, "pad"):
        if pad[1] in ("50", "51", "52", "53"):
            pad[1] = Q("49")
    for item in fp:
        if isinstance(item, list) and item[0] == "descr":
            item[1] = Q(
                "ESP32-C3-MINI-1 (13.2 x 16.6 mm). Land pattern identical to ESP32-C6-MINI-1 (KiCad library); "
                "pads 49-53 (GND) merged into EP 49. "
                "https://www.espressif.com/sites/default/files/documentation/esp32-c3-mini-1_datasheet_en.pdf"
            )
        if isinstance(item, list) and item[0] == "property" and item[1] == "Value":
            item[2] = Q("ESP32-C3-MINI-1")
    with open(
        os.path.join(pretty, "ESP32-C3-MINI-1.kicad_mod"), "w", encoding="utf-8", newline="\n"
    ) as f:
        f.write(S.dump(fp) + "\n")
    with open(os.path.join(OUT, "sym-lib-table"), "w", encoding="utf-8", newline="\n") as f:
        f.write(
            '(sym_lib_table\n\t(version 7)\n\t(lib (name "Dictula")(type "KiCad")(uri "${KIPRJMOD}/Dictula.kicad_sym")(options "")(descr "Dictula project symbols"))\n)\n'
        )
    with open(os.path.join(OUT, "fp-lib-table"), "w", encoding="utf-8", newline="\n") as f:
        f.write(
            '(fp_lib_table\n\t(version 7)\n\t(lib (name "Dictula")(type "KiCad")(uri "${KIPRJMOD}/Dictula.pretty")(options "")(descr "Dictula project footprints"))\n)\n'
        )


# ---------------------------------------------------------------------------
# Schematic
# ---------------------------------------------------------------------------

# Group layout on an A3 sheet: (title, origin x, y, [(ref, dx, dy)], note)
GROUPS = [
    (
        "usb",
        25.4,
        30.48,
        [("J1", 17.78, 30.48), ("R7", 55.88, 25.4), ("R8", 68.58, 25.4)],
        "USB-C J1 (GT-USB-7010ASV): CC1/CC2 je 5,1 k nach GND (Sink), D+/D- direkt an GPIO19/18 (USB-Serial/JTAG).",
    ),
    (
        "power",
        25.4,
        106.68,
        [
            ("U6", 20.32, 15.24),
            ("R9", 45.72, 20.32),
            ("C3", 5.08, 40.64),
            ("C4", 17.78, 40.64),
            ("U7", 63.5, 15.24),
            ("C5", 88.9, 20.32),
            ("C6", 101.6, 20.32),
            ("J2", 35.56, 50.8),
        ],
        "Laden: TP4054, I_CHG = 1000 V / R9 (10 k -> 100 mA, Annahme; Original-Wert unbekannt). CHRG offen.\n"
        "LDO AP2112K-3.3 bzw. ME6211C33 (pinkompatibel), EN fest an BAT. Akku 1S LiPo 200 mAh und Taster an J2 (Lötpads 1 BAT+, 2 BAT-).",
    ),
    (
        "leds",
        152.4,
        30.48,
        [("D1", 12.7, 10.16), ("R4", 45.72, 12.7), ("D2", 12.7, 30.48), ("R6", 45.72, 33.02)],
        "LEDs aktiv LOW: Anode an 3V3, 330 R, rot an GPIO10, grün an GPIO8 (GPIO8 = Strap, LED zieht ihn hoch).",
    ),
    (
        "audio_mics",
        152.4,
        96.52,
        [
            ("U4", 15.24, 12.7),
            ("U5", 15.24, 43.18),
            ("C9", 50.8, 10.16),
            ("C10", 50.8, 40.64),
            ("R10", 63.5, 25.4),
        ],
        "2x ICS-43434 (Bottom Port, Schallloch in der Platine): U4 links (L/R = GND), U5 rechts (L/R = 3V3).\n"
        "SCK = GPIO2, WS = GPIO3, SD = GPIO4 mit 100 k Pulldown.",
    ),
    (
        "imu_i2c",
        248.92,
        30.48,
        [("U3", 25.4, 25.4), ("C8", 60.96, 15.24), ("R2", 73.66, 15.24), ("R3", 86.36, 15.24)],
        "LSM6DSL, I2C-Adresse 0x6A (SA0 = GND, CS = 3V3), Pullups 4,7 k; INT1 = GPIO5 (Deep-Sleep-Wake).",
    ),
    (
        "mcu",
        25.4,
        190.5,
        [("U1", 33.02, 40.64), ("C1", 78.74, 20.32), ("R5", 91.44, 20.32), ("C11", 104.14, 20.32)],
        "ESP32-C3-MINI-1-N4 (C2838502). EN: 10 k / 1 uF. Taster TS6 an J2 Pad 4 (GPIO9, Boot-Strap, interner Pullup) / Pad 3 (GND).\n"
        "GPIO20/21 sind hier SPI-Pins des Audio-Flash: Konsole nur über USB-Serial-JTAG.",
    ),
    (
        "flash_spi2",
        152.4,
        190.5,
        [("U2", 25.4, 25.4), ("C7", 55.88, 20.32)],
        "W25Q128JV 16 MB auf SPI2: CS = GPIO21, CLK = GPIO0, MOSI = GPIO20, MISO = GPIO1; /WP und /HOLD an 3V3.",
    ),
]


# where each group's note goes (offset from the group origin)
NOTE_AT = {
    "usb": (0, 63.5),
    "power": (0, 66.04),
    "leds": (0, 48.26),
    "audio_mics": (0, 66.04),
    "imu_i2c": (0, 58.42),
    "mcu": (50.8, 66.04),
    "flash_spi2": (0, 50.8),
}


def label(net, x, y, pin_angle):
    """Global label on a pin end (global: board nets carry the plain name, e.g. GND)."""
    ang = (pin_angle + 180) % 360
    just = "left" if ang in (0, 90) else "right"
    return [
        "global_label",
        Q(net),
        ["shape", "passive"],
        ["at", x, y, ang],
        ["fields_autoplaced", "yes"],
        ["effects", ["font", ["size", 1.27, 1.27]], ["justify", just]],
        ["uuid", Q(uid("label", net, x, y))],
        [
            "property",
            Q("Intersheetrefs"),
            Q("${INTERSHEET_REFS}"),
            ["at", x, y, 0],
            ["effects", ["font", ["size", 1.27, 1.27]], ["hide", "yes"]],
        ],
    ]


def placed_symbol(ref, lib_id, value, footprint, x, y, fields, root_uuid, sym_def):
    su = uid("sym", ref)
    pins = symbol_pins(sym_def)
    if (
        ref[0] in "UJ" and ref != "J2"
    ):  # ICs: reference/value below the body, beside the bottom pin label
        bottom = -min(py for _px, py, _a in pins.values())
        rx, ry = x + 5.08, y + bottom + 2.54
    else:
        rx, ry = x + 2.54, y - 6.35
    node = [
        "symbol",
        ["lib_id", Q(lib_id)],
        ["at", x, y, 0],
        ["unit", 1],
        ["exclude_from_sim", "no"],
        ["in_bom", "no" if ref in BOARD_ONLY else "yes"],
        ["on_board", "yes"],
        ["dnp", "no"],
        ["uuid", Q(su)],
        [
            "property",
            Q("Reference"),
            Q(ref),
            ["at", rx, ry, 0],
            ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left"]],
        ],
        [
            "property",
            Q("Value"),
            Q(value),
            ["at", rx, ry + 2.54, 0],
            ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left"]],
        ],
        [
            "property",
            Q("Footprint"),
            Q(footprint),
            ["at", x, y, 0],
            ["effects", ["font", ["size", 1.27, 1.27]], ["hide", "yes"]],
        ],
        [
            "property",
            Q("Datasheet"),
            Q("~"),
            ["at", x, y, 0],
            ["effects", ["font", ["size", 1.27, 1.27]], ["hide", "yes"]],
        ],
    ]
    for k, v in fields.items():
        node.append(
            [
                "property",
                Q(k),
                Q(v),
                ["at", x, y, 0],
                ["effects", ["font", ["size", 1.27, 1.27]], ["hide", "yes"]],
            ]
        )
    for num in pins:
        node.append(["pin", Q(num), ["uuid", Q(uid("pin", ref, num))]])
    node.append(
        [
            "instances",
            ["project", Q(NAME), ["path", Q("/" + root_uuid), ["reference", Q(ref)], ["unit", 1]]],
        ]
    )
    return node, su


def build_schematic():
    root = uid("root")
    lib_ids = sorted({p[0] for p in PARTS.values()} | {"power:PWR_FLAG"})
    defs = {lid: get_symbol(lid) for lid in lib_ids}
    lib_block = ["lib_symbols"]
    for lid in lib_ids:
        d = _copy(defs[lid])
        d[1] = Q(lid)
        lib_block.append(d)
    items = []
    sym_uuids = {}
    for title, gx, gy, members, note in GROUPS:
        items.append(
            [
                "text",
                Q(title),
                ["exclude_from_sim", "no"],
                ["at", gx, gy - 5.08, 0],
                [
                    "effects",
                    ["font", ["size", 2.54, 2.54], ["bold", "yes"]],
                    ["justify", "left", "bottom"],
                ],
                ["uuid", Q(uid("title", title))],
            ]
        )
        for ref, dx, dy in members:
            lib_id, value, fpn, nets, fields = PARTS[ref]
            x, y = gx + dx, gy + dy
            node, su = placed_symbol(ref, lib_id, value, fpn, x, y, fields, root, defs[lib_id])
            sym_uuids[ref] = su
            items.append(node)
            seen = set()
            for num, (px, py, pang) in symbol_pins(defs[lib_id]).items():
                ax, ay = round(x + px, 2), round(y - py, 2)
                net = nets.get(num, "MISSING")
                if (ax, ay) in seen:
                    continue
                seen.add((ax, ay))
                if net is NC:
                    items.append(["no_connect", ["at", ax, ay], ["uuid", Q(uid("nc", ref, num))]])
                else:
                    items.append(label(net, ax, ay, pang))
        ndx, ndy = NOTE_AT[title]
        items.append(
            [
                "text",
                Q(note),
                ["exclude_from_sim", "no"],
                ["at", gx + ndx, gy + ndy, 0],
                ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "bottom"]],
                ["uuid", Q(uid("note", title))],
            ]
        )
    # power flags
    for i, net in enumerate(PWR_FLAGS):
        x, y = 355.6 + 12.7 * i, 190.5
        node, _ = placed_symbol(
            f"#FLG0{i + 1}",
            "power:PWR_FLAG",
            "PWR_FLAG",
            "",
            x,
            y,
            {},
            root,
            defs["power:PWR_FLAG"],
        )
        items.append(node)
        items.append(label(net, x, y, 90))
    items.append(
        [
            "text",
            Q(
                "Rekonstruktion (Task_25, 2026-12-05): Netze aus schematic.png (Diktiergerät V3, EasyEDA), Werte aus docs/architecture.md.\n"
                "Bauteilwerte ohne Quelle (Annahme): R9 10 k, C1/C3/C4/C5 10 uF, C11 1 uF, C6-C10 100 nF.\n"
                "Erzeugt von tools/scripts/kicad_build.py - Änderungen dort vornehmen, nicht hier."
            ),
            ["exclude_from_sim", "no"],
            ["at", 248.92, 246.38, 0],
            ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "bottom"]],
            ["uuid", Q(uid("note", "rekonstruktion"))],
        ]
    )
    sch = [
        "kicad_sch",
        ["version", "20250114"],
        ["generator", Q("eeschema")],
        ["generator_version", Q("9.0")],
        ["uuid", Q(root)],
        ["paper", Q("A3")],
        [
            "title_block",
            ["title", Q("Dictula - Diktiergerät V3 (rekonstruiert)")],
            ["date", Q("2026-12-05")],
            ["rev", Q("V3-R1")],
            [
                "comment",
                1,
                Q("ESP32-C3-MINI-1 Recorder; 16 MB SPI-Flash; 2x I2S-Mic; IMU; TP4054 + LDO"),
            ],
        ],
        lib_block,
        *items,
        ["sheet_instances", ["path", Q("/"), ["page", Q("1")]]],
        ["embedded_fonts", "no"],
    ]
    with open(os.path.join(OUT, NAME + ".kicad_sch"), "w", encoding="utf-8", newline="\n") as f:
        f.write(S.dump(sch) + "\n")
    return sym_uuids


# ---------------------------------------------------------------------------
# Project file (net classes, rules: JLCPCB 2-layer standard)
# ---------------------------------------------------------------------------


def write_project():
    pro = {
        "meta": {"filename": NAME + ".kicad_pro", "version": 3},
        "board": {
            "design_settings": {
                "defaults": {"board_outline_line_width": 0.05},
                "rules": {
                    "min_clearance": 0.15,
                    "min_track_width": 0.15,
                    "min_via_diameter": 0.5,
                    "min_via_annular_width": 0.1,
                    "min_through_hole_diameter": 0.3,
                    "min_hole_to_hole": 0.25,
                    "min_hole_clearance": 0.15,  # GT-USB-7010ASV: NPTH peg 0.19 mm from pads A1/A12
                    "min_copper_edge_clearance": 0.25,
                    "min_silk_clearance": 0.0,
                },
                "track_widths": [0.0, 0.2, 0.3, 0.4],
                "via_dimensions": [
                    {"diameter": 0.0, "drill": 0.0},
                    {"diameter": 0.6, "drill": 0.3},
                ],
            }
        },
        "net_settings": {
            "classes": [
                {
                    "name": "Default",
                    "clearance": 0.15,
                    "track_width": 0.2,
                    "via_diameter": 0.6,
                    "via_drill": 0.3,
                    "diff_pair_width": 0.2,
                    "diff_pair_gap": 0.15,
                    "microvia_diameter": 0.3,
                    "microvia_drill": 0.1,
                    "wire_width": 6,
                    "bus_width": 12,
                    "line_style": 0,
                    "schematic_color": "rgba(0, 0, 0, 0.000)",
                    "pcb_color": "rgba(0, 0, 0, 0.000)",
                    "priority": 2147483647,
                },
                {
                    "name": "Power",
                    "clearance": 0.15,
                    "track_width": 0.4,
                    "via_diameter": 0.6,
                    "via_drill": 0.3,
                    "diff_pair_width": 0.2,
                    "diff_pair_gap": 0.15,
                    "microvia_diameter": 0.3,
                    "microvia_drill": 0.1,
                    "wire_width": 6,
                    "bus_width": 12,
                    "line_style": 0,
                    "schematic_color": "rgba(0, 0, 0, 0.000)",
                    "pcb_color": "rgba(0, 0, 0, 0.000)",
                    "priority": 0,
                },
            ],
            "meta": {"version": 4},
            "netclass_patterns": [
                {"netclass": "Power", "pattern": p} for p in ("VBUS", "BAT", "3V3", "GND")
            ],
        },
        "sheets": [[uid("root"), "Root"]],
        "text_variables": {},
    }
    with open(os.path.join(OUT, NAME + ".kicad_pro"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(pro, f, indent=2)


# ---------------------------------------------------------------------------
# Board
# ---------------------------------------------------------------------------


def build_board(sym_uuids):
    import pcbnew

    mm = pcbnew.FromMM
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(2)
    nets = {}
    for _lib, _v, _fp, pinmap, _f in PARTS.values():
        for n in pinmap.values():
            if n and n not in nets:
                ni = pcbnew.NETINFO_ITEM(board, n)
                board.Add(ni)
                nets[n] = ni
    pin_names = {}
    for ref, (lib_id, *_rest) in PARTS.items():
        names = {}
        for unit in S.children(get_symbol(lib_id), "symbol"):
            for p in S.children(unit, "pin"):
                names.setdefault(S.child(p, "number")[1], S.child(p, "name")[1])
        pin_names[ref] = names
    for ref, (_lib_id, value, fpid, pinmap, fields) in PARTS.items():
        lib, name = fpid.split(":")
        libdir = (
            os.path.join(OUT, lib + ".pretty")
            if lib == "Dictula"
            else os.path.join(FPDIR, lib + ".pretty")
        )
        fp = pcbnew.FootprintLoad(libdir, name)
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        fp.SetReference(ref)
        fp.SetValue(value)
        x, y, rot = PLACE[ref]
        kx, ky = kxy(x, y)
        fp.SetPosition(pcbnew.VECTOR2I(mm(kx), mm(ky)))
        fp.SetOrientationDegrees(rot)
        fp.SetPath(pcbnew.KIID_PATH(f"/{sym_uuids[ref]}"))
        fp.SetSheetfile(NAME + ".kicad_sch")
        fp.SetSheetname("Root")
        for k, v in fields.items():
            fp.SetField(k, v)
        if ref in BOARD_ONLY:
            fp.SetExcludedFromBOM(True)
            fp.SetExcludedFromPosFiles(True)
        for pad in fp.Pads():
            num = pad.GetNumber()
            if not num:
                continue
            if num not in pinmap:
                continue
            net = pinmap[num]
            if net is NC:  # KiCad names single-pin nets of no-connect pins like this
                net = f"unconnected-({ref}-{pin_names[ref][num]}-Pad{num})"
                if net not in nets:
                    nets[net] = pcbnew.NETINFO_ITEM(board, net)
                    board.Add(nets[net])
            pad.SetNet(nets[net])
        board.Add(fp)
    x0, y0, x1, y1 = BOARD
    rect = pcbnew.PCB_SHAPE(board)
    rect.SetShape(pcbnew.SHAPE_T_RECT)
    a, b = kxy(x0, y1), kxy(x1, y0)
    rect.SetStart(pcbnew.VECTOR2I(mm(a[0]), mm(a[1])))
    rect.SetEnd(pcbnew.VECTOR2I(mm(b[0]), mm(b[1])))
    rect.SetLayer(pcbnew.Edge_Cuts)
    rect.SetWidth(mm(0.05))
    board.Add(rect)
    board.GetDesignSettings().SetAuxOrigin(pcbnew.VECTOR2I(mm(100), mm(100)))
    board.GetDesignSettings().SetGridOrigin(pcbnew.VECTOR2I(mm(100), mm(100)))
    # Solid GND under the module on B.Cu: no tracks there (vias allowed)
    ka = pcbnew.ZONE(board)
    ka.SetIsRuleArea(True)
    ka.SetLayer(pcbnew.B_Cu)
    ka.SetDoNotAllowTracks(True)
    ka.SetDoNotAllowVias(False)
    ka.SetDoNotAllowPads(False)
    ka.SetDoNotAllowZoneFills(False)
    ka.SetDoNotAllowFootprints(False)
    ka.SetZoneName("GND_unter_Modul")
    ol = ka.Outline()
    ol.NewOutline()
    for px, py in ((-11.4, -2.9), (4.2, -2.9), (4.2, 9.3), (-11.4, 9.3)):
        k = kxy(px, py)
        ol.Append(mm(k[0]), mm(k[1]))
    board.Add(ka)
    # text
    t = pcbnew.PCB_TEXT(board)
    t.SetText("Dictula V3-R1")
    t.SetLayer(pcbnew.B_SilkS)
    k = kxy(-2.3, 1.0)
    t.SetPosition(pcbnew.VECTOR2I(mm(k[0]), mm(k[1])))
    t.SetTextSize(pcbnew.VECTOR2I(mm(1.0), mm(1.0)))
    t.SetMirrored(True)
    board.Add(t)
    path = os.path.join(OUT, NAME + ".kicad_pcb")
    pcbnew.SaveBoard(path, board)
    return path


def add_zones(board, layers=None):
    """GND pours. Before routing only B.Cu (Freerouting treats it as a plane and drops a via per
    GND pad); after routing on both layers."""
    import pcbnew

    mm = pcbnew.FromMM
    gnd = board.FindNet("GND")
    x0, y0, x1, y1 = BOARD
    made = {}
    for layer in layers or (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(gnd)
        z.SetLocalClearance(mm(0.15))
        z.SetMinThickness(mm(0.15))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        ol = z.Outline()
        ol.NewOutline()
        for px, py in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
            k = kxy(px, py)
            ol.Append(mm(k[0]), mm(k[1]))
        board.Add(z)
        made[layer] = z
    return made


def stitch_gnd(board):
    """Tie every GND pour island (F.Cu and B.Cu) to the other layer with a via, plus a ~4 mm grid."""
    import pcbnew

    mm = pcbnew.FromMM
    gnd = board.FindNet("GND")
    areas = [board.GetArea(i) for i in range(board.GetAreaCount())]
    zones = {z.GetLayer(): z for z in areas if z.GetNetname() == "GND" and not z.GetIsRuleArea()}
    r = 0.27  # via radius 0.25 (fill edge already keeps the zone clearance to other nets)
    ring = [(r * math.cos(a * math.pi / 4), r * math.sin(a * math.pi / 4)) for a in range(8)]
    holes = [
        (pcbnew.ToMM(t.GetPosition().x), pcbnew.ToMM(t.GetPosition().y))
        for t in board.GetTracks()
        if t.Type() == pcbnew.PCB_VIA_T
    ]
    holes += [
        (pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y))
        for f in board.GetFootprints()
        for p in f.Pads()
        if p.HasHole()
    ]
    gnd_holes = [
        (pcbnew.ToMM(t.GetPosition().x), pcbnew.ToMM(t.GetPosition().y))
        for t in board.GetTracks()
        if t.Type() == pcbnew.PCB_VIA_T and t.GetNetname() == "GND"
    ]
    gnd_holes += [
        (pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y))
        for f in board.GetFootprints()
        for p in f.Pads()
        if p.HasHole() and p.GetNetname() == "GND"
    ]
    x0, y0, x1, y1 = BOARD
    grid = [
        kxy(x0 + 0.5 + 0.1 * i, y0 + 0.5 + 0.1 * j)
        for i in range(int((x1 - x0 - 1) / 0.1))
        for j in range(int((y1 - y0 - 1) / 0.1))
    ]
    added = []

    def fits(x, y, poly):
        return all(
            poly.Contains(pcbnew.VECTOR2I(mm(x + dx), mm(y + dy))) for dx, dy in [(0, 0), *ring]
        )

    def far(x, y, d):
        return all(math.hypot(x - hx, y - hy) >= d for hx, hy in holes)

    def add(x, y):
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
        v.SetWidth(mm(0.5))
        v.SetDrill(mm(0.3))
        v.SetNet(gnd)
        board.Add(v)
        holes.append((x, y))
        gnd_holes.append((x, y))
        added.append((x, y))

    def unconnected():
        pcbnew.ZONE_FILLER(board).Fill(board.Zones())
        board.BuildConnectivity()
        return board.GetConnectivity().GetUnconnectedCount(False)

    # grid stitching every ~4 mm where both pours are solid
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    top = zones[pcbnew.F_Cu].GetFilledPolysList(pcbnew.F_Cu)
    bot = zones[pcbnew.B_Cu].GetFilledPolysList(pcbnew.B_Cu)
    for kx, ky in grid:
        if (
            fits(kx, ky, top)
            and fits(kx, ky, bot)
            and far(kx, ky, 0.9)
            and all(math.hypot(kx - ax, ky - ay) >= 4.0 for ax, ay in added)
        ):
            add(kx, ky)
    # then one via per island that is still cut off (kept only if it really joins something)
    base = unconnected()
    for _round in range(4):
        if base == 0:
            break
        top = zones[pcbnew.F_Cu].GetFilledPolysList(pcbnew.F_Cu)
        bot = zones[pcbnew.B_Cu].GetFilledPolysList(pcbnew.B_Cu)
        progress = False
        for this, other in ((top, bot), (bot, top)):
            for i in range(this.OutlineCount()):
                island = pcbnew.SHAPE_POLY_SET()
                island.AddOutline(this.Outline(i))
                tried = 0
                for kx, ky in grid:
                    if tried >= 40:
                        break
                    if not (
                        fits(kx, ky, island)
                        and fits(kx, ky, this)
                        and fits(kx, ky, other)
                        and far(kx, ky, 0.9)
                    ):
                        continue
                    tried += 1
                    add(kx, ky)
                    now = unconnected()
                    if now < base:
                        base, progress = now, True
                        break
                    via = [
                        t
                        for t in board.GetTracks()
                        if t.Type() == pcbnew.PCB_VIA_T
                        and t.GetPosition() == pcbnew.VECTOR2I(mm(kx), mm(ky))
                    ]
                    for v in via:
                        board.Remove(v)
                    added.pop()
                    holes.pop()
                    gnd_holes.pop()
        if not progress:
            break
    print(f"GND-Stitching: offene Verbindungen danach {base}")
    return base
    print(f"GND-Stitching: {len(added)} Vias")


def freeroute(board, tag):
    import pcbnew

    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    dsn = os.path.join(OUT, "build", f"{NAME}_{tag}.dsn")
    ses = os.path.join(OUT, "build", f"{NAME}_{tag}.ses")
    os.makedirs(os.path.dirname(dsn), exist_ok=True)
    if not pcbnew.ExportSpecctraDSN(board, dsn):
        raise SystemExit("DSN-Export fehlgeschlagen")
    if os.path.exists(ses):
        os.remove(ses)
    passes = os.environ.get("FREEROUTING_PASSES", "100")
    cmd = [
        FREEROUTING,
        "-de",
        dsn,
        "-do",
        ses,
        "-mp",
        passes,
        "-host",
        "KiCad",
        "--gui.enabled=false",
    ]
    print("Freerouting:", " ".join(cmd))
    res = subprocess.run(cmd, check=True, timeout=1800, capture_output=True, text=True)
    done = [ln for ln in (res.stdout + res.stderr).splitlines() if "stage completed" in ln]
    print(tag, done[-1] if done else "")
    if not pcbnew.ImportSpecctraSES(board, ses):
        raise SystemExit("SES-Import fehlgeschlagen")


def gnd_pad_vias(board, variant=0):
    """Give every GND pad of the small parts its own via to the B.Cu plane, joined by a short
    locked track, before routing (as one would by hand). Stitching after routing left islands
    in crowded corners (U3, C7, C8) because signal tracks had taken both layers there."""
    import pcbnew

    mm = pcbnew.FromMM
    gnd = board.FindNet("GND")
    clearance = mm(0.15)
    x0, y0, x1, y1 = BOARD
    fps = list(board.GetFootprints())
    keepouts = [z for f in fps for z in f.Zones() if z.GetIsRuleArea()]
    holes = [
        (p.GetPosition(), max(p.GetDrillSize().x, p.GetDrillSize().y) / 2)
        for f in fps
        for p in f.Pads()
        if p.HasHole()
    ]
    others = [p for f in fps for p in f.Pads() if p.GetNetname() != "GND"]
    placed = []

    def ok(via, track):
        pos = via.GetPosition()
        cx, cy = pcbnew.ToMM(pos.x) - 100.0, 100.0 - pcbnew.ToMM(pos.y)
        if not (x0 + 0.5 <= cx <= x1 - 0.5 and y0 + 0.5 <= cy <= y1 - 0.5):
            return False
        if any(z.Outline().Contains(pos) for z in keepouts):
            return False
        if any((pos - hp).EuclideanNorm() < mm(0.25 + 0.2) + hr for hp, hr in holes):
            return False
        if any((pos - q).EuclideanNorm() < mm(0.65) for q in placed):
            return False
        for item in (via, track):
            shape = item.GetEffectiveShape(pcbnew.F_Cu)
            for p in others:
                if p.IsOnLayer(pcbnew.F_Cu) and p.GetEffectiveShape(pcbnew.F_Cu).Collide(
                    shape, clearance
                ):
                    return False
        return True

    count = 0
    for f in fps:
        if f.GetReference() in ("U1", "J1", "J2"):
            continue
        for pad in f.Pads():
            if pad.GetNetname() != "GND" or pad.HasHole():
                continue
            c = pad.GetPosition()
            half = max(pad.GetSize().x, pad.GetSize().y) / 2
            out = c - f.GetPosition()  # prefer the side facing away from the part
            a0 = math.atan2(out.y, out.x) if out.EuclideanNorm() else 0.0
            # other attempts try neighbouring directions
            a0 += ((variant + 1) % 3 - 1) * math.pi / 8
            angles = sorted(
                (k * math.pi / 8 for k in range(16)),
                key=lambda a: abs(math.remainder(a - a0, 2 * math.pi)),
            )
            done = False
            for extra in (0.35, 0.45, 0.6, 0.8):
                for a in angles:
                    d = half + mm(extra)
                    pos = pcbnew.VECTOR2I(int(c.x + d * math.cos(a)), int(c.y + d * math.sin(a)))
                    via = pcbnew.PCB_VIA(board)
                    via.SetPosition(pos)
                    via.SetWidth(mm(0.5))
                    via.SetDrill(mm(0.3))
                    via.SetNet(gnd)
                    track = pcbnew.PCB_TRACK(board)
                    track.SetStart(c)
                    track.SetEnd(pos)
                    track.SetWidth(mm(0.25))
                    track.SetLayer(pcbnew.F_Cu)
                    track.SetNet(gnd)
                    if ok(via, track):
                        for item in (via, track):
                            item.SetLocked(True)
                            board.Add(item)
                        placed.append(pos)
                        count += 1
                        done = True
                        break
                if done:
                    break
            if not done:
                print("kein GND-Via fuer", f.GetReference(), pad.GetNumber())
    return count


def route(path, variant=0):
    """GND as plane on both layers (Freerouting routes all signals and assumes the F.Cu plane
    connects GND pads); stitch_gnd then ties every F.Cu GND island to the B.Cu plane."""
    import pcbnew

    board = pcbnew.LoadBoard(path)  # fresh from build_board: no tracks, no zones
    print("GND-Vias an Pads:", gnd_pad_vias(board, variant))
    zones = add_zones(board)
    freeroute(board, "pass1")
    # Pass 2: Freerouting assumed the planes join all GND pads, but tracks can cut the pours
    # into islands. Fix the signal routes, drop GND copper and planes, route GND as a net.
    for t in list(board.GetTracks()):
        if t.GetNetname() == "GND" and not t.IsLocked():  # keep the pad vias
            board.Remove(t)
        else:
            t.SetLocked(True)
    for z in zones.values():
        board.Remove(z)
    freeroute(board, "pass2")
    add_zones(board)
    for t in board.GetTracks():  # Freerouting necks down at fine-pitch pads
        if t.Type() == pcbnew.PCB_TRACE_T and t.GetWidth() < pcbnew.FromMM(0.15):
            t.SetWidth(pcbnew.FromMM(0.15))
    left = stitch_gnd(board)
    fill_and_save(board, path)
    return left


def fill_and_save(board, path):
    import pcbnew

    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    pcbnew.SaveBoard(path, board)


def export_fab():
    """Fertigungsdaten nach docs/hardware/kicad/fab/ (Gerber + Bohrdaten als ZIP, BOM, Bestückung, PDFs, STEP)."""
    import zipfile

    cli = os.path.join(KICAD, "bin", "kicad-cli.exe")
    pcb = os.path.join(OUT, NAME + ".kicad_pcb")
    sch = os.path.join(OUT, NAME + ".kicad_sch")
    fab = os.path.join(OUT, "fab")
    tmp = os.path.join(OUT, "build", "gerber")
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp, exist_ok=True)
    os.makedirs(fab, exist_ok=True)
    layers = "F.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts"

    def run(*args):
        subprocess.run([cli, *args], check=True, capture_output=True)

    run(
        "pcb",
        "export",
        "gerbers",
        "--layers",
        layers,
        "--subtract-soldermask",
        "--check-zones",
        "-o",
        tmp + os.sep,
        pcb,
    )
    run(
        "pcb",
        "export",
        "drill",
        "--format",
        "excellon",
        "--excellon-separate-th",
        "--generate-map",
        "--map-format",
        "gerberx2",
        "-o",
        tmp + os.sep,
        pcb,
    )
    with zipfile.ZipFile(os.path.join(fab, NAME + "_gerber.zip"), "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(os.listdir(tmp)):
            z.write(os.path.join(tmp, f), f)
    run(
        "sch",
        "export",
        "bom",
        "--fields",
        "Reference,Value,Footprint,LCSC,Note,${QUANTITY}",
        "--labels",
        "Designator,Value,Footprint,LCSC,Note,Qty",
        "--group-by",
        "Value,Footprint,Note",
        "-o",
        os.path.join(fab, NAME + "_bom.csv"),
        sch,
    )
    run(
        "pcb",
        "export",
        "pos",
        "--side",
        "front",
        "--format",
        "csv",
        "--units",
        "mm",
        "--exclude-dnp",
        "-o",
        os.path.join(fab, NAME + "_cpl.csv"),
        pcb,
    )
    run("sch", "export", "pdf", "-o", os.path.join(fab, NAME + "_schaltplan.pdf"), sch)
    run(
        "pcb",
        "export",
        "pdf",
        "--layers",
        "F.Cu,F.Silkscreen,Edge.Cuts",
        "--mode-single",
        "-o",
        os.path.join(fab, NAME + "_top.pdf"),
        pcb,
    )
    run(
        "pcb",
        "export",
        "pdf",
        "--layers",
        "B.Cu,B.Silkscreen,Edge.Cuts",
        "--mode-single",
        "--mirror",
        "-o",
        os.path.join(fab, NAME + "_bottom.pdf"),
        pcb,
    )
    run(
        "pcb",
        "export",
        "step",
        "--subst-models",
        "--force",
        "-o",
        os.path.join(fab, NAME + ".step"),
        pcb,
    )
    print("Fertigungsdaten:", fab)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument(
        "--no-route", action="store_true", help="nur Schaltplan und unverlegte Platine erzeugen"
    )
    ap.add_argument(
        "--sch-only", action="store_true", help="nur den Schaltplan neu erzeugen (Platine bleibt)"
    )
    ap.add_argument(
        "--fab-only",
        action="store_true",
        help="nur Fertigungsdaten aus der vorhandenen Platine exportieren",
    )
    args = ap.parse_args()
    if args.fab_only:
        export_fab()
        return
    if args.sch_only:
        build_schematic()
        return
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, NAME + ".kicad_pcb")
    write_project_libs()
    sym_uuids = build_schematic()
    write_project()
    path = build_board(sym_uuids)
    if not args.no_route:
        if not os.path.exists(FREEROUTING):
            raise SystemExit(f"Freerouting nicht gefunden: {FREEROUTING}")
        # Freerouting is not deterministic: retry until every connection is made
        unrouted = os.path.join(OUT, NAME + ".unrouted.kicad_pcb")
        shutil.copy(path, unrouted)
        best = None
        for attempt in range(1, int(os.environ.get("ROUTE_ATTEMPTS", "6")) + 1):
            shutil.copy(unrouted, path)
            left = route(path, variant=attempt - 1)
            print(f"Versuch {attempt}: {left} offene Verbindungen")
            if best is None or left < best[0]:
                with open(path, encoding="utf-8") as f:
                    best = (left, f.read())
            if left == 0:
                break
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(best[1])
        os.remove(unrouted)
        export_fab()
    print("fertig:", path)


if __name__ == "__main__":
    main()
