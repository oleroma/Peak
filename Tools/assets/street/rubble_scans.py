"""Turns photo scans of real rubble into heaps and low fields that lie on the game's ground.

    PEAK_CACHE=... python Tools/assets/street/rubble_scans.py [names]       all of them without names

The scans are free models (CC-BY 4.0, see SCANS). Their shapes are fine, a million triangles, but their pictures are small. So the
shape gives the relief, the scan's picture the colours, and repeating pictures of concrete the detail below a centimetre:
smooth where the scan is flat, broken where it is rough. What was not rubble (sacks, grass, paving) is cut away, the ground
is levelled and sunk a little below z = 0: only pieces and dust stick out of the game's own ground, and the edge ends raggedly.
A heap can be laid over a mound that makes it higher than the scan was. Needs numba, xatlas and fast-simplification beside bpy.
"""
import hashlib
import io
import json
import math
import pathlib
import struct
import sys
import time

import numpy as np
from PIL import Image, ImageDraw
from numba import njit, prange
from scipy import ndimage
from scipy.spatial import cKDTree

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE)]
f32 = np.float32
Image.MAX_IMAGE_PIXELS = None

SCANS = {
    "pile": ("73bf27415ba141aa951a79c6f0782b7b", "000-019", "concrete rubble pile 01", "joeshu", "concrete-rubble-pile-01"),
    "mixed": ("f08a177759244ed4a944f61b1622c7c2", "000-125", "Destroyed construction debris", "matousekfoto", "destroyed-construction-debris"),
    "stones": ("3f161258ebde4bd8afc98e57c9e06890", "000-107", "Debris concrete junk", "matousekfoto", "debris-concrete-junk"),
    "waste": ("dd40f5b267f84146ad7ec912cf12fbe8", "000-111", "Pile of construction waste [3D SCAN; 8K; PBR]", "MrUnity", "pile-of-construction-waste-3d-scan-8k-pbr"),
    "room": ("26a39af97df845f49b4a16e33a5fa06a", "000-034", "Interior Debris Scan", "CommonSpence", "interior-debris-scan"),
    "cracked": ("d2b69c58066a423db9fda0f1fa4e98dc", "000-008", "Cracked Concrete Block", "Adam Crockett", "cracked-concrete-block"),
}


# ---------------------------------------------------------------- reading

def fetched(key):
    import street_lib
    uid, folder = SCANS[key][:2]
    return street_lib._kept(f"https://huggingface.co/datasets/allenai/objaverse/resolve/main/glbs/{folder}/{uid}.glb", street_lib.CACHE / "scans" / f"{uid}.glb")


def read(path):
    """Points in cm (layout axes), triangles, texture coordinates per corner (v downwards), picture of each triangle, pictures."""
    data = path.read_bytes()
    size = struct.unpack("<I", data[12:16])[0]
    j, start = json.loads(data[20:20 + size]), 20 + size + 8
    kinds = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
    wide = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

    def accessor(i):
        a = j["accessors"][i]
        view, n, t = j["bufferViews"][a["bufferView"]], wide[a["type"]], np.dtype(kinds[a["componentType"]])
        at, step = start + view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride", 0) or n * t.itemsize
        raw = np.frombuffer(data, np.uint8, step * (a["count"] - 1) + n * t.itemsize, at)
        rows = np.lib.stride_tricks.as_strided(raw, (a["count"], n * t.itemsize), (step, 1))
        return np.ascontiguousarray(rows).view(t).reshape(-1, n)

    def picture(i):
        view = j["bufferViews"][j["images"][j["textures"][i]["source"]]["bufferView"]]
        return Image.open(io.BytesIO(data[start + view.get("byteOffset", 0):][:view["byteLength"]])).convert("RGB")

    pictures = []
    for m in j["materials"]:
        colour = m.get("pbrMetallicRoughness", {}).get("baseColorTexture") or m.get("extensions", {}).get("KHR_materials_pbrSpecularGlossiness", {}).get("diffuseTexture")
        pictures.append(np.asarray(picture(colour["index"])) if colour else np.full((4, 4, 3), 128, np.uint8))
    vs, fs, uvs, ms, count = [], [], [], [], 0

    def walk(i, above):
        nonlocal count
        node = j["nodes"][i]
        if "matrix" in node:
            here = np.array(node["matrix"], float).reshape(4, 4).T
        else:
            here = np.eye(4)
            x, y, z, w = node.get("rotation", (0, 0, 0, 1))
            turn = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                             [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
            here[:3, :3], here[:3, 3] = turn * np.array(node.get("scale", (1, 1, 1))), node.get("translation", (0, 0, 0))
        here = above @ here
        if "mesh" in node:
            for p in j["meshes"][node["mesh"]]["primitives"]:
                a = p["attributes"]
                q = accessor(a["POSITION"]).astype(float) @ here[:3, :3].T + here[:3, 3]
                f = accessor(p["indices"]).reshape(-1, 3).astype(np.int64)
                vs.append(q[:, [0, 2, 1]] * 100)  # Unreal reads (x, y, z) as (x, z, y)
                fs.append(f + count)
                uvs.append(accessor(a["TEXCOORD_0"])[f])
                ms.append(np.full(len(f), p["material"]))
                count += len(q)
        for c in node.get("children", ()):
            walk(c, here)

    for root in j["scenes"][j.get("scene", 0)]["nodes"]:
        walk(root, np.eye(4))
    v, f, uv = np.concatenate(vs), np.concatenate(fs), np.concatenate(uvs)
    # The same point is listed once for each island of the picture: put them together.
    lo, hi = v.min(0), v.max(0)
    key = np.round((v - lo) / (hi - lo).max() * 2e6).astype(np.int64)
    _, first, back = np.unique(key[:, 0] << 42 | key[:, 1] << 21 | key[:, 2], return_index=True, return_inverse=True)
    v, f, m = v[first], back.reshape(-1)[f], np.concatenate(ms)
    ok = (f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])
    v, f, uv, m = v, f[ok], uv[ok], m[ok]
    # Triangles as the layout wants them: seen from outside against the clock. A pile looks up.
    n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    if n[:, 2].sum() < 0:
        f, uv = f[:, ::-1].copy(), uv[:, ::-1].copy()
    return v, f, uv, m, pictures


