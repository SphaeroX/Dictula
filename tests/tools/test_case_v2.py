"""Fit check of the V2 enclosure (Task_34) against the V2 board and battery.

The enclosure lies in `docs/hardware/v2/mechanics/Gehaeuse_V3_Einbaulage.stl` (shell and lid
in their assembled position). World coordinates: x = board x, y = -board y (board origin top
left, view on the battery side), z = 0 at the outer front face, z grows towards the back.
The check samples points in every volume that must stay free (board, parts, battery, sound
channels, USB plug, button gap) and tests them against the mesh by ray casting; points that
must be solid (gaskets, supports, button tongue) are tested the other way round.
"""

import math
import struct
from collections import defaultdict

import pytest

from test_kicad_v2 import (  # noqa: F401 (board: fixture)
    HEIGHT_MM,
    V2,
    board,
    child,
    children,
    footprints,
)

STL = V2 / "mechanics" / "Gehaeuse_V3_Einbaulage.stl"

# Stack (README "Gehäuse V3"), mm
FRONT = 1.0
GAP = 0.65  # front parts (<= 0.6 mm)
Z_PCB = FRONT + GAP  # front face of the board
PCB_T = 0.8
Z_TOP = Z_PCB + PCB_T  # battery-side face of the board
PARTS = 3.0
FOAM = 0.3
BATTERY = (1.0, 21.0, 6.0, 32.0)  # x0, x1, y0, y1 (board coordinates), 402025 incl. PCM
BATTERY_T = 4.2
Z_BATTERY = Z_TOP + PARTS + FOAM
MIC_HOLES = ((2.4, 7.5), (19.6, 7.5))
LED = (11.0, 22.5)
NOTCH = (11 - 4.62, 33 - 6.53, 11 + 4.62, 33.0)
SWITCH_TIP_X = -0.305  # actuator of SW1 beyond the board edge (F.Fab of the footprint)
SWITCH = (15.4, Z_TOP + 0.8)  # board y, z of the actuator centre
GRID = 0.5
COURTYARD_MARGIN = 0.15


class Mesh:
    def __init__(self, path):
        data = path.read_bytes()
        (n,) = struct.unpack_from("<I", data, 80)
        self.tris = []
        for i in range(n):
            v = struct.unpack_from("<9f", data, 84 + i * 50 + 12)
            self.tris.append(((v[0], v[1], v[2]), (v[3], v[4], v[5]), (v[6], v[7], v[8])))
        self.cells = defaultdict(list)
        for t in self.tris:
            xs = [p[0] for p in t]
            ys = [p[1] for p in t]
            for cx in range(math.floor(min(xs) / GRID), math.floor(max(xs) / GRID) + 1):
                for cy in range(math.floor(min(ys) / GRID), math.floor(max(ys) / GRID) + 1):
                    self.cells[(cx, cy)].append(t)

    def inside(self, x, y, z):
        """Parity of the crossings of a ray from (x, y, z) towards +z. The point is nudged by
        a fraction of a micrometre so the ray never runs exactly through a triangle edge."""
        x, y = x + 1.234e-5, y + 2.345e-5
        hits = 0
        for (ax, ay, az), (bx, by, bz), (cx, cy, cz) in self.cells[
            (math.floor(x / GRID), math.floor(y / GRID))
        ]:
            d = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
            if abs(d) < 1e-12:
                continue
            u = ((x - ax) * (cy - ay) - (cx - ax) * (y - ay)) / d
            v = ((bx - ax) * (y - ay) - (x - ax) * (by - ay)) / d
            if u < 0 or v < 0 or u + v > 1:
                continue
            if az + u * (bz - az) + v * (cz - az) > z:
                hits += 1
        return hits % 2 == 1


@pytest.fixture(scope="module")
def mesh():
    if not STL.exists():
        pytest.fail("Gehäuse fehlt: docs/hardware/v2/mechanics/Gehaeuse_V3_Einbaulage.stl")
    return Mesh(STL)


def frange(a, b, step):
    n = max(1, round((b - a) / step))
    return [a + (b - a) * i / n for i in range(n + 1)]


def solid_points(mesh, x0, x1, y0, y1, z0, z1, step=0.25):
    """Points of the box (board coordinates, z as world) that lie inside the enclosure."""
    return [
        (round(x, 3), round(y, 3), round(z, 3))
        for x in frange(x0, x1, step)
        for y in frange(y0, y1, step)
        for z in frange(z0, z1, step)
        if mesh.inside(x, -y, z)
    ]


