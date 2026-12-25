"""Builds the broken concrete: pieces of floor slab with torn edges, gravel and bent steel, and the crumbs around them.

    python Tools/assets/build_rubble.py [--out FOLDER] [names]

Needs what build_props.py needs and scipy and scikit-image. A piece is worked out as a solid in a fine grid: the
boxes that stop bullets in the game (SlabParts in PropModels.h), with corners broken off and roughened breaks. The light mesh comes from the same solid with the lost detail in its normal
map. The colours use two photographs by Poly Haven (CC0) that Tools/assets/fetch.py brings. Results go where those of
build_props.py go, with their entries in Assets/manifest/props.json.
"""
import argparse
import hashlib
import json
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE / "people"), str(HERE)]

import bpy
import numpy as np
from scipy import ndimage
from skimage import measure

import bake
import garment as g
import paint as c

ROOT = HERE.parents[1]
PHOTOS = ROOT / "Assets" / "Downloaded" / "Surfaces"
MANIFEST = ROOT / "Assets" / "manifest" / "props.json"
HALF = np.array([75.0, 55.0, 17.0])
PIECES = {"ConcreteSlabA": 3, "ConcreteSlabB": 11, "ConcreteSlabC": 27}


def hit_boxes():
    """For each piece the boxes that stop bullets, in cm: low and high corners. The game's code has them from -1 to 1."""
    code = (ROOT / "Source" / "Peak" / "Core" / "PropModels.h").read_text(encoding="utf-8")
    code = code[code.index("Parts[SlabShapes] = {"):code.index("return Parts[shape]")]
    numbers = np.array(re.findall(r"-?\d+(?:\.\d+)?", code), float)
    return dict(zip(PIECES, numbers.reshape(3, 3, 2, 3) * HALF))


def bumps(p, scale, seed, octaves=3):
    return (c.clouds(p.astype(np.float32), scale, seed, octaves) - .5) * 2


class Slab:
    """Distances to the surface of a piece, negative inside, in cm."""

    def __init__(self, seed, boxes):
        r = np.random.default_rng(seed)
        self.seed = seed
        self.middle, self.half = boxes.mean(1), (boxes[:, 1] - boxes[:, 0]) / 2
        # Breaks lean a little, each side of each box its own way.
        self.lean = r.uniform(-.13, .13, (len(boxes), 2, 2))
        self.turn = r.uniform(-.045, .045, (len(boxes), 2, 2))
        # Corners that stand out alone are broken off.
        self.corners = []
        solid = lambda x, y: bool(((boxes[:, 0, 0] < x) & (x < boxes[:, 1, 0]) & (boxes[:, 0, 1] < y) & (y < boxes[:, 1, 1])).any())
        for x, y in sorted({(x, y) for box in boxes for x in box[:, 0] for y in box[:, 1]}):
            full = [(i, j) for i in (-1, 1) for j in (-1, 1) if solid(x + i, y + j)]
            if len(full) == 1:
                out = -np.array(full[0], float) * r.uniform(.55, 1.45, 2)
                n = np.array([*out, r.uniform(-.7, .7)])
                self.corners.append((np.array([x, y, 0]), n / np.linalg.norm(n), r.uniform(5, 14)))

    def rim(self, p):
        wobble = 1.5 * bumps(p, 30, self.seed, 2) + 1.5 * bumps(p, 11, self.seed + 5, 2)
        # Breaks go in steps, flat for a hand's width and then over a sharp edge.
        step = (c.noise(p.astype(np.float32), 17, self.seed + 31) * 4 + .2 * bumps(p, 8, self.seed + 32, 2)) % 1
        wobble += 2.2 * (step - .5) + .5
        d = np.full(p.shape[:-1], 1e9)
        for k in range(len(self.half)):
            q = p - self.middle[k]
            sides = []
            for axis in (0, 1):
                for sign in (0, 1):
                    # Where two boxes meet nothing leans, or a gap would open.
                    face = self.middle[k] + self.half[k] * np.eye(3)[axis] * (2 * sign - 1)
                    free = np.all(np.any(np.abs(face - self.middle)[:, :2] > self.half[:, :2] + .5, 1) | (np.arange(len(self.half)) == k))
                    tilt = (self.lean[k, axis, sign] * q[..., 2] + self.turn[k, axis, sign] * q[..., 1 - axis]) if free else -1.0
                    sides.append(q[..., axis] * (2 * sign - 1) - self.half[k, axis] + tilt)
            d = np.minimum(d, np.max(sides, 0))
        d = d + wobble
        for at, n, deep in self.corners:
            away = np.linalg.norm((p - at)[..., :2], axis=-1)
            d = np.maximum(d, np.minimum((p - at) @ n + deep + wobble, 34 - away))
        # Stones stand out of a break, and small ones have left holes.
        return d + 1.3 * bumps(p, 4.2, self.seed + 9, 2) - 1.5 * np.clip(c.noise(p.astype(np.float32), 5.5, self.seed + 13) - .62, 0, 1)

    def faces(self, p):
        up, down = p[..., 2] - HALF[2] * .94, -HALF[2] * .94 - p[..., 2]
        # The top was a floor. Its skin has come off in places, and the underside is rougher.
        skin = np.clip((c.noise(p.astype(np.float32) * [1, 1, 0], 27, self.seed + 21) - .60) / .06, 0, 1)
        return np.maximum(up + skin * (1.3 + .7 * bumps(p, 5, self.seed + 3, 2)), down + .5 * bumps(p, 9, self.seed + 4, 2))

    def __call__(self, p):
        return np.maximum(self.rim(p), self.faces(p))