def colours(uv, m, pictures):
    """Linear colour at each corner of each triangle."""
    out = np.zeros((*uv.shape[:2], 3), f32)
    for i, p in enumerate(pictures):
        k = np.nonzero(m == i)[0]
        if len(k):
            a = (p.astype(f32) / 255) ** 2.2
            t = uv[k] % 1
            at = [np.clip(t[..., 1] * p.shape[0] - .5, 0, p.shape[0] - 1), np.clip(t[..., 0] * p.shape[1] - .5, 0, p.shape[1] - 1)]
            out[k] = np.stack([ndimage.map_coordinates(a[..., c], at, order=1) for c in range(3)], -1)
    return out


# ---------------------------------------------------------------- quick loops

@njit(cache=True, fastmath=True)
def raster(p, values, height, width, out, mask, depth):
    """Fills triangles given in pixels (n, 3, 3: x, y, nearness) with what their corners say; the nearest one stays."""
    for i in range(p.shape[0]):
        ax, ay, bx, by, cx, cy = p[i, 0, 0], p[i, 0, 1], p[i, 1, 0], p[i, 1, 1], p[i, 2, 0], p[i, 2, 1]
        area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
        if abs(area) < 1e-12:
            continue
        x0, x1 = max(int(math.floor(min(ax, bx, cx))), 0), min(int(math.ceil(max(ax, bx, cx))), width - 1)
        y0, y1 = max(int(math.floor(min(ay, by, cy))), 0), min(int(math.ceil(max(ay, by, cy))), height - 1)
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                w1 = ((x - ax) * (cy - ay) - (y - ay) * (cx - ax)) / area
                w2 = ((bx - ax) * (y - ay) - (by - ay) * (x - ax)) / area
                w0 = 1 - w1 - w2
                if w0 < -1e-4 or w1 < -1e-4 or w2 < -1e-4:
                    continue
                near = w0 * p[i, 0, 2] + w1 * p[i, 1, 2] + w2 * p[i, 2, 2]
                if mask[y, x] and depth[y, x] >= near:
                    continue
                mask[y, x], depth[y, x] = True, near
                for c in range(values.shape[2]):
                    out[y, x, c] = w0 * values[i, 0, c] + w1 * values[i, 1, c] + w2 * values[i, 2, c]


def filled(p, values, height, width):
    out, mask, depth = np.zeros((height, width, values.shape[2]), f32), np.zeros((height, width), np.bool_), np.full((height, width), -1e30, f32)
    raster(p.astype(np.float64), values.astype(f32), height, width, out, mask, depth)
    return out, mask


