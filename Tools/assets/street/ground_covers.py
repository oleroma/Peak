"""Manholes and small iron covers. Real covers were photographed from all sides by others (see SCANS); here each is looked at from
straight above, once for its colour and once for its height, cleaned of company names, and set into a collar of asphalt or concrete.

    covers()    Covers_*.jpg   8 cells of 130 cm, 4096 x 2048, and the heights in cm that belong to them

Runs in the Python that has Blender (it needs scipy).
"""
import json
import pathlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage

import street_lib as st

import ground_pictures as gp

CM, CELL, WIDE, HIGH = 130.0, 1024, 4, 2
PX = CELL / CM
OBJAVERSE = "https://huggingface.co/datasets/allenai/objaverse/resolve/main/glbs/"
SCANS = {  # name: (file, width in cm or None if it is right, credit)
    "water": ("water_manhole_cover", None, {"title": "Water Manhole Cover", "author": "Poly Haven", "licence": "CC0-1.0", "source": "https://polyhaven.com/a/water_manhole_cover"}),
    "square": ("000-115/d36b497645f14a2699d48ed727380738", 110, {"title": "Square Manhole Cover #3DST37", "author": "James", "licence": "CC-BY-4.0",
               "source": "https://sketchfab.com/3d-models/d36b497645f14a2699d48ed727380738"}),
    "round": ("000-085/206a48fa283e4b6b821b9a7b87eabf93", None, {"title": "Sewer Cover 3D scan", "author": "grafi", "licence": "CC-BY-4.0",
              "source": "https://sketchfab.com/3d-models/206a48fa283e4b6b821b9a7b87eabf93"}),
}


def scan(name):
    """The file of a scan on this machine."""
    file = SCANS[name][0]
    if "/" in file:
        return st._kept(f"{OBJAVERSE}{file}.glb", st.CACHE / "scans" / file.split("/")[1] / "scan.glb")
    listed = json.loads(st._get(f"https://api.polyhaven.com/files/{file}"))["gltf"]["2k"]["gltf"]
    folder = st.CACHE / "scans" / file
    for path, f in listed["include"].items():
        if ".." in path or path.startswith("/"):
            raise ValueError(path)
        st._kept(f["url"], folder / path)
    return st._kept(listed["url"], folder / f"{file}.gltf")


