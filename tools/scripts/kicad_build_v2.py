r"""Build the KiCad project of hardware V2 in docs/hardware/v2/kicad/ (Task_32 ff.).

Single source of the V2 schematic (and, from Task_33, the board). V1 stays untouched: this
script reuses the helpers of kicad_build.py but writes only below docs/hardware/v2/kicad/.

    & "C:\Program Files\KiCad\10.0\bin\python.exe" tools\scripts\kicad_build_v2.py --sch-only

Footprints of the JLCPCB parts come from tools/scripts/easyeda_import.py (DictulaV2.pretty).
Check: `uv run pytest tests/tools/test_kicad_v2.py`.

Datasheet values used here (Task_32 notes): BQ25185 SLUSF65B (ICHG = 300 V / RISET,
RILIM/VSET 18 k = 4.2 V / 500 mA, TS/MR 10 k to GND without NTC, STAT1/2 open drain,
STAT2 LOW = charging, STAT1 LOW = fault), IM73D122 (L/R = GND drives on the falling edge,
100 nF at VDD), CSNP32GCR01 SPI mode (pin 2 CS, 3 SCLK, 5 DI, 6 DO; pull-ups on all data
lines, 2.2 uF at VCC), ESP32-C6-MINI-1 v1.5 (pin table, straps GPIO8/9/15, MTMS/MTDI).
"""

# ruff: noqa: E501  (netlist and notes are data; long lines stay readable)
import argparse
import json
import math
import os
import re
import shutil
import subprocess
import sys
import uuid

sys.path.insert(0, os.path.dirname(__file__))
import kicad_build as kb  # noqa: E402
import kicad_sexpr as S  # noqa: E402
from kicad_sexpr import Q  # noqa: E402

ROOT = kb.ROOT
OUT = os.path.join(ROOT, "docs", "hardware", "v2", "kicad")
NAME = "dictula_v2"
LIB = "DictulaV2"
NS = uuid.UUID("3b6f0d2e-6a51-4c1e-9d7a-5f0e2c9b8a41")

# kicad_build's helpers read these module globals
kb.OUT = OUT
kb.NAME = NAME
kb.NS = NS
uid = kb.uid

R0402 = "Resistor_SMD:R_0402_1005Metric"
C0402 = "Capacitor_SMD:C_0402_1005Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
TP = "TestPoint:TestPoint_Pad_D1.0mm"
NC = None

# LCSC numbers (JLCPCB), checked 2026-12-15 (jlcsearch mirror); "basic" = no extended fee
LCSC = {
    "100nF": "C1525",
    "1uF": "C52923",  # 25 V X5R 0402
    "10uF": "C15525",  # 6.3 V X5R 0402
    "10uF/25V": "C96446",  # 0603
    "4.7uF": "C23733",
    "10nF": "C15195",
    "18pF": "C1549",
    "10k": "C25744",
    "100k": "C25741",
    "1M": "C26083",
    "5.1k": "C25905",
    "4.7k": "C25900",
    "18k": "C25810",  # 0603 basic (0402 18 k not stocked as basic)
    "47k": "C25792",
    "100R": "C25076",
    "470R": "C25117",
    "330R": "C25104",
    "200R": "C25087",
    "0R": "C17168",
}


R0603 = "Resistor_SMD:R_0603_1608Metric"


def R(value, a, b, note=None, dnp=False):
    extra = {"LCSC": LCSC[value]}
    if note:
        extra["Note"] = note
    if dnp:
        extra["DNP"] = "yes"
    shown = value[:-1] if value.endswith("R") else value  # "470R" -> "470", "0R" -> "0"
    return ("Device:R", shown, R0603 if value == "18k" else R0402, {"1": a, "2": b}, extra)


def C(value, a, b, fp=C0402, note=None):
    extra = {"LCSC": LCSC[value]}
    if note:
        extra["Note"] = note
    return ("Device:C", value.split("/")[0], fp, {"1": a, "2": b}, extra)


def TPT(net, label):
    return ("Connector:TestPoint", label, TP, {"1": net}, {"Note": "Testpad, nicht bestückt"})


# ---------------------------------------------------------------------------
# Netlist
# ---------------------------------------------------------------------------

GND_PINS = ("1", "2", "11", "14", *[str(n) for n in range(36, 54)])

# Module pin -> net (also the reference for tests and docs/hardware/v2/README.md)
U1_PINS = {
    **dict.fromkeys(GND_PINS, "GND"),
    "3": "3V3",
    "8": "EN",
    "5": "BTN",  # IO2, LP GPIO (wake)
    "6": "VSYS_SENSE",  # IO3, ADC1_CH3
    "9": "CHG_STAT",  # IO4 (MTMS strap, SDIO edge only), BQ25185 STAT2
    "10": "MOTOR_EN",  # IO5 (MTDI strap, SDIO edge only), gate pull-down
    "12": "XTAL32_P",  # IO0
    "13": "XTAL32_N",  # IO1
    "15": "PDM_CLK",  # IO6
    "16": "PDM_DAT",  # IO7
    "17": "USB_DN",  # IO12
    "18": "USB_DP",  # IO13
    "19": "SD_PWR_EN",  # IO14
    "20": "PDM_DAT2",  # IO15 (strap JTAG source, floating by default; ignored with default eFuses) - option for mic 2
    "22": "CHG_FAULT",  # IO8 (strap: pulled up), BQ25185 STAT1
    "23": "BOOT",  # IO9 (strap: pulled up, button pad to GND = download)
    "24": "SD_CS",  # IO18
    "25": "SD_CLK",  # IO19
    "26": "SD_MOSI",  # IO20
    "27": "SD_MISO",  # IO21
    "28": "LED_R",  # IO22
    "29": "LED_G",  # IO23
    "30": "LED_B",  # IO17 / U0RXD
    "31": "UART_TX",  # IO16 / U0TXD, ROM log: test pad only
    **dict.fromkeys(("4", "7", "21", "32", "33", "34", "35"), NC),
}