def above(v, f, corner, path, step=None):
    """The scan from above with a grid, for choosing what to keep."""
    lo, hi = v.min(0), v.max(0)
    s = 1100 / (hi[0] - lo[0])
    h = int((hi[1] - lo[1]) * s) + 2
    q = v[f]
    p = np.stack([(q[..., 0] - lo[0]) * s, (q[..., 1] - lo[1]) * s, q[..., 2]], -1)
    out, _ = filled(p, np.concatenate([corner, q[..., 2:]], -1), h, 1102)
    im = Image.fromarray((np.clip(out[..., :3], 0, 1) ** (1 / 2.2) * 255).astype(np.uint8))
    d, step = ImageDraw.Draw(im), step or 10 ** math.floor(math.log10(hi[0] - lo[0])) / 2
    for a, far in ((0, h), (1, 1102)):
        for i in range(int(lo[a] // step) + 1, int(hi[a] // step) + 1):
            t = (i * step - lo[a]) * s
            d.line((t, 0, t, far) if a == 0 else (0, t, far, t), fill=(255, 90, 0))
            d.text((t + 2, 2) if a == 0 else (2, t + 2), f"{i * step:.0f}", fill="yellow")
    im.save(path, quality=88)
    return out[..., 3]


# ---------------------------------------------------------------- shaping

def soft(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def level(v, reach, tries=600, seed=1):
    """A plane through the ground around the heap: the one that most of the low places agree on. Returns v with that plane at z = 0."""
    lo, hi = v.min(0), v.max(0)
    size = (hi[0] - lo[0]) / 48
    cell = ((v[:, :2] - lo[:2]) / size).astype(int)
    key = cell[:, 0] * 1000 + cell[:, 1]
    order = np.lexsort((v[:, 2], key))
    first = np.unique(key[order], return_index=True)[1]
    low = v[order[first]]
    r, best, plane = np.random.default_rng(seed), 0, None
    for _ in range(tries):
        a, b, c = low[r.choice(len(low), 3, replace=False)]
        n = np.cross(b - a, c - a)
        n /= max(np.linalg.norm(n), 1e-9)
        n *= np.sign(n[2]) or 1
        if n[2] < .9:
            continue
        d = (low - a) @ n
        votes = (np.abs(d) < reach).sum() - .6 * (d < -reach).sum()
        if votes > best:
            best, plane = votes, (n, a)
    n, a = plane
    near = low[np.abs((low - a) @ n) < reach]
    centre = near.mean(0)
    n = np.linalg.svd(near - centre)[2][2]
    return upright(v, n * np.sign(n[2]), centre)


def upright(v, n, centre):
    n = np.asarray(n, float) / np.linalg.norm(n)
    x = np.cross([0, 1, 0], n)
    x /= np.linalg.norm(x)
    return (v - centre) @ np.stack([x, np.cross(n, x), n], 1) + [centre[0], centre[1], 0]


class Plan:
    """The heap from above on a fine grid: how far a place is from the edge of what is kept, and from the foot of the heap."""

    def __init__(self, v, outline, cut=(), cells=900):
        a = np.asarray(outline, float)
        self.lo, hi = a.min(0) - 20, a.max(0) + 20
        self.size = (hi - self.lo).max() / cells
        shape = np.ceil((hi - self.lo) / self.size).astype(int) + 1
        im = Image.new("L", tuple(shape.tolist()))
        ImageDraw.Draw(im).polygon([tuple(p) for p in (a - self.lo) / self.size], fill=1)
        for o in cut:
            ImageDraw.Draw(im).polygon([tuple(p) for p in (np.asarray(o, float) - self.lo) / self.size], fill=0)
        self.kept = np.asarray(im).astype(bool)
        self.edge = ndimage.distance_transform_edt(np.pad(self.kept, 1))[1:-1, 1:-1] * self.size
        i = np.floor((v[:, :2] - self.lo) / self.size).astype(int)
        ok = ((i >= 0) & (i < shape)).all(1)
        high = np.full(self.kept.shape, -1e9)
        np.maximum.at(high, (i[ok, 1], i[ok, 0]), v[ok, 2])
        self.high = high

    def foot(self, height, close=6):
        """Distance to the foot of the heap: where it is higher than `height` without gaps."""
        heap = ndimage.binary_fill_holes(ndimage.binary_closing((self.high > height) & self.kept, iterations=close))
        parts, n = ndimage.label(ndimage.binary_opening(heap, iterations=close))
        heap = parts == np.argmax(np.bincount(parts.ravel())[1:]) + 1 if n else heap
        return ndimage.distance_transform_edt(heap) * self.size

    def at(self, field, v):
        i = ((v[:, 1] - self.lo[1]) / self.size, (v[:, 0] - self.lo[0]) / self.size)
        return ndimage.map_coordinates(field.astype(f32), i, order=1, mode="constant")


def kept(v, f, keep, *per_corner):
    """Only the triangles in `keep`, with the points they use."""
    f = f[keep]
    used, back = np.unique(f, return_inverse=True)
    return v[used], back.reshape(-1, 3), used, *[a[keep] for a in per_corner]


def shells(f, count):
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    e = np.concatenate([f[:, :2], f[:, 1:]])
    return connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(count, count)), directed=False)[1]


def corner_normals(v, f):
    n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    out = np.zeros_like(v)
    for k in range(3):
        np.add.at(out, f[:, k], n)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)


# ---------------------------------------------------------------- pictures

@njit(parallel=True, cache=True, fastmath=True)
def laid_on(p, n, picture, tile, out):
    """A picture that repeats, laid on from three sides; bytes in, 0 to 1 out. Rows run downwards, so up in the picture is up."""
    h, w = picture.shape[0], picture.shape[1]
    for i in prange(p.shape[0]):
        wx, wy, wz = n[i, 0] ** 4, n[i, 1] ** 4, n[i, 2] ** 4
        s = wx + wy + wz + 1e-9
        for c in range(3):
            out[i, c] = 0
        for k in range(3):
            a = (wx, wy, wz)[k] / s
            if a < .02:
                continue
            u = (p[i, 1] if k == 0 else p[i, 0]) / tile * w
            v = -(p[i, 1] if k == 2 else p[i, 2]) / tile * h
            iu, iv = math.floor(u), math.floor(v)
            fu, fv = u - iu, v - iv
            x0, y0 = int(iu) % w, int(iv) % h
            x1, y1 = (x0 + 1) % w, (y0 + 1) % h
            for c in range(3):
                low = picture[y0, x0, c] * (1 - fu) + picture[y0, x1, c] * fu
                top = picture[y1, x0, c] * (1 - fu) + picture[y1, x1, c] * fu
                out[i, c] += a * (low * (1 - fv) + top * fv) / 255