def from_above(name):
    """Colour (linear) and height in cm of a scan on a cell of 130 cm; nan where it has nothing."""
    import bpy
    import mathutils
    kept = st.CACHE / f"cover_{name}.npz"
    if kept.is_file():
        a = np.load(kept)
        return a["rgb"].astype(np.float32), a["height"].astype(np.float32)
    s = st.studio("night")
    s.world.node_tree.nodes["Background"].inputs[1].default_value = 0
    bpy.ops.import_scene.gltf(filepath=str(scan(name)))
    bpy.context.view_layer.update()
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    points = np.concatenate([np.array([tuple(o.matrix_world @ v.co) for v in o.data.vertices]) for o in meshes])
    lo, hi = points.min(0), points.max(0)
    scale = SCANS[name][1] / 100 / max(hi - lo) if SCANS[name][1] else 1.0
    for o in [o for o in bpy.data.objects if o.parent is None]:
        o.matrix_world = mathutils.Matrix.Scale(scale, 4) @ mathutils.Matrix.Translation(-mathutils.Vector((lo + hi) / 2)) @ o.matrix_world
    camera = bpy.data.objects.new("Above", bpy.data.cameras.new("Above"))
    s.collection.objects.link(camera)
    s.camera, camera.data.type, camera.data.ortho_scale, camera.location = camera, "ORTHO", CM / 100, (0, 0, 2)
    s.render.resolution_x = s.render.resolution_y = CELL
    s.render.film_transparent = True
    s.cycles.samples, s.cycles.use_denoising, s.cycles.use_adaptive_sampling, s.cycles.pixel_filter_type = 12, False, False, "BOX"
    s.render.image_settings.file_format, s.render.image_settings.color_depth = "OPEN_EXR", "32"
    views = {}
    for what in ("color", "height"):
        for m in {m for o in meshes for m in o.data.materials if m}:
            t = m.node_tree
            shader = next((n for n in t.nodes if n.type == "BSDF_PRINCIPLED"), None)
            light = t.nodes.new("ShaderNodeEmission")
            if what == "height":
                g, x, a = t.nodes.new("ShaderNodeNewGeometry"), t.nodes.new("ShaderNodeSeparateXYZ"), t.nodes.new("ShaderNodeMath")
                a.inputs[1].default_value = 1.0
                t.links.new(g.outputs["Position"], x.inputs[0])
                t.links.new(x.outputs[2], a.inputs[0])
                t.links.new(a.outputs[0], light.inputs[0])
            elif shader and shader.inputs["Base Color"].links:
                t.links.new(shader.inputs["Base Color"].links[0].from_socket, light.inputs[0])
            else:
                t.links.new(next(n for n in t.nodes if n.type == "TEX_IMAGE").outputs[0], light.inputs[0])
            t.links.new(light.outputs[0], next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
        path = st.CACHE / f"cover_{name}_{what}.exr"
        s.render.filepath = str(path)
        bpy.ops.render.render(write_still=True)
        image = bpy.data.images.load(str(path))
        views[what] = np.array(image.pixels[:], np.float32).reshape(CELL, CELL, 4)[::-1]
        path.unlink()
    alpha = views["height"][..., 3]
    height = np.where(alpha > 0.5, (views["height"][..., 0] / np.maximum(alpha, 1e-3) - 1) * 100, np.nan)
    colour = views["color"][..., :3] / np.maximum(views["color"][..., 3:], 1e-3)
    np.savez_compressed(kept, rgb=colour.astype(np.float16), height=height.astype(np.float32))
    return colour, height


# ---------------------------------------------------------------- drawing

yy, xx = np.mgrid[:CELL, :CELL].astype(np.float32)
X, Y = (xx + 0.5) / PX - CM / 2, (yy + 0.5) / PX - CM / 2
SHAPE = (CELL, CELL)
blur, smooth = ndimage.gaussian_filter, gp.smooth


def resized(a, factor, at=(0.0, 0.0), turn=0.0, order=1, fill=np.nan):
    """A cell made smaller by `factor` round its middle and moved to `at` cm."""
    c, s = np.cos(turn), np.sin(turn)
    x, y = (X - at[0]) / factor, (Y - at[1]) / factor
    x, y = x * c + y * s, y * c - x * s
    where = ((y + CM / 2) * PX - 0.5, (x + CM / 2) * PX - 0.5)
    if factor < 0.7:  # keeps it from sparkling
        width = 0.45 / factor
        a = blur(np.nan_to_num(a), (width, width) + (0,) * (a.ndim - 2))
    if a.ndim == 3:
        return np.stack([ndimage.map_coordinates(a[..., k], where, order=order, mode="constant", cval=0) for k in range(a.shape[2])], -1)
    return ndimage.map_coordinates(a, where, order=order, mode="constant", cval=fill)


def grey(colour):
    """Concrete with most of its colour taken away; the photograph has a green cast."""
    return colour.mean(-1, keepdims=True) * np.array([1.0, 0.975, 0.93]) * 0.85 + colour * 0.15


def noisy(seed, size, octaves=4):
    return gp.soft(SHAPE, size * PX, seed, octaves)


class Cell:
    """Colour, slopes, roughness, metal and height of one cell, and the outline up to which it is stone or iron."""

    def __init__(self, seed):
        self.seed = seed
        self.colour, self.slope = np.zeros(SHAPE + (3,), np.float32), np.zeros(SHAPE + (2,), np.float32)
        self.rough, self.metal, self.high, self.shade = np.full(SHAPE, 0.9, np.float32), np.zeros(SHAPE, np.float32), np.zeros(SHAPE, np.float32), np.ones(SHAPE, np.float32)

    def lay(self, mask, colour=None, slope=None, rough=None, metal=None, high=None, shade=None):
        for name, value in (("colour", colour), ("slope", slope), ("rough", rough), ("metal", metal), ("high", high), ("shade", shade)):
            if value is not None:
                old = getattr(self, name)
                m = mask[..., None] if old.ndim == 3 else mask
                setattr(self, name, (old * (1 - m) + value * m).astype(np.float32))

    def collar(self, inner, outer, kind="asphalt", top=1.05, foot=0.14):
        """`inner` and `outer` are distances in cm: negative inside the iron, and to the collar's outer edge (negative inside)."""
        s = self.seed
        turn = np.random.default_rng(s).integers(0, 900, 2)
        if kind == "asphalt":
            photo, bumps = np.roll(gp.linear(gp.photo("asphalt_track", "color", 1575)), turn, (0, 1))[:CELL, :CELL], np.roll(gp.slopes_of(gp.photo("asphalt_track", "normal", 1575)), turn, (0, 1))[:CELL, :CELL]
            colour = photo * np.array([2.4, 2.9, 3.1]) * (0.75 + 0.5 * noisy(s + 1, 25)[..., None]) * 1.1
            rough = 0.88
        else:
            photo, bumps = np.roll(gp.linear(gp.photo("granular_concrete", "color", 1890)), turn, (0, 1))[:CELL, :CELL], np.roll(gp.slopes_of(gp.photo("granular_concrete", "normal", 1890)), turn, (0, 1))[:CELL, :CELL]
            colour = grey(photo) * 0.42 * (0.72 + 0.55 * noisy(s + 1, 30)[..., None])
            rough = 0.92
        width = np.maximum(inner - outer, 1e-3)
        t = np.clip(inner / width, 0, 1)
        lumps = (noisy(s + 2, 9, 3) - 0.5) * 0.22 + (noisy(s + 3, 1.6, 2) - 0.5) * 0.10
        high = foot + (top - foot) * (1 - smooth(t, 0.05, 1.0) if kind == "asphalt" else 1 - smooth(t, 0.82, 1.0)) + lumps * smooth(-outer, 0, 2.5)
        seal = np.exp(-((outer + 1.6) / 1.5) ** 2) * smooth(noisy(s + 4, 14), 0.2, 0.6) if kind == "asphalt" else np.exp(-np.abs(outer) / 0.9) * 0.6
        dirt = np.exp(-np.maximum(inner, 0) / 2.2) * 0.75
        colour = colour * (1 - 0.72 * np.maximum(seal, dirt)[..., None])
        self.lay(np.ones(SHAPE, np.float32), colour, bumps, rough - 0.10 * seal * (kind == "asphalt"), 0.0, high)

    def iron(self, mask, colour, relief, top=1.2, bright=1.0, grime=0.6):
        """`relief` in cm, 0 is the walked top. Tops are rubbed by wheels and shoes, dirt lies in between."""
        up = smooth(relief, -0.32, -0.05)
        rub = up * (0.35 + 0.65 * noisy(self.seed + 5, 18)) * bright
        c = colour * (1 - grime * (1 - up)[..., None] * np.array([0.75, 0.82, 0.88]))
        c = c * (1 - 0.45 * rub[..., None]) + np.array([0.17, 0.155, 0.145]) * 0.45 * rub[..., None]
        self.lay(mask, c, 0.0, 0.93 - 0.46 * rub, 0.55 * rub, top + relief, np.clip(1 + relief * 0.8, 0.25, 1))

    def cut(self, seam, width=0.35, depth=0.5):
        """A gap full of dirt where `seam`, a distance in cm, is 0."""
        gap = 1 - smooth(np.abs(seam) + (noisy(self.seed + 6, 2.5) - 0.5) * 0.3, width * 0.6, width * 1.5)
        self.lay(gap, np.array([0.022, 0.02, 0.018]) * (0.6 + noisy(self.seed + 7, 0.6, 2)[..., None]), 0.0, 0.97, 0.0, self.high - depth, 0.4)


def flattened(height, inside, scale=1.0, reach=9.0, low=-0.7, up=0.3):
    """The relief of a scan without the bend of the whole."""
    h = np.where(np.isnan(height) | ~inside, 0, height)
    w = blur((~np.isnan(height) & inside).astype(np.float32), reach * PX)
    level = blur(h, reach * PX) / np.maximum(w, 1e-3)
    r = np.where(inside, np.nan_to_num(height, nan=-2.0) - level, 0) * scale
    return np.clip(r - np.percentile(r[inside], 88), low, up)


def lettering(text, size, at=(0, 0)):
    """Raised letters as a mask, `size` cm high."""
    big = Image.new("L", (CELL * 2, CELL * 2), 0)
    font = ImageFont.load_default(size=size * PX * 2 / 0.72)
    ImageDraw.Draw(big).text(((at[0] + CM / 2) * PX * 2, (at[1] + CM / 2) * PX * 2), text, font=font, fill=255, anchor="mm", stroke_width=2)
    return np.asarray(big.resize((CELL, CELL), Image.LANCZOS), np.float32) / 255


def rounded(x, y, half_x, half_y, corner):
    """Distance in cm to a rounded rectangle, negative inside."""
    dx, dy = np.abs(x) - half_x + corner, np.abs(y) - half_y + corner
    return np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) - corner


