"""Turns sculptures into points of light for the start screen: Content/Menu/Lights.bin.

python Tools/menu/bake.py <folder for the downloads> <Antonio SemiBold as ttf> [picture.png of all figures]

Little endian: "LITE", then 16 bit numbers: figures, points of each, letters' strands, letters' rows.
Every figure: points of { int16 x, y, z, 32767 is 1; int8 nx, ny, nz, 127 is 1; uint8 how bright its own colour is, 100 is usual }.
Height goes from -1 to 1 or the width does, whichever is larger; x is to the right, y up, z towards the eye.
The title: strands x rows of { uint8 how much of the letter is there }.
Needs numpy, scipy, trimesh, pillow. The models are downloaded again from Objaverse, credits are in Content/Menu/SOURCES.md.
"""
import concurrent.futures
import math
import struct
import sys
import urllib.request
from pathlib import Path

import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter

ROOT = Path(__file__).resolve().parents[2]
BASE = "https://huggingface.co/datasets/allenai/objaverse/resolve/main/"
POINTS, MANY, STRANDS, ROWS = 15000, 260000, 440, 190
# name: address, then how it stands in front of the eye in degrees: turned round, tipped forwards, rolled
MODELS = {
    "eagle": ("glbs/000-011/9f25e7c83840435396225970ba47b75e.glb", 0, -62, 0), "stag": ("glbs/000-080/5d6c6d1918b64f75b76f321e8bc7a0ee.glb", 152, 4, 0), "raven": ("glbs/000-116/ec9c0ac738fd4495af334ea2092e8d89.glb", 12, 4, 0),
    "key": ("glbs/000-067/a4aca11a2259462f8735a60eead33962.glb", 18, 6, -14), "snake": ("glbs/000-036/2b0c944a3f154ba58cc124ddabd8c806.glb", 60, 8, 0), "owl": ("glbs/000-081/19c989a6681145bc999c332699eb852e.glb", 4, 4, 0),
    "lion": ("glbs/000-059/c2491d01807640a48a893207528f65ee.glb", 44, 6, 0), "crown": ("glbs/000-027/5689a9525a2c425d93f7d483b93d8cfa.glb", 16, 16, 0), "butterfly": ("glbs/000-011/20a41658fa284141815977b277a08520.glb", 22, 8, -8), "hourglass": ("glbs/000-106/5e6cfe2d5543419dad355550c01f79d0.glb", 10, 10, 0),
    "wolf": ("glbs/000-109/b195f0e1b7be4ec9b8d2f6d55006133a.glb", -18, 5, 0),
    "falcon": ("glbs/000-136/8ccec652c6894dc08654807b77911bbb.glb", -84, 3, 0), "nefertiti": ("glbs/000-015/ce5b14926e494558ab584375a8d63ca7.glb", 34, 2, 0),
    "sphinx": ("glbs/000-050/67b3007d2707483393ca4a3ee94ac759.glb", 200, 4, 0),
    "nike": ("glbs/000-154/4edd6459f2834e7ab0b395e71cee2513.glb", -32, 2, 0),
    "dragon": ("glbs/000-101/5f150cd861a245008045b89cdb6fbb7c.glb", 192, 6, 0),
    "sunstone": ("glbs/000-008/4b49a7f89c894df9b9f02786e23a8fc0.glb", 0, 82, 0),
    "cat": ("glbs/000-148/2c315a3fdd3140a8a4d1f53f3d7e3d12.glb", 78, 4, 0),
    "udjat": ("glbs/000-046/7300d219ed944585ace4b2509bef4f6e.glb", 188, 2, 0),
    "ship": ("glbs/000-146/d32f48fd2be64f948ee4d80a6da70ae8.glb", 74, 8, 0),
    "moai": ("glbs/000-066/7099390468214c2dbcf283454e7b5c8a.glb", 48, 2, 0),
    "griffin": ("glbs/000-146/70beb7bc734e4ab18b282873375f593b.glb", 66, 4, 0)}