@njit(parallel=True, cache=True, fastmath=True)
def bumped(n, way, picture_normal, p, tile, strength):
    """Adds the bumps of a normal picture, laid on from three sides, to normals in space."""
    h, w = picture_normal.shape[0], picture_normal.shape[1]
    for i in prange(p.shape[0]):
        a, b, c = way[i, 0], way[i, 1], way[i, 2]
        wx, wy, wz = a ** 4, b ** 4, c ** 4
        s = wx + wy + wz + 1e-9
        for k in range(3):
            share = (wx, wy, wz)[k] / s
            if share < .02:
                continue
            x = int(math.floor((p[i, 1] if k == 0 else p[i, 0]) / tile * w)) % w
            y = int(math.floor(-(p[i, 1] if k == 2 else p[i, 2]) / tile * h)) % h
            g = share * strength[i]
            tx, ty = (picture_normal[y, x, 0] / 127.5 - 1) * g, (picture_normal[y, x, 1] / 127.5 - 1) * g
            if k == 0:
                n[i, 1] += tx
                n[i, 2] += ty
            elif k == 1:
                n[i, 0] += tx
                n[i, 2] += ty
            else:
                n[i, 0] += tx
                n[i, 1] += ty


def linear_bytes(path, size=2048):
    im = Image.open(path).convert("RGB")
    return np.asarray(im if im.width == size else im.resize((size, size), Image.LANCZOS))


def details(cm=1.0):
    """The pictures that give the detail: cast concrete and a fresh break. Each: colour over its mean, normals, occlusion and roughness, cm."""
    import street_lib
    cast = street_lib.surface("concrete_wall_007")
    own = street_lib.BUILT / "Street" / "RubblePictures"
    sets = ([street_lib.on_disk(cast[k]) for k in ("color", "normal", "orm")], 216 * cm), ([own / f"break_{k}.jpg" for k in ("color", "normal", "orm")], 140 * cm)
    out = []
    for paths, tile in sets:
        c, n, o = [linear_bytes(p) for p in paths]
        out.append((c, n, o, tile, ((c[::4, ::4].astype(f32) / 255) ** 2.2).mean((0, 1))))
    return out