def wobble(seed, size=24, much=3.0):
    return (noisy(seed, size, 4) - 0.5) * 2 * much


def merged(cells):
    """Small covers share a cell: each quarter belongs to one of them."""
    whole = Cell(0)
    for (sx, sy), c in cells:
        mask = ((np.sign(X) == sx) & (np.sign(Y) == sy)).astype(np.float32)
        whole.lay(mask, c.colour, c.slope, c.rough, c.metal, c.high, c.shade)
    return whole


def draw():
    """All cells, and for each cover (cell, middle in cm, field of the distance to its edge)."""
    cells, edges = {}, {}
    R = np.hypot(X, Y)

    rgb, h = from_above("water")
    a = Cell(11)
    outer = R - 52 - wobble(21, 26, 4.5)
    a.collar(R - 34.3, outer)
    relief = np.clip(np.nan_to_num(h, nan=-9) - 3.38, -0.75, 0)
    worn = (0.55 + 0.75 * noisy(22, 14, 5)) * (0.86 + 0.28 * noisy(23, 1.2, 3))
    a.iron(1 - smooth(R, 34.0, 34.4), rgb * worn[..., None] * np.array([1.12, 1.0, 0.92]), blur(relief, 0.6) - 0.05 * noisy(24, 1.0, 3), bright=0.8, grime=0.75)
    a.cut(R - 34.5)
    cells[0], edges["ManholeA"] = a, (0, (0, 0), outer)

    rgb, h = from_above("round")
    b = Cell(12)
    outer = rounded(X, Y, 56, 50, 4) - wobble(31, 20, 2.2)
    b.collar(R - 38.0, outer, top=0.95)
    inside = R < 36.5
    relief = flattened(h, inside, 1.15)
    moss = smooth(38.6 + wobble(32, 5, 1.6) - R, 0, 0.8)
    b.lay(moss, rgb * 0.62, 0.0, 0.95, 0.0, 1.0 + 0.12 * noisy(33, 1.5, 3), 0.8)
    b.iron(1 - smooth(R, 36.2, 36.7), rgb ** 1.15 * 0.80, relief, grime=0.45)
    cells[1], edges["ManholeB"] = b, (1, (0, 0), outer)

    rgb, h = from_above("square")
    c = Cell(13)
    frame = rounded(X + 1.0, Y + 0.7, 47.8, 47.5, 4.5)
    outer = rounded(X, Y, 61.5, 60.5, 2.5) - wobble(41, 16, 1.1)
    c.collar(frame, outer, kind="concrete", top=1.0, foot=0.2)
    name = R_at(-1.8, -0.5)
    hide = 1 - smooth(name, 14.6, 15.6)  # the telephone company's letters
    flat = blur(rgb, (9, 9, 0)) * (0.86 + 0.28 * noisy(43, 0.8, 3)[..., None])
    rgb = rgb * (1 - hide[..., None]) + flat * hide[..., None]
    h = np.nan_to_num(h) * (1 - hide) + blur(np.nan_to_num(h), 14) * hide
    relief = flattened(h, frame < 0, 1.7, reach=6.0, low=-0.55)
    ring = (np.exp(-((name - 13.4) / 0.5) ** 2) + np.exp(-((name - 5.5) / 0.5) ** 2)) * 0.25
    band = smooth(frame, -3.9, -3.3)  # the frame is smooth, the scan of it is not
    relief = (relief + ring * hide - 0.1 * hide) * (1 - band) - 0.06 * band * (1 + noisy(44, 2, 3))
    c.iron(1 - smooth(frame, -0.3, 0.1), rgb ** 1.1 * 0.55, relief, grime=0.45, bright=0.55)
    c.cut(frame + 3.6, 0.3, 0.45)
    c.cut(frame - 0.2, 0.5, 0.35)
    line = gp.crack_line(np.random.default_rng(4), ((47 + 65) * PX, (44 + 65) * PX), ((63 + 65) * PX, (61 + 65) * PX), 1.0)
    c.cut(gp.distance_to(line, SHAPE, 40)[0] / PX, 0.12, 0.35)
    line = gp.crack_line(np.random.default_rng(5), ((-49 + 65) * PX, (10 + 65) * PX), ((-63 + 65) * PX, (16 + 65) * PX), 1.0)
    c.cut(gp.distance_to(line, SHAPE, 40)[0] / PX, 0.12, 0.35)
    cells[2], edges["ManholeC"] = c, (2, (0, 0), outer)

    # The lid of a cellar or of a meter: the pattern of the same scan between new edges.
    u = Cell(14)
    half = 30 - 3.2
    at = (np.clip((Y / 41.5 * 41 + 65) * PX - 0.5, 0, CELL - 1), np.clip((-43.5 + np.abs(X) * 0.98 + 65) * PX - 0.5, 0, CELL - 1))
    plate = np.stack([ndimage.map_coordinates(rgb[..., k], at, order=1) for k in range(3)], -1)
    bars = ndimage.map_coordinates(flattened(h, frame < -4, 1.7, reach=6.0, low=-0.55), at, order=1)
    lid = rounded(X, Y, half, 41.8, 1.0)
    outer = rounded(X, Y, 33.2, 48.2, 1.2) - wobble(51, 9, 0.35)
    rust = smooth(noisy(56, 9, 5), 0.45, 0.8)[..., None] * 0.7
    metal = np.array([0.088, 0.078, 0.071]) * (1 - rust) + np.array([0.125, 0.062, 0.034]) * rust
    u.lay(np.ones(SHAPE, np.float32), grey(gp.linear(gp.photo("granular_concrete", "color", 1890))[:CELL, :CELL]) * 0.40, gp.slopes_of(gp.photo("granular_concrete", "normal", 1890))[:CELL, :CELL], 0.92, 0.0,
          0.16 + 0.55 * smooth(-outer, 0, 1.2) + 0.08 * noisy(53, 2, 3), 1.0)
    u.iron(1 - smooth(rounded(X, Y, 30, 45, 1.5), -0.2, 0.1), metal * (0.6 + 0.8 * noisy(54, 7))[..., None], np.zeros(SHAPE, np.float32) - 0.05, top=1.0)
    plate = plate.mean(-1, keepdims=True) * np.array([1.02, 0.98, 0.94]) * 0.75 + plate * 0.25  # steel rather than rust, or it looks like parquet
    u.iron(1 - smooth(lid, -0.2, 0.1), plate ** 1.1 * 0.42 * (0.6 + 0.7 * noisy(55, 12)[..., None]), bars, top=1.0, grime=0.7)
    u.cut(lid - 0.1, 0.28, 0.45)
    for sign in (-1, 1):  # finger holes
        hole = rounded(X, Y - sign * 36, 2.6, 0.9, 0.9)
        u.lay(1 - smooth(hole, -0.25, 0.1), np.array([0.008, 0.007, 0.006]), 0.0, 1.0, 0.0, 0.25, 0.1)
    u.cut(rounded(X, Y, 30, 45, 1.5) - 0.1, 0.25, 0.25)
    cells[3], edges["CoverUtility"] = u, (3, (0, 0), outer)

    # Small ones.
    small = []
    q = CM / 4
    rgb, h = from_above("water")
    w = Cell(15)
    k = 12.5 / 34.55
    at = (-q, -q)
    r = R_at(*at)
    outer = r - 21 - wobble(61, 11, 2.6)
    w.collar(r - 14.6, outer, top=0.95)
    w.iron(1 - smooth(r, 14.2, 14.6), metal * (0.6 + 0.8 * noisy(62, 6))[..., None], -0.05 * noisy(63, 2, 3), top=1.05, bright=0.5)
    w.iron(1 - smooth(r, 12.2, 12.5), resized(rgb, k, at) * 1.1, resized(np.clip(np.nan_to_num(h, nan=2.6) - 3.38, -0.75, 0), k, at, fill=-0.7) * 0.8, top=1.05)
    w.cut(r - 12.7, 0.22, 0.4)
    w.cut(r - 14.7, 0.25, 0.3)
    small.append(((-1, -1), w))
    edges["CoverWater"] = (4, at, outer)

    g = Cell(16)
    at = (q, -q)
    x, y = X - at[0], Y - at[1]
    box = rounded(x, y, 12.5, 12.5, 1.5)
    outer = rounded(x, y, 19.5, 18.5, 3) - wobble(71, 9, 1.5)
    g.collar(box, outer, top=0.95)
    lid = rounded(x, y, 9.8, 9.8, 1.2)
    letters = lettering("GAS", 5.2, at)
    studs = smooth(0.62 - np.hypot((x + 50) % 2.6 - 1.3, (y + 50) % 2.6 - 1.3), 0, 0.3) * (np.abs(y) > 4.6)
    g.iron(1 - smooth(box, -0.2, 0.1), metal * (0.6 + 0.8 * noisy(72, 6))[..., None], -0.05 * noisy(73, 2, 3), top=1.05, bright=0.5)
    g.iron(1 - smooth(lid, -0.2, 0.1), metal * (0.6 + 0.8 * noisy(74, 5))[..., None], np.maximum(blur(letters, 0.8), studs) * 0.42 - 0.45, top=1.08)
    g.cut(lid - 0.1, 0.22, 0.4)
    g.cut(box - 0.1, 0.25, 0.3)
    small.append(((1, -1), g))
    edges["CoverGas"] = (4, at, outer)

    rgb, h = from_above("round")
    o = Cell(17)
    at = (-q, q)
    r = R_at(*at)
    k = 19.0 / 36.5
    outer = np.maximum(np.abs(X - at[0]), np.abs(Y - at[1])) - 26.5 - wobble(81, 8, 0.5)
    stone = np.tile(gp.linear(gp.photo("gravel_embedded_concrete", "color", 788)), (2, 2, 1))[:CELL, :CELL]
    stone_n = np.tile(gp.slopes_of(gp.photo("gravel_embedded_concrete", "normal", 788)), (2, 2, 1))[:CELL, :CELL]
    o.lay(np.ones(SHAPE, np.float32), stone * np.array([0.74, 0.77, 0.80]) * (0.7 + 0.5 * noisy(82, 12)[..., None]) * (1 - 0.6 * np.exp(-np.maximum(r - 19, 0) / 1.5)[..., None]), stone_n * 0.9, 0.8, 0.0,
          0.18 + 0.72 * smooth(-outer, 0, 1.0) - 0.1 * noisy(83, 1.2, 2), 1.0)
    o.iron(1 - smooth(r, 18.8, 19.1), resized(rgb, k, at) ** 1.15 * 0.62, resized(flattened(h, R < 36.5, 1.0), k, at, fill=0.0) * 0.9, top=1.0, grime=0.4)
    o.cut(r - 19.2, 0.3, 0.3)
    small.append(((-1, 1), o))
    edges["CoalCover"] = (4, at, outer)
    cells[4] = merged(small)
    return cells, edges


