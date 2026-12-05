r"""Render the README hardware media (docs/media/hardware/) from enclosure STLs and PCB scan.

Outputs: dictula_closed.png, dictula_exploded.png, pcb_scan.png, dictula_turntable.mp4/.gif.
The PCB scan is taken from platine.stl.scanruler (scan.stl + its stored alignment), so it sits
in the enclosure coordinates (scan z + 0.55 mm, see docs/hardware/README.md).

Not part of the project environment (pyrender needs a pinned PyOpenGL). Run it in a throwaway venv:
    uv venv -p 3.12 %TEMP%\dr
    uv pip install -p %TEMP%\dr trimesh pyrender imageio imageio-ffmpeg pillow "networkx>=3"
    uv pip install -p %TEMP%\dr --no-deps pyopengl==3.1.9 pyglet==1.5.29
    %TEMP%\dr\Scripts\python tools/scripts/render_media.py stills video
Needs an OpenGL-capable GPU (offscreen window via pyglet).
"""

import io
import json
import math
import os
import sys
import zipfile

import numpy as np

np.infty = np.inf  # pyrender 0.1.45 still uses the alias removed in NumPy 2
import imageio  # noqa: E402
import imageio.v3 as iio  # noqa: E402
import pyrender  # noqa: E402
import trimesh  # noqa: E402
from PIL import Image  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MECH = os.path.join(ROOT, "docs", "hardware", "mechanics")
OUT = os.path.join(ROOT, "docs", "media", "hardware")

COL = dict(
    base=(0.86, 0.87, 0.88, 1),
    lid=(0.16, 0.37, 0.42, 1),
    cap=(0.93, 0.45, 0.13, 1),
    pcb=(0.09, 0.40, 0.24, 1),
)


def load_pcb():
    with zipfile.ZipFile(os.path.join(MECH, "platine.stl.scanruler")) as z:
        proj = json.loads(z.read("project.json"))
        mesh = trimesh.load(io.BytesIO(z.read("scan.stl")), file_type="stl")
    a = proj["scan"]["appliedAlignment"]
    r, t = np.array(a["r"]).reshape(3, 3), np.array(a["t"])
    mesh.vertices = mesh.vertices @ r.T + t + [0, 0, 0.55]
    return mesh


def load():
    m = lambda n: trimesh.load(os.path.join(MECH, n))  # noqa: E731
    return dict(
        base=m("Gehaeuse_V2_Unterteil.stl"),
        lid=m("Gehaeuse_V2_Deckel.stl"),
        cap=m("Gehaeuse_V2_Tasterkappe.stl"),
        pcb=load_pcb(),
    )


def look_at(eye, target, up=(0, 0, 1)):
    eye, target, up = map(np.asarray, (eye, target, up))
    f = target - eye
    f = f / np.linalg.norm(f)
    s = np.cross(f, up)
    s /= np.linalg.norm(s)
    u = np.cross(s, f)
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = s, u, -f, eye
    return m


def tr(dx=0, dy=0, dz=0):
    m = np.eye(4)
    m[:3, 3] = (dx, dy, dz)
    return m


class Renderer:
    def __init__(self, w, h):
        self.r = pyrender.OffscreenRenderer(w, h)
        self.w, self.h = w, h

    def render(self, parts, eye, target, yfov=0.32):
        sc = pyrender.Scene(bg_color=(1, 1, 1, 0), ambient_light=(0.35, 0.35, 0.37))
        for name, (mesh, pose) in parts.items():
            mat = pyrender.MetallicRoughnessMaterial(
                baseColorFactor=COL[name], metallicFactor=0, roughnessFactor=0.55
            )
            sc.add(pyrender.Mesh.from_trimesh(mesh, material=mat, smooth=name == "pcb"), pose=pose)
        cp = look_at(eye, target)
        sc.add(pyrender.PerspectiveCamera(yfov=yfov, aspectRatio=self.w / self.h), pose=cp)
        sc.add(pyrender.DirectionalLight(color=(1, 1, 1), intensity=3.2), pose=cp)
        sc.add(
            pyrender.DirectionalLight(color=(1, 0.97, 0.92), intensity=2.5),
            pose=look_at((60, -80, 140), (0, 0, 0)),
        )
        sc.add(
            pyrender.DirectionalLight(color=(0.85, 0.9, 1), intensity=1.4),
            pose=look_at((-80, 90, 40), (0, 0, 0)),
        )
        flags = pyrender.RenderFlags.RGBA | pyrender.RenderFlags.SHADOWS_DIRECTIONAL
        return self.r.render(sc, flags=flags)[0]


P = load()
C = np.array([4.5, 0, 6.0])


def orbit(az_deg, el_deg, dist):
    a, e = math.radians(az_deg), math.radians(el_deg)
    return C + dist * np.array([math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)])


def ease(x):
    x = min(max(x, 0), 1)
    return x * x * (3 - 2 * x)


def on_white(img):
    a = img[..., 3:4].astype(np.float32) / 255
    return (img[..., :3] * a + 255 * (1 - a)).astype(np.uint8)


def stills():
    r = Renderer(1800, 1100)
    closed = {k: (P[k], tr()) for k in ("base", "lid", "cap")}
    iio.imwrite(f"{OUT}/dictula_closed.png", r.render(closed, orbit(-48, 33, 150), C))
    exploded = {
        "base": (P["base"], tr()),
        "pcb": (P["pcb"], tr()),
        "cap": (P["cap"], tr(dx=8)),
        "lid": (P["lid"], tr(dy=19.8, dz=26.4)),
    }
    iio.imwrite(
        f"{OUT}/dictula_exploded.png", r.render(exploded, orbit(-62, 40, 230), C + [0, 7, 10])
    )
    iio.imwrite(
        f"{OUT}/pcb_scan.png",
        r.render({"pcb": (P["pcb"], tr())}, (0, -75, 95), (0, 0, 5), yfov=0.36),
    )


def video(frames=300, fps=30):
    r = Renderer(1280, 800)
    w = imageio.get_writer(
        f"{OUT}/dictula_turntable.mp4", fps=fps, codec="libx264", quality=8, pixelformat="yuv420p"
    )
    gif = []
    for i in range(frames):
        t = i / frames
        o = ease((t - 0.22) / 0.2) - ease((t - 0.75) / 0.2)  # closed → open → closed
        parts = {
            "base": (P["base"], tr()),
            "pcb": (P["pcb"], tr()),
            "cap": (P["cap"], tr(dx=8 * o)),
            "lid": (P["lid"], tr(dz=34 * o)),
        }
        rgb = on_white(
            r.render(parts, orbit(-60 + 360 * t, 36 + 16 * o, 175 + 90 * o), C + [0, 0, 17 * o])
        )
        w.append_data(rgb)
        if i % 3 == 0:
            gif.append(Image.fromarray(rgb).resize((640, 400), Image.LANCZOS))
    w.close()
    pal = [g.convert("P", palette=Image.ADAPTIVE, colors=128) for g in gif]
    pal[0].save(
        f"{OUT}/dictula_turntable.gif",
        save_all=True,
        append_images=pal[1:],
        duration=100,
        loop=0,
        optimize=True,
    )


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    if "stills" in sys.argv:
        stills()
    if "video" in sys.argv:
        video()