def solid(shape, step):
    axes = [np.arange(-h - 5, h + 5 + step, step) for h in HALF]
    p = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
    d = np.stack([shape(q) for q in p])  # one layer at a time
    keep, _ = ndimage.label(d < 0)
    main = np.argmax(np.bincount(keep[keep > 0]))
    d = np.where((d < 0) & (keep != main), .1, d)
    v, f, _, _ = measure.marching_cubes(d.astype(np.float32), 0.0, spacing=(step,) * 3)
    v = v + [a[0] for a in axes]
    a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
    assert np.einsum("ij,ij->", a, np.cross(b, c)) > 0  # Blender shows a piece that is inside out just as well, and the game does not
    return v, f


def tube(way, radius, around=6):
    way = np.asarray(way, float)
    points, faces = [], []
    for i, p in enumerate(way):
        z = way[min(i + 1, len(way) - 1)] - way[max(i - 1, 0)]
        z /= np.linalg.norm(z)
        x = np.cross(z, [0.3, 0.2, 1.0])
        x /= np.linalg.norm(x)
        y = np.cross(z, x)
        points += [p + radius * (x * np.cos(a) + y * np.sin(a)) for a in np.linspace(0, 2 * np.pi, around, endpoint=False)]
        for k in range(around):
            if i:
                a, b = (i - 1) * around + k, (i - 1) * around + (k + 1) % around
                faces += [[a, b, b + around], [a, b + around, a + around]]
    end = (len(way) - 1) * around
    faces += [[end, end + k, end + k + 1] for k in range(1, around - 1)]
    return np.array(points), np.array(faces)


def bars(shape, seed):
    """Steel lies in a net near the underside and comes out of the breaks, bent."""
    r = np.random.default_rng(seed + 100)
    out = []
    for axis, count in ((0, 4), (1, 5)):
        for at in np.linspace(-.62, .62, count) * HALF[1 - axis] + r.uniform(-4, 4, count):
            for sign in (-1, 1):
                if r.random() < .45:
                    continue
                line = np.zeros((80, 3))
                line[:, axis], line[:, 1 - axis], line[:, 2] = sign * np.linspace(20, HALF[axis], 80), at, -8.0 + axis * 2
                inside = np.nonzero(shape(line) < -1)[0]
                if not len(inside):
                    continue
                start = line[inside[-1]]
                way = np.zeros(3)
                way[axis] = sign
                aside = np.cross(way, [0, 0, 1]) * r.uniform(-.9, .9) + np.array([0, 0, r.uniform(-.7, 1.0)])
                long = r.uniform(9, 30)
                out.append(tube([start - way * 5 + (way * t + aside * t * t * .8) * (long + 5) for t in np.linspace(0, 1, 6)], .75))
    return out