CARVED = {"sunstone": (0.9, 7.0), "udjat": (1.2, 12.0)}  # flat stones, and how fine and how wide their grooves are
ORDER = ["eagle", "eagle2", "moon", "wolf", "sphinx", "nike", "stag", "tree", "dragon", "sunstone", "key", "raven", "cat", "udjat", "falcon", "nefertiti",
         "ship", "moai", "snake", "eye", "owl", "labyrinth", "griffin", "ouroboros", "crown", "lion", "butterfly", "hourglass"]


def turn(yaw, pitch, roll):
    y, p, r = np.radians([yaw, pitch, roll])
    ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    rx = np.array([[1, 0, 0], [0, math.cos(p), -math.sin(p)], [0, math.sin(p), math.cos(p)]])
    rz = np.array([[math.cos(r), -math.sin(r), 0], [math.sin(r), math.cos(r), 0], [0, 0, 1]])
    return rz @ rx @ ry


def fit(p):
    middle = (p.max(0) + p.min(0)) / 2
    return (p - middle) / np.abs(p - middle)[:, :2].max()


def brightness(mesh, points, faces):
    """Of the model's own colours at these points, 1 on average."""
    try:
        picture = mesh.visual.material.baseColorTexture or mesh.visual.material.image
        weights = trimesh.triangles.points_to_barycentric(mesh.triangles[faces], points)
        uv = (mesh.visual.uv[mesh.faces[faces]] * weights[:, :, None]).sum(1) % 1.0
        grey = np.asarray(picture.convert("L"), dtype=float)
        light = grey[((1 - uv[:, 1]) * (grey.shape[0] - 1)).astype(int), (uv[:, 0] * (grey.shape[1] - 1)).astype(int)] / 255
        return np.clip(light / max(light.mean(), 0.02), 0.25, 2.4)
    except (AttributeError, TypeError, ValueError):
        return np.ones(len(points))


def model(name, folder):
    address, yaw, pitch, roll = MODELS[name]
    file = folder / f"{name}.glb"
    if not file.exists():
        file.write_bytes(urllib.request.urlopen(BASE + address, timeout=60).read())
    count = MANY
    parts = [g for g in trimesh.load(file, force="scene").dump() if hasattr(g, "faces") and len(g.faces)]
    areas = np.array([g.area for g in parts])
    p, n, light = [], [], []
    for part, share in zip(parts, areas / areas.sum()):
        if round(count * share) < 1:
            continue
        points, faces = trimesh.sample.sample_surface(part, round(count * share), seed=5)
        p.append(points)
        n.append(part.face_normals[faces])
        light.append(brightness(part, points, faces))
    p, n, light = np.concatenate(p), np.concatenate(n), np.concatenate(light)
    if name == "hourglass":  # it was scanned lying askew
        axis = np.linalg.svd(p - p.mean(0), full_matrices=False)[2][0]
        axis *= np.sign(axis[1])
        lean = trimesh.geometry.align_vectors(axis, [0, 1, 0])[:3, :3]
        p, n = p @ lean.T, n @ lean.T
    around = turn(yaw, pitch, roll)
    if name == "butterfly":  # wings are thin, both sides count
        n = np.where((n @ around.T)[:, 2:3] < 0, -n, n)
    p, n = fit(p @ around.T), n @ around.T
    if name in CARVED:
        light = light ** 0.3 * carved(p, n, *CARVED[name])
    return p, n, light


def carved(p, n, fine, wide):
    """1 on what stands out of a flat stone, near 0 in its grooves: a relief shows little by its shading alone."""
    front = n[:, 2] > 0.1
    cell = ((p[:, 1::-1] + 1.1) / 2.2 * 330).astype(int)
    heights, there = np.zeros((330, 330)), np.zeros((330, 330))
    np.add.at(heights, tuple(cell[front].T), p[front, 2])
    np.add.at(there, tuple(cell[front].T), 1.0)

    def mean(width):
        return gaussian_filter(heights, width) / np.maximum(gaussian_filter(there, width), 1e-4)
    out = (mean(fine) - mean(wide))[tuple(cell.T)]
    spread = np.std(out[front])
    return np.where(front, 0.04 + 1.0 / (1.0 + np.exp(-3.0 * out / spread)), 0.04)