def R_at(x, y):
    return np.hypot(X - x, Y - y)


def covers():
    cells, edges = draw()
    colour, orm = np.full((CELL * HIGH, CELL * WIDE, 3), 60, np.uint8), np.full((CELL * HIGH, CELL * WIDE, 3), 255, np.uint8)
    normal = np.full((CELL * HIGH, CELL * WIDE, 3), (128, 128, 255), np.uint8)
    heights = np.zeros((CELL * HIGH, CELL * WIDE), np.float16)
    for i, c in cells.items():
        at = slice(i // WIDE * CELL, (i // WIDE + 1) * CELL), slice(i % WIDE * CELL, (i % WIDE + 1) * CELL)
        colour[at] = gp.coded(c.colour)
        normal[at] = gp.packed(c.slope * 0.9 + gp.bent(blur(c.high, 0.7), PX, 0.8))
        orm[at] = (np.stack([np.clip(c.shade, 0, 1), np.clip(c.rough, 0.3, 1), np.clip(c.metal, 0, 1)], -1) * 255 + 0.5).astype(np.uint8)
        heights[at] = c.high
    gp.keep(gp.FOLDER, "Covers", colour, normal, orm, CELL * WIDE)
    np.savez_compressed(st.CACHE / "cover_heights.npz", heights=heights, **{f"edge_{name}": field.astype(np.float32) for name, (_, _, field) in edges.items()},
                        places=np.array({name: (cell, middle) for name, (cell, middle, _) in edges.items()}, dtype=object))


def heights():
    path = st.CACHE / "cover_heights.npz"
    if not path.is_file():
        covers()
    return np.load(path, allow_pickle=True)


if __name__ == "__main__":
    covers()