def joined(parts):
    points, faces, start = [], [], 0
    for p, f in parts:
        points.append(p)
        faces.append(np.asarray(f) + start)
        start += len(p)
    return np.concatenate(points), np.concatenate(faces)


def unwrap(ob, size):
    g.select_only(ob)
    if not ob.data.uv_layers:
        ob.data.uv_layers.new(name="UVMap")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(72), island_margin=4 / size, area_weight=.3)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=4 / size, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")


def mesh_of(ob):
    ob.data.calc_loop_triangles()
    t = np.array([list(x.vertices) for x in ob.data.loop_triangles])
    loops = np.array([list(x.loops) for x in ob.data.loop_triangles])
    uv = np.empty(len(ob.data.loops) * 2, np.float32)
    ob.data.uv_layers.active.data.foreach_get("uv", uv)
    return g.points_of(ob), t, loops, uv.reshape(-1, 2)


def photo(name):
    folder = PHOTOS / name
    return c.load(next(folder.glob("*_diff_*")), 1024), c.load(next(folder.glob("*_arm_*")), 1024, linear=True)


def three_ways(picture, p, n, step):
    """A photograph laid on from three sides. step: how many cm it covers."""
    weight = np.abs(n) ** 4
    weight /= weight.sum(-1, keepdims=True)
    out = 0
    for k, (a, b) in enumerate(((1, 2), (0, 2), (0, 1))):
        uv = np.stack([p[..., a], p[..., b]], -1) / step % 1
        out = out + weight[..., k:k + 1] * c.sample(picture, uv)
    return out


def painted(p, n, broken, steel, seed, shade):
    """Linear colour and roughness from the place of every texel. broken: 0 on the old floor, 1 in a break."""
    old, old_arm = photo("concrete_floor_worn_001")
    torn, torn_arm = photo("concrete_wall_008")
    q = p.astype(np.float32)
    floor = three_ways(old, q, n, 170)
    floor = floor / floor.mean((0, 1)) * np.float32([.235, .226, .212]) * (.45 + 1.1 * c.clouds(q, 38, seed))[..., None]
    # Dark stains, soft and speckled.
    floor = floor * (1 - .4 * np.clip((c.clouds(q, 24, seed + 23, 6) - .52) / .22, 0, 1))[..., None]
    grain = c.luminance(three_ways(torn, q, n, 60))
    inside = np.float32([.300, .283, .258]) * (grain / grain.mean() * (.72 + .56 * c.clouds(q, 13, seed + 1)))[..., None]
    # Gravel: every stone has its own grey or brown.
    cell = np.floor(q / 2.3 + 1.4 * np.stack([c.noise(q, 3.1, seed + k) for k in (2, 3, 4)], -1)).astype(np.int64)
    tone = ((cell @ np.array([73856093, 19349663, 83492791])) & 0xFFFF) / 65535.0
    stone = (tone > .58) * np.clip((c.noise(q, 2.1, seed + 7) - .36) / .14, 0, 1)
    kinds = np.float32([[.15, .14, .135], [.36, .33, .29], [.24, .19, .145], [.42, .41, .39]])
    inside = inside * (1 - stone[..., None] * .8) + kinds[(tone * 997).astype(int) % 4] * (stone * .8)[..., None]
    colour = floor * (1 - broken[..., None]) + inside * broken[..., None]
    # Dust lies on what faces up, soot and wet dirt sit in the hollows.
    dust = np.clip(n[..., 2], 0, 1) * c.clouds(q, 21, seed + 11)
    colour = colour * (1 - .30 * dust[..., None]) + np.float32([.33, .31, .28]) * (.30 * dust)[..., None]
    colour *= (.45 + .55 * np.clip(shade, 0, 1) ** 1.2)[..., None]
    rough = .86 + .08 * broken - .10 * (1 - broken) * c.clouds(q, 30, seed + 12)
    rust = np.float32([.115, .050, .024]) * (.5 + c.clouds(q, 3, seed + 14))[..., None]
    colour = np.where(steel[..., None], rust, colour)
    return colour, np.where(steel, .78, rough)