def choose(name, made, count, rng):
    """Where light falls there are many points, in the shade few: the darkness draws the figure as much as the light."""
    p, n, light = made
    cell = 0.016
    place = ((p[:, 0] + 1.1) / cell).astype(int) * 400 + ((p[:, 1] + 1.1) / cell).astype(int)
    nearest = np.full(place.max() + 1, -9.0)
    np.maximum.at(nearest, place, p[:, 2])
    seen = p[:, 2] > nearest[place] - (0.5 if name in ("tree", "labyrinth", "eye") else 0.07)
    shade = np.clip(n @ np.array([-0.5, 0.62, 0.6]), 0, 1) ** 1.6
    edge = np.clip(1 - np.abs(n[:, 2]), 0, 1) ** 4
    weight = (0.03 + shade ** 1.25 + 0.5 * edge) * light ** (2.4 if name in ("moon", "ouroboros", *CARVED) else 1.5) * np.where(seen, 1.0, 0.05)
    if name != "moon":
        weight *= np.where(n[:, 2] > -0.1, 1.0, 0.15)
    return rng.choice(len(p), count, replace=False, p=weight / weight.sum())


def moon(rng):
    v = rng.normal(size=(MANY, 3))
    n = v / np.linalg.norm(v, axis=1)[:, None]
    light, bumped = np.ones(MANY), n.copy()
    for _ in range(9):  # the dark seas
        c = rng.normal(size=3); c /= np.linalg.norm(c)
        light -= 0.5 * np.exp(-(((1 - n @ c) / rng.uniform(0.05, 0.22)) ** 2))
    for _ in range(90):
        c = rng.normal(size=3); c /= np.linalg.norm(c)
        size, off = rng.uniform(0.05, 0.2) ** 1.2, np.arccos(np.clip(n @ c, -1, 1))
        inside = off / size
        away = n - c
        bumped += (away / (np.linalg.norm(away, axis=1)[:, None] + 1e-6)) * (np.where(inside < 1.25, np.sin(np.clip(inside, 0, 1.25) * math.pi / 0.625) * -0.55, 0))[:, None]
        light += 0.6 * np.exp(-(((inside - 1) / 0.16) ** 2))
    return n * 0.98, bumped / np.linalg.norm(bumped, axis=1)[:, None], np.clip(light, 0.25, 2.2)


def eye(rng):
    """Lids, lashes, the fibres of the iris round a black pupil, and a spot of light."""
    def curve(x, high, up):  # of a lid, -1 to 1
        return up * high * (1 - np.abs(x) ** 2.1) + 0.05 * x
    p, light = [], []
    for up, high, thick, count in ((1, 0.56, 0.030, 26000), (-1, 0.40, 0.018, 14000), (1, 0.70, 0.022, 9000)):
        x = rng.uniform(-1, 1, count) * (1 if high < 0.6 else 0.86)
        spread = rng.normal(size=count) * thick * (1.1 - x ** 2)
        p.append(np.stack([x, curve(x, high, up) + spread, 0.22 * (1 - x ** 2)], 1)); light.append(np.full(count, 1.2 if high != 0.70 else 0.5))
    for k in range(64):  # lashes
        x0 = -0.93 + 1.86 * k / 63
        u = rng.random(420)
        long = 0.20 * (0.5 + 0.5 * math.sin(k * 2.4) ** 2) * (1.15 - x0 ** 2)
        p.append(np.stack([x0 + u * long * (x0 * 1.3 + 0.1), curve(x0, 0.56, 1) + u * long * (1 - 0.35 * u), 0.22 * (1 - x0 ** 2) + u * 0.12], 1)); light.append(1.1 - u)
    count = 120000
    angle, u = rng.random(count) * 2 * math.pi, rng.random(count) ** 0.7
    r = 0.15 + 0.29 * u
    strands = 0.5 + 0.5 * np.sin(angle * 57 + 2.2 * np.sin(angle * 9) + 5 * u)
    y = np.sin(angle) * r + 0.05
    x = np.cos(angle) * r
    inside = (y < curve(x, 0.54, 1)) & (y > curve(x, 0.38, -1))
    p.append(np.stack([x, y, 0.26 - 0.3 * r ** 2], 1)[inside])
    light.append((0.15 + 1.7 * strands ** 3 + 1.4 * np.exp(-(((u - 1) / 0.08) ** 2)) + 0.9 * np.exp(-((u / 0.12) ** 2)))[inside])
    spot = rng.normal(size=(2500, 2)) * 0.022
    p.append(np.concatenate([spot + [-0.09, 0.16], np.full((2500, 1), 0.3)], 1)); light.append(np.full(2500, 2.2))
    p, light = np.concatenate(p), np.concatenate(light)
    return p * 0.98, np.tile([0.0, 0.3, 0.95], (len(p), 1)), light