def paint(v, f, uv, dense, size, tone, contrast, dust, grey, flat_at, relief, cm=1.0):
    """Colour, normals and occlusion/roughness of a light mesh from the dense one: (points, normals, linear colours, roughness of shape,
    occlusion). `cm` stretches the detail for a heap that the game mostly shows larger."""
    from rubble_concrete import noise
    n = corner_normals(v, f)
    p2 = np.concatenate([uv[..., :1] * size - .5, uv[..., 1:] * size - .5, np.zeros((*uv.shape[:2], 1))], -1)
    drawn, mask = filled(p2, np.concatenate([v[f], n[f], np.broadcast_to(np.arange(len(f))[:, None, None], (len(f), 3, 1))], -1), size, size)
    row, column = np.nonzero(mask)
    dv, dn, dc, dr, da = [np.asarray(x, f32) for x in dense]
    # Colour: the scan's, brought to the common grey.
    light = np.maximum(dc @ f32([.2126, .7152, .0722]), 1e-4)
    mean = np.median(light)
    dc = (dc * (1 - grey) + light[:, None] * f32([1.045, 1.0, .925]) * grey) / light[:, None]
    # White plaster and pale stones would stand out from the plates around the heap: what is lighter than most goes towards their grey.
    light = (light / mean) ** contrast
    dc = np.clip(dc, .5, 1.7) * (tone * light * 2.2 / (light + 1.2))[:, None]
    broken = soft((dr - flat_at) / (flat_at * 1.5)).astype(f32)
    dusty = np.clip(.55 + .7 * noise(dv.astype(float), 46 * cm, 5, 3), 0, 1).astype(f32) * f32(dust)
    known = np.concatenate([dn, dc, broken[:, None], dusty[:, None], da[:, None]], 1).astype(f32)
    tree, sets = cKDTree(dv), details(cm)
    e1, e2 = v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]
    u1, u2 = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    det = u1[:, 0] * u2[:, 1] - u2[:, 0] * u1[:, 1]
    det = np.where(np.abs(det) < 1e-14, 1e-14, det)[:, None]
    along, up = ((e1 * u2[:, 1:] - e2 * u1[:, 1:]) / det).astype(f32), (-(e2 * u1[:, :1] - e1 * u2[:, :1]) / det).astype(f32)
    full = [np.zeros((size, size, 3), np.uint8) for _ in range(3)]
    for at in range(0, len(row), 1 << 20):
        r, c = row[at:at + (1 << 20)], column[at:at + (1 << 20)]
        pos, nrm, tri = drawn[r, c, :3], drawn[r, c, 3:6], np.clip(np.round(drawn[r, c, 6]).astype(int), 0, len(f) - 1)
        nrm = nrm / np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
        far, k = tree.query(pos + nrm * f32(.1), k=3, workers=2)
        w = (1 / (far + .05) ** 2).astype(f32)
        w /= w.sum(1, keepdims=True)
        told = np.einsum("ij,ijk->ik", w, known[k])
        shape, colour, rough, lies, open_ = told[:, :3], told[:, 3:6], told[:, 6:7], told[:, 7:8], told[:, 8:9]
        shape = shape / np.maximum(np.linalg.norm(shape, axis=1, keepdims=True), 1e-9)
        world, buffer, factor, orm = shape.copy(), np.empty_like(pos), 0, 0
        for (picture, bumps, other, tile, average), share in zip(sets, (1 - rough, rough)):
            laid_on(pos, shape, picture, tile, buffer)
            factor = factor + share * np.clip((buffer ** f32(2.2) / average.astype(f32)) ** f32(1.9), .16, 2.0)
            laid_on(pos, shape, other, tile, buffer)
            orm = orm + share * buffer
            bumped(world, shape, bumps, pos, tile, share[:, 0] * f32(relief))
        colour = colour * factor
        # Dust lies on what faces up, thickest in sheltered places.
        lies = lies * np.clip(shape[:, 2:] * 1.5 - .45, 0, 1)
        colour = colour * (1 - lies) + f32([.335, .318, .288]) * f32(tone / .25) * (.9 + .2 * factor.mean(1, keepdims=True)) * lies
        # Into the axes of the texture.
        world /= np.maximum(np.linalg.norm(world, axis=1, keepdims=True), 1e-9)
        t = along[tri] - nrm * (along[tri] * nrm).sum(1, keepdims=True)
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        side = np.cross(nrm, t)
        side *= np.where((side * up[tri]).sum(1, keepdims=True) < 0, -1, 1)
        local = np.stack([(world * t).sum(1), (world * side).sum(1), np.maximum((world * nrm).sum(1), .12)], -1)
        local /= np.linalg.norm(local, axis=1, keepdims=True)
        orm = np.concatenate([np.clip(orm[:, :1] * open_, 0, 1), np.clip(orm[:, 1:2] * .85 + .15, 0, 1), np.zeros_like(open_)], 1)
        for picture, a in zip(full, (np.clip(colour * (.45 + .55 * open_), 0, 1) ** f32(1 / 2.2), local * .5 + .5, orm)):
            picture[r, c] = (a * 255 + .5).astype(np.uint8)
    del drawn
    near = ndimage.distance_transform_edt(~mask, return_distances=False, return_indices=True)
    return [a[near[0], near[1]] for a in full]


def smoothing(f, count):
    """A matrix that averages over neighbouring points."""
    from scipy.sparse import coo_matrix, diags
    e = np.concatenate([f[:, :2], f[:, 1:], f[:, ::2]])
    a = coo_matrix((np.ones(len(e) * 2, f32), (np.concatenate([e[:, 0], e[:, 1]]), np.concatenate([e[:, 1], e[:, 0]]))), shape=(count, count)).tocsr()
    a.data[:] = 1
    a = a + diags(np.ones(count, f32))
    return diags(1 / np.asarray(a.sum(1)).ravel()) @ a


def shelter(v, reaches=(4, 12, 30)):
    """How open each point of a heap lies to the sky, 0 to 1: it is darker where the surroundings are higher."""
    lo, step = v[:, :2].min(0), 1.0
    shape = np.ceil((v[:, :2].max(0) - lo) / step).astype(int) + 1
    i = ((v[:, :2] - lo) / step).astype(int)
    high = np.full(shape, -1e9)
    np.maximum.at(high, (i[:, 0], i[:, 1]), v[:, 2])
    near = ndimage.distance_transform_edt(high < -1e8, return_distances=False, return_indices=True)
    high = high[near[0], near[1]]
    open_ = 1.0
    for r in reaches:
        around = ndimage.gaussian_filter(high, r / step)
        below = around[i[:, 0], i[:, 1]] - v[:, 2]
        open_ = open_ * (1 - .55 * soft(below / (r * .9)))
    return np.clip(open_, .12, 1)


def unwrapped(v, f, size, padding=3):
    """Texture coordinates by xatlas, v downwards. Returns points, triangles and uv per corner; points are doubled at seams only in uv."""
    import xatlas
    atlas = xatlas.Atlas()
    atlas.add_mesh(v.astype(f32), f.astype(np.uint32))
    chart, pack = xatlas.ChartOptions(), xatlas.PackOptions()
    chart.max_cost, chart.normal_deviation_weight, chart.roundness_weight, chart.straightness_weight = 6.0, 1.2, .01, 3.0
    chart.max_iterations = 1
    pack.resolution, pack.padding, pack.bilinear, pack.bruteForce = size, padding, True, False
    atlas.generate(chart, pack)
    names, corners, uv = atlas[0]
    print(f"  {atlas.chart_count} charts, {atlas.utilization if np.isscalar(atlas.utilization) else atlas.utilization[0]:.2f} used, {atlas.width} x {atlas.height}", flush=True)
    scale = np.array([atlas.width, atlas.height], float) / max(atlas.width, atlas.height)
    return names[corners].astype(np.int64), (uv * scale)[corners]