def finish(name, low, size, high, broken_at, steel_from, seed, folder):
    """Bakes, paints and writes. steel_from: the first vertex that belongs to a bar."""
    low.data.validate()  # thinning leaves a few faces twice
    unwrap(low, size)
    g.select_only(low)
    bpy.ops.object.shade_smooth_by_angle(angle=np.radians(38))
    points, tris, loops, uv = mesh_of(low)
    normal = c.unpack(bake.bake("NORMAL", low, high, size, 1, out=1.6, reach=3.4) if high else np.ones((size, size, 3), np.float32) * [.5, .5, 1])
    lost = np.linalg.norm(normal - c.unpack(np.zeros((1, 1, 3), np.float32)), axis=-1) < .05
    lost |= ~(normal[..., 2] > .25)  # no dense mesh within reach, or another side of it
    normal = np.where(lost[..., None], np.float32([0, 0, 1]), np.nan_to_num(normal))
    shade = bake.bake("AO", low, None, size, 12, distance=22)[..., 0]
    values = np.zeros((len(uv), 7), np.float32)
    n = np.nan_to_num(g.normals_of(low))
    values[loops.ravel(), :3], values[loops.ravel(), 3:6] = points[tris.ravel()], n[tris.ravel()]
    values[loops.ravel(), 6] = tris.ravel() >= steel_from
    drawn, mask = c.raster(uv, loops, values, size)
    drawn = c.spread(drawn, mask)
    p, n, steel = drawn[..., :3], drawn[..., 3:6], drawn[..., 6] > .5
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)
    # A shadow is soft: the few rays of the bake must not show.
    shade = c.spread(shade[..., None], mask)[..., 0]
    shade = ndimage.gaussian_filter(shade, 1.6)
    broken = broken_at(p)
    colour, rough = painted(p, n, broken, steel, seed, shade)
    normal = np.where(steel[..., None] | ~mask[..., None], np.float32([0, 0, 1]), normal)
    texels = size / 260.0
    fine = c.luminance(colour) / .3 * .10 * (.3 + .7 * broken) * ~steel
    normal = c.blend_normals(normal, c.normal_from(fine, texels))
    normal = c.spread(normal, mask)
    folder.mkdir(parents=True, exist_ok=True)
    c.save(folder / f"{name}_color.jpg", colour, srgb=True, quality=86)
    c.save(folder / f"{name}_normal.jpg", c.pack(normal), quality=86)
    c.save(folder / f"{name}_orm.jpg", np.stack([.35 + .65 * shade, rough, np.zeros_like(rough)], -1), quality=80)
    low.data.materials.clear()
    low.data.materials.append(bpy.data.materials.new(name))
    g.select_only(low)
    bpy.ops.export_scene.gltf(filepath=str(folder / f"{name}.glb"), export_format="GLB", use_selection=True, export_image_format="NONE", export_yup=True,
                              export_animations=False, export_normals=True, export_tangents=False, export_skins=False, export_morph=False)
    p = g.points_of(low)
    return len(low.data.polygons), p


def slab(name, seed, folder, size=1024, triangles=3000):
    boxes = np.sort(hit_boxes()[name] * [1, -1, 1], axis=1)  # Blender's y points the other way, as in props_lib.py
    shape = Slab(seed, boxes)
    points, faces = solid(shape, .7)
    dense = g.new_object("dense", points, faces)
    for poly in dense.data.polygons:
        poly.use_smooth = True
    light = dense.copy()
    light.data = dense.data.copy()
    bpy.context.scene.collection.objects.link(light)
    g.apply(light, "DECIMATE", decimate_type="COLLAPSE", ratio=triangles / len(faces), use_collapse_triangulate=True)
    light.data.calc_loop_triangles()
    p, f = g.points_of(light), np.array([list(t.vertices) for t in light.data.loop_triangles])
    steel = bars(shape, seed)
    ob = g.new_object(name, *joined([(p, f), *steel]))

    def broken(q):
        return np.clip((HALF[2] * .94 - .9 - np.abs(q[..., 2])) / .8, 0, 1)

    return finish(name, ob, size, dense, broken, len(p), seed, folder)