def ouroboros(rng):
    """The snake that bites its own tail, with scales."""
    count = 230000
    along, around = rng.random(count), rng.random(count) * 2 * math.pi  # along: from the neck round to the tip of the tail
    ring = 0.78

    def body(u):
        return 0.018 + 0.125 * np.clip(1 - u, 0, 1) ** 0.62 * (0.72 + 0.28 * np.clip(u / 0.16, 0, 1))

    def tube(angle, off, thick, flat, turn_):
        """A place on a tube round the ring, and the way it faces. Angle 0 is at the top and runs clockwise."""
        out = np.stack([np.sin(angle), np.cos(angle), np.zeros_like(angle)], 1)
        side, front = np.cos(turn_), np.sin(turn_)
        way = out * side[:, None] + np.array([0.0, 0.0, 1.0]) * front[:, None]
        return out * (ring + off)[:, None] + out * (side * thick)[:, None] + np.array([0.0, 0.0, 1.0]) * (front * thick * flat)[:, None], way
    whole = 2 * math.pi
    start = 0.34  # where the neck begins, the head reaches back from it to the tail
    keep = rng.random(count) < (body(along) + 0.02) / 0.165
    u, a = along[keep], around[keep]
    p, n = tube(start + u * (whole - start + 0.02), np.zeros(len(u)), body(u), 1.0, a)
    # Scales lie in a lattice of diamonds that gets finer with the body, with plain plates along the belly, inside.
    row, column = u * 40 * (1 + 0.5 * u), a / whole * 10
    one, two = np.abs(((row + column) % 1) - 0.5) * 2, np.abs(((row - column) % 1) - 0.5) * 2
    scale = np.clip(1.25 - np.maximum(one, two) ** 5 * 1.6, 0.02, 1.25)
    belly = np.cos(a) < -0.72
    light = np.where(belly, np.clip(1.2 - np.abs((u * 78 % 1) - 0.5) ** 4 * 22, 0.1, 1.1), scale)
    # The head: broad behind the eyes, narrow at the snout, two jaws with the tail between them.
    count = 52000
    v, a = rng.random(count), rng.random(count) * whole  # v: from the neck to the snout
    broad = np.interp(v, [0, 0.25, 0.45, 0.7, 0.9, 1.0], [0.105, 0.165, 0.170, 0.115, 0.080, 0.015])
    angle = start + 0.02 - v * 0.52
    upper = np.cos(a) > 0
    gape = np.clip(v - 0.3, 0, 1) * 0.13
    q, m = tube(angle, np.where(upper, gape, -gape) + 0.01, broad * np.where(upper, 0.85, 0.62), 1.0, a)
    glow = 0.62 + 0.5 * np.exp(-((np.abs(np.cos(a)) / 0.16) ** 2)) * (v > 0.32)
    # An eye on the side that is turned to us.
    eyes = np.array([math.sin(start + 0.02 - 0.5 * 0.52), math.cos(start + 0.02 - 0.5 * 0.52)]) * (ring + 0.115)
    off = np.linalg.norm(q[:, :2] - eyes, axis=1)
    glow = np.where(q[:, 2] > 0, np.where(off < 0.016, 0.02, np.where(off < 0.036, 2.6, np.where(off < 0.048, 0.05, glow))), glow)
    p, n, light = np.concatenate([p, q]), np.concatenate([n, m]), np.concatenate([light, glow])
    return p, n, light