# ref: (lib_id, value, footprint, {pin: net}, extra fields)
PARTS = {
    "U1": (
        "RF_Module:ESP32-C6-MINI-1",
        "ESP32-C6-MINI-1-N4",
        f"{LIB}:ESP32-C6-MINI-1",
        U1_PINS,
        {"LCSC": "C5736265"},
    ),
    "C1": C("10uF", "3V3", "GND"),
    "C2": C("10uF", "3V3", "GND", note="Puffer direkt am Modulpin 3V3 (Layout-Review F1)"),
    "R1": R("10k", "3V3", "EN"),
    "C3": C("1uF", "EN", "GND", note="EN-Verzögerung (RC 10 ms)"),
    "R2": R("10k", "3V3", "BOOT", note="Strap GPIO9 = 1 (SPI-Boot)"),
    "Y1": (
        "Device:Crystal",
        "32.768kHz",
        f"{LIB}:Crystal_SC-32S_3.2x1.5",
        {"1": "XTAL32_P", "2": "XTAL32_N"},
        {"LCSC": "C97606", "Note": "CL 12,5 pF"},
    ),
    "C4": C(
        "18pF",
        "XTAL32_P",
        "GND",
        note="Lastkapazität, beim Bring-up gegen die RTC-Abweichung prüfen",
    ),
    "C5": C(
        "18pF",
        "XTAL32_N",
        "GND",
        note="Lastkapazität, beim Bring-up gegen die RTC-Abweichung prüfen",
    ),
    # USB
    "J1": (
        f"{LIB}:USB_C_16P",
        "TYPE-C 16P CB0.8",
        f"{LIB}:USB_C_16P_CB0.8",
        {
            "A1B12": "GND",
            "B1A12": "GND",
            "A4B9": "VBUS",
            "B4A9": "VBUS",
            "A5": "CC1",
            "B5": "CC2",
            "A6": "USB_DP",
            "B6": "USB_DP",
            "A7": "USB_DN",
            "B7": "USB_DN",
            "A8": NC,
            "B8": NC,
            "0": "GND",
        },
        {
            "LCSC": "C2906289",
            "Note": "versenkt (Platinenausschnitt 9,25 x 6,5 mm), Schirmbeine THT",
        },
    ),
    "R3": R("5.1k", "CC1", "GND"),
    "R4": R("5.1k", "CC2", "GND"),
    "U2": (
        f"{LIB}:USBLC6-2P6",
        "USBLC6-2P6",
        f"{LIB}:USBLC6-2P6_SOT666",
        {"1": "USB_DP", "6": "USB_DP", "3": "USB_DN", "4": "USB_DN", "2": "GND", "5": "VBUS"},
        {"LCSC": "C15999"},
    ),
    # Charger (BQ25185) and 3.3 V
    "U3": (
        f"{LIB}:BQ25185",
        "BQ25185DLHR",
        f"{LIB}:BQ25185DLH_WSON10",
        {
            "10": "VBUS",
            "1": "SYS",
            "2": "BAT",
            "5": "GND",
            "11": "GND",
            "4": "GND",
            "8": "ISET",
            "7": "ILIM",
            "6": "TS_MR",
            "9": "CHG_FAULT",
            "3": "CHG_STAT",
        },
        {"LCSC": "C19725033", "Note": "CE an GND: Laden immer frei"},
    ),
    "C6": C("10uF/25V", "VBUS", "GND", fp=C0603, note="IN, 25 V"),
    "C7": C("10uF/25V", "SYS", "GND", fp=C0603, note="SYS, 25 V"),
    "C8": C("1uF", "BAT", "GND", note="BAT"),
    "R5": R("4.7k", "ISET", "GND", note="ICHG = 300 V / 4,7 k = 64 mA (0,4 C bei 150 mAh)"),
    "R6": R("18k", "ILIM", "GND", note="4,2 V / 500 mA (Tabelle 6-1)"),
    "R7": R(
        "10k",
        "TS_MR",
        "GND",
        note="TS ohne NTC; Testpad MR: 10 s an GND mit USB, dann USB ab = Lagermodus",
    ),
    "R8": R("10k", "3V3", "CHG_STAT", note="STAT2 LOW = lädt"),
    "R9": R("10k", "3V3", "CHG_FAULT", note="STAT1 LOW = Fehler; zugleich Strap GPIO8 = 1"),
    "U4": (
        f"{LIB}:RT9080",
        "RT9080-33GJ5",
        f"{LIB}:RT9080_TSOT23-5",
        {"1": "SYS", "3": "SYS", "2": "GND", "5": "3V3", "4": NC},
        {"LCSC": "C841192"},
    ),
    "C9": C("1uF", "SYS", "GND", note="LDO-Eingang"),
    "R10": R("1M", "SYS", "VSYS_SENSE", note="Akkumessung an SYS (Teiler 1:2)"),
    "R11": R("1M", "VSYS_SENSE", "GND"),
    "C10": C("100nF", "VSYS_SENSE", "GND"),
    "BT1": (
        "Connector:TestPoint",
        "BAT+",
        "TestPoint:TestPoint_Pad_1.5x1.5mm",
        {"1": "BAT"},
        {"Note": "Lötpad Akku +"},
    ),
    "BT2": (
        "Connector:TestPoint",
        "BAT-",
        "TestPoint:TestPoint_Pad_1.5x1.5mm",
        {"1": "GND"},
        {"Note": "Lötpad Akku -"},
    ),
    # Microphones (PDM, both on one data line; mic 2 optionally on its own line)
    "MK1": (
        f"{LIB}:IM73D122",
        "IM73D122V01",
        f"{LIB}:IM73D122V01",
        {"1": "PDM_DAT", "2": "3V3", "3": "PDM_CLK", "4": "GND", "5": "GND"},
        {"LCSC": "C5563886", "Note": "links: L/R = GND, Daten an fallender Flanke"},
    ),
    "MK2": (
        f"{LIB}:IM73D122",
        "IM73D122V01",
        f"{LIB}:IM73D122V01",
        {"1": "MK2_DAT", "2": "3V3", "3": "PDM_CLK", "4": "3V3", "5": "GND"},
        {"LCSC": "C5563886", "Note": "rechts: L/R = VDD, Daten an steigender Flanke"},
    ),
    "C11": C("1uF", "3V3", "GND", note="an MK1 VDD (Datenblatt: 1 uF)"),
    "C12": C("1uF", "3V3", "GND", note="an MK2 VDD (Datenblatt: 1 uF)"),
    "R12": R("0R", "MK2_DAT", "PDM_DAT", note="Stereo auf einer Leitung (Standard)"),
    "R13": R(
        "0R",
        "MK2_DAT",
        "PDM_DAT2",
        note="Rückfall K1: eigene Leitung an GPIO15 (dann R12 entfernen)",
        dnp=True,
    ),
    # SD-NAND with load switch
    "U5": (
        f"{LIB}:SDNAND",
        "CSNP32GCR01-BOW",
        f"{LIB}:SDNAND_LGA8_6.2x8",
        {
            "8": "SD_VCC",
            "4": "GND",
            "2": "SD_CS",
            "3": "SD_CLK",
            "5": "SD_MOSI",
            "6": "SD_MISO",
            "1": "SD_RSV",
            "7": "SD_RSV",
            "9": NC,
        },
        {
            "LCSC": "C5440134",
            "Note": "SPI-Modus; Alternative SLC MKDV4GIL-AST (C26159626), gleicher Footprint",
        },
    ),
    "Q1": (
        f"{LIB}:PMOS_GSD",
        "AO3401A",
        f"{LIB}:SOT-23_AO3401A",
        {"1": "SD_GATE", "2": "3V3", "3": "SD_VCC"},
        {"LCSC": "C15127", "Note": "Lastschalter SD-NAND"},
    ),
    "R14": R("100k", "3V3", "SD_GATE", note="aus im Reset"),
    "R15": R("10k", "SD_PWR_EN", "SD_GATE", note="mit C13: Sanftanlauf ~1 ms"),
    "C13": C(
        "100nF", "3V3", "SD_GATE", note="Gate-RC 10 k x 100 nF: SD_VCC steigt in ~1 ms (Review R1)"
    ),
    "R25": R("10k", "SD_VCC", "GND", note="Entladung nach dem Abschalten (Review R2)"),
    "C14": C("4.7uF", "SD_VCC", "GND"),
    "C15": C("100nF", "SD_VCC", "GND"),
    "R16": R("47k", "SD_VCC", "SD_CS"),
    "R17": R("47k", "SD_VCC", "SD_MOSI"),
    "R18": R("47k", "SD_VCC", "SD_MISO"),
    "R19": R("47k", "SD_VCC", "SD_RSV", note="DAT1 und DAT2 gemeinsam"),
    # RGB LED (front side), button, vibration motor
    "D1": (
        f"{LIB}:LED_RGB_CA",
        "XL-1615RGBC-RF",
        f"{LIB}:LED_RGB_XL-1615RGBC-RF",
        {"2": "3V3", "1": "LED_RK", "3": "LED_GK", "4": "LED_BK"},
        {"LCSC": "C965840", "Note": "Front (B.Cu), gemeinsame Anode"},
    ),
    "R20": R("470R", "LED_RK", "LED_R"),
    "R21": R("330R", "LED_GK", "LED_G"),
    "R22": R("200R", "LED_BK", "LED_B"),
    "SW1": (
        f"{LIB}:SW_EVPAKE31A",
        "EVPAKE31A",
        f"{LIB}:SW_EVPAKE31A",
        {"1": "BTN", "3": "BTN", "2": "GND", "4": "GND", "5": "GND"},
        {"LCSC": "C569760", "Note": "seitlich betätigt, rechte Kante"},
    ),
    # Coin motor LCM0720A3134F (C2895081, 7 x 2.1 mm, 3 V, leads): the SMD ERM is 4.6 mm high and
    # does not fit under the battery (3.0 mm). Glued under the battery, leads soldered by hand.
    "MT1": (
        "Connector:TestPoint",
        "MOT+",
        "TestPoint:TestPoint_Pad_1.0x1.0mm",
        {"1": "SYS"},
        {"Note": "Lötpad Motor + (rot), Münzmotor LCM0720A3134F C2895081 separat bestellen"},
    ),
    "MT2": (
        "Connector:TestPoint",
        "MOT-",
        "TestPoint:TestPoint_Pad_1.0x1.0mm",
        {"1": "MOT_N"},
        {"Note": "Lötpad Motor - (blau), Münzmotor LCM0720A3134F C2895081 separat bestellen"},
    ),
    "Q2": (
        f"{LIB}:NMOS_GSD",
        "AO3400A",
        f"{LIB}:SOT-23_AO3400A",
        {"1": "MOT_G", "2": "GND", "3": "MOT_N"},
        {"LCSC": "C20917"},
    ),
    "R23": R("100R", "MOTOR_EN", "MOT_G"),
    "R24": R("100k", "MOT_G", "GND", note="Motor aus im Reset"),
    "D2": (
        "Device:D_Schottky",
        "1N5819WS",
        f"{LIB}:D_SOD-323_1N5819WS",
        {"1": "SYS", "2": "MOT_N"},
        {"LCSC": "C191023", "Note": "Freilauf"},
    ),
    # Test pads
    "TP1": TPT("3V3", "3V3"),
    "TP2": TPT("GND", "GND"),
    "TP3": TPT("SYS", "SYS"),
    "TP4": TPT("VBUS", "VBUS"),
    "TP5": TPT("EN", "EN"),
    "TP6": TPT("BOOT", "BOOT"),
    "TP7": TPT("UART_TX", "TX"),
    "TP8": TPT("PDM_CLK", "PDM_CLK"),
    "TP9": TPT("PDM_DAT", "PDM_DAT"),
    "TP10": TPT("TS_MR", "MR"),
}

BOARD_ONLY = {r for r in PARTS if r.startswith(("TP", "BT", "MT"))}
DNP = {r for r, p in PARTS.items() if p[4].get("DNP") == "yes"}
PWR_FLAGS = ["GND", "VBUS", "BAT", "SD_VCC"]

# ---------------------------------------------------------------------------
# Symbols (project library DictulaV2)
# ---------------------------------------------------------------------------


def sprop(key, value, x=0.0, y=0.0, hidden=False):
    """Symbol property in the KiCad 10 library form (hide on the property, not in effects:
    an effects-level hide is read differently by library and schematic -> ERC lib_symbol_mismatch)."""
    p = [
        "property",
        Q(key),
        Q(value),
        ["at", x, y, 0],
        ["show_name", "no"],
        ["do_not_autoplace", "no"],
    ]
    if hidden:
        p.append(["hide", "yes"])
    return p + [["effects", ["font", ["size", 1.27, 1.27]]]]