def courtyards(board):  # noqa: F811
    """ref -> (layer, x0, x1, y0, y1): courtyard boxes in board coordinates, shrunk by the
    usual courtyard margin to the part body."""
    out = {}
    for ref, fp in footprints(board).items():
        at = child(fp, "at")
        fx, fy = float(at[1]) - 100.0, float(at[2]) - 100.0
        a = math.radians(float(at[3]) if len(at) > 3 else 0.0)
        pts = []
        for kind in ("fp_line", "fp_rect", "fp_poly"):
            for g in children(fp, kind):
                if not child(g, "layer")[1].endswith("CrtYd"):
                    continue
                local = [
                    (float(c[1]), float(c[2]))
                    for c in g
                    if isinstance(c, list) and c[0] in ("start", "end")
                ]
                pts_node = child(g, "pts")
                if pts_node is not None:
                    local += [(float(c[1]), float(c[2])) for c in children(pts_node, "xy")]
                pts += [
                    (
                        fx + px * math.cos(a) + py * math.sin(a),
                        fy - px * math.sin(a) + py * math.cos(a),
                    )
                    for px, py in local
                ]
        if pts:
            m = COURTYARD_MARGIN
            out[ref] = (
                child(fp, "layer")[1],
                min(p[0] for p in pts) + m,
                max(p[0] for p in pts) - m,
                min(p[1] for p in pts) + m,
                max(p[1] for p in pts) - m,
            )
    return out


def test_board_fits(mesh):
    bad = [
        p
        for p in solid_points(mesh, 0.02, 21.98, 0.02, 32.98, Z_PCB + 0.01, Z_TOP - 0.01, GRID)
        if not (NOTCH[0] < p[0] < NOTCH[2] and p[1] > NOTCH[1])
    ]
    assert not bad, bad[:5]


def test_parts_fit(mesh, board):  # noqa: F811
    """Front parts between front cover and board, battery-side parts under the battery."""
    fps = footprints(board)
    for ref, (layer, x0, x1, y0, y1) in courtyards(board).items():
        name = fps[ref][1].split(":")[1]
        h = HEIGHT_MM.get(name, 0.1)
        if layer == "B.Cu":
            z0, z1 = Z_PCB - h, Z_PCB - 0.01
        else:
            z0, z1 = (Z_PCB if ref == "J1" else Z_TOP + 0.01), Z_TOP + h
        bad = solid_points(mesh, x0, x1, y0, y1, z0, z1)
        assert not bad, (ref, bad[:3])


def test_battery_and_foam_fit(mesh):
    x0, x1, y0, y1 = BATTERY
    assert not solid_points(
        mesh, x0, x1, y0, y1, Z_TOP + PARTS + 0.01, Z_BATTERY + BATTERY_T - 0.01, GRID
    )
    assert BATTERY[2] >= 5.6  # antenna end of the module not behind the battery


def test_board_is_supported_and_held(mesh):
    """Front side: the board rests on supports (antenna strip, gaskets); back side: lid closes
    over the battery."""
    assert mesh.inside(11.0, -2.5, Z_PCB - 0.05)  # antenna strip support
    assert mesh.inside(11.0, -16.5, Z_BATTERY + BATTERY_T + 0.5)  # lid over the battery
    for x in (-0.3, 22.3):  # side walls guide the board
        assert mesh.inside(x, -10.0, Z_PCB + 0.4)


def test_mic_channels_and_gaskets(mesh):
    for hx, hy in MIC_HOLES:
        for z in frange(0.02, Z_PCB - 0.02, 0.1):
            assert not mesh.inside(hx, -hy, z), ("Kanal zu", hx, z)
        for k in range(12):  # closed ring between cover and board around the hole
            a = 2 * math.pi * k / 12
            assert mesh.inside(hx + 1.2 * math.cos(a), -hy + 1.2 * math.sin(a), Z_PCB - 0.05)


def test_led_window(mesh):
    for z in frange(0.02, FRONT - 0.02, 0.1):
        assert not mesh.inside(LED[0], -LED[1], z)


def test_usb_plug_opening(mesh):
    """Free space in front of the socket for the plug shell (8.4 x 2.6 mm)."""
    bad = solid_points(mesh, 11 - 4.3, 11 + 4.3, 33.0, 35.0, Z_PCB + 0.35, Z_PCB + 0.35 + 2.6)
    assert not bad, bad[:5]


def test_button_tongue(mesh):
    y, z = SWITCH
    assert not mesh.inside(SWITCH_TIP_X - 0.01, -y, z)  # actuator not preloaded
    assert mesh.inside(SWITCH_TIP_X - 0.1, -y, z)  # tongue right behind it
    for slot_z in (Z_PCB - 0.2, Z_TOP + 3.0):  # tongue cut free above and below
        assert not mesh.inside(-0.8, -(y - 1.0), slot_z)