def rods(lines, rng):
    """Points on round rods: from, to, how thick at both ends."""
    a, b, ra, rb = (np.array(v, dtype=float) for v in zip(*lines))
    weight = np.linalg.norm(b - a, axis=1) * (ra + rb + 0.006)
    which = rng.choice(len(lines), MANY, p=weight / weight.sum())
    u, angle = rng.random(MANY), rng.random(MANY) * 2 * math.pi
    along = (b - a)[which]
    along /= np.linalg.norm(along, axis=1)[:, None]
    side = np.cross(along, [0.31, 0.2, 0.93]); side /= np.linalg.norm(side, axis=1)[:, None]
    n = side * np.cos(angle)[:, None] + np.cross(along, side) * np.sin(angle)[:, None]
    r = ra[which] + (rb - ra)[which] * u
    return a[which] + (b - a)[which] * u[:, None] + n * r[:, None], n


def tree(rng):
    lines = []

    def grow(at, way, length, thick, left):
        bend = way + rng.normal(size=3) * 0.13 + np.array([0, 0.05, 0])
        middle = at + way * length * 0.5
        end = middle + bend / np.linalg.norm(bend) * length * 0.5
        lines.extend([(at, middle, thick, thick * 0.86), (middle, end, thick * 0.86, thick * 0.7)])
        if left:
            twist = rng.random() * 6.28
            for k in range(3 if left > 4 else 2 + (rng.random() < 0.4)):
                turned = np.array([math.cos(twist + k * 2.3), 0.0, math.sin(twist + k * 2.3)]) * rng.uniform(0.55, 0.95) + bend * 0.85
                grow(end, turned / np.linalg.norm(turned), length * rng.uniform(0.7, 0.84), thick * 0.62, left - 1)

    grow(np.array([0.0, 0, 0]), np.array([0.03, 1.0, 0]), 0.62, 0.085, 7)
    for k in range(6):
        out = np.array([math.cos(k * 1.05), -0.35, math.sin(k * 1.05)])
        lines.append((np.array([0, 0.06, 0]), out * rng.uniform(0.28, 0.42), 0.06, 0.012))
    p, n = rods(lines, rng)
    return fit(p), n, np.ones(MANY)


def labyrinth(rng):
    """A round maze of seven rings, every place in it can be reached."""
    rings, cells = 7, 24
    doors, seen, path = set(), {(0, 0)}, [(0, 0)]
    while path:
        r, c = path[-1]
        ways = [w for w in ((r + 1, c), (r - 1, c), (r, (c + 1) % cells), (r, (c - 1) % cells)) if 0 <= w[0] < rings and w not in seen]
        if not ways:
            path.pop()
            continue
        way = ways[rng.integers(len(ways))]
        doors |= {((r, c), way), (way, (r, c))}
        seen.add(way)
        path.append(way)
    radius = lambda ring: 0.16 + 0.84 * ring / rings
    walls = []  # a flat piece each: from angle, to angle, from radius, to radius
    step = 2 * math.pi / cells
    for r in range(rings + 1):
        for c in range(cells):
            opened = r == rings and c == 5 or r == 0 and c == 17 or 0 < r < rings and ((r - 1, c), (r, c)) in doors
            if not opened:
                walls.append((c * step, (c + 1) * step, radius(r), radius(r)))
            if r < rings and ((r, c), (r, (c + 1) % cells)) not in doors:
                walls.append(((c + 1) * step, (c + 1) * step, radius(r), radius(r + 1)))
    w = np.array(walls)
    size = np.abs(w[:, 1] - w[:, 0]) * w[:, 2] + w[:, 3] - w[:, 2]
    which = rng.choice(len(w), MANY, p=size / size.sum())
    u, h = rng.random(MANY), rng.random(MANY) ** 0.6
    angle, r = w[which, 0] + (w[which, 1] - w[which, 0]) * u, w[which, 2] + (w[which, 3] - w[which, 2]) * u
    p = np.stack([np.cos(angle) * r, h * 0.13, np.sin(angle) * r], 1)
    p[:, [0, 2]] += rng.normal(size=(MANY, 2)) * 0.004
    around = turn(0, 58, 0)
    n = np.tile([0.0, 0.35, 0.94], (MANY, 1))
    return fit(p @ around.T), n, 0.35 + 1.1 * h