def crumbs(name, folder, size=512):
    """What lies around: lumps from a fist to a grain, thickest near the middle, on a round patch 100 cm wide each way."""
    r = np.random.default_rng(5)
    parts = []
    for i in range(74):
        big = 7.5 * (i + 1) ** -.42 * r.uniform(.8, 1.25)
        away = 96 * r.uniform(.12, 1) ** .7 - big
        a = r.uniform(0, 2 * np.pi)
        if i < 8:  # the first ones mark the rim
            away, a = 97 - big * .9, i * np.pi / 4
        cloud = r.normal(size=(11 if i < 24 else 7, 3))
        cloud = cloud / np.linalg.norm(cloud, axis=1, keepdims=True) * r.uniform(.75, 1.1, (len(cloud), 1)) * big * [1, .8, .62]
        import bmesh
        bm = bmesh.new()
        for q in cloud:
            bm.verts.new(q)
        bmesh.ops.convex_hull(bm, input=bm.verts)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.verts.index_update()
        used = [v for v in bm.verts if v.link_faces]
        number = {v: n for n, v in enumerate(used)}
        p = np.array([v.co[:] for v in used])
        f = np.array([[number[v] for v in t.verts] for t in bm.faces])
        bm.free()
        parts.append((p + [np.cos(a) * away, np.sin(a) * away, -p[:, 2].min() - big * .12], f))
    p, f = joined(parts)
    ob = g.new_object(name, p, f)
    count, p = finish(name, ob, size, None, lambda q: np.ones(q.shape[:-1]), len(p) + 1, 41, folder)
    return count, p


def entry(name, count, p, folder):
    q = p * [1, -1, 1]
    lo, hi = q.min(0), q.max(0)
    files = [folder / f"{name}.glb", *(folder / f"{name}_{k}.jpg" for k in ("color", "normal", "orm"))]
    at = lambda f: f"Props/{name}/{f.name}"
    flat = name == "ConcreteCrumbs"
    return {"id": f"Props/{name}", "kind": "static_mesh", "title": "Crumbled concrete" if flat else f"Broken slab {name[-1]}", "author": "Off Kilter", "licence": "CC0-1.0", "source": "Tools/assets/build_rubble.py",
            "changes": "Made by us, with the CC0 textures concrete_floor_worn_001, concrete_wall_008 from polyhaven.com.",
            "files": [{"path": at(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in files], "main": at(files[0]),
            "materials": {name: {k: at(f) for k, f in zip(("color", "normal", "orm"), files[1:])}}, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0, 0, 0]},
            "lods": [1.0, .45, .15] if count > 1500 else [1.0, .4], "max_texture": 512 if flat else 1024, "triangles": count,
            # Bars stick out and stop nobody: the box is that of the concrete.
            **({} if flat else {"hit_boxes_cm": hit_boxes()[name].round(2).tolist()}),
            "box_cm": [lo.round(1).tolist(), hi.round(1).tolist()] if flat else [(-HALF).tolist(), HALF.tolist()]}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("names", nargs="*")
    parser.add_argument("--out", type=pathlib.Path, default=None, help="a trial: writes no manifest")
    options = parser.parse_args()
    known = {e["id"]: e for e in json.loads(MANIFEST.read_text(encoding="utf-8"))}
    for name in options.names or [*PIECES, "ConcreteCrumbs"]:
        folder = (options.out or ROOT / "Assets" / "Built" / "Props") / name
        bpy.ops.wm.read_factory_settings(use_empty=True)
        count, p = slab(name, PIECES[name], folder) if name in PIECES else crumbs(name, folder)
        print(f"{name}: {count} triangles, {p.min(0).round(1)} to {p.max(0).round(1)}", flush=True)
        known[f"Props/{name}"] = entry(name, count, p, folder)
    if not options.out:
        MANIFEST.write_text(json.dumps(list(known.values()), indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