# ---------------------------------------------------------------- the heaps

def inside(v, *outlines):
    """Which points lie in one of the outlines, seen from above."""
    out = np.zeros(len(v), bool)
    for o in outlines:
        o, odd = np.asarray(o, float), np.zeros(len(v), bool)
        for (ax, ay), (bx, by) in zip(o, np.roll(o, -1, 0)):
            if ay != by:
                odd ^= ((ay > v[:, 1]) != (by > v[:, 1])) & (v[:, 0] < (bx - ax) * (v[:, 1] - ay) / (by - ay) + ax)
        out |= odd
    return out


HEAPS = {
    # `scale`: cm per unit of the scan. `reach`: how uneven its ground is, in units. `keep` and `cut`: outlines from above, in units.
    # `mound`: cm that the middle is lifted by, `run` cm from the foot. `fall`: (units, units), where the outline cuts through the
    # heap, it goes down by so much within so much. `sink`: cm that the scan's ground lies below the game's.
    "RubbleHeap": dict(scan="pile", scale=.2, reach=14, triangles=60000, size=4096, mound=62, run=135, sink=1.4, fall=(430, 260), flat=.5, grey=.35, contrast=1.45, dust=.45,
                       keep=[(-1560, -330), (-830, -300), (-800, -540), (-420, -640), (-300, -850), (180, -860), (560, -1040), (1000, -1000), (1130, -800), (1760, -760),
                             (1900, -300), (1900, 500), (1500, 930), (600, 1060), (-300, 1050), (-1100, 900), (-1330, 520), (-1640, 200)], cut=[[(-1700, -345), (-760, -345), (-770, -190), (-900, -20), (-1060, -120), (-1330, -290), (-1700, -290)]]),
    # `foot` far below the ground: all of the outline counts as heap, and the mound begins at its edge.
    "RubbleField": dict(scan="room", scale=.95, reach=7, triangles=40000, size=2048, mound=11, run=70, foot=-900, sink=2.5, flat=.45, grey=.55, contrast=1.2, dust=.5,
                        keep=[(-238, -92), (-120, -118), (-30, -142), (55, -150), (92, -112), (150, -92), (222, -58), (246, 8), (150, 30), (128, 62), (128, 120), (98, 150), (92, 196), (52, 238), (66, 305), (20, 326), (-60, 292),
                              (-150, 296), (-222, 286), (-244, 180), (-236, 60), (-252, -20)], cut=[]),
    "RubbleStones": dict(scan="stones", scale=1.15, reach=9, triangles=52000, size=2048, mound=34, run=110, foot=-900, sink=4, fall=(34, 46), flat=.5, grey=.9, contrast=1.1, dust=.4,
                         keep=[(-76, -128), (-40, -150), (-8, -168), (34, -160), (60, -140), (84, -104), (118, -74), (126, -20), (134, 40), (138, 76), (126, 108), (100, 158), (62, 200), (12, 238), (-40, 246), (-66, 214), (-104, 170), (-140, 122),
                               (-146, 70), (-128, 12), (-136, -30), (-104, -60), (-100, -98)], cut=[]),
    "RubbleMixed": dict(scan="mixed", scale=2.3, reach=5, triangles=60000, size=2048, mound=46, run=130, foot=-900, sink=3, fall=(16, 24), flat=.5, grey=.85, contrast=1.2, dust=.45,
                        keep=[(-150, 3402), (-128, 3376), (-98, 3372), (-72, 3352), (-52, 3338), (-20, 3334), (14, 3346), (30, 3362), (34, 3400), (44, 3428), (56, 3450), (40, 3478), (20, 3506), (-2, 3532), (-34, 3552), (-56, 3572), (-84, 3560),
                              (-120, 3556), (-146, 3530), (-160, 3500), (-166, 3466), (-160, 3430)], cut=[]),
}


def shaped(h, v, plan, f, a, n, rough):
    """The heap in cm on the game's ground: lifted by a mound, let down where it was cut."""
    s = h["scale"]
    out = (v - h.get("centre", (0, 0, 0))) * s
    foot = plan.at(plan.foot(h.get("foot", 28)), v) * s
    lift = h["mound"] * soft(foot / h["run"]) ** .8
    if h.get("fall"):
        down, far = h["fall"]
        lift -= down * s * (1 - soft(plan.at(plan.edge, v) / far)) * soft(plan.at(plan.tall, v) / 60)
    lift = stiff(lift, out, f, a, n, rough)
    # The ground between the pieces sinks further than the pieces: its flat patches would show as puddles.
    out[:, 2] += lift - h["sink"] - 3 * (1 - soft(out[:, 2] / 4.5))
    return out