def box_symbol(name, left, right, ref="U", descr="", top=(), bottom=(), width=15.24):
    """Rectangle symbol: pins as (number, name, type)."""
    rows = max(len(left), len(right), 1)
    half = width / 2
    h_top = 2.54 * ((rows + 1) // 2) + 2.54
    pins = []
    for i, (num, nm, kind) in enumerate(left):
        pins.append(kb.pin(kind, -half - 2.54, h_top - 2.54 * (i + 1), 0, nm, num))
    for i, (num, nm, kind) in enumerate(right):
        pins.append(kb.pin(kind, half + 2.54, h_top - 2.54 * (i + 1), 180, nm, num))
    bottom_y = h_top - 2.54 * (rows + 1)
    for i, (num, nm, kind) in enumerate(bottom):
        pins.append(
            kb.pin(kind, -2.54 * (len(bottom) - 1) / 2 + 2.54 * i, bottom_y - 2.54, 90, nm, num)
        )
    for i, (num, nm, kind) in enumerate(top):
        pins.append(kb.pin(kind, -2.54 * (len(top) - 1) / 2 + 2.54 * i, h_top + 2.54, 270, nm, num))
    rect = [
        "rectangle",
        ["start", -half, h_top],
        ["end", half, bottom_y],
        ["stroke", ["width", 0.254], ["type", "default"]],
        ["fill", ["type", "background"]],
    ]
    return [
        "symbol",
        Q(name),
        ["pin_names", ["offset", 0]],
        ["exclude_from_sim", "no"],
        ["in_bom", "yes"],
        ["on_board", "yes"],
        ["in_pos_files", "yes"],
        ["duplicate_pin_numbers_are_jumpers", "no"],
        sprop("Reference", ref, 0, h_top + 1.27),
        sprop("Value", name, 0, bottom_y - 1.27),
        sprop("Footprint", "", 0, 0, True),
        sprop("Datasheet", "", 0, 0, True),  # "~" is read differently by lib and schematic
        sprop("Description", descr, 0, 0, True),
        sprop("ki_keywords", name, 0, 0, True),
        ["symbol", Q(name + "_0_1"), rect],
        ["symbol", Q(name + "_1_1"), *pins],
        ["embedded_fonts", "no"],
    ]


def project_symbols():
    P, IN, B, W, PO, NCP = (
        "passive",
        "input",
        "bidirectional",
        "power_in",
        "power_out",
        "no_connect",
    )
    return {
        "USB_C_16P": box_symbol(
            "USB_C_16P",
            [
                ("A4B9", "VBUS", P),
                ("B4A9", "VBUS", P),
                ("A5", "CC1", B),
                ("B5", "CC2", B),
                ("A6", "D+", B),
                ("B6", "D+", B),
                ("A7", "D-", B),
                ("B7", "D-", B),
            ],
            [
                ("A8", "SBU1", B),
                ("B8", "SBU2", B),
                ("A1B12", "GND", P),
                ("B1A12", "GND", P),
                ("0", "SHIELD", P),
            ],
            "J",
            "USB-C 16P, versenkt (CB0.8)",
            width=12.7,
        ),
        "USBLC6-2P6": box_symbol(
            "USBLC6-2P6",
            [("1", "I/O1", P), ("3", "I/O2", P), ("5", "VBUS", P)],
            [("6", "I/O1", P), ("4", "I/O2", P), ("2", "GND", P)],
            "U",
            "USB ESD protection",
        ),
        "BQ25185": box_symbol(
            "BQ25185",
            [
                ("10", "IN", W),
                ("4", "~{CE}", IN),
                ("8", "ISET", P),
                ("7", "ILIM/VSET", P),
                ("6", "TS/MR", P),
            ],
            [
                ("1", "SYS", PO),
                ("2", "BAT", P),
                ("9", "STAT1", "open_collector"),
                ("3", "STAT2", "open_collector"),
                ("5", "GND", W),
                ("11", "EP", P),
            ],
            "U",
            "1-cell linear charger with power path",
            width=17.78,
        ),
        "RT9080": box_symbol(
            "RT9080",
            [("1", "VIN", W), ("3", "EN", IN), ("4", "NC", NCP)],
            [("5", "VOUT", PO), ("2", "GND", W)],
            "U",
            "LDO 3.3 V 600 mA, Iq 2 uA",
        ),
        "IM73D122": box_symbol(
            "IM73D122",
            [("2", "VDD", W), ("3", "CLK", IN), ("4", "L/R", IN)],
            [("1", "DATA", "tri_state"), ("5", "GND", W)],
            "MK",
            "PDM MEMS microphone, bottom port",
        ),
        "SDNAND": box_symbol(
            "SDNAND",
            [("8", "VCC", W), ("2", "CS/DAT3", IN), ("3", "SCLK", IN), ("5", "DI/CMD", IN)],
            [
                ("6", "DO/DAT0", "tri_state"),
                ("1", "DAT2", P),
                ("7", "DAT1", P),
                ("4", "VSS", W),
                ("9", "NC", NCP),
            ],
            "U",
            "SD-NAND, SPI mode",
        ),
        "PMOS_GSD": box_symbol(
            "PMOS_GSD",
            [("1", "G", IN)],
            [("2", "S", P), ("3", "D", P)],
            "Q",
            "P-MOSFET SOT-23 (1 G, 2 S, 3 D)",
            width=7.62,
        ),
        "NMOS_GSD": box_symbol(
            "NMOS_GSD",
            [("1", "G", IN)],
            [("3", "D", P), ("2", "S", P)],
            "Q",
            "N-MOSFET SOT-23 (1 G, 2 S, 3 D)",
            width=7.62,
        ),
        "LED_RGB_CA": box_symbol(
            "LED_RGB_CA",
            [("2", "A", P)],
            [("1", "R", P), ("3", "G", P), ("4", "B", P)],
            "D",
            "RGB LED, common anode",
            width=7.62,
        ),
        "SW_EVPAKE31A": box_symbol(
            "SW_EVPAKE31A",
            [("1", "A", P), ("3", "A'", P)],
            [("2", "B", P), ("4", "MECH", P), ("5", "MECH", P)],
            "SW",
            "Side-actuated tact switch",
            width=7.62,
        ),
    }


_PROJECT = None


def get_symbol(lib_id):
    global _PROJECT
    lib, name = lib_id.split(":")
    if lib == LIB:
        if _PROJECT is None:
            _PROJECT = project_symbols()
        return kb._copy(_PROJECT[name])
    return kb.flatten(lib, name)


kb.get_symbol = get_symbol


def write_project_libs():
    lib = [
        "kicad_symbol_lib",
        ["version", "20251024"],
        ["generator", Q("dictula_kicad_build_v2")],
        ["generator_version", Q("10.0")],
    ]
    lib += list(project_symbols().values())
    with open(os.path.join(OUT, LIB + ".kicad_sym"), "w", encoding="utf-8", newline="\n") as f:
        f.write(S.dump(lib) + "\n")
    # ESP32-C6-MINI-1 from the KiCad library: courtyard = module body (the library courtyard
    # includes Espressif's 15 mm antenna clearance), keepout = antenna part of the module.
    with open(
        os.path.join(kb.FPDIR, "RF_Module.pretty", "ESP32-C6-MINI-1.kicad_mod"), encoding="utf-8"
    ) as f:
        fp = S.parse(f.read())[0]
    fp[:] = [
        it
        for it in fp
        if not (
            isinstance(it, list) and it[0] == "fp_line" and S.child(it, "layer")[1] == "F.CrtYd"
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
            ["uuid", Q(uid("fp", "c6mini", "crtyd"))],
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
    for item in fp:
        if isinstance(item, list) and item[0] == "descr":
            item[1] = Q(
                "ESP32-C6-MINI-1 (13.2 x 16.6 mm), KiCad library land pattern; courtyard = module body, keepout = antenna area"
            )
    with open(
        os.path.join(OUT, LIB + ".pretty", "ESP32-C6-MINI-1.kicad_mod"),
        "w",
        encoding="utf-8",
        newline="\n",
    ) as f:
        f.write(S.dump(fp) + "\n")
    with open(os.path.join(OUT, "sym-lib-table"), "w", encoding="utf-8", newline="\n") as f:
        f.write(
            f'(sym_lib_table\n\t(version 7)\n\t(lib (name "{LIB}")(type "KiCad")(uri "${{KIPRJMOD}}/{LIB}.kicad_sym")(options "")(descr "Dictula V2 project symbols"))\n)\n'
        )
    with open(os.path.join(OUT, "fp-lib-table"), "w", encoding="utf-8", newline="\n") as f:
        f.write(
            f'(fp_lib_table\n\t(version 7)\n\t(lib (name "{LIB}")(type "KiCad")(uri "${{KIPRJMOD}}/{LIB}.pretty")(options "")(descr "Dictula V2 footprints (JLCPCB/EasyEDA, converted)"))\n)\n'
        )


# ---------------------------------------------------------------------------
# Schematic
# ---------------------------------------------------------------------------

# (title, x, y, width, [refs], note)
GROUPS = [
    (
        "usb",
        20,
        30,
        120,
        ["J1", "U2", "R3", "R4"],
        "USB-C (versenkt) mit ESD-Schutz USBLC6-2P6, CC1/CC2 je 5,1 k (Sink). D+/D- an GPIO13/12 (USB-Serial-JTAG: Konsole, Flashen).",
    ),
    (
        "power",
        20,
        105,
        120,
        [
            "U3",
            "R5",
            "R6",
            "R7",
            "R8",
            "R9",
            "C6",
            "C7",
            "C8",
            "BT1",
            "BT2",
            "U4",
            "C9",
            "R10",
            "R11",
            "C10",
        ],
        "Lader BQ25185: 64 mA, 4,2 V, 500 mA Eingang; SYS 4,5 V mit USB, sonst = Akku. CE an GND. STAT2 (lädt) an GPIO4, STAT1 (Fehler) an GPIO8.\n"
        "TS/MR mit 10 k an GND (kein NTC). Lagermodus: Testpad MR mit USB 10 s an GND, dann USB ab; Aufwecken nur per USB. 3,3 V: RT9080 (Iq 2 uA) an SYS.",
    ),
    (
        "mcu",
        20,
        200,
        120,
        ["U1", "C1", "C2", "R1", "C3", "R2", "Y1", "C4", "C5"],
        "ESP32-C6-MINI-1-N4. Straps: GPIO9 10 k hoch (BOOT-Testpad an GND = Download), GPIO8 10 k hoch (R9), GPIO15 floatend (wirkt nur mit gebrannten JTAG-eFuses), GPIO4/5 (MTMS/MTDI) nur SDIO-Flanken.\n"
        "32-kHz-Quarz an GPIO0/1 (Light Sleep mit BLE). Taster an GPIO2 (LP-GPIO, weckt aus Light und Deep Sleep), Akkumessung GPIO3 (ADC1_CH3).",
    ),
    (
        "audio",
        150,
        30,
        120,
        ["MK1", "MK2", "C11", "C12", "R12", "R13"],
        "2x IM73D122 (PDM, Bottom-Port, Schallloch 0,8 mm in der Platine). Takt GPIO6, Daten GPIO7: MK1 L/R = GND (fallende Flanke), MK2 L/R = VDD (steigende Flanke).\n"
        "Rückfall K1: R12 entfernen, R13 bestücken -> MK2 an GPIO15.",
    ),
    (
        "storage",
        150,
        105,
        120,
        ["U5", "Q1", "R14", "R15", "C13", "C14", "C15", "R16", "R17", "R18", "R19", "R25"],
        "SD-NAND 4 GB über SPI: CS GPIO18, CLK GPIO19, MOSI GPIO20, MISO GPIO21. Lastschalter AO3401A an GPIO14 (LOW = an), Pull-ups an SD_VCC.\n"
        "Vor dem Abschalten alle SD-Leitungen der MCU hochohmig oder LOW setzen (sonst Rückspeisung über die Leitungen).",
    ),
    (
        "ui",
        280,
        30,
        120,
        ["D1", "R20", "R21", "R22", "SW1", "MT1", "MT2", "Q2", "R23", "R24", "D2"],
        "RGB-LED (Front, gemeinsame Anode) an GPIO22/23/17, LEDC-PWM, aktiv LOW. Taster an GPIO2 gegen GND (interner Pull-up).\n"
        "Münzmotor LCM0720A3134F (C2895081, 3 V, Litzen an MT1/MT2) an SYS, Low-Side AO3400A an GPIO5 (100 k Pulldown), Freilaufdiode; PWM-Tastgrad 3,0 V / V_SYS.",
    ),
    (
        "testpads",
        280,
        200,
        120,
        [f"TP{i}" for i in range(1, 11)],
        "Testpads: 3V3, GND, SYS, VBUS, EN, BOOT, UART-TX (ROM-Log), PDM-Takt/-Daten, MR (Lagermodus).",
    ),
]


def sym_extent(sym_def):
    pins = kb.symbol_pins(sym_def).values()
    xs = [p[0] for p in pins] or [0]
    ys = [p[1] for p in pins] or [0]
    return min(xs), max(xs), min(ys), max(ys)


def build_schematic():
    root = uid("root")
    lib_ids = sorted({p[0] for p in PARTS.values()} | {"power:PWR_FLAG"})
    defs = {lid: get_symbol(lid) for lid in lib_ids}
    lib_block = ["lib_symbols"]
    for lid in lib_ids:
        d = kb._copy(defs[lid])
        d[1] = Q(lid)
        lib_block.append(d)
    items, sym_uuids = [], {}
    kb.BOARD_ONLY = BOARD_ONLY
    for title, gx, gy, gw, members, note in GROUPS:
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
        cx, cy, row_h = gx, gy, 0.0
        for ref in members:
            lib_id, value, fpn, nets, fields = PARTS[ref]
            x0, x1, y0, y1 = sym_extent(defs[lib_id])
            w = (x1 - x0) + 30.48  # room for labels on both sides
            h = (y1 - y0) + 12.7
            if cx + w > gx + gw and cx > gx:
                cx, cy, row_h = gx, cy + row_h, 0.0
            x = round((cx - x0 + 15.24) / 2.54) * 2.54
            y = round((cy + y1 + 5.08) / 2.54) * 2.54
            node, su = kb.placed_symbol(
                ref,
                lib_id,
                value,
                fpn,
                x,
                y,
                {k: v for k, v in fields.items() if k != "DNP"},
                root,
                defs[lib_id],
            )
            if ref in DNP:
                node[:] = [
                    ["dnp", "yes"] if isinstance(n, list) and n[0] == "dnp" else n for n in node
                ]
            sym_uuids[ref] = su
            items.append(node)
            seen = set()
            for num, (px, py, pang) in kb.symbol_pins(defs[lib_id]).items():
                ax, ay = round(x + px, 2), round(y - py, 2)
                net = nets.get(num, "MISSING")
                if (ax, ay) in seen:
                    continue
                seen.add((ax, ay))
                if net is NC:
                    items.append(["no_connect", ["at", ax, ay], ["uuid", Q(uid("nc", ref, num))]])
                else:
                    items.append(kb.label(net, ax, ay, pang))
            cx += w
            row_h = max(row_h, h)
        items.append(
            [
                "text",
                Q(note),
                ["exclude_from_sim", "no"],
                ["at", gx, cy + row_h + 2.54, 0],
                ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "top"]],
                ["uuid", Q(uid("note", title))],
            ]
        )
    for i, net in enumerate(PWR_FLAGS):
        x, y = 152.4 + 12.7 * i, 269.24
        node, _ = kb.placed_symbol(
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
        items.append(kb.label(net, x, y, 90))
    items.append(
        [
            "text",
            Q(
                "Hardware V2 (Task_32, 2026-12-15). Erzeugt von tools/scripts/kicad_build_v2.py - Änderungen dort vornehmen, nicht hier.\n"
                "Footprints der JLCPCB-Teile: tools/scripts/easyeda_import.py. Werte und Datenblatt-Quellen: docs/hardware/v2/README.md."
            ),
            ["exclude_from_sim", "no"],
            ["at", 20, 285, 0],
            ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "bottom"]],
            ["uuid", Q(uid("note", "herkunft"))],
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
            ["title", Q("Dictula - Hardware V2")],
            ["date", Q("2026-12-15")],
            ["rev", Q("V2.0")],
            [
                "comment",
                1,
                Q(
                    "ESP32-C6-MINI-1; 2x PDM IM73D122; SD-NAND 4 GB; BQ25185 + RT9080; RGB-LED; ERM-Motor"
                ),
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


def write_project():
    kb.write_project()  # writes OUT/NAME.kicad_pro with the V1 rules (JLCPCB 2 layers)
    path = os.path.join(OUT, NAME + ".kicad_pro")
    with open(path, encoding="utf-8") as f:
        pro = json.load(f)
    rules = pro["board"]["design_settings"]["rules"]
    rules.update(
        min_clearance=0.127,
        min_track_width=0.127,
        min_via_diameter=0.45,
        min_through_hole_diameter=0.2,
        min_via_annular_width=0.075,  # JLCPCB 4 layers: 0.25 hole in 0.4 pad
    )
    pro["board"]["design_settings"]["track_widths"] = [0.0, 0.127, 0.2, 0.3]
    pro["board"]["design_settings"]["via_dimensions"] = [
        {"diameter": 0.0, "drill": 0.0},
        {"diameter": 0.45, "drill": 0.25},
    ]
    pro["board"]["design_settings"]["rule_severities"] = {
        "silk_overlap": "ignore",  # EasyEDA silk outlines of 0402 neighbours; silk is clipped at pads
        "silk_over_copper": "ignore",
        "silk_edge_clearance": "ignore",
        "nonmirrored_text_on_back_layer": "ignore",  # hidden designators only
        "text_height": "ignore",
    }
    classes = [c for c in pro["net_settings"]["classes"] if c["name"] != "GND"]
    power = next(c for c in classes if c["name"] == "Power")
    classes.append({**power, "name": "GND"})  # as on the board (apply_rules), review H11
    for cls in classes:
        cls.update(clearance=0.127, via_diameter=0.45, via_drill=0.25)
        cls["track_width"] = {"Default": 0.127, "Power": 0.15, "GND": 0.2}[cls["name"]]
    pro["net_settings"]["classes"] = classes
    pro["net_settings"]["netclass_patterns"] = [
        {"netclass": "GND" if p == "GND" else "Power", "pattern": p} for p in POWER_NETS
    ]
    pro["sheets"] = [[uid("root"), "Root"]]
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(pro, f, indent=2)


# ---------------------------------------------------------------------------
# Board (Task_33)
# Coordinates in mm on the battery side (F.Cu, KiCad top view): origin at the top-left corner,
# x to the right, y down. The front (B.Cu) is the mirror image: front x = 22 - x. Antenna end
# of the module at the top edge, USB-C at the bottom, button on the left edge here (= right edge
# seen from the front).
# ---------------------------------------------------------------------------

POWER_NETS = ("VBUS", "BAT", "SYS", "3V3", "SD_VCC", "GND", "MOT_N")
W, H = 22.0, 33.0
ORIGIN = 100.0
NOTCH = (W / 2 - 4.62, H - 6.53, W / 2 + 4.62, H)  # USB-C mid-mount cut-out (EasyEDA outline)
ANTENNA_Y = 5.6  # strip above the module pads: no copper but the module itself
MIC_HOLES = ((2.4, 7.5), (19.6, 7.5))

# ref: (x, y, rotation, side)
PLACE = {
    "U1": (11.0, 11.0, 0, "F"),
    "MK2": (2.4, 7.5 + 1.09, 180, "F"),
    "MK1": (19.6, 7.5 + 1.09, 180, "F"),
    # left column beside the module
    "C12": (1.15, 11.1, 0, "F"),
    "C2": (3.15, 11.1, 0, "F"),
    "SW1": (1.95, 15.4, 90, "F"),
    # right column beside the module
    "C11": (18.9, 11.1, 0, "F"),
    "C9": (18.9, 16.0, 0, "F"),
    "U4": (19.9, 13.5, 0, "F"),
    "C1": (20.85, 11.1, 0, "F"),
    "C10": (20.85, 16.0, 0, "F"),
    # below the module
    "Y1": (7.7, 18.3, 0, "F"),
    "C4": (6.0, 20.3, 90, "F"),
    "C5": (9.2, 20.3, 90, "F"),
    "U3": (3.1, 21.55, 0, "F"),
    "C6": (0.85, 19.5, 90, "F"),
    "R6": (4.3, 18.6, 0, "F"),
    "C7": (1.6, 24.3, 0, "F"),
    "C8": (4.1, 24.2, 270, "F"),
    "R5": (5.6, 22.9, 90, "F"),
    "R7": (6.75, 22.9, 90, "F"),
    "U2": (11.0, 21.6, 90, "F"),
    "R3": (9.6, 23.95, 90, "F"),
    "R4": (12.4, 23.95, 90, "F"),
    "U5": (17.4, 21.3, 0, "F"),
    "J1": (11.0, H - 4.69, 0, "F"),
    # bottom strips beside the USB-C cut-out
    "BT1": (1.35, 26.4, 0, "F"),
    "BT2": (1.35, 29.0, 0, "F"),
    "MT1": (1.15, 31.95, 0, "F"),
    "MT2": (3.35, 31.95, 0, "F"),
    "Q1": (19.7, 25.95, 0, "F"),
    "Q2": (19.7, 29.25, 0, "F"),
    "D2": (3.55, 27.9, 90, "F"),
    # front side (B.Cu): LED with its resistors, low passives under the module, test pads
    "D1": (11.0, 22.5, 0, "B"),
    "R20": (13.3, 22.075, 0, "B"),
    "R21": (8.7, 22.075, 0, "B"),
    "R22": (8.7, 23.2, 0, "B"),
    "R10": (6.6, 8.0, 0, "B"),
    "R11": (6.6, 9.3, 0, "B"),
    "C3": (6.6, 13.2, 0, "B"),
    "R1": (6.6, 11.9, 0, "B"),
    "R8": (6.6, 14.5, 0, "B"),
    "R23": (6.6, 15.8, 0, "B"),
    "R24": (8.7, 15.8, 0, "B"),
    "R9": (12.9, 15.8, 0, "B"),
    "R2": (15.0, 15.8, 0, "B"),
    "R12": (8.7, 10.6, 0, "B"),
    "R13": (8.7, 9.3, 0, "B"),
    "R14": (10.8, 14.5, 0, "B"),
    "R15": (12.9, 14.5, 0, "B"),
    "C13": (10.8, 13.2, 0, "B"),
    "R16": (15.4, 8.0, 0, "B"),
    "R17": (15.4, 9.3, 0, "B"),
    "R18": (15.4, 10.6, 0, "B"),
    "R19": (15.4, 11.9, 0, "B"),
    "R25": (15.4, 13.2, 0, "B"),
    "C14": (20.4, 18.8, 0, "B"),
    "C15": (20.4, 20.0, 0, "B"),
    "C10_": None,
    "TP1": (1.3, 26.2, 0, "B"),
    "TP2": (3.5, 26.2, 0, "B"),
    "TP3": (1.3, 28.4, 0, "B"),
    "TP4": (3.5, 28.4, 0, "B"),
    "TP5": (1.3, 30.6, 0, "B"),
    "TP6": (3.5, 30.6, 0, "B"),
    "TP7": (18.5, 26.2, 0, "B"),
    "TP8": (20.7, 26.2, 0, "B"),
    "TP9": (18.5, 28.4, 0, "B"),
    "TP10": (20.7, 28.4, 0, "B"),
}
PLACE.pop("C10_")


def _xy(x, y):
    import pcbnew

    return pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN + x), pcbnew.FromMM(ORIGIN + y))


def _rule_area(board, name, pts, layers, footprints=False):
    import pcbnew

    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    lset = pcbnew.LSET()
    for layer in layers:
        lset.AddLayer(layer)
    z.SetLayerSet(lset)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowFootprints(footprints)
    z.SetZoneName(name)
    ol = z.Outline()
    ol.NewOutline()
    for x, y in pts:
        ol.Append(pcbnew.FromMM(ORIGIN + x), pcbnew.FromMM(ORIGIN + y))
    board.Add(z)
    return z


def build_board(sym_uuids):
    import pcbnew

    mm = pcbnew.FromMM
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(4)
    ds = board.GetDesignSettings()
    ds.SetBoardThickness(mm(0.8))
    nets = {}
    for _lib, _v, _fp, pinmap, _f in PARTS.values():
        for n in pinmap.values():
            if n and n not in nets:
                nets[n] = pcbnew.NETINFO_ITEM(board, n)
                board.Add(nets[n])
    for ref, (lib_id, value, fpid, pinmap, fields) in PARTS.items():
        lib, name = fpid.split(":")
        libdir = (
            os.path.join(OUT, lib + ".pretty")
            if lib == LIB
            else os.path.join(kb.FPDIR, lib + ".pretty")
        )
        fp = pcbnew.FootprintLoad(libdir, name)
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        fp.SetReference(ref)
        fp.SetValue(value)
        x, y, rot, side = PLACE[ref]
        board.Add(fp)  # Flip needs the board (layer set), otherwise pcbnew crashes
        fp.SetPosition(_xy(x, y))
        if side == "B":
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        fp.SetOrientationDegrees(rot)
        fp.Reference().SetVisible(False)  # 22 mm board: designators would not be legible
        fp.Value().SetVisible(False)
        for item in fp.GraphicalItems():
            if item.Type() == pcbnew.PCB_TEXT_T:
                item.SetVisible(False)
        fp.SetPath(pcbnew.KIID_PATH(f"/{sym_uuids[ref]}"))
        fp.SetSheetfile(NAME + ".kicad_sch")
        fp.SetSheetname("Root")
        for k, v in fields.items():
            if k != "DNP":
                fp.SetField(k, v)
        for fld in fp.GetFields():  # LCSC, notes: data only, nothing on the silkscreen
            fld.SetVisible(False)
        if ref in BOARD_ONLY:
            fp.SetExcludedFromBOM(True)
            fp.SetExcludedFromPosFiles(True)
        if ref in DNP:
            fp.SetDNP(True)
        names = {}
        for unit in S.children(get_symbol(lib_id), "symbol"):
            for p in S.children(unit, "pin"):
                names.setdefault(S.child(p, "number")[1], S.child(p, "name")[1])
        for pad in fp.Pads():
            num = pad.GetNumber()
            if not num or num not in pinmap:
                continue
            net = pinmap[num]
            if net is NC:
                net = f"unconnected-({ref}-{names[num]}-Pad{num})"
                if net not in nets:
                    nets[net] = pcbnew.NETINFO_ITEM(board, net)
                    board.Add(nets[net])
            pad.SetNet(nets[net])
            if ref == "BT2":
                pad.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    # outline with the USB-C cut-out
    nx0, ny0, nx1, _ = NOTCH
    pts = [(0, 0), (W, 0), (W, H), (nx1, H), (nx1, ny0), (nx0, ny0), (nx0, H), (0, H)]
    for a, b in zip(pts, pts[1:] + pts[:1], strict=False):
        seg = pcbnew.PCB_SHAPE(board)
        seg.SetShape(pcbnew.SHAPE_T_SEGMENT)
        seg.SetStart(_xy(*a))
        seg.SetEnd(_xy(*b))
        seg.SetLayer(pcbnew.Edge_Cuts)
        seg.SetWidth(mm(0.05))
        board.Add(seg)
    ds.SetAuxOrigin(_xy(0, 0))
    ds.SetGridOrigin(_xy(0, 0))
    cu = (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu)
    # antenna: no copper in the top strip on any layer (module keepout covers the module part)
    _rule_area(
        board, "Antenne", [(0, 0), (W, 0), (W, ANTENNA_Y), (0, ANTENNA_Y)], cu, footprints=False
    )
    # front: free ring around each sound hole for the gasket of the front cover
    for name, (hx, hy) in zip(("MK2", "MK1"), MIC_HOLES, strict=True):
        ring = [
            (hx + 1.8 * math.cos(a * math.pi / 8), hy + 1.8 * math.sin(a * math.pi / 8))
            for a in range(16)
        ]
        z = _rule_area(board, f"Dichtring_{name}", ring, (pcbnew.B_Cu,), footprints=True)
        z.SetDoNotAllowTracks(False)
        z.SetDoNotAllowVias(True)
        z.SetDoNotAllowZoneFills(False)
    # 32 kHz crystal: no foreign tracks or vias under it on In2 (review R3; In1 is GND)
    yx, yy, _, _ = PLACE["Y1"]
    _rule_area(
        board,
        "Quarz",
        [(yx - 1.9, yy - 1.1), (yx + 1.9, yy - 1.1), (yx + 1.9, yy + 1.1), (yx - 1.9, yy + 1.1)],
        (pcbnew.In2_Cu,),
    )

    def silk(text, x, y, layer=pcbnew.F_SilkS, size=1.0):
        t = pcbnew.PCB_TEXT(board)
        t.SetText(text)
        t.SetLayer(layer)
        t.SetPosition(_xy(x, y))
        t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
        t.SetTextThickness(mm(0.15))
        if layer == pcbnew.B_SilkS:
            t.SetMirrored(True)
        board.Add(t)

    silk("Dictula V2.0", W / 2, 25.3, pcbnew.B_SilkS)
    # polarity of the hand-soldered leads (review R6)
    for ref, sign in (("BT1", "+"), ("BT2", "-"), ("MT1", "+"), ("MT2", "-")):
        x, y, _, _ = PLACE[ref]
        if ref.startswith("BT"):
            silk(sign, x + 1.15, y)  # between battery pad and D2
        else:
            silk(sign, x, y - 1.35)  # above the motor pad
    path = os.path.join(OUT, NAME + ".kicad_pcb")
    pcbnew.SaveBoard(path, board)
    return path


def gnd_zone(board, layer, priority=0):
    import pcbnew

    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNet(board.FindNet("GND"))
    z.SetLocalClearance(pcbnew.FromMM(0.15))
    z.SetMinThickness(pcbnew.FromMM(0.15))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    z.SetAssignedPriority(priority)
    ol = z.Outline()
    ol.NewOutline()
    for x, y in ((0, 0), (W, 0), (W, H), (0, H)):
        ol.Append(pcbnew.FromMM(ORIGIN + x), pcbnew.FromMM(ORIGIN + y))
    board.Add(z)
    return z


def _pad(board, ref, num):
    return next(p for p in board.FindFootprintByReference(ref).Pads() if p.GetNumber() == num)


def _track(board, net, pts, layer, width=0.15):
    import pcbnew

    for a, b in zip(pts, pts[1:], strict=False):
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(_xy(*a))
        t.SetEnd(_xy(*b))
        t.SetLayer(layer)
        t.SetWidth(pcbnew.FromMM(width))
        t.SetNet(board.FindNet(net))
        t.SetLocked(True)
        board.Add(t)


def _via(board, net, xy):
    import pcbnew

    v = pcbnew.PCB_VIA(board)
    v.SetPosition(_xy(*xy))
    v.SetWidth(pcbnew.FromMM(0.45))
    v.SetDrill(pcbnew.FromMM(0.25))
    v.SetNet(board.FindNet(net))
    v.SetLocked(True)
    board.Add(v)


def preroute(board):
    """Hand-made fan-outs where Freerouting gets stuck: the USB-C pins alternate
    D-/D+/D-/D+ (B7 A6 A7 B6), so the outer pair goes straight to the ESD chip on F.Cu and
    the inner pair joins it through In2; ILIM runs straight from R6 to U3."""
    import pcbnew

    def at(ref, num):
        q = _pad(board, ref, num).GetPosition()
        return pcbnew.ToMM(q.x) - ORIGIN, pcbnew.ToMM(q.y) - ORIGIN

    b7, a6, a7, b6 = at("J1", "B7"), at("J1", "A6"), at("J1", "A7"), at("J1", "B6")
    u1, u3, u4, u5, u6 = (at("U2", n) for n in "13456")
    jog = u4[1] + 0.7
    f, in2 = pcbnew.F_Cu, pcbnew.In2_Cu
    # outer pins straight to the lower ESD pins, upper pins joined under the body (flow-through)
    _track(board, "USB_DN", [b7, (b7[0], jog), u4], f)
    _track(board, "USB_DP", [b6, (b6[0], jog), u6], f)
    _track(board, "USB_DN", [u3, u4], f)
    _track(board, "USB_DP", [u1, u6], f)
    # inner pins drop to In2 and come back up on the outer pin's track
    dp_via, dn_via = (a6[0], a6[1] - 0.85), (a7[0], a7[1] - 1.7)
    for net, pin, v, outer in (("USB_DP", a6, dp_via, b6), ("USB_DN", a7, dn_via, b7)):
        back = (outer[0], v[1])
        _track(board, net, [pin, v], f)
        _via(board, net, v)
        _track(board, net, [v, back], in2)
        _via(board, net, back)
    # VBUS of the ESD chip leaves downwards between the data lines, clear of the LED pads (B.Cu)
    vbus = (u5[0], u5[1] + 1.15)
    _track(board, "VBUS", [u5, vbus], f, 0.2)
    _via(board, "VBUS", vbus)
    # CC resistors sit right behind their socket pins
    _track(board, "CC1", [at("R3", "1"), at("J1", "A5")], f)
    b5 = at("J1", "B5")
    _track(board, "CC2", [at("R4", "1"), (b5[0], b5[1] - 0.8), b5], f)  # clear of SBU1 (A8)
    # BAT from the charger to its capacitor (pin 1 on top), under the charger's lower pins
    # charger pins between the two pad rows: every escape gets its via right at the pin,
    # otherwise one track walls in its neighbour (BAT used to trap CHG_STAT)
    for ref, pin, net, end in (
        ("U3", "2", "BAT", (2.45, 23.35)),
        ("U3", "3", "CHG_STAT", (3.2, 23.3)),
        ("U3", "9", "CHG_FAULT", (2.55, 19.7)),
        ("U2", "2", "GND", (11.0, 19.7)),  # ESD ground: no room for a via beside the pin
    ):
        _track(board, net, [at(ref, pin), end], f)
        _via(board, net, end)
    _track(board, "VBUS", [at("U3", "10"), at("C6", "1")], f)
    # second 3V3 pad of each microphone
    for mk in ("MK1", "MK2"):
        pins = [p for p in ("2", "4") if _pad(board, mk, p).GetNetname() == "3V3"]
        if len(pins) == 2:
            _track(board, "3V3", [at(mk, pins[0]), at(mk, pins[1])], f)
    r6, u37 = at("R6", "1"), at("U3", "7")
    _track(board, "ILIM", [r6, (u37[0], r6[1]), u37], pcbnew.F_Cu)


class Fanout:
    """Places a via next to a pad with a short locked track, clear of pads of other nets,
    existing copper, holes, keepouts and the board edge (as one would by hand)."""

    def __init__(self, board):
        import pcbnew

        self.board = board
        mm = pcbnew.FromMM
        self.clearance = mm(0.2)  # Freerouting measures fixed vias more strictly than the DRC
        fps = list(board.GetFootprints())
        self.holes = [
            (p.GetPosition(), max(p.GetDrillSize().x, p.GetDrillSize().y) / 2)
            for f in fps
            for p in f.Pads()
            if p.HasHole()
        ]
        self.keepouts = [z for z in board.Zones() if z.GetIsRuleArea() and z.GetDoNotAllowVias()]
        self.keepouts += [z for f in fps for z in f.Zones() if z.GetIsRuleArea()]
        self.pads = [p for f in fps for p in f.Pads()]
        self.placed = [t.GetPosition() for t in board.GetTracks() if t.Type() == pcbnew.PCB_VIA_T]

    def ok(self, via, track, layer, net):
        import pcbnew

        mm = pcbnew.FromMM
        pos = via.GetPosition()
        x, y = pcbnew.ToMM(pos.x) - ORIGIN, pcbnew.ToMM(pos.y) - ORIGIN
        e = 0.5  # Freerouting keeps 0.25 mm copper-to-edge
        if not (e <= x <= W - e and e <= y <= H - e):
            return False
        nx0, ny0, nx1, _ = NOTCH
        if nx0 - e <= x <= nx1 + e and y >= ny0 - e:
            return False
        if any(z.Outline().Collide(pos, mm(0.4)) for z in self.keepouts):
            return False
        if any((pos - q).EuclideanNorm() < mm(0.6) for q in self.placed):
            return False
        if any((pos - hp).EuclideanNorm() < hr + mm(0.6) for hp, hr in self.holes):
            return False
        vshape = via.GetEffectiveShape(pcbnew.F_Cu)
        tshape = track.GetEffectiveShape(layer)
        for p in self.pads:
            for lyr in (pcbnew.F_Cu, pcbnew.B_Cu):
                if not p.IsOnLayer(lyr):
                    continue
                ps = p.GetEffectiveShape(lyr)
                if p.GetNetname() == net or not net:
                    # no via in or touching a pad, even of its own net (solder wicking)
                    if ps.Collide(vshape, mm(0.06)):
                        return False
                    continue
                if ps.Collide(vshape, self.clearance) or (
                    lyr == layer and ps.Collide(tshape, self.clearance)
                ):
                    return False
        for t in self.board.GetTracks():
            if t.GetNetname() == net:
                continue
            ts = t.GetEffectiveShape(t.GetLayer())
            if ts.Collide(vshape, self.clearance) or (
                t.GetLayer() == layer and ts.Collide(tshape, self.clearance)
            ):
                return False
        return True

    def add(self, pad, width=0.2, prefer=None):
        import pcbnew

        mm = pcbnew.FromMM
        f = pad.GetParentFootprint()
        layer = pcbnew.B_Cu if f.IsFlipped() else pcbnew.F_Cu
        net = pad.GetNetname()
        c = pad.GetPosition()
        size = pad.GetSize(layer)
        half = min(size.x, size.y) / 2
        if prefer is None:
            out = c - f.GetPosition()
            prefer = math.atan2(out.y, out.x) if out.EuclideanNorm() else math.pi / 2
        angles = sorted(
            (k * math.pi / 8 for k in range(16)),
            key=lambda a: abs(math.remainder(a - prefer, 2 * math.pi)),
        )
        for extra in (0.3, 0.4, 0.55, 0.75, 1.0, 1.3):
            for a in angles:
                d = half + mm(extra)
                pos = pcbnew.VECTOR2I(int(c.x + d * math.cos(a)), int(c.y + d * math.sin(a)))
                via = pcbnew.PCB_VIA(self.board)
                via.SetPosition(pos)
                via.SetWidth(mm(0.45))
                via.SetDrill(mm(0.25))
                via.SetNet(pad.GetNet())
                track = pcbnew.PCB_TRACK(self.board)
                track.SetStart(c)
                track.SetEnd(pos)
                track.SetWidth(mm(width))
                track.SetLayer(layer)
                track.SetNet(pad.GetNet())
                if self.ok(via, track, layer, net):
                    for item in (via, track):
                        item.SetLocked(True)
                        self.board.Add(item)
                    self.placed.append(pos)
                    return pcbnew.ToMM(pos.x) - ORIGIN, pcbnew.ToMM(pos.y) - ORIGIN
        return None

    def islands(self):
        """A via in every GND fill piece on F.Cu, In2 and B.Cu that has none (pours cut
        into islands by the routing)."""
        import pcbnew

        mm = pcbnew.FromMM
        gnd = self.board.FindNet("GND")
        vias = [
            t.GetPosition()
            for t in self.board.GetTracks()
            if t.Type() == pcbnew.PCB_VIA_T and t.GetNetname() == "GND"
        ]
        pads = [p for f in self.board.GetFootprints() for p in f.Pads() if p.GetNetname() == "GND"]
        count = 0
        for z in self.board.Zones():
            if z.GetIsRuleArea() or z.GetNetname() != "GND":
                continue
            layer = z.GetLayer()
            polys = z.GetFilledPolysList(layer)
            for i in range(polys.OutlineCount()):
                ol = polys.Outline(i)
                if any(ol.PointInside(v) for v in vias):
                    continue  # a piece held only by an SMD pad still needs a via
                if any(
                    p.IsOnLayer(layer) and p.HasHole() and ol.PointInside(p.GetPosition())
                    for p in pads
                ):
                    continue
                box = ol.BBox()
                step = mm(0.25)
                done = False
                yy = box.GetTop()
                while yy <= box.GetBottom() and not done:
                    xx = box.GetLeft()
                    while xx <= box.GetRight() and not done:
                        pos = pcbnew.VECTOR2I(int(xx), int(yy))
                        if ol.PointInside(pos) and ol.SquaredDistance(pos) >= mm(0.3) ** 2:
                            via = pcbnew.PCB_VIA(self.board)
                            via.SetPosition(pos)
                            via.SetWidth(mm(0.45))
                            via.SetDrill(mm(0.25))
                            via.SetNet(gnd)
                            track = pcbnew.PCB_TRACK(self.board)
                            track.SetStart(pos)
                            track.SetEnd(pos)
                            track.SetWidth(mm(0.1))
                            track.SetLayer(layer)
                            if self.ok(via, track, layer, "GND"):
                                self.board.Add(via)
                                self.placed.append(pos)
                                vias.append(pos)
                                count += 1
                                done = True
                        xx += step
                    yy += step
        return count

    def stitch(self, pitch=1.4):
        """GND vias on a grid wherever there is room: ties the pours of all four layers
        together (also between the module's ground pads and along the antenna edge)."""
        import pcbnew

        mm = pcbnew.FromMM
        gnd = self.board.FindNet("GND")
        count = 0
        n_x, n_y = int(W / pitch), int(H / pitch)
        for j in range(n_y + 1):
            for i in range(n_x + 1):
                x = 0.5 + i * (W - 1.0) / n_x
                y = 0.5 + j * (H - 1.0) / n_y
                via = pcbnew.PCB_VIA(self.board)
                via.SetPosition(_xy(x, y))
                via.SetWidth(mm(0.45))
                via.SetDrill(mm(0.25))
                via.SetNet(gnd)
                track = pcbnew.PCB_TRACK(self.board)
                track.SetStart(_xy(x, y))
                track.SetEnd(_xy(x, y))
                track.SetWidth(mm(0.1))
                track.SetLayer(pcbnew.F_Cu)
                if self.ok(via, track, pcbnew.F_Cu, "GND"):
                    self.board.Add(via)
                    self.placed.append(via.GetPosition())
                    count += 1
        return count


def supply_trunks(board):
    """Review F1: 3V3 (LDO -> module pin 3) and SYS (charger -> LDO input) as 0.4 mm tracks
    on In2 instead of 0.15 mm detours."""
    import pcbnew

    fan = Fanout(board)
    for net, (ref_a, pin_a, deg_a), via_pts, (ref_b, pin_b, deg_b) in (
        ("3V3", ("U4", "5", 270), [], ("U1", "3", 180)),
        (
            "SYS",
            ("C7", "1", 270),
            [(1.15, 20.9), (10.5, 20.4), (12.2, 20.4)],
            ("C9", "1", 180),
        ),  # between charger and crystal, under the ESD chip
    ):
        a = fan.add(_pad(board, ref_a, pin_a), 0.4, math.radians(deg_a))
        b = fan.add(_pad(board, ref_b, pin_b), 0.4, math.radians(deg_b))
        if not (a and b):
            raise SystemExit(f"kein Platz für die {net}-Leitung")
        _track(board, net, [a, *via_pts, b], pcbnew.In2_Cu, 0.4)
        if net == "3V3":
            # the LDO output caps and the 3V3 pin of microphone 1 sit right beside the LDO:
            # fixed short links instead of leaving them to Freerouting (it kept missing one)
            f = pcbnew.F_Cu
            u45, c111, c11 = (
                _pad(board, "U4", "5").GetPosition(),
                _pad(board, "C11", "1").GetPosition(),
                _pad(board, "C1", "1").GetPosition(),
            )
            mm = pcbnew.ToMM
            xy = [(mm(v.x) - ORIGIN, mm(v.y) - ORIGIN) for v in (u45, c111, c11)]
            _track(board, net, [xy[0], xy[1]], f, 0.3)
            _track(board, net, [xy[2], (xy[2][0] - 0.27, xy[2][1] + 0.65), a], f, 0.2)
            m = fan.add(_pad(board, "MK1", "2"), 0.2, math.radians(180))
            if not m:
                raise SystemExit("kein Platz für das 3V3-Via an MK1")
            _track(board, net, [m, a], pcbnew.In2_Cu, 0.3)


def remove_dead_fanouts(board):
    """Signal vias that Freerouting did not use: the via only carries its own fan-out stub.
    Via and stub go; the stub would be a small antenna on the net (PDM clock). A track end
    anywhere on the via's copper counts as a connection (Freerouting does not always end
    exactly on the centre)."""
    import pcbnew

    removed = 0
    tracks = [t for t in board.GetTracks() if t.Type() != pcbnew.PCB_VIA_T]
    for via in [t for t in board.GetTracks() if t.Type() == pcbnew.PCB_VIA_T]:
        if via.GetNetname() == "GND":
            continue
        pos, r = via.GetPosition(), via.GetWidth(pcbnew.F_Cu) / 2

        def touches(t, p=pos, rad=r):
            return any((e - p).EuclideanNorm() <= rad for e in (t.GetStart(), t.GetEnd()))

        ends = [t for t in tracks if t.GetNetCode() == via.GetNetCode() and touches(t)]
        if len(ends) != 1:
            continue
        stub = ends[0]
        far = stub.GetEnd() if (stub.GetStart() - pos).EuclideanNorm() <= r else stub.GetStart()
        pad_at_far = any(
            p.GetNetCode() == via.GetNetCode() and p.HitTest(far)
            for f in board.GetFootprints()
            for p in f.Pads()
        )
        if not pad_at_far:
            continue  # not a pad fan-out stub
        board.Remove(via)
        board.Remove(stub)
        tracks.remove(stub)
        removed += 1
    return removed


def prune_dangling(path):
    """Freerouting sometimes leaves short track ends that touch nothing. The DRC finds them
    reliably (the connectivity API in Python reports false positives at vias): remove every
    unlocked track the DRC calls dangling, refill, repeat."""
    import tempfile

    import pcbnew

    removed = 0
    for _ in range(5):
        with tempfile.TemporaryDirectory() as tmp:
            rpt = os.path.join(tmp, "drc.json")
            subprocess.run(
                [
                    os.path.join(kb.KICAD, "bin", "kicad-cli.exe"),
                    "pcb",
                    "drc",
                    "--format",
                    "json",
                    "-o",
                    rpt,
                    path,
                ],
                check=True,
                capture_output=True,
            )
            with open(rpt, encoding="utf-8") as fh:
                report = json.load(fh)
        uuids = {
            item["uuid"]
            for v in report.get("violations", [])
            if v["type"] in ("track_dangling", "via_dangling")
            for item in v["items"]
        }
        if not uuids:
            break
        board = pcbnew.LoadBoard(path)
        dead = [t for t in board.GetTracks() if t.m_Uuid.AsString() in uuids and not t.IsLocked()]
        if not dead:
            break
        for t in dead:
            board.Remove(t)
        removed += len(dead)
        pcbnew.ZONE_FILLER(board).Fill(board.Zones())
        pcbnew.SaveBoard(path, board)
    return removed


def gnd_pad_vias(board):
    """Every GND pad of the small parts (both sides) gets its own via to the In1 plane;
    Freerouting then only routes signals. The module and the USB-C socket keep their GND
    pads for Freerouting (no via in pad)."""
    fan = Fanout(board)
    missing = []
    for f in board.GetFootprints():
        if f.GetReference() in ("U1", "J1"):
            continue
        for pad in f.Pads():
            if pad.GetNetname() == "GND" and not pad.HasHole() and not fan.add(pad):
                missing.append(f"{f.GetReference()}.{pad.GetNumber()}")
    return missing


# Pads that get a via stub before routing (Freerouting left them open): ref, pad, direction
# (degrees, KiCad y down: 90 = towards the USB end)
SIGNAL_FANOUT = (
    ("U1", "15", 90),  # PDM_CLK to both microphones on In2
    ("MK2", "3", 0),
    ("MK1", "3", 180),
    ("BT1", "1", 0),
    ("U3", "3", 60),  # CHG_STAT
    ("TP5", "1", 270),
    ("J1", "A4B9", 270),  # VBUS of the socket into the inner layers
    ("J1", "B4A9", 270),
)


def apply_rules(board, clearance=0.127):
    """Net classes as in the .kicad_pro. pcbnew in the same process keeps the project it saw
    first (before write_project), so the rules are set on the board directly as well.
    GND has its own class so that Freerouting can leave it to the pours (-inc GND)."""
    import pcbnew

    mm = pcbnew.FromMM
    ds = board.GetDesignSettings()
    ns = ds.m_NetSettings
    classes = {"Default": (ns.GetDefaultNetclass(), 0.127)}
    for name, width in (("Power", 0.15), ("GND", 0.2)):
        if name not in ns.GetNetclasses():
            ns.SetNetclass(name, pcbnew.NETCLASS(name))
        classes[name] = (ns.GetNetclasses()[name], width)
    for nc, width in classes.values():
        nc.SetClearance(mm(clearance))
        nc.SetTrackWidth(mm(width))
        nc.SetViaDiameter(mm(0.45))
        nc.SetViaDrill(mm(0.25))
    for net in POWER_NETS:
        ns.SetNetclassPatternAssignment(net, "GND" if net == "GND" else "Power")
    ds.m_TrackMinWidth = mm(0.127)
    ds.m_ViasMinSize = mm(0.45)
    ds.m_MinThroughDrill = mm(0.2)
    ds.m_MinClearance = mm(0.127)
    ds.m_ViasMinAnnularWidth = mm(0.075)
    board.SynchronizeNetsAndNetClasses(True)


def freeroute(board, tag):
    """kb.freeroute with GND left out (-inc GND): GND pads have their own vias and the
    pours on all four layers join them afterwards."""
    import pcbnew

    dsn = os.path.join(OUT, "build", f"{NAME}_{tag}.dsn")
    ses = os.path.join(OUT, "build", f"{NAME}_{tag}.ses")
    os.makedirs(os.path.dirname(dsn), exist_ok=True)
    if not pcbnew.ExportSpecctraDSN(board, dsn):
        raise SystemExit("DSN-Export fehlgeschlagen")
    if os.path.exists(ses):
        os.remove(ses)
    passes = os.environ.get("FREEROUTING_PASSES", "100")
    cmd = [kb.FREEROUTING, "-de", dsn, "-do", ses, "-mp", passes, "-inc", "GND"]
    cmd += ["-host", "KiCad", "--gui.enabled=false"]
    res = subprocess.run(cmd, check=True, timeout=1800, capture_output=True, text=True)
    done = [ln for ln in (res.stdout + res.stderr).splitlines() if "stage completed" in ln]
    print(tag, done[-1] if done else "")
    if not pcbnew.ImportSpecctraSES(board, ses):
        raise SystemExit("SES-Import fehlgeschlagen")


def route(path):
    """All four layers carry signals; GND is not routed but poured on every layer after
    routing, joined by a via at every GND pad (placed before routing). Freerouting works
    with 0.15 mm clearance so its small rounding errors stay above the 0.127 mm rule."""
    import pcbnew

    board = pcbnew.LoadBoard(path)
    apply_rules(board, clearance=0.15)
    board.SetLayerType(pcbnew.In1_Cu, pcbnew.LT_POWER)  # In1 stays a solid GND plane
    preroute(board)
    supply_trunks(board)
    gnd_zone(board, pcbnew.In1_Cu)  # the plane is in the DSN, Freerouting leaves In1 alone
    fan = Fanout(board)
    for ref, num, deg in SIGNAL_FANOUT:
        if not fan.add(_pad(board, ref, num), 0.15, math.radians(deg)):
            print("kein Fan-out-Via an", ref, num)
    missing = gnd_pad_vias(board)
    if missing:
        print("kein GND-Via an:", ", ".join(missing))
    freeroute(board, "v2_1")
    for n in range(2, 2 + int(os.environ.get("V2_EXTRA_PASSES", "3"))):
        if signal_unconnected(board) == 0:
            break
        freeroute(board, f"v2_{n}")
    print("Fan-out-Stummel entfernt:", remove_dead_fanouts(board))
    print("GND-Stitching-Vias:", Fanout(board).stitch())
    for t in board.GetTracks():  # Freerouting necks down at fine-pitch pads
        if t.Type() == pcbnew.PCB_TRACE_T and t.GetWidth() < pcbnew.FromMM(0.127):
            t.SetWidth(pcbnew.FromMM(0.127))
    apply_rules(board)
    for layer in (pcbnew.F_Cu, pcbnew.In2_Cu, pcbnew.B_Cu):
        gnd_zone(board, layer)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    for _ in range(3):
        added = Fanout(board).islands()
        print("Vias für GND-Inseln:", added)
        if not added:
            break
        pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.BuildConnectivity()
    left = board.GetConnectivity().GetUnconnectedCount(False)
    pcbnew.SaveBoard(path, board)
    return left


def signal_unconnected(board):
    """Open connections with the GND pours in place (removed again afterwards)."""
    import pcbnew

    zones = [gnd_zone(board, layer) for layer in (pcbnew.F_Cu, pcbnew.In2_Cu, pcbnew.B_Cu)]
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.BuildConnectivity()
    count = board.GetConnectivity().GetUnconnectedCount(False)
    for z in zones:
        board.Remove(z)
    board.BuildConnectivity()
    return count


def _expand_refs(text):
    """'R7,R16-R19' -> ['R7', 'R16', 'R17', 'R18', 'R19'] (KiCad BOM ranges)."""
    out = []
    for part in (p.strip() for p in text.split(",")):
        m = re.fullmatch(r"([A-Z]+)(\d+)-\1?(\d+)", part)
        if m:
            out += [f"{m[1]}{n}" for n in range(int(m[2]), int(m[3]) + 1)]
        elif part:
            out.append(part)
    return out


def export_fab():
    """Fabrication data for JLCPCB in docs/hardware/v2/kicad/fab/: Gerber + drill (ZIP, four
    copper layers), BOM and CPL in JLCPCB's column format (both sides; test pads, battery and
    motor pads and DNP parts left out), PDFs of both sides and a STEP model."""
    import csv
    import zipfile

    cli = os.path.join(kb.KICAD, "bin", "kicad-cli.exe")
    pcb = os.path.join(OUT, NAME + ".kicad_pcb")
    sch = os.path.join(OUT, NAME + ".kicad_sch")
    fab = os.path.join(OUT, "fab")
    tmp = os.path.join(OUT, "build", "gerber")
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp, exist_ok=True)
    os.makedirs(fab, exist_ok=True)

    def run(*args):
        subprocess.run([cli, *args], check=True, capture_output=True)

    layers = (
        "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts"
    )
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
        "-o",
        tmp + os.sep,
        pcb,
    )
    with zipfile.ZipFile(os.path.join(fab, NAME + "_gerber.zip"), "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(os.listdir(tmp)):
            z.write(os.path.join(tmp, f), f)
    assembled = sorted(r for r in PARTS if r not in BOARD_ONLY and r not in DNP)
    raw = os.path.join(OUT, "build", "bom_raw.csv")
    run(
        "sch",
        "export",
        "bom",
        "--fields",
        "Value,Reference,Footprint,LCSC",
        "--labels",
        "Comment,Designator,Footprint,LCSC Part #",
        "--group-by",
        "Value,Footprint,LCSC",
        "--exclude-dnp",
        "-o",
        raw,
        sch,
    )
    with open(raw, encoding="utf-8-sig", newline="") as fh:
        rows = list(csv.DictReader(fh))
    with open(os.path.join(fab, NAME + "_bom.csv"), "w", encoding="utf-8", newline="") as fh:
        w = csv.DictWriter(fh, ["Comment", "Designator", "Footprint", "LCSC Part #"])
        w.writeheader()
        for row in rows:
            refs = [r for r in _expand_refs(row["Designator"]) if r in assembled]
            if refs:
                w.writerow({**{k: row[k] for k in w.fieldnames}, "Designator": ",".join(refs)})
    raw = os.path.join(OUT, "build", "pos_raw.csv")
    run(
        "pcb",
        "export",
        "pos",
        "--side",
        "both",
        "--format",
        "csv",
        "--units",
        "mm",
        "--use-drill-file-origin",
        "-o",
        raw,
        pcb,
    )
    with open(raw, encoding="utf-8-sig", newline="") as fh:
        rows = list(csv.DictReader(fh))
    with open(os.path.join(fab, NAME + "_cpl.csv"), "w", encoding="utf-8", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for row in sorted(rows, key=lambda r: r["Ref"]):
            if row["Ref"] in assembled:
                side = "Top" if row["Side"] == "top" else "Bottom"
                w.writerow(
                    [
                        row["Ref"],
                        f"{float(row['PosX']):.3f}mm",
                        f"{float(row['PosY']):.3f}mm",
                        side,
                        f"{float(row['Rot']):.0f}",
                    ]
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
        os.path.join(fab, NAME + "_akkuseite.pdf"),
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
        os.path.join(fab, NAME + "_front.pdf"),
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


def erc():
    cli = os.path.join(kb.KICAD, "bin", "kicad-cli.exe")
    rpt = os.path.join(OUT, "build", "erc.json")
    os.makedirs(os.path.dirname(rpt), exist_ok=True)
    subprocess.run(
        [
            cli,
            "sch",
            "erc",
            "--format",
            "json",
            "--severity-all",
            "-o",
            rpt,
            os.path.join(OUT, NAME + ".kicad_sch"),
        ],
        check=True,
        capture_output=True,
    )
    with open(rpt, encoding="utf-8") as f:
        data = json.load(f)
    viol = [v for s in data.get("sheets", []) for v in s.get("violations", [])]
    for v in viol:
        print(
            v["severity"],
            v["type"],
            v["description"],
            [i.get("description") for i in v.get("items", [])],
        )
    return viol


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument(
        "--sch-only", action="store_true", help="nur Bibliothek, Schaltplan und Projekt erzeugen"
    )
    ap.add_argument("--no-route", action="store_true", help="Platine nur platzieren")
    ap.add_argument("--fab-only", action="store_true", help="nur Fertigungsdaten aus der Platine")
    args = ap.parse_args()
    os.makedirs(os.path.join(OUT, LIB + ".pretty"), exist_ok=True)
    write_project_libs()
    build_schematic()
    write_project()
    viol = erc()
    print("ERC:", len(viol), "Meldungen")
    if args.sch_only:
        return
    if args.fab_only:
        export_fab()
        return
    sym_uuids = {ref: uid("sym", ref) for ref in PARTS}
    path = build_board(sym_uuids)
    print("Platine:", path)
    if args.no_route:
        return
    # Freerouting does not give the same result every run: try a few times, keep the best
    best = None
    for attempt in range(1, int(os.environ.get("V2_ROUTE_ATTEMPTS", "5")) + 1):
        build_board(sym_uuids)
        left = route(path)
        print("lose Bahnenden entfernt:", prune_dangling(path))
        print(f"Versuch {attempt}: offene Verbindungen nach dem Routing:", left)
        if best is None or left < best:
            best = left
            shutil.copyfile(path, path + ".best")
        if left == 0:
            break
    shutil.move(path + ".best", path)
    print("offene Verbindungen:", best)
    export_fab()


if __name__ == "__main__":
    main()