def title(face):
    font = ImageFont.truetype(face, 400)
    x, letters = 0.0, []
    for letter in "OFF KILTER":
        letters.append((x, letter))
        x += font.getlength(letter) + 36
    big = Image.new("L", (int(x) + 100, 700))
    pen = ImageDraw.Draw(big)
    for at, letter in letters:
        pen.text((at + 20, 60), letter, font=font, fill=255)
    big = big.crop(big.getbbox())
    print("title", round(big.width / big.height, 3), "times as wide as high")
    return np.asarray(big.resize((STRANDS, ROWS), Image.BOX)).T.tobytes()


def main():
    folder, face = Path(sys.argv[1]), sys.argv[2]
    folder.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ProcessPoolExecutor(4) as pool:
        made = dict(zip(MODELS, pool.map(model, MODELS, [folder] * len(MODELS))))
    for k, (name, paint) in enumerate({"moon": moon, "tree": tree, "eye": eye, "ouroboros": ouroboros, "labyrinth": labyrinth}.items()):
        made[name] = paint(np.random.default_rng(11 + k))
    rng = np.random.default_rng(3)
    out = [b"LITE" + struct.pack("<4H", len(ORDER), POINTS, STRANDS, ROWS)]
    mix, picked = {}, {}
    for name in ORDER:
        p, n, light = made["eagle" if name == "eagle2" else name]
        if name.startswith("eagle"):  # it fills both halves
            if not mix:
                order = choose(name, made["eagle"], POINTS * 2, rng)
                mix = {"eagle": order[:POINTS], "eagle2": order[POINTS:]}
            order = mix[name]
        else:
            order = choose(name, made[name], POINTS, rng)
        picked[name] = order
        row = np.zeros(POINTS, dtype=[("p", "<i2", 3), ("n", "i1", 3), ("l", "u1")])
        row["p"] = np.clip(p[order], -1, 1) * 32767
        row["n"] = np.clip(n[order], -1, 1) * 127
        row["l"] = np.clip(light[order] * 100, 0, 255)
        out.append(row.tobytes())
    out.append(title(face))
    target = ROOT / "Content/Menu/Lights.bin"
    target.write_bytes(b"".join(out))
    print(target, target.stat().st_size)
    if len(sys.argv) > 3:
        sheet = Image.new("L", (5 * 380, len(ORDER) // 5 * 380))
        for k, name in enumerate(n for n in ORDER if n != "eagle2"):
            order = np.concatenate([picked["eagle"], picked["eagle2"]]) if name == "eagle" else picked[name]
            p = made[name][0][order]
            pic = np.zeros((380, 380))
            np.add.at(pic, (((1 - p[:, 1]) * 185 + 4).astype(int), ((p[:, 0] + 1) * 185 + 4).astype(int)), 0.45)
            sheet.paste(Image.fromarray((np.clip(pic, 0, 1) * 255).astype("u1")), ((k % 5) * 380, (k // 5) * 380))
        sheet.save(sys.argv[3])


if __name__ == "__main__":
    main()