def stiff(lift, v, f, a, n, rough, least=260):
    """Plates must not bend with the mound: over each flat piece the lift becomes a plane, and around it the rest follows."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    flat = (rough < np.percentile(rough, 52)) & (v[:, 2] > 4)
    for _ in range(6):
        n = a @ n
    n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    e = np.concatenate([f[:, :2], f[:, 1:]])
    e = e[flat[e].all(1) & ((n[e[:, 0]] * n[e[:, 1]]).sum(1) > .9975)]
    part = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(v), len(v))), directed=False)[1]
    size = np.bincount(part)
    held, out = np.zeros(len(v), bool), lift.copy()
    order = np.argsort(part, kind="stable")
    ends = np.cumsum(size)
    for i in np.nonzero(size > least)[0]:
        k = order[ends[i] - size[i]:ends[i]]
        if np.linalg.norm(n[k].mean(0)) < .97:
            continue
        at = np.c_[v[k, :2] - v[k, :2].mean(0), np.ones(len(k))]
        out[k] = at @ np.linalg.lstsq(at, lift[k], rcond=None)[0]
        held[k] = True
    print(f"  {(size > least).sum()} plates, {held.mean():.2f} of the points", flush=True)
    change = np.where(held, out - lift, 0)
    for _ in range(60):
        change = np.where(held, out - lift, (a @ change) * .985)
    return lift + change


def build(name):
    import fast_simplification
    import street_lib
    h, start = HEAPS[name], time.time()
    told = lambda what: print(f"  {time.time() - start:5.1f} s {what}", flush=True)
    v, f, uv, m, pictures = read(fetched(h["scan"]))
    corner = colours(uv, m, pictures)
    v = level(v, h["reach"])
    plan = Plan(v, h["keep"], h["cut"])
    f, corner = [a[(inside(v, h["keep"]) & ~inside(v, *h["cut"]))[f].all(1)] for a in (f, corner)]
    plan.tall = ndimage.gaussian_filter(np.where(plan.kept, np.clip(plan.high, 0, 1e4), 0), 20)
    h["centre"] = np.append((np.min(h["keep"], 0) + np.max(h["keep"], 0)) / 2, 0)
    v, f, _, corner = kept(v, f, np.ones(len(f), bool), corner)
    a = smoothing(f, len(v))
    around = n = corner_normals(v, f)
    for _ in range(8):
        around = a @ around
    rough = 1 - np.linalg.norm(around, axis=1)
    for _ in range(4):
        rough = a @ rough
    v = shaped(h, v, plan, f, a, n, rough)
    # Nobody sees what lies under the ground; loose crumbs that hang on nothing go too.
    v, f, used, corner = kept(v, f, v[f][..., 2].max(1) > -2.5, corner)
    part = shells(f, len(v))
    big = np.bincount(part)[part] > 150
    v, f, used, corner = kept(v, f, big[f].all(1), corner)
    n = corner_normals(v, f)
    a = smoothing(f, len(v))
    around = n
    for _ in range(8):
        around = a @ around
    rough = 1 - np.linalg.norm(around, axis=1)
    for _ in range(4):
        rough = a @ rough
    told(f"{len(f)} triangles kept, roughness {np.percentile(rough, [10, 30, 50, 70, 90]).round(4)}")
    colour, share = np.zeros((len(v), 3)), np.bincount(f.ravel(), minlength=len(v))[:, None]
    for k in range(3):
        for c in range(3):
            colour[:, c] += np.bincount(f[:, k], corner[:, k, c], len(v))
    colour /= np.maximum(share, 1)
    open_ = shelter(v)
    q, g = fast_simplification.simplify(v.astype(f32), f.astype(np.int32), target_count=h["triangles"], agg=h.get("agg", 6))
    q, g = q.astype(float), g.astype(np.int64)
    g = g[(g[:, 0] != g[:, 1]) & (g[:, 1] != g[:, 2]) & (g[:, 0] != g[:, 2])]
    q, g, _ = kept(q, g, q[g][..., 2].max(1) > -1.5)
    told(f"thinned to {len(g)}")
    blanket(name, q, g)
    g, uv = unwrapped(q, g, h["size"])
    told("unwrapped")
    pictures = paint(q, g, uv, (v, n, colour, rough, open_), h["size"], .205, h["contrast"], h["dust"], h["grey"], np.percentile(rough, h["flat"] * 100), h.get("relief", 1.7), h.get("cm", .9))
    told("painted")
    # The files.
    folder = street_lib.BUILT / "Street" / name
    folder.mkdir(parents=True, exist_ok=True)
    files, roles = {}, {}
    for role, a, size, quality in zip(("color", "normal", "orm"), pictures, h.get("sizes", (h["size"], 2048, 1024)), (82, 86, 80)):
        im, path = Image.fromarray(a), folder / f"{name}_{role}.jpg"
        (im if im.width == size else im.resize((size, size), Image.BOX)).save(path, quality=quality, subsampling=0 if role == "normal" else 2)
        data = path.read_bytes()
        roles[role] = path.relative_to(street_lib.BUILT).as_posix()
        files[roles[role]] = {"path": roles[role], "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
    o = made(name, *hem(q, g, uv))
    uid, _, title, author, slug = SCANS[h["scan"]]
    credit = {"title": title, "author": author, "licence": "CC-BY-4.0", "source": f"https://sketchfab.com/3d-models/{slug}-{uid}",
              "changes": h.get("changes", "Cut out, levelled and laid over a mound; thinned; new texture coordinates; colours greyed, detail from CC0 textures of polyhaven.com added.")}
    entry = street_lib.write(name, "rubble", [o], {"Heap": roles}, files, credit, lods=[1.0, .4, .12], max_texture=h["size"])
    told(f"written, pictures {[round(x['bytes'] / 1e6, 2) for x in files.values()]} MB")
    return entry


def blanket(name, v, f):
    """Prints the line for Blankets in Core/RubblePiles.h: how high the heap is in 10 x 6 fields, so that others can lie on it."""
    long, wide = np.abs(v[:, 0]).max() * 2, np.abs(v[:, 1]).max() * 2
    r = np.random.default_rng(1)
    a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
    size = np.abs(np.cross(b - a, c - a)[:, 2])
    i = r.choice(len(f), 300000, p=size / size.sum())
    s, t = r.random((2, len(i), 1))
    s, t = np.where(s + t > 1, 1 - s, s), np.where(s + t > 1, 1 - t, t)
    at = a[i] + (b[i] - a[i]) * s + (c[i] - a[i]) * t
    m, n = np.clip((at[:, 0] / long + .5) * 10, 0, 9).astype(int), np.clip((at[:, 1] / wide + .5) * 6, 0, 5).astype(int)
    tops = [int(np.clip(np.percentile(at[(m == x) & (n == y), 2], 88), 0, 255)) if ((m == x) & (n == y)).sum() > 20 else 0 for y in range(6) for x in range(10)]
    print(f'  {{"Street/{name}", {long:.0f}, {wide:.0f}, {{{", ".join(map(str, tops))}}}}},', flush=True)


def hem(v, f, uv, rows=((13, 11), (34, 38)), seed=3):
    """Lets the open edge of the heap run out and down in crumbs, or one would look under it where it lies on a slope. rows: how far
    out and down each further row of points lies, cm."""
    r = np.random.default_rng(seed)
    e = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
    where = np.concatenate([np.stack([np.arange(len(f)), np.full(len(f), k), np.full(len(f), (k + 1) % 3)], -1) for k in range(3)])
    key = np.sort(e, 1)
    _, back, count = np.unique(key[:, 0] * (len(v) + 1) + key[:, 1], return_inverse=True, return_counts=True)
    rim = count[back.reshape(-1)] == 1
    e, where = e[rim], where[rim]
    side = np.stack([v[e[:, 1], 1] - v[e[:, 0], 1], v[e[:, 0], 0] - v[e[:, 1], 0]], -1)  # to the right of the way is outside
    way = np.zeros((len(v), 2))
    for k in (0, 1):
        np.add.at(way, e[:, k], side)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    used, new = np.unique(e, return_inverse=True)
    new, first = new.reshape(-1, 2), len(v)
    ua, ub = uv[where[:, 0], where[:, 1]], uv[where[:, 0], where[:, 2]]
    vs, fs, us, last = [v], [f], [uv], e
    for k, (out, down) in enumerate(rows):
        many = len(used)
        vs.append(np.concatenate([v[used, :2] + way[used] * out * r.uniform(.35, 1.65, (many, 1)), v[used, 2:] - down * r.uniform(.6, 1.4, (many, 1))], 1))
        here = new + first + k * many
        a, b, c, d = last[:, 0], last[:, 1], here[:, 0], here[:, 1]
        fs += [np.stack([b, a, c], -1), np.stack([b, c, d], -1)]
        us += [np.stack([ub, ua, ua], 1), np.stack([ub, ua, ub], 1)]
        last = here
    return np.concatenate(vs), np.concatenate(fs), np.concatenate(us)


def made(name, v, f, uv):
    """A Blender object with our own normals, so that the baked picture fits."""
    import bpy
    import props_lib as lib
    lib.reset(2)
    mesh = bpy.data.meshes.new(name)
    f, uv = f[:, ::-1], uv[:, ::-1]  # the turned y axis mirrors everything
    mesh.vertices.add(len(v))
    mesh.vertices.foreach_set("co", (v * [.01, -.01, .01]).astype(f32).ravel())
    mesh.loops.add(f.size)
    mesh.loops.foreach_set("vertex_index", f.astype(np.int32).ravel())
    mesh.polygons.add(len(f))
    mesh.polygons.foreach_set("loop_start", np.arange(0, f.size, 3, dtype=np.int32))
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", np.stack([uv[..., 0], 1 - uv[..., 1]], -1).astype(f32).ravel())
    mesh.update(calc_edges=True)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
    mesh.materials.append(bpy.data.materials.new("Heap"))
    mesh.validate(clean_customdata=False)
    n = corner_normals(v, f[:, ::-1]) * [1, -1, 1]
    mesh.normals_split_custom_set_from_vertices(n.astype(f32).tolist())
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


if __name__ == "__main__":
    for name in sys.argv[1:] or HEAPS:
        build(name)
