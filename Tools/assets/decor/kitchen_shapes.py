"""What we model ourselves for kitchens, bathrooms, the restaurant and the bar, in centimetres: x to the right, y towards whoever
uses the thing, z up. One function per model: it gets the pictures that kitchen.json names and returns (shape, looks, size of the
texture). The tools come first, then the restaurant, the bar, the kitchen at home, the bathroom and the restaurant's kitchen.
"""
import math
import pathlib
import random
import tempfile

import bmesh
import bpy
import mathutils
import numpy
from mathutils import noise
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

import props_lib
from props_lib import V, rgb

DRAWN = pathlib.Path(tempfile.mkdtemp(prefix="peak_kitchen_"))  # our own small pictures, made again at every build


# ---------------------------------------------------------------- materials


class Look(props_lib.Look):
    """`relief` is a picture of heights and `deep` how many centimetres from its black to its white, `normals` a picture of slopes and
    `steep` how much of them; `across` turns a picture whose grain runs from left to right; `uneven` is how much the roughness
    follows the picture `arm`."""

    def __init__(self, *numbers, relief=None, deep=0.05, normals=None, steep=1.0, across=False, arm=None, uneven=0.25, **more):
        super().__init__(*numbers, **more)
        self.relief, self.deep, self.normals, self.steep, self.across, self.arm, self.uneven = relief, deep, normals, steep, across, arm, uneven


def of(path, word):
    """One picture of a material of Poly Haven: "diff", "nor_gl", "arm", "disp"."""
    folder = path.parent if path.parent.name != "textures" else path.parent.parent
    return next(iter(sorted(folder.rglob(f"*_{word}_*"))), None)


def stuff(path, cm, tone="#ffffff", rough=0.5, steep=0.8, **more):
    """A material of Poly Haven whose picture is `cm` wide."""
    return Look(tone, rough, picture=of(path, "diff"), picture_cm=cm, normals=of(path, "nor_gl"), arm=of(path, "arm"), steep=steep, **{"dirt": 0.25, "vary": 0.05, "smudge": 0.08, **more})


def grey(path, light=1.0, name=None):
    """The same picture without its colour, as bright as `light` on average: for cloth that is dyed here."""
    out = DRAWN / f"{name or path.stem}_grey.png"
    if not out.is_file():
        a = numpy.asarray(Image.open(path).convert("L"), numpy.float32)
        Image.fromarray((a / a.mean() * 200 * light).clip(0, 255).astype(numpy.uint8)).convert("RGB").save(out)
    return out


def cloth(path, cm, tone, rough=0.9, steep=0.8, **more):
    """The weave of a scanned cloth in a colour of our own."""
    return Look(tone, rough, picture=grey(of(path, "diff")), picture_cm=cm, normals=of(path, "nor_gl"), steep=steep, **{"dirt": 0.2, "vary": 0.04, "smudge": 0.05, **more})


def steel(axis="x", tone="#b4b6b8", rough=0.33, **more):
    return Look(tone, rough, 1.0, **{"brushed": axis, "vary": 0.03, "dirt": 0.22, "smudge": 0.08, **more})


CHROME = Look("#c6c8ca", 0.14, 1.0, vary=0.03, smudge=0.14, dirt=0.25)
BRASS = Look("#b98f45", 0.24, 1.0, vary=0.05, smudge=0.2, dirt=0.4)
BLACK = Look("#1b1c1e", 0.55, grit=0.25, dirt=0.15, vary=0.08)
IRON = Look("#232426", 0.5, 0.6, grit=0.2, dirt=0.3, vary=0.08, wear=0.25, wear_colour="#5a5b5c", wear_metal=1.0)
CHINA = Look("#dcd9d2", 0.13, dirt=0.12, vary=0.02, smudge=0.06)
GAP = Look("#0c0c0d", 0.9, dirt=0)


def paint(colour, rough=0.45, **more):
    """Lacquered board or sheet, clean and in use."""
    return Look(colour, rough, **{"dirt": 0.22, "vary": 0.025, "smudge": 0.1, "grit": 0.05, "grit_size": 0.5, **more})


# ---------------------------------------------------------------- the texture of a model
#
# props_lib.bake lets Cycles work out every texel, which takes a minute and more per model. The same looks, worked out with numpy
# for all texels at once, take seconds; only how open a place is (dirt gathers in corners) still comes from Cycles, at half the size.


_LATTICE = numpy.random.default_rng(11).random((48, 48, 48), numpy.float32)


def _noise(p, octaves=3, rough=0.55):
    """Smooth noise at points (n, 3), 0..1 and mostly between 0.3 and 0.7."""
    total, weight, out = 0.0, 1.0, 0.0
    for k in range(octaves):
        q = p * (2.03 ** k) + 13.7 * k
        i = numpy.floor(q)
        f = (q - i).astype(numpy.float32)
        f = f * f * (3 - 2 * f)
        i = i.astype(numpy.int32) % 48
        j = (i + 1) % 48
        x0, y0, z0, x1, y1, z1 = i[:, 0], i[:, 1], i[:, 2], j[:, 0], j[:, 1], j[:, 2]
        fx, fy, fz = f[:, 0], f[:, 1], f[:, 2]
        low = (_LATTICE[x0, y0, z0] * (1 - fx) + _LATTICE[x1, y0, z0] * fx) * (1 - fy) + (_LATTICE[x0, y1, z0] * (1 - fx) + _LATTICE[x1, y1, z0] * fx) * fy
        top = (_LATTICE[x0, y0, z1] * (1 - fx) + _LATTICE[x1, y0, z1] * fx) * (1 - fy) + (_LATTICE[x0, y1, z1] * (1 - fx) + _LATTICE[x1, y1, z1] * fx) * fy
        out = out + weight * (low * (1 - fz) + top * fz)
        total += weight
        weight *= rough
    return out / total


def _ramp(x, lo, hi, a=0.0, b=1.0):
    return a + (b - a) * numpy.clip((x - lo) / (hi - lo), 0, 1)


_PICTURES = {}


def _sample(path, uv, shrink, wrap, linear):
    """The picture at (n, 2) coordinates, where 0..1 is once the whole of it, made smaller first where texels are coarser than it."""
    key = (str(path), round(math.log2(max(1.0, shrink)) * 2) / 2, linear)
    if key not in _PICTURES:
        image = Image.open(path).convert("RGB")
        k = 2 ** key[1]
        if k > 1:
            image = image.resize((max(4, round(image.width / k)), max(4, round(image.height / k))), Image.BOX)
        a = numpy.asarray(image, numpy.float32) / 255
        _PICTURES[key] = numpy.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4).astype(numpy.float32) if linear else a
    a = _PICTURES[key]
    high, wide = a.shape[:2]
    x, y = uv[:, 0] * wide - 0.5, (1 - uv[:, 1]) * high - 0.5
    i, j = numpy.floor(x), numpy.floor(y)
    fx, fy = (x - i)[:, None].astype(numpy.float32), (y - j)[:, None].astype(numpy.float32)
    i, j = i.astype(numpy.int64), j.astype(numpy.int64)
    if wrap:
        x0, x1, y0, y1 = i % wide, (i + 1) % wide, j % high, (j + 1) % high
    else:
        x0, x1, y0, y1 = i.clip(0, wide - 1), (i + 1).clip(0, wide - 1), j.clip(0, high - 1), (j + 1).clip(0, high - 1)
    return (a[y0, x0] * (1 - fx) + a[y0, x1] * fx) * (1 - fy) + (a[y1, x0] * (1 - fx) + a[y1, x1] * fx) * fy


def _surface(look, p, uv, tint, open_, texel):
    """Colour, roughness, metal, height in cm and slopes along the picture's axes for the texels of one material. `p` in cm."""
    n = len(p)
    where = p.astype(numpy.float32)
    get = lambda name, other=None: getattr(look, name, other)
    k = 1 / look.picture_cm if look.picture_cm else 1.0
    at = uv * k
    if get("across"):
        at = numpy.stack((-at[:, 1], at[:, 0]), 1)
    wrap = bool(look.picture_cm)

    def shrink(path):
        return Image.open(path).size[0] * k * texel if wrap else Image.open(path).size[0] * look.unit

    colour = numpy.tile(numpy.array(rgb(look.colour), numpy.float32), (n, 1))
    if look.picture:
        tone = _sample(look.picture, at, shrink(look.picture), wrap, True)
        colour = tone * colour if look.picture_mix >= 1 else colour * (1 - look.picture_mix) + colour * tone * look.picture_mix
    colour = colour * tint[:, :3]
    fine = _noise(where / 6, 4)
    shade = _ramp(_noise(where / 45, 2), 0.3, 0.7, -look.vary, look.vary) + _ramp(fine, 0.3, 0.7, 1 - look.vary * 0.5, 1 + look.vary * 0.5)
    colour = colour * shade[:, None]
    rough = numpy.full(n, look.rough, numpy.float32)
    if get("arm") and look.uneven:
        g = _sample(look.arm, at, shrink(look.arm), wrap, False)[:, 1]
        rough += (g - g.mean()) * look.uneven * 2
    if look.smudge:
        rough += _ramp(_noise(where / 14, 5, 0.65), 0.35, 0.7, -look.smudge * 0.5, look.smudge)
    height = numpy.zeros(n, numpy.float32)
    if look.speckle:
        spots = _ramp(_noise(where / look.speckle[1], 2), 1 - look.speckle[2], 1.06 - look.speckle[2])[:, None]
        colour = colour * (1 - spots) + numpy.array(rgb(look.speckle[0]), numpy.float32) * spots
    if look.brushed:
        stretch = numpy.array([0.02 if a == look.brushed else 1.0 for a in "xyz"], numpy.float32) / max(0.12, texel * 1.1)
        lines = _noise(where * stretch, 2)
        rough += _ramp(lines, 0.3, 0.7, -0.07, 0.07)
        colour = colour * (0.75 + 0.5 * lines)[:, None]
    if look.weave:
        a = _noise(numpy.concatenate((uv * [1, 0.12], uv[:, :1] * 0), 1) / look.weave, 1)
        b = _noise(numpy.concatenate((uv * [0.12, 1], uv[:, :1] * 0 + 5), 1) / look.weave, 1)
        threads = numpy.maximum(a, b)
        height += threads * 0.05
        colour = colour * (0.5 + 0.5 * _ramp(threads, 0.35, 0.75, 0.45, 1.25))[:, None]
    if look.grit:
        height += _noise(where / max(look.grit_size, texel * 1.5), 2) * look.grit * 0.25 * min(1.0, look.grit_size / texel)
    metal = numpy.full(n, look.metal, numpy.float32)
    if look.scratch:
        flat = numpy.concatenate((uv, uv[:, :1] * 0), 1)
        cut = _ramp(_noise(flat * [1, 0.03, 1] / 1.6, 3), 0.64, 0.70) * _ramp(_noise(where / 20, 2), 0.45, 0.6, 0, look.scratch)
        rough += cut * 0.25
        colour = colour + (0.5 - colour) * (cut * 0.14)[:, None]
    if look.wear:
        grime = look.wear if look.grime is None else look.grime
        worn = _noise(where / 6, 5, 0.72)
        mask = tint[:, 3] * _ramp(open_, 0.5, 0.75) * _ramp(worn, 0.56 - look.wear * 0.2, 0.62 - look.wear * 0.2)
        low = _ramp(where[:, 2], 2, 60, grime, grime * 0.1) * _ramp(_noise(where / 8, 4, 0.7), 0.5, 0.7)
        colour = colour * (1 - low * 0.6)[:, None]
        colour = colour * (1 - mask)[:, None] + numpy.array(rgb(look.wear_colour or look.colour), numpy.float32) * mask[:, None]
        rough = rough * (1 - mask) + look.wear_rough * mask
        if look.wear_metal is not None:
            metal = metal * (1 - mask) + look.wear_metal * mask
        height -= mask * 0.02
    if look.dirt:
        inside = _ramp(open_, 0.25, 0.85, look.dirt, 0) * _ramp(fine, 0.3, 0.6, 0.55, 1)
        colour = colour * (1 - inside[:, None] * (1 - numpy.array([0.22, 0.19, 0.15], numpy.float32)))
        rough += inside * 0.25
    slope = numpy.zeros((n, 2), numpy.float32)
    if get("normals"):
        m = _sample(look.normals, at, shrink(look.normals), wrap, False) * 2 - 1
        slope = -m[:, :2] / numpy.maximum(m[:, 2:], 0.2) * look.steep
        if get("across"):  # back from the turned picture to the coordinates
            slope = numpy.stack((slope[:, 1], -slope[:, 0]), 1)
    if get("relief"):
        height += _sample(look.relief, at, shrink(look.relief), wrap, False)[:, 0] * look.deep
    return colour, rough.clip(0.04, 1), metal, height, slope


def _raster(corners, width, height):
    """Which triangle fills each texel, and where in it. Corners in texels, y downwards."""
    which = numpy.full((height, width), -1, numpy.int32)
    inside = numpy.full((height, width), -0.8, numpy.float32)
    weights = numpy.zeros((height, width, 2), numpy.float32)
    for i, ((x0, y0), (x1, y1), (x2, y2)) in enumerate(corners.tolist()):
        twice = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(twice) < 1e-6:
            continue
        a, b = max(0, int(min(x0, x1, x2) - 1)), min(width, int(max(x0, x1, x2) + 2))
        c, d = max(0, int(min(y0, y1, y2) - 1)), min(height, int(max(y0, y1, y2) + 2))
        if a >= b or c >= d:
            continue
        x, y = numpy.arange(a, b, dtype=numpy.float32) + 0.5, numpy.arange(c, d, dtype=numpy.float32)[:, None] + 0.5
        u = ((x1 - x) * (y2 - y) - (x2 - x) * (y1 - y)) / twice
        v = ((x2 - x) * (y0 - y) - (x0 - x) * (y2 - y)) / twice
        far = numpy.minimum(numpy.minimum(u * abs(twice) / (math.hypot(x2 - x1, y2 - y1) + 1e-9), v * abs(twice) / (math.hypot(x0 - x2, y0 - y2) + 1e-9)), (1 - u - v) * abs(twice) / (math.hypot(x1 - x0, y1 - y0) + 1e-9))
        better = far > inside[c:d, a:b]
        inside[c:d, a:b][better] = far[better]
        which[c:d, a:b][better] = i
        weights[c:d, a:b][better] = numpy.stack((u, v), 2)[better]
    return which, weights


def _spread(which, reach=7):
    """For every texel the index of the nearest filled one, so that the pieces get a margin."""
    near = numpy.where(which.ravel() >= 0, numpy.arange(which.size), -1).reshape(which.shape)
    for _ in range(reach):
        empty = near < 0
        if not empty.any():
            break
        for axis, step in ((0, 1), (0, -1), (1, 1), (1, -1)):
            moved = numpy.roll(near, step, axis)
            take = empty & (moved >= 0) & (near < 0)
            near[take] = moved[take]
    return near


def _openness(o, size, reach, rays=12):
    """How open every place is, 0 in a corner and 1 in the open: from Cycles, at half the size and smoothed."""
    width, height = max(64, size[0] // 2), max(64, size[1] // 2)
    scene = bpy.context.scene
    scene.cycles.samples, scene.cycles.use_denoising, scene.render.bake.margin = 1, False, 4
    image = bpy.data.images.new("open", width, height, alpha=False, float_buffer=False, is_data=True)
    material = bpy.data.materials.new("open")
    material.use_nodes = True
    t = material.node_tree
    t.nodes.clear()
    ao, emit, out, target = (t.nodes.new(k) for k in ("ShaderNodeAmbientOcclusion", "ShaderNodeEmission", "ShaderNodeOutputMaterial", "ShaderNodeTexImage"))
    ao.samples = rays
    ao.inputs["Distance"].default_value = reach / 100
    t.links.new(ao.outputs["AO"], emit.inputs[0])
    t.links.new(emit.outputs[0], out.inputs[0])
    target.image = image
    t.nodes.active = target
    own = [s.material for s in o.material_slots]
    for s in o.material_slots:
        s.material = material
    props_lib.select([o])
    bpy.ops.object.bake(type="EMIT", margin=4, use_clear=True)
    for s, m in zip(o.material_slots, own):
        s.material = m
    a = numpy.empty(width * height * 4, numpy.float32)
    image.pixels.foreach_get(a)
    bpy.data.images.remove(image)
    a = Image.fromarray((a.reshape(height, width, 4)[::-1, :, 0] * 255).clip(0, 255).astype(numpy.uint8), "L")
    return numpy.asarray(a.filter(ImageFilter.GaussianBlur(0.9)).resize(size, Image.BILINEAR), numpy.float32) / 255


def bake(o, looks, size, folder, name, dirt_reach=14, quality=(88, 86, 82), **unused):
    """Does what props_lib.bake does. Parts that were made with `fine` get more or less of the picture than their size asks for."""
    width, height = size
    mesh = o.data
    props_lib.select([o])
    squeeze = width / height
    flat = lambda k: mathutils.Matrix.Diagonal((1, 1, k, 1)) if squeeze < 1 else mathutils.Matrix.Diagonal((1 / k, 1, 1, 1))
    if squeeze != 1:  # long pictures: unwrapped while it is squeezed, the pieces fit a square again
        mesh.transform(flat(squeeze))
    mesh.uv_layers.active = mesh.uv_layers.new(name="atlas")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris(quad_method="BEAUTY", ngon_method="BEAUTY")
    bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=4 / max(size), area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    fine = mesh.attributes.get("fine")
    if fine:
        weight, count = numpy.ones(len(mesh.polygons), numpy.float32), numpy.empty(len(mesh.polygons), numpy.int32)
        fine.data.foreach_get("value", weight)
        mesh.polygons.foreach_get("loop_total", count)
        weight[weight <= 0] = 1
        at = numpy.empty(len(mesh.loops) * 2, numpy.float32)
        mesh.uv_layers["atlas"].uv.foreach_get("vector", at)
        mesh.uv_layers["atlas"].uv.foreach_set("vector", (at.reshape(-1, 2) * numpy.repeat(weight, count)[:, None]).ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=3 / max(size), rotate=squeeze == 1, shape_method="AABB" if len(mesh.polygons) > 1500 else "CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    if squeeze != 1:
        mesh.transform(flat(1 / squeeze))
    props_lib.weigh(o)
    mesh = o.data
    open_ = _openness(o, size, dirt_reach)

    mesh.calc_loop_triangles()
    n = len(mesh.loop_triangles)
    loops, of, points = numpy.empty(n * 3, numpy.int32), numpy.empty(n, numpy.int32), numpy.empty(n * 3, numpy.int32)
    mesh.loop_triangles.foreach_get("loops", loops)
    mesh.loop_triangles.foreach_get("vertices", points)
    mesh.loop_triangles.foreach_get("material_index", of)
    co = numpy.empty(len(mesh.vertices) * 3, numpy.float32)
    mesh.vertices.foreach_get("co", co)
    layer = {}
    for word in ("atlas", "src"):
        layer[word] = numpy.empty(len(mesh.loops) * 2, numpy.float32)
        mesh.uv_layers[word].uv.foreach_get("vector", layer[word])
    tint = numpy.empty(len(mesh.loops) * 4, numpy.float32)
    mesh.color_attributes["tint"].data.foreach_get("color", tint)
    corner = (co.reshape(-1, 3) * (100, -100, 100)).astype(numpy.float32)[points].reshape(n, 3, 3)
    atlas, src, tint = layer["atlas"].reshape(-1, 2)[loops].reshape(n, 3, 2), layer["src"].reshape(-1, 2)[loops].reshape(n, 3, 2), tint.reshape(-1, 4)[loops].reshape(n, 3, 4)
    texels = numpy.stack((atlas[:, :, 0] * width, (1 - atlas[:, :, 1]) * height), 2)
    which, weights = _raster(texels, width, height)
    filled = which >= 0
    i, w = which[filled], weights[filled]
    w = numpy.stack((w[:, 0], w[:, 1], 1 - w[:, 0] - w[:, 1]), 1).clip(0, 1)
    mixed = lambda a: (a[i] * w[:, :, None]).sum(1)
    p, uv, hue, open_ = mixed(corner), mixed(src), mixed(tint), open_[filled]
    # How many centimetres a texel is wide, and how the picture of the material lies in the texture.
    edge1, edge2 = corner[:, 1] - corner[:, 0], corner[:, 2] - corner[:, 0]
    area = numpy.linalg.norm(numpy.cross(edge1, edge2), axis=1) / 2
    d1, d2 = texels[:, 1] - texels[:, 0], texels[:, 2] - texels[:, 0]
    spans = numpy.abs(d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]) / 2
    wide = numpy.sqrt(area / numpy.maximum(spans, 1e-6))
    a1, a2, s1, s2 = atlas[:, 1] - atlas[:, 0], atlas[:, 2] - atlas[:, 0], src[:, 1] - src[:, 0], src[:, 2] - src[:, 0]
    a1, a2 = a1 * (width, height), a2 * (width, height)
    det = a1[:, 0] * a2[:, 1] - a1[:, 1] * a2[:, 0]
    det = numpy.where(numpy.abs(det) < 1e-9, 1e-9, det)
    along = (s1 * a2[:, 1:2] - s2 * a1[:, 1:2]) / det[:, None]  # change of the picture's coordinates per texel to the right
    up = (s2 * a1[:, 0:1] - s1 * a2[:, 0:1]) / det[:, None]  # and per texel upwards
    unit = numpy.maximum(numpy.sqrt(numpy.abs(along[:, 0] * up[:, 1] - along[:, 1] * up[:, 0])), 1e-9)

    colour, orm, rise, slope = (numpy.zeros((filled.sum(), k), numpy.float32) for k in (3, 3, 1, 2))
    for m, slot in enumerate(o.material_slots):
        look = looks[slot.material.name]
        mine = of[i] == m
        if not mine.any():
            continue
        own = of == m
        texel = float(numpy.average(wide[own], weights=numpy.maximum(spans[own], 1e-6)))
        look.unit = float(numpy.average(unit[own], weights=numpy.maximum(spans[own], 1e-6)))
        c, rough, metal, high, lean = _surface(look, p[mine], uv[mine], hue[mine], open_[mine], texel)
        colour[mine], rise[mine, 0] = c, high
        orm[mine] = numpy.stack((open_[mine], rough, metal), 1)
        t = i[mine]
        slope[mine, 0] = (lean * along[t]).sum(1) / unit[t]
        slope[mine, 1] = (lean * up[t]).sum(1) / unit[t]
    near = _spread(which)
    back = numpy.zeros(which.size, numpy.int64)
    back[numpy.flatnonzero(filled.ravel())] = numpy.arange(int(filled.sum()))
    take = back[numpy.where(near < 0, 0, near)]
    # Slopes from heights: the difference between neighbours of the same piece.
    level, cm = rise[:, 0][take], wide[i][take]
    level[near < 0] = 0
    gx = (numpy.roll(level, -1, 1) - numpy.roll(level, 1, 1)) / (2 * cm)
    gy = (numpy.roll(level, 1, 0) - numpy.roll(level, -1, 0)) / (2 * cm)
    gx, gy = gx.clip(-1.6, 1.6) + slope[:, 0][take], gy.clip(-1.6, 1.6) + slope[:, 1][take]
    normal = numpy.stack((-gx, -gy, numpy.ones_like(gx)), 2)
    normal /= numpy.linalg.norm(normal, axis=2, keepdims=True)
    c = colour[take].clip(0, 1)
    pictures = {"color": numpy.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055), "normal": normal * 0.5 + 0.5, "orm": orm[take]}
    empty = {"color": (0.35, 0.33, 0.3), "normal": (0.5, 0.5, 1), "orm": (1, 0.6, 0)}
    files = {}
    for k, kind in enumerate(("color", "normal", "orm")):
        pictures[kind][near < 0] = empty[kind]
        files[kind] = props_lib.save(Image.fromarray((pictures[kind] * 255 + 0.5).clip(0, 255).astype(numpy.uint8)), folder, f"{name}_{kind}", quality[k])
    mesh.uv_layers.remove(mesh.uv_layers["src"])
    props_lib.one_material(o, name)
    for word in [a.name for a in mesh.color_attributes]:
        mesh.color_attributes.remove(mesh.color_attributes[word])
    if mesh.attributes.get("fine"):
        mesh.attributes.remove(mesh.attributes["fine"])
    return files


props_lib.bake = bake  # what decor.py calls


# ---------------------------------------------------------------- shapes


def oblong(x0, x1, y0, y1, r, steps=3):
    """The outline of a rectangle with round corners, as (x, y), against the clock."""
    r = max(0.01, min(r, (x1 - x0) / 2 - 0.01, (y1 - y0) / 2 - 0.01))
    out = []
    for cx, cy, start in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        for k in range(steps + 1):
            a = math.radians(start + 90 * k / steps)
            out.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return out


def bent(points, steps=4):
    """More points along a smooth curve through the given ones."""
    p = [V(q) for q in points]
    out = []
    for i in range(len(p) - 1):
        a, b, c, d = p[max(i - 1, 0)], p[i], p[i + 1], p[min(i + 2, len(p) - 1)]
        for k in range(steps):
            t = k / steps
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [p[-1]]


class Shape(props_lib.Shape):
    """With `fine` a part takes more (above 1) or less of the texture. `looks` collects what scans bring along."""

    def __init__(self, seed=1):
        super().__init__(seed)
        self.fine, self.looks = 1.0, {}

    def add(self, bm, material, **more):
        fine = more.pop("fine", self.fine)
        o = super().add(bm, material, **more)
        self._mark(o, fine)
        return o

    def _mark(self, o, fine):
        a = o.data.attributes.new("fine", "FLOAT", "FACE")
        a.data.foreach_set("value", numpy.full(len(o.data.polygons), fine, numpy.float32))

    def loft(self, rings, material, caps=True, follow=False, **more):
        """A skin over closed rings of points, which all have the same number of points. With `follow` the picture goes round it
        like a label round a bottle, instead of being pressed on from the nearest side."""
        bm = bmesh.new()
        rows = [[bm.verts.new(p) for p in ring] for ring in rings]
        n = len(rows[0])
        for a, b in zip(rows, rows[1:]):
            for i in range(n):
                bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
        if caps:
            bm.faces.new(rows[0])
            bm.faces.new(rows[-1])
        o = self.add(bm, material, **more)
        if follow:
            v = [V(p) for p in rings[len(rings) // 2]]
            round_ = [0.0]
            for i in range(n):
                round_.append(round_[-1] + (v[(i + 1) % n] - v[i]).length)
            rise = [0.0]
            for a, b in zip(rings, rings[1:]):
                rise.append(rise[-1] + sum((V(q) - V(p)).length for p, q in zip(a, b)) / n)
            layer = o.data.uv_layers["src"].uv
            for f in o.data.polygons:
                if f.loop_total != 4:
                    continue
                at = [o.data.loops[l].vertex_index % n for l in f.loop_indices]
                for l, k in zip(f.loop_indices, at):
                    layer[l].vector = (round_[n if k == 0 and n - 1 in at else k], rise[o.data.loops[l].vertex_index // n])
        return o

    def cushion(self, lo, hi, material, r=3.0, crown=1.0, corner=None, steps=3, under=True, **more):
        """A soft box: all edges round, the top a little higher in its middle."""
        corner = corner or r
        ring = lambda inset, z, k=1.0: [(x, y, z) for x, y in oblong(lo[0] + inset, hi[0] - inset, lo[1] + inset, hi[1] - inset, max(corner - inset, 0.2) * k, steps)]
        rings = []
        for k in range(steps + 1):
            a = math.pi / 2 * k / steps
            rings.append(ring(r * (1 - math.sin(a)), lo[2] + r * (1 - math.cos(a))) if under else ring(0, lo[2] + r * k / steps))
        for k in range(steps + 1):
            a = math.pi / 2 * k / steps
            rings.append(ring(r * (1 - math.cos(a)), hi[2] - r + r * math.sin(a)))
        least = min(hi[0] - lo[0], hi[1] - lo[1]) / 2
        for part, up in ((0.45, 0.6), (0.8, 0.95)):
            rings.append(ring(r + (least - r) * part, hi[2] + crown * up, 0.8))
        return self.loft(rings, material, **more)

    def adopt(self, o, material, uv=None, tint=(1, 1, 1), node="", fine=None):
        """Makes a mesh that Blender's own tools built, in Blender's axes, a part. `uv` names its layer for the picture."""
        mesh = o.data
        for layer in [l.name for l in mesh.uv_layers if l.name != uv]:
            mesh.uv_layers.remove(mesh.uv_layers[layer])
        if uv:
            mesh.uv_layers[uv].name = "src"
        else:
            mesh.uv_layers.new(name="src")
        for a in [a.name for a in mesh.color_attributes]:
            mesh.color_attributes.remove(mesh.color_attributes[a])
        colour = mesh.color_attributes.new("tint", "FLOAT_COLOR", "CORNER")
        colour.data.foreach_set("color", numpy.tile(numpy.array([*tint, 0], numpy.float32), len(mesh.loops)))
        mesh.materials.clear()
        mesh.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
        for p in mesh.polygons:
            p.material_index, p.use_smooth = 0, True
        self._mark(o, self.fine if fine is None else fine)
        self.parts.setdefault(node, []).append(o)
        return o

    def scan(self, path, at=(0, 0, 0), tris=400, size=None, scale=1.0, yaw=0, tilt=None, tint=(1, 1, 1), pick=None, colour="#ffffff", rough=None, fine=None, grey_to=None, bury=0.0, name=None):
        """A thing that somebody scanned, with its own picture, standing on `at`. `size` stretches it, `tilt` is (axis, degrees)."""
        import re

        objects = props_lib.load(path)
        if pick:
            for o in [o for o in objects if not re.search(pick, o.name)]:
                objects.remove(o)
                bpy.data.objects.remove(o)
        o = props_lib.join(objects, "scan")
        if tilt:
            o.data.transform(mathutils.Matrix.Rotation(math.radians(tilt[1]), 4, tilt[0].upper()))
        a, b = props_lib.bounds([o])
        low, wide = [float(v) for v in a], [float(y - x) for x, y in zip(a, b)]
        k = [size[i] / max(wide[i], 1e-6) for i in range(3)] if size else [scale] * 3
        middle = (low[0] + wide[0] / 2, low[1] + wide[1] / 2, low[2] + wide[2] * bury)
        move = mathutils.Matrix.Translation(props_lib.place(at)) @ mathutils.Matrix.Rotation(math.radians(-yaw), 4, "Z") @ mathutils.Matrix.Diagonal((*k, 1)) @ mathutils.Matrix.Translation(-props_lib.place(middle))
        o.data.transform(move)
        looks = {m.name: props_lib.source_textures(m) for m in o.data.materials}
        props_lib.select([o])
        if len(o.data.materials) > 1:
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.separate(type="MATERIAL")
            bpy.ops.object.mode_set(mode="OBJECT")
        pieces = [p for p in bpy.context.selected_objects if p.type == "MESH" and p.data.polygons]
        total = sum(props_lib.triangles(p) for p in pieces)
        for p in pieces:
            of = p.data.materials[p.data.polygons[0].material_index] if p.data.materials else None
            look = looks.get(of.name) if of else None
            word = f"{name or path.parent.name}_{of.name if of else 'plain'}"
            if total > tris:
                props_lib.slim(p, max(12, props_lib.triangles(p) / total * tris))
            if word not in self.looks:
                image = look and look["color"]
                file = None
                if image:
                    file = pathlib.Path(bpy.path.abspath(image.filepath)) if image.filepath and not image.packed_file else DRAWN / f"{word}.png"
                    if not file.is_file():
                        image.filepath_raw, image.file_format = str(file), "PNG"
                        image.save()
                    if grey_to:
                        file = grey(file, grey_to, word)
                base = look["base"] if look else (0.5, 0.5, 0.5)
                self.looks[word] = Look(colour, rough if rough is not None else 0.5, 0.0, picture=file, dirt=0.12, vary=0.02, smudge=0.05) if file else Look(rough=rough or 0.5, dirt=0.12)
                if not file:
                    self.looks[word].colour = "#%02x%02x%02x" % tuple(round(255 * min(1, max(0, c)) ** (1 / 2.2)) for c in base)
            self.adopt(p, word, uv=p.data.uv_layers[0].name if p.data.uv_layers else None, tint=tint, fine=fine)
        return pieces

    def lump(self, centre, radii, material, seed=1, rough=0.18, size=0.6, detail=2, flat=None, turn=0, **more):
        """An uneven round thing: a potato, a crumb, a loaf. `flat` cuts it off below that height."""
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=detail, radius=1)
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        for v in bm.verts:
            k = 1 + rough * noise.noise(v.co / size + V((seed * 7.1, seed * 3.3, seed * 1.7))) * 2
            x, y, z = v.co.x * radii[0] * k, v.co.y * radii[1] * k, v.co.z * radii[2] * k
            v.co = (centre[0] + x * c - y * s, centre[1] + x * s + y * c, max(centre[2] + z, -1e9 if flat is None else flat))
        return self.add(bm, material, **more)

    def drape(self, wide, deep, cell, at, bodies, material, frames=50, turn=0.0, tris=2500, thick=0.3, bend=0.4, weight=0.25, fold=None, disc=False, pins=None, tint=(1, 1, 1), fine=None, selves=True, soft=3):
        """Lets a cloth of wide x deep centimetres fall on `bodies` (objects) and keeps how it lies. `at` is where its middle
        starts, `fold` may move the points of the sheet before, `pins` picks the ones that stay."""
        nx, ny = max(2, round(wide / cell)), max(2, round(deep / cell))
        a = math.radians(turn)
        verts, uvs = [], []
        for j in range(ny + 1):
            for i in range(nx + 1):
                u, v = i / nx * 2 - 1, j / ny * 2 - 1
                if disc:
                    u, v = u * math.sqrt(1 - v * v / 2), v * math.sqrt(1 - u * u / 2)
                u, v = u * wide / 2, v * deep / 2
                p = [u * math.cos(a) - v * math.sin(a), u * math.sin(a) + v * math.cos(a), 0]
                if fold:
                    p = fold(*p)
                verts.append(props_lib.place([p[k] + at[k] for k in range(3)]))
                uvs.append((u, v))
        faces = [(j * (nx + 1) + i, j * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i) for j in range(ny) for i in range(nx)]
        mesh = bpy.data.meshes.new("cloth")
        mesh.from_pydata(verts, [], faces)
        layer = mesh.uv_layers.new(name="rest")
        for loop in mesh.loops:
            layer.uv[loop.index].vector = uvs[loop.vertex_index]
        o = bpy.data.objects.new("cloth", mesh)
        scene = bpy.context.scene
        scene.collection.objects.link(o)
        for body in bodies:
            hit = body.modifiers.get("hit") or body.modifiers.new("hit", "COLLISION")
            hit.settings.thickness_outer, hit.settings.cloth_friction, hit.settings.damping = 0.002, 12.0, 0.6
        m = o.modifiers.new("cloth", "CLOTH")
        s = m.settings
        s.quality, s.mass, s.air_damping = 7, weight, 1.5
        s.tension_stiffness = s.compression_stiffness = 18
        s.shear_stiffness, s.bending_stiffness = 6, bend
        s.tension_damping = s.compression_damping = 8
        s.shear_damping, s.bending_damping = 6, 0.6
        if pins:
            group = o.vertex_groups.new(name="pin")
            group.add([i for i, uv in enumerate(uvs) if pins(*uv)], 1.0, "REPLACE")
            s.vertex_group_mass = "pin"
        c = m.collision_settings
        c.distance_min, c.collision_quality, c.use_self_collision, c.self_distance_min = 0.003, 3, selves, 0.003
        scene.frame_start, scene.frame_end = 1, frames
        m.point_cache.frame_start, m.point_cache.frame_end = 1, frames
        for frame in range(1, frames + 1):
            scene.frame_set(frame)
        seen = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        bpy.data.objects.remove(o)
        o = bpy.data.objects.new("cloth", seen)
        scene.collection.objects.link(o)
        props_lib.select([o])
        if soft:
            calm = o.modifiers.new("calm", "SMOOTH")
            calm.factor, calm.iterations = 0.5, soft
            bpy.ops.object.modifier_apply(modifier="calm")
        now, half = props_lib.triangles(o), tris * 0.47
        if now > half:
            slim = o.modifiers.new("slim", "DECIMATE")
            slim.ratio, slim.use_collapse_triangulate = half / now, True
            bpy.ops.object.modifier_apply(modifier="slim")
        for p in o.data.polygons:
            p.use_smooth = True
        two = o.modifiers.new("two", "SOLIDIFY")
        two.thickness, two.offset, two.use_even_offset = thick / 100, 1.0, False
        bpy.ops.object.modifier_apply(modifier="two")
        return self.adopt(o, material, uv="rest", tint=tint, fine=fine)

    def forget(self, *objects):
        """Bodies that only a cloth had to fall on."""
        for o in objects:
            for parts in self.parts.values():
                if o in parts:
                    parts.remove(o)
            bpy.data.objects.remove(o)
        self.parts = {k: v for k, v in self.parts.items() if v}


# ---------------------------------------------------------------- pictures of our own


def letters(size, face="Caladea-Bold.ttf"):
    for name in (face, "DejaVuSerif-Bold.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default(size)


def keep(name, image, mode="RGB"):
    path = DRAWN / f"{name}.png"
    image.convert(mode).save(path)
    return path


def wicker(rows=30, stakes=10, side=1024, seed=5):
    """Flat strands that go over and under upright stakes: a tile of colour and one of height."""
    r = numpy.random.default_rng(seed)
    y, x = numpy.mgrid[0:side, 0:side].astype(numpy.float32) / side
    x = x + 0.0022 * numpy.sin(2 * numpy.pi * (y * 3 + 0.2)) + 0.0014 * numpy.sin(2 * numpy.pi * (y * 7 + x * 2))
    y = y + 0.0019 * numpy.sin(2 * numpy.pi * (x * 4 + 0.7)) + 0.0010 * numpy.sin(2 * numpy.pi * (x * 9 + y * 5))
    row = numpy.floor(y * rows).astype(int) % rows
    stake = numpy.floor(x * stakes + 0.5).astype(int) % stakes
    v, u = (y * rows) % 1 - 0.5, (x * stakes + 0.5) % 1 - 0.5
    over = numpy.cos(numpy.pi * (x * stakes + row))
    strand = 0.55 * over + 0.75 * numpy.sqrt(numpy.clip(1 - (v / 0.5) ** 2, 0, 1))
    upright = 0.62 * numpy.sqrt(numpy.clip(1 - (u / 0.24) ** 2, 0, 1)) - 0.05
    front = strand >= upright
    height = numpy.maximum(numpy.maximum(strand, upright), -0.1)
    height = (height + 0.1) / 1.4
    streak = numpy.kron(r.normal(0, 1, (side // 4, side // 32)), numpy.ones((4, 32)))[:side, :side]
    tone = numpy.where(front, r.normal(1, 0.035, rows)[row], r.normal(0.92, 0.04, stakes)[stake]) + 0.05 * streak
    tone = tone * (0.26 + 0.74 * numpy.clip(height * 1.3, 0, 1) ** 0.85)
    warm = numpy.where(front, r.normal(0, 0.012, rows)[row], 0)[..., None] * numpy.array([1, 0.2, -0.9])
    colour = numpy.clip(tone[..., None] * (numpy.array([0.86, 0.80, 0.70]) + warm), 0, 1)
    return keep("wicker", Image.fromarray((colour * 255).astype(numpy.uint8))), keep("wicker_height", Image.fromarray((height.clip(0, 1) * 255).astype(numpy.uint8)), "L")


# ---------------------------------------------------------------- crockery, cutlery, glasses


def plate(s, x, y, z=0.0, r=13.5, material="china", sides=36, **more):
    k = r / 13.5
    s.lathe((x, y, z), [(0, 0.35), (6.6 * k, 0.35), (7.2 * k, 0.0), (7.8 * k, 0.05), (9.0 * k, 0.75), (13.2 * k, 2.0), (13.5 * k, 2.2), (13.35 * k, 2.42), (12.9 * k, 2.38), (9.3 * k, 1.28), (8.3 * k, 0.72), (0, 0.66)], material, sides, **more)


def _sheet(s, rows, material, thick=0.16, **more):
    """A narrow thing of metal: rows of (x, y, half its width, height, how hollow)."""
    s.loft([[(x - w, y, z + h), (x - w * 0.5, y, z + thick * 0.4), (x + w * 0.5, y, z + thick * 0.4), (x + w, y, z + h), (x + w * 0.55, y, z - thick * 0.6), (x - w * 0.55, y, z - thick * 0.6)] for x, y, w, z, h in rows], material, **more)


def turned(s, first, x, y, z, degrees, tip=0.0):
    """Moves everything that was added since `first` (what `marks` said) from the origin to its place."""
    m = mathutils.Matrix.Translation(props_lib.place((x, y, z))) @ mathutils.Matrix.Rotation(math.radians(-degrees), 4, "Z") @ mathutils.Matrix.Rotation(math.radians(tip), 4, "X")
    for node, parts in s.parts.items():
        for o in parts[first.get(node, 0):]:
            o.data.transform(m)


def marks(s):
    return {node: len(parts) for node, parts in s.parts.items()}


def fork(s, x, y, z=0.25, turn=0, tip=0.0, material="steel"):
    first = marks(s)
    _sheet(s, [(0, 9.8, 0.75, 0.25, 0), (0, 8.5, 0.95, 0.4, 0), (0, 5, 0.6, 0.75, 0), (0, 0, 0.36, 0.95, 0), (0, -2.5, 0.42, 0.7, 0), (0, -4, 1.0, 0.45, 0.12), (0, -5.4, 1.25, 0.35, 0.15), (0, -6, 1.22, 0.4, 0.1)], material)
    for i in range(4):
        a = (i - 1.5) * 0.66
        _sheet(s, [(a, -5.9, 0.23, 0.42, 0), (a, -8, 0.2, 0.62, 0), (a * 0.96, -10, 0.09, 1.15, 0)], material, 0.14)
    turned(s, first, x, y, z, turn, tip)


def knife(s, x, y, z=0.25, turn=0, tip=0.0, material="steel"):
    first = marks(s)
    _sheet(s, [(0, 10.5, 0.7, 0.2, 0), (0, 9.5, 0.95, 0.25, 0), (0, 4, 0.7, 0.35, 0), (0, 0.5, 0.55, 0.35, 0)], material, 0.5)
    _sheet(s, [(0, 0.6, 0.6, 0.35, 0), (-0.15, -1, 0.9, 0.35, 0), (-0.2, -6, 1.0, 0.3, 0), (-0.05, -9.5, 0.75, 0.25, 0), (0.35, -11.3, 0.2, 0.2, 0)], material, 0.16)
    turned(s, first, x, y, z, turn, tip)


def spoon(s, x, y, z=0.25, turn=0, tip=0.0, k=1.0, material="steel"):
    first = marks(s)
    _sheet(s, [(0, 9.8 * k, 0.7 * k, 0.25, 0), (0, 8.5 * k, 0.9 * k, 0.4, 0), (0, 4 * k, 0.5 * k, 0.8, 0), (0, -2 * k, 0.36 * k, 0.9, 0)], material)
    _sheet(s, [(0, -1.8 * k, 0.4 * k, 0.9, 0), (0, -3 * k, 1.2 * k, 0.6, 0.25), (0, -5 * k, 2.0 * k, 0.15, 0.55), (0, -7 * k, 1.9 * k, 0.15, 0.55), (0, -8.8 * k, 1.1 * k, 0.45, 0.25), (0, -9.5 * k, 0.3 * k, 0.65, 0.05)], material)
    turned(s, first, x, y, z, turn, tip)


def goblet(s, x, y, z=0.0, high=21.0, bowl=4.1, fill=0.0, liquid="wine", sides=18, node="Glass", lie=None):
    """A wine glass: a shell of glass with a stem, and what is in it as a body of its own. `lie` is (yaw, tip) for one that fell."""
    k, stem = bowl / 4.1, high * 0.43
    first = marks(s)
    out = [(3.7 * k, 0.12), (3.5 * k, 0.34), (1.2, 0.7), (0.42, 1.3), (0.36, stem * 0.6), (0.5, stem - 0.6), (1.5 * k, stem + 0.25), (3.0 * k, stem + 1.5), (3.95 * k, stem + 3.5), (4.1 * k, stem + 5.2), (3.75 * k, stem + 8.4), (3.25 * k, high)]
    inner = [(3.1 * k, high), (3.58 * k, stem + 8.4), (3.92 * k, stem + 5.2), (3.76 * k, stem + 3.6), (2.8 * k, stem + 1.75), (1.2 * k, stem + 0.7), (0, stem + 0.55)]
    s.lathe((0, 0, 0), [(0, 0.05), (3.7 * k, 0.0)] + out + inner, "clear", sides, node=node)
    if fill:
        top = stem + 0.7 + fill * 7.5
        body = [(r * 0.985, h + 0.03) for r, h in reversed(inner) if h < top - 0.2]
        at = next((a[0] + (b[0] - a[0]) * (top - a[1]) / (b[1] - a[1]) for a, b in zip(inner[::-1], inner[-2::-1]) if a[1] <= top <= b[1]), 3.5 * k)
        s.lathe((0, 0, 0), [(0, stem + 0.6)] + body[1:] + [(at * 0.985, top), (0, top - 0.02)], liquid, max(12, sides - 4))
    if lie:
        a = math.radians(lie[0])
        rest = mathutils.Matrix.Translation(props_lib.place((x, y, z + 3.75 * k))) @ mathutils.Matrix.Rotation(-a, 4, "Z") @ mathutils.Matrix.Rotation(math.radians(lie[1]), 4, "X")
        for part, parts in s.parts.items():
            for o in parts[first.get(part, 0):]:
                o.data.transform(rest)
    else:
        turned(s, first, x, y, z, 0)


def tumbler(s, x, y, z=0.0, high=10.0, r=3.6, fill=0.0, liquid="water", sides=16, slope=0.9, node="Glass"):
    low = r * slope
    at = lambda h: low + (r - low) * h / high
    s.lathe((x, y, z), [(0, 0.06), (low - 0.25, 0.0), (low, 0.3), (r, high), (r - 0.18, high + 0.05), (at(1.2) - 0.2, 1.2), (0, 1.0)], "clear", sides, node=node)
    if fill:
        top = 1.2 + fill * (high - 1.4)
        clear = liquid == "water"  # drawn like the glass itself
        s.lathe((x, y, z), [(0, 1.06), (at(1.2) - 0.26, 1.26), (at(top) - 0.26, top), (0, top - 0.02)], liquid, sides, node=node if clear else "")


WINE = Look("#3a0510", 0.07, vary=0.02, dirt=0, smudge=0)
WHITEWINE = Look("#c9b26a", 0.07, vary=0.02, dirt=0, smudge=0)
CUTLERY = Look("#bfc0c0", 0.2, 1.0, vary=0.03, smudge=0.15, dirt=0.2)


# Bottles: (radius, height) from the foot to where the closure begins, the closure's height, and where a label may sit.
BOTTLES = {
    "bordeaux": ([(3.3, 0), (3.7, 0.4), (3.72, 18.6), (3.35, 20.2), (1.75, 22.4), (1.45, 23.4), (1.42, 25.0)], 30.0, (6.0, 15.5)),
    "burgundy": ([(3.7, 0), (4.1, 0.4), (4.12, 14.5), (3.7, 17.0), (2.2, 21.0), (1.55, 23.6), (1.45, 25.2)], 29.6, (4.5, 12.5)),
    "sparkling": ([(4.0, 0), (4.4, 0.5), (4.42, 15), (4.0, 18), (2.2, 23), (1.6, 25.4), (1.5, 26)], 31.5, (5.0, 13.0)),
    "whisky": ([(3.6, 0), (4.0, 0.5), (4.05, 16.0), (3.7, 18.0), (2.0, 19.8), (1.5, 20.6), (1.45, 23.5)], 27.0, (4.5, 14.0)),
    "vodka": ([(3.3, 0), (3.6, 0.5), (3.65, 21.0), (3.2, 23.0), (1.7, 24.6), (1.45, 25.4), (1.4, 28.0)], 31.0, (7.0, 17.0)),
    "gin": ([(4.2, 0), (4.6, 0.6), (4.6, 12.5), (4.2, 14.6), (2.2, 16.0), (1.7, 16.8), (1.65, 18.6)], 22.0, (3.2, 11.0)),
    "round": ([(3.2, 0), (4.6, 1.6), (5.6, 5.0), (5.5, 9.0), (4.2, 12.6), (2.0, 15.0), (1.6, 17.6)], 21.5, (3.0, 9.6)),
    "tall": ([(3.0, 0), (3.3, 0.5), (3.0, 12.0), (2.6, 20), (1.7, 26), (1.45, 28), (1.4, 30.0)], 34.0, (5.0, 13.0)),
    "beer": ([(2.8, 0), (3.05, 0.4), (3.05, 12.4), (2.7, 14.4), (1.6, 17.4), (1.3, 19.4), (1.3, 22.0)], 23.0, (3.4, 10.0)),
    "water": ([(3.6, 0), (4.0, 0.6), (4.0, 17.5), (3.6, 20.0), (1.9, 23.4), (1.5, 24.4), (1.45, 27.4)], 29.4, (6.0, 13.0)),
}
LABELS = 16


def labels():
    """Sixteen labels side by side: paper, frames, a small emblem and lines that only look like print."""
    r, cell, high = random.Random(8), 160, 256
    papers = ["#e6dfcc", "#d9ceb0", "#ece7da", "#1f2320", "#b9995a", "#e9e3d2", "#5a1e1c", "#dcd4c0", "#26344a", "#e8e0c9", "#c7bfae", "#2f4636", "#e4dbc4", "#101113", "#d8c79a", "#efe9dc"]
    inks = ["#2a2622", "#5a1f1a", "#1f2f45", "#c9a75c", "#241d14", "#3c5a3e", "#e2cf9d", "#22201d", "#d9c48a", "#7a2a1c", "#1d1b19", "#e0d6b4", "#30415c", "#b9bcbe", "#5b2716", "#a03a22"]
    whole = Image.new("RGB", (cell * LABELS, high))
    for n, (paper, ink) in enumerate(zip(papers, inks)):
        i = Image.new("RGB", (cell, high), paper)
        d = ImageDraw.Draw(i)
        if n % 3 != 2:
            d.rectangle((9, 9, cell - 10, high - 10), outline=ink, width=2 + n % 2)
        y = 34 + n * 13 % 22
        c = cell // 2
        kind = n % 5
        if kind == 0:
            d.ellipse((c - 24, y, c + 24, y + 48), outline=ink, width=4)
            d.polygon([(c, y + 9), (c + 14, y + 37), (c - 14, y + 37)], fill=ink)
        elif kind == 1:
            d.polygon([(c, y), (c + 28, y + 26), (c, y + 52), (c - 28, y + 26)], outline=ink, width=4)
            d.ellipse((c - 7, y + 19, c + 7, y + 33), fill=ink)
        elif kind == 2:
            for k in range(9):
                a = math.pi * (0.1 + 0.8 * k / 8)
                d.line((c, y + 48, c + 40 * math.cos(a), y + 48 - 44 * math.sin(a)), fill=ink, width=3)
        elif kind == 3:
            d.polygon([(c - 44, y + 48), (c - 14, y + 8), (c + 4, y + 30), (c + 16, y + 16), (c + 44, y + 48)], fill=ink)
        else:
            d.rectangle((14, y, cell - 15, y + 40), fill=ink)
        y += 66
        for w, h in ((r.randint(84, 112), 13), (r.randint(56, 90), 8), (r.randint(70, 104), 3), (r.randint(60, 100), 3), (r.randint(40, 90), 3), (r.randint(50, 80), 6)):
            if y > high - 26:
                break
            x = c - w / 2
            while x < c + w / 2 - 3:  # words that nobody can read
                step = r.randint(3, 8) if h > 5 else r.randint(5, 14)
                d.rectangle((x, y, min(x + step - 2, c + w / 2), y + h), fill=ink)
                x += step + (4 if r.random() < 0.15 else 0)
            y += h + r.randint(8, 15)
        whole.paste(i.filter(ImageFilter.GaussianBlur(0.7)), (n * cell, 0))
    return keep("labels", whole)


def _band(s, x, y, z0, z1, r, cell, of=LABELS, spread=66, steps=6, material="label", turn=0.0, **more):
    """A label pasted round the front of something round."""
    half = r * math.sin(math.radians(spread))
    points = [[(x + (r + 0.03) * math.sin(a), y + (r + 0.03) * math.cos(a), z) for a in [math.radians(spread * (2 * k / steps - 1)) for k in range(steps + 1)]] for z in (z0, z1)]
    s.grid(points, material, fit=(0, x - half - cell * 2 * half, x + half + (of - 1 - cell) * 2 * half, 2, z0, z1), **more)


def bottle(s, x, y, z, kind, tint=(0.02, 0.03, 0.015), label=None, cap=(0.05, 0.05, 0.05), sides=12, fill=None, liquid=(0.45, 0.16, 0.02), scale=1.0, fine=1.0, clear=False, lid=True):
    """A bottle whose glass is baked, or with `clear` a shell of real glass round what is left in it."""
    body, high, (l0, l1) = BOTTLES[kind]
    k = scale
    body = [(r * k, h * k) for r, h in body]
    high, l0, l1 = high * k, l0 * k, l1 * k
    if clear:
        s.lathe((x, y, z), [(0, 0.1)] + body + [(body[-1][0], high - 1.2)], "clear", sides, node="Glass")
        if fill:
            top = body[2][1] * fill
            s.lathe((x, y, z), [(0, 0.5), (body[1][0] * 0.93, 0.6)] + [(r * 0.94, h) for r, h in body[2:] if h < top] + [(numpy.interp(top, [h for _, h in body[1:]], [r for r, _ in body[1:]]) * 0.94, top), (0, top - 0.02)], "liquid", sides, tint=liquid, fine=fine * 0.7)
    else:
        s.lathe((x, y, z), [(0, 0.1)] + body + ([] if lid else [(body[-1][0], high - 0.8), (body[-1][0] + 0.12, high - 0.7), (body[-1][0] + 0.1, high), (body[-1][0] - 0.35, high), (0, high - 1.0)]), "glass", sides, tint=tint, fine=fine)
    if lid:
        r, h = body[-1]
        s.lathe((x, y, z), [(r + 0.02, h - 0.6), (r + 0.12, h - 0.2), (r + 0.12, high - 0.15), (r - 0.1, high), (0, high)], "cap", max(8, sides - 2), tint=cap, fine=fine)
    if label is not None:
        _band(s, x, y, z + l0, z + l1, body[2][0], label, steps=max(4, sides // 2), fine=fine * 1.8)
    return high


def spirits(seed, sides=10):
    """An endless row of bottles as a bar has them, none like the one before: arguments for `bottle`."""
    r = random.Random(seed)
    looks = [("whisky", (0.30, 0.10, 0.012)), ("vodka", (0.42, 0.50, 0.50)), ("gin", (0.10, 0.30, 0.22)), ("round", (0.36, 0.17, 0.03)), ("tall", (0.50, 0.30, 0.04)), ("whisky", (0.16, 0.045, 0.01)), ("vodka", (0.05, 0.12, 0.28)), ("bordeaux", (0.03, 0.05, 0.02)),
             ("gin", (0.46, 0.50, 0.48)), ("tall", (0.28, 0.02, 0.02)), ("whisky", (0.42, 0.22, 0.04)), ("burgundy", (0.05, 0.07, 0.02)), ("vodka", (0.50, 0.52, 0.50)), ("round", (0.12, 0.03, 0.01)), ("sparkling", (0.02, 0.04, 0.02)), ("gin", (0.20, 0.10, 0.28))]
    last = None
    while True:
        n = r.randrange(len(looks))
        if n == last:
            continue
        last = n
        kind, glass = looks[n]
        yield dict(kind=kind, tint=tuple(c * r.uniform(0.75, 1.2) for c in glass), label=r.randrange(LABELS), cap=r.choice(((0.03, 0.03, 0.03), (0.45, 0.30, 0.10), (0.30, 0.04, 0.03), (0.40, 0.40, 0.40), (0.08, 0.05, 0.03))), scale=r.uniform(0.92, 1.05), sides=sides)


def bottle_looks():
    return {"glass": Look("#ffffff", 0.07, vary=0.10, dirt=0.05, smudge=0.05), "cap": Look("#ffffff", 0.35, 0.3, vary=0.03, dirt=0.1), "label": Look("#ffffff", 0.6, picture=labels(), dirt=0.05, vary=0.02), "liquid": Look("#ffffff", 0.06, vary=0.05, dirt=0, smudge=0)}


def pool(s, points, z, material, high=0.12, **more):
    """Something spilt: a flat drop with the given outline."""
    n = len(points)
    cx, cy = sum(p[0] for p in points) / n, sum(p[1] for p in points) / n
    ring = lambda k, h: [(cx + (x - cx) * k, cy + (y - cy) * k, z + h) for x, y in points]
    s.loft([ring(1.0, 0), ring(0.97, high * 0.7), ring(0.86, high)], material, **more)


def splash(cx, cy, r, seed, long=1.0, turn=0.0, n=26, rough=0.35):
    """An uneven round outline."""
    out = []
    for k in range(n):
        a = 2 * math.pi * k / n
        q = r * (1 + rough * 2 * (noise.noise(V((math.cos(a) * 1.3 + seed, math.sin(a) * 1.3, seed * 2.7)))) + 0.10 * math.sin(a * 5 + seed))
        x, y = q * math.cos(a) * long, q * math.sin(a)
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        out.append((cx + x * c - y * s, cy + x * s + y * c))
    return out


def crumpled(s, x, y, z, wide=30, tris=700, seed=1, material="linen", turn=20, on=(), tint=(1, 1, 1)):
    """A cloth that somebody dropped: it falls on a few balls that are taken away afterwards."""
    r = random.Random(seed)
    table = s.box((x - 40, y - 40, z - 3), (x + 40, y + 40, z), "nothing", 0)
    balls = [s.lathe((x + r.uniform(-0.22, 0.22) * wide, y + r.uniform(-0.22, 0.22) * wide, z), [(0, 0), (2.0, 0.2), (2.4 * r.uniform(0.7, 1.2), 1.4), (1.3, 2.9), (0, 3.2)], "nothing", 10) for _ in range(4)]
    k = 0.62
    fold = lambda u, v, w: ((u + 2.2 * math.sin(v * 0.55 + seed)) * k, (v + 2.2 * math.sin(u * 0.5 + seed * 2)) * k, 3.5 + 2.4 * math.sin(u * 0.42 + seed) * math.cos(v * 0.38 + 2 * seed))
    o = s.drape(wide, wide, wide / 34, (x, y, z + 1.5), [table, *balls, *on], material, frames=34, turn=turn, tris=tris, thick=0.25, bend=0.05, weight=0.15, fold=fold, tint=tint, soft=1)
    s.forget(table, *balls)
    return o


# Food: colours that vary within a piece, browned where it stuck to the pan.
def food_looks(tex=None):
    return {"potato": Look("#c98f3c", 0.42, vary=0.30, speckle=("#7c4518", 2.2, 0.42), grit=0.5, grit_size=0.35, dirt=0.35), "crust": Look("#4a2412", 0.45, vary=0.4, speckle=("#1f0f08", 1.1, 0.45), grit=1.0, grit_size=0.3, dirt=0.4),
            "meat": Look("#a14a3c", 0.32, vary=0.28, speckle=("#c98276", 0.7, 0.36), grit=0.35, grit_size=0.25, dirt=0.3), "bean": Look("#4d7a2a", 0.35, vary=0.25, dirt=0.4), "sauce": Look("#3a1a0c", 0.16, vary=0.2, dirt=0), "carrot": Look("#d0641c", 0.38, vary=0.2, dirt=0.35),
            "leaf": Look("#5f8c33", 0.42, vary=0.35, dirt=0.4), "tomato": Look("#b5281a", 0.18, vary=0.12, dirt=0.3), "crumb": Look("#e0c089", 0.75, vary=0.15, speckle=("#b98a4c", 0.5, 0.4), grit=1.2, grit_size=0.3, dirt=0.3)}


def _bean(s, x, y, z, turn, long=7.0):
    a = math.radians(turn)
    c, d = math.cos(a), math.sin(a)
    s.pipe([(x + c * u - d * b, y + d * u + c * b, z + h) for u, b, h in ((-long / 2, 0, 0.1), (-long * 0.2, 0.35, 0.3), (long * 0.2, 0.35, 0.3), (long / 2, 0, 0.05))], [0.18, 0.42, 0.42, 0.16], "bean", 6)


def _steak(s, x, y, z, turn=0, slices=2, seed=3):
    """What is left of a steak: a piece with its brown crust and slices that show the inside."""
    first = marks(s)
    s.lump((-2.2, 0, 0.9), (4.2, 3.1, 1.35), "crust", seed, 0.16, 0.9, 2, flat=0.0)
    for i in range(slices):
        ring = [(q[0], q[1]) for q in oblong(-2.4, 2.4, 0, 2.0, 0.8, 2)]
        s.loft([[(2.6 + i * 1.5 + t + w * 0.45, u * k, 0.1 + w * k * 0.9) for u, w in ring] for t, k in ((0, 0.96), (0.95, 1.0))], "meat")
        s.loft([[(2.6 + i * 1.5 + t + w * 0.45, u * 1.05, 0.05 + w * 0.95) for u, w in ring] for t in (0.15, 0.8)], "crust", caps=False)
    turned(s, first, x, y, z, turn)


# ---------------------------------------------------------------- restaurant


def table_dark(tex):
    """A heavy table: boards with ends across, square posts, a rail between them."""
    s = Shape(101)
    r = random.Random(3)
    y = -40.0
    for i, w in enumerate((15.2, 17.4, 14.2, 18.0, 15.2)):
        up, light = r.uniform(-0.12, 0.12), r.uniform(0.85, 1.12)
        s.box((-62.3, y + 0.06, 70.4), (62.3, y + w - 0.06, 75 + up), "top", 0.35, 2, grain="x", tint=(1.75 * light, 1.62 * light, 1.5 * light), fine=1.25)
        y += w
    for x0, x1 in ((-70, -62.4), (62.4, 70)):
        s.box((x0, -40, 70.2), (x1, 40, 75.1), "top", 0.5, 2, grain="y", tint=(1.68, 1.55, 1.44), fine=1.25)
    for x in (-57, 57):
        s.box((x - 5, -33, 0), (x + 5, -23, 70.4), "post", 0.5, 2, skip="+z")
        s.box((x - 5, 23, 0), (x + 5, 33, 70.4), "post", 0.5, 2, skip="+z")
        s.box((x - 2.6, -23.2, 60.5), (x + 2.6, 23.2, 70.3), "post", 0.3, 2, grain="y", skip="+z")
        s.box((x - 3, -23.2, 12), (x + 3, 23.2, 20), "post", 0.4, 2, grain="y")
    for y0 in (-31.2, 28.4):
        s.box((-52.2, y0, 61), (52.2, y0 + 2.8, 70.3), "post", 0.3, 1, grain="x", skip="+z")
    s.box((-54.2, -3.5, 12.6), (54.2, 3.5, 19.4), "post", 0.4, 2, grain="x")
    wood = dict(across=True, wear=0.3, wear_colour="#6d4a2e", wear_rough=0.5, grime=0.1, dirt=0.4, scratch=0.25)
    return s, {"top": stuff(tex["wood"], 100, "#ffffff", 0.34, **wood), "post": stuff(tex["wood"], 100, "#d8d0c8", 0.45, **wood)}, (1024, 1024)


def _pedestal(s, high, foot=24.0):
    s.lathe((0, 0, 0), [(0, 0.2), (foot, 0.0), (foot, 1.0), (foot - 1.2, 1.7), (8, 3.0), (4.4, 4.4), (3.7, 6.5), (3.7, high)], "iron", 28, fine=0.6)


def _corner_round(size, z0, z1, r, inset=0.0):
    return [[(x, y, z) for x, y in oblong(-size / 2 + i, size / 2 - i, -size / 2 + i, size / 2 - i, r, 4)] for z, i in ((z0, inset), (z1 - 0.8, 0), (z1 - 0.2, 0.25), (z1, 0.9))]


def table_cloth(tex):
    """A white cloth over a square table: it lies on the top and hangs as it fell, corners in folds."""
    s = Shape(102)
    top = s.loft(_corner_round(80, 70, 74.6, 3), "wood", fine=0.3)
    s.drape(139, 139, 1.7, (0.8, -0.5, 77), [top], "cloth", frames=70, turn=1.6, tris=5200, thick=0.35, bend=0.5)
    _pedestal(s, 70.5)
    return s, {"cloth": cloth(tex["linen"], 27, "#d9d6ce", 0.88, 0.7, dirt=0.1), "wood": Look("#5a4634", 0.6), "iron": IRON}, (1024, 1024)


def table_cloth_round(tex):
    s = Shape(103)
    top = s.lathe((0, 0, 70), [(0, 0), (59.0, 0), (60, 0.8), (60, 3.8), (59.3, 4.5), (0, 4.6)], "wood", 40, fine=0.3)
    s.drape(188, 188, 1.9, (0.6, 0.9, 77), [top], "cloth", frames=75, turn=9, tris=6800, thick=0.35, bend=0.4, disc=True)
    _pedestal(s, 70.5, 30)
    return s, {"cloth": cloth(tex["linen"], 27, "#d9d6ce", 0.88, 0.7, dirt=0.1), "wood": Look("#5a4634", 0.6), "iron": IRON}, (1024, 1024)


def chair_wicker(tex):
    """High back, seat and skirt of one weave, on four white legs."""
    s = Shape(104)
    colour, height = wicker()
    hollow = lambda x, half, k: -k * (1 - (x / half) ** 2)
    rings = []
    for z, y, t, half in ((29, -20.5, 6.4, 23.0), (47, -21.0, 6.6, 23.6), (58, -21.7, 6.4, 23.6), (70, -23.0, 6.0, 23.4), (82, -24.9, 5.6, 23.1), (93, -27.2, 5.4, 22.8), (100, -29.0, 5.2, 22.4), (103.2, -29.9, 4.4, 21.8), (104.8, -30.3, 2.8, 20.8), (105.3, -30.4, 1.0, 19.6)):
        k = 1.7 * min(1, max(0, (z - 47) / 30))
        rings.append([(x, yy + y + hollow(x, half, k), z) for x, yy in oblong(-half, half, -t / 2, t / 2, min(t / 2 - 0.05, 2.6), 3)])
    s.loft(rings, "weave", fine=1.15, follow=True)
    rings = []
    for z, grow, r in ((28.5, -1.2, 3.5), (28.2, -0.3, 4), (34, 0.0, 4), (43.6, 0.3, 4), (46.0, -0.3, 4), (47.3, -1.6, 4)):
        ring = []
        for x, y in oblong(-24 - grow, 24 + grow, -20.0, 27.5 + grow, max(0.5, r), 3):
            up = 0.0
            if z < 29:  # the lower edge is cut in a flat arch
                up = 3.4 * max(0.0, 1 - (x / 20) ** 2) if y > 22 else 3.0 * max(0.0, 1 - ((y - 3) / 19) ** 2) if abs(x) > 20 else 0
            ring.append((x, y, z + up))
        rings.append(ring)
    s.loft(rings, "weave", follow=True)
    s.loft([[(x, y, z) for x, y in oblong(-22.4 + i, 22.4 - i, -18.4 + i * 0.3, 25.9 - i, max(1, 4 - i * 0.2), 3)] for z, i in ((47.2, 0), (47.8, 1.6), (48.5, 9))], "weave", fine=1.1)
    for x in (-1, 1):
        for y0, lean in ((23.4, 0.6), (-19.6, -2.6)):
            s.loft([[(x * (20.6 + dx * 1.0) + u, y0 + lean * dx + v, z) for u, v in oblong(-w, w, -w, w, 0.5, 1)] for z, w, dx in ((0, 1.65, 1.0), (0.6, 1.75, 0.98), (31.5, 2.5, 0))], "leg")
    return s, {"weave": Look("#ffffff", 0.72, picture=colour, picture_cm=27, relief=height, deep=0.5, vary=0.05, dirt=0.3, smudge=0.05), "leg": paint("#c9c1b1", 0.5, wear=0.3, wear_colour="#8f7a5c", dirt=0.35)}, (1024, 1024)


def _napkin(s, x, y, z, turn=0, wide=9.0, long=20.0, layers=3):
    first = marks(s)
    for i in range(layers):
        s.cushion((-wide / 2 + i * 0.12, -long / 2 + i * 0.2, 0.02 + i * 0.5), (wide / 2 - i * 0.1, long / 2 - i * 0.1, 0.55 + i * 0.5), "linen", 0.24, 0.25, 0.5, 2)
    turned(s, first, x, y, z, turn)


def place_setting_clean(tex):
    """Laid and not yet used: plates, a folded napkin with a sprig, forks, knife, glasses for wine and water."""
    s = Shape(105)
    plate(s, 0, 1.5, 0, 13.8, fine=1.1)
    plate(s, 0, 1.5, 0.78, 10.4, "china2", fine=1.1)
    _napkin(s, 0, 2.0, 2.0, 0, 9.0, 21)
    fork(s, -17.0, 2.5, 0.12, 1)
    fork(s, -20.3, 3.2, 0.12, 0)
    knife(s, 17.0, 2.5, 0.05, 180)
    goblet(s, 17.5, -13.0, 0, 21.0, 4.1)
    tumbler(s, 9.0, -15.5, 0, 10.5, 3.5, 0.55)
    looks = {"china": CHINA, "china2": Look("#d3d0c8", 0.14, dirt=0.15, vary=0.02), "steel": CUTLERY, "linen": cloth(tex["linen"], 27, "#d2cdc1", 0.92)}
    return s, looks, (512, 512)


def candle_glass(tex):
    """A candle in a glass that keeps the draught off."""
    s = Shape(106)
    s.lathe((0, 0, 0), [(0, 0.05), (3.7, 0.0), (4.2, 0.5), (4.5, 6), (4.3, 11.5), (4.12, 11.5), (4.3, 6), (4.0, 0.9), (0, 0.8)], "clear", 24, node="Glass")
    s.lathe((0, 0, 0.85), [(0, 0), (3.85, 0), (4.0, 0.6), (4.12, 4.3), (3.6, 4.45), (2.4, 4.15), (0, 4.05)], "wax", 20)
    s.rod((0, 0, 4.7), (0.12, 0, 6.0), 0.09, "wick", 5, 0)
    s.lathe((0.1, 0, 5.6), [(0, 0), (0.32, 0.25), (0.48, 0.8), (0.42, 1.6), (0.2, 2.6), (0, 3.4)], "flame", 10, node="Glow")
    return s, {"wax": Look("#d8c79c", 0.4, dirt=0.05, vary=0.05), "wick": GAP}, (256, 256)


def booth_bench(tex):
    """A bench with a high back in upright channels of leather, on a dark plinth. Several stand side by side."""
    s = Shape(107)
    s.box((-70, 3, 0), (70, 52, 9), "plinth", 0.2, skip="-z")
    s.box((-70, 0, 9), (70, 58, 26), "shell", 0.4, 1, grain="x")
    s.cushion((-69.6, 14, 25.5), (69.6, 62.5, 47), "leather", 4.5, 1.6, 5.0, 3, fine=1.1)
    s.pipe([(-65, 61.4, 42.6), (0, 61.7, 42.6), (65, 61.4, 42.6)], 0.42, "seam", 6)
    # The back: channels bulge out of a curve that leans back and rolls over at the top.
    path = [(16.5, 40, 0.3), (16.0, 46, 0.8), (15.0, 58, 1.0), (13.2, 74, 1.0), (11.6, 90, 1.0), (10.6, 101, 1.0), (9.4, 106.4, 0.9), (6.4, 109.4, 0.7), (3.0, 110.2, 0.4), (0.6, 109.0, 0.1), (0.4, 100, 0)]
    slopes = []
    for i in range(len(path)):
        (y0, z0, _), (y1, z1, _) = path[max(0, i - 1)], path[min(len(path) - 1, i + 1)]
        d = math.hypot(y1 - y0, z1 - z0)
        slopes.append(((z1 - z0) / d, -(y1 - y0) / d))
    count, each = 12, 6
    rows = []
    for (y, z, k), (ny, nz) in zip(path, slopes):
        row = []
        for i in range(count * each + 1):
            u = i / each % 1
            out = 2.6 * k * (abs(math.sin(math.pi * u)) ** 0.55)
            row.append((-70 + 140 * i / (count * each), y + ny * out, z + nz * out))
        rows.append(row)
    s.grid(rows, "leather", grain="z")
    for x in (-70, 68.8):
        s.profile([(0, 9), (19, 9), (19, 46), (17.2, 58), (15.4, 74), (13.8, 90), (12.6, 101), (11.0, 107.4), (7.0, 111), (0, 111)], x, x + 1.2, "shell", "x", 0.25, grain="z")
    s.box((-69, 0, 25), (69, 1.0, 104), "shell", 0, grain="x")
    hide = dict(dirt=0.5, vary=0.10, smudge=0.12)
    return s, {"leather": stuff(tex["leather"], 40, "#ffffff", 0.42, 0.8, **hide), "seam": stuff(tex["leather"], 40, "#8a7a70", 0.45, 0.5), "shell": stuff(tex["wood"], 110, "#a89890", 0.38, 0.6, across=True), "plinth": Look("#17181a", 0.6, dirt=0.4, scratch=0.5)}, (1024, 1024)


def place_setting_used(tex):
    """The meal was good: half a steak, potatoes, beans, a fork left on the plate, a napkin thrown down, wine half drunk."""
    s = Shape(108)
    plate(s, 0, 1.5, 0, 13.8, fine=1.1)
    pool(s, splash(-1.0, 2.0, 5.2, 2, 1.3, 20), 0.66, "sauce", 0.1)
    _steak(s, -3.6, 1.2, 0.72, 25, 2, 3)
    r = random.Random(5)
    for k, (x, y) in enumerate(((4.6, -3.2), (6.6, -0.6), (3.2, -5.6))):
        s.lump((x, y, 1.7), (1.9, 1.5, 1.35), "potato", 4 + k, 0.12, 1.2, 1, flat=0.66, turn=r.uniform(0, 90))
    s.lump((5.0, 3.6, 1.2), (1.3, 1.5, 0.95), "potato", 9, 0.25, 0.8, 1, flat=0.66)
    for k in range(6):
        _bean(s, -4.5 + r.uniform(-2.4, 2.4), 7.4 + r.uniform(-1.2, 1.0), 1.0 + k % 3 * 0.35, r.uniform(-30, 30), r.uniform(5, 7.5))
    for _ in range(9):
        s.lump((r.uniform(-8, 8), r.uniform(-6, 9), 0.8), (0.28, 0.24, 0.2), "potato", r.randint(1, 99), 0.3, 1, 0)
    fork(s, -8.4, 6.8, 1.75, 38, -5)
    knife(s, 11.0, 5.5, 1.75, 158, -5)
    crumpled(s, -21.0, 1.0, 0, 34, 900, 4)
    goblet(s, 17.5, -13.0, 0, 21.0, 4.1, 0.42)
    tumbler(s, 9.5, -16.0, 0, 10.5, 3.5, 0.3)
    s.box((14.2, 8.6, 0.0), (15.4, 9.6, 0.5), "crumb", 0.15)
    return s, {"china": CHINA, "steel": CUTLERY, "wine": WINE, "linen": cloth(tex["linen"], 27, "#d2cdc1", 0.92), **food_looks()}, (1024, 512)


def place_setting_spilled(tex):
    """Somebody jumped up: the glass lies in its wine, the plate is askew, half of the food is on the table."""
    s = Shape(109)
    r = random.Random(11)
    first = marks(s)
    plate(s, 0, 0, 0, 13.8, fine=1.1)
    pool(s, splash(0.5, 0.5, 5.0, 5, 1.4, -30), 0.66, "sauce", 0.1)
    _steak(s, -2.0, -2.4, 0.72, -40, 1, 8)
    s.lump((4.6, 3.0, 1.6), (1.8, 1.5, 1.3), "potato", 21, 0.12, 1.2, 1, flat=0.66)
    for k in range(3):
        _bean(s, -5 + k, 5.6 + k * 0.6, 0.95, -20 + k * 22, 6.5)
    turned(s, first, -3.0, 2.0, 0.0, 14, 1.6)
    for k, (x, y, q) in enumerate(((13.6, 9.6, 1.0), (17.4, 5.6, 0.85), (10.8, 13.4, 0.7))):
        s.lump((x, y, 1.0 * q), (1.8 * q, 1.45 * q, 1.2 * q), "potato", 31 + k, 0.14, 1.2, 1, flat=0.02, turn=r.uniform(0, 90))
    for k in range(4):
        _bean(s, 12 + r.uniform(-3, 5), 11 + r.uniform(-3, 4), 0.35, r.uniform(0, 180), r.uniform(5, 7))
    pool(s, splash(13.5, 10.0, 3.4, 9, 1.5, 40), 0.0, "sauce", 0.08)
    pool(s, splash(11.0, -9.5, 7.6, 3, 1.75, -14, 40, 0.5), 0.0, "wine", 0.13)
    for x, y, q in ((-4, -14.5, 0.9), (-7.4, -12.8, 0.5), (24.5, -14, 0.8), (22, -4.2, 0.55)):
        pool(s, splash(x, y, q, x, 1.2, 10, 10), 0.0, "wine", 0.1)
    goblet(s, 25.0, -7.6, 0, 21.0, 4.1, lie=(72, 88))
    fork(s, -20.5, 3.0, 0.15, -24)
    knife(s, 8.0, 15.4, 0.1, 78)
    crumpled(s, -17.5, -11.5, 0, 34, 900, 7)
    return s, {"china": CHINA, "steel": CUTLERY, "wine": Look("#4a0716", 0.1, vary=0.06, dirt=0, smudge=0), "linen": cloth(tex["linen"], 27, "#d2cdc1", 0.92), **food_looks()}, (1024, 512)


def _menu_pages():
    """A cover and two pages of dishes that exist nowhere."""
    paper, ink, green = "#e9e2d0", "#2c2722", "#22352c"
    cover = Image.new("RGB", (512, 720), green)
    d = ImageDraw.Draw(cover)
    d.rectangle((26, 26, 485, 693), outline="#b79a5b", width=4)
    d.rectangle((38, 38, 473, 681), outline="#b79a5b", width=1)
    d.text((256, 300), "Menu", font=letters(120, "Caladea-Italic.ttf"), fill="#cdb277", anchor="mm")
    d.line((156, 390, 356, 390), fill="#b79a5b", width=3)
    d.ellipse((246, 380, 266, 400), fill="#b79a5b")
    out = Image.new("RGB", (512 * 3, 720), paper)
    out.paste(cover, (0, 0))
    pages = (("To begin", [("Tomato soup, basil oil", "8"), ("Beetroot, goat's cheese, walnuts", "11"), ("Smoked trout, cucumber, dill", "13"), ("Warm bread, salted butter", "5")], "From the garden", [("Risotto with wild mushrooms", "19"), ("Roast squash, lentils, sage", "17"), ("Green salad, mustard dressing", "9")]),
             ("From the fire", [("Steak, potatoes, green beans", "32"), ("Half a chicken, lemon, thyme", "24"), ("Lamb shoulder for two", "46"), ("Sea bass, fennel, olives", "28")], "To finish", [("Dark chocolate tart", "9"), ("Pears in red wine", "8"), ("Three cheeses, quince", "12")]))
    for n, (a, first, b, second) in enumerate(pages):
        x0 = 512 * (n + 1)
        d = ImageDraw.Draw(out)
        y = 64
        for head, dishes in ((a, first), (b, second)):
            d.text((x0 + 256, y), head, font=letters(44, "Caladea-Italic.ttf"), fill="#7a2f22", anchor="mm")
            d.line((x0 + 200, y + 34, x0 + 312, y + 34), fill="#b79a5b", width=2)
            y += 72
            for dish, price in dishes:
                d.text((x0 + 44, y), dish, font=letters(25, "Caladea-Regular.ttf"), fill=ink, anchor="lm")
                d.text((x0 + 468, y), price, font=letters(25, "Caladea-Regular.ttf"), fill=ink, anchor="rm")
                y += 47
            y += 34
    return keep("menu", out)


def menu_card(tex):
    """A folded card that stands on the table: a dark cover, the dishes inside."""
    s = Shape(110)
    pages = _menu_pages()
    w, h, t = 15.0, 21.0, 0.14
    for side, page in ((-1, 1), (1, 2)):
        a = math.radians(32) * side
        c, d = math.cos(a), math.sin(a)
        at = lambda u, v, z: (side * u * c + v * d * side * 0, -abs(u * d) * -1 + v, z)
        lo, hi = (0, w)
        inner = [[(side * u * c, u * abs(d) + 0.0, z) for u in (0, w / 2, w)] for z in (0, h)]
        outer = [[(side * u * c, u * abs(d) - t, z) for u in (0, w / 2, w)] for z in (0, h)]
        x0, x1 = (-w * c, 0) if side < 0 else (0, w * c)
        span = x1 - x0
        s.grid(inner, "page", fit=(0, x0 - page * span, x0 + (3 - page) * span, 2, 0, h), fine=1.2)
        s.grid(outer, "page", fit=(0, x1 if side > 0 else x1, x1 - 3 * span, 2, 0, h), fine=0.9)
        rim = [(0, 0, 0), (side * w * c, w * abs(d), 0), (side * w * c, w * abs(d), h), (0, 0, h)]
        for p, q in zip(rim, rim[1:]):
            s.grid([[p, q], [(p[0], p[1] - t, p[2]), (q[0], q[1] - t, q[2])]], "rim")
    return s, {"page": Look("#ffffff", 0.6, picture=pages, dirt=0.08, vary=0.02), "rim": Look("#d9d2c0", 0.8)}, (512, 512)


def bread_basket(tex):
    """A small basket with a napkin, rolls and croissants from scans."""
    s = Shape(111)
    s.scan(tex["basket"], (0, 0, 0), 1100, scale=0.78, fine=1.0)
    s.cushion((-11.5, -8.0, 1.5), (11.5, 8.0, 5.0), "linen", 1.4, 0.6, 4, 2)
    for x, y, a, b in ((-12.6, -3, 8, 0), (3, 9.2, 0, 8)):
        s.cushion((x - 5 - a * 0.2, y - 4 - b * 0.1, 5.2), (x + 5 + a * 0.2, y + 4 + b * 0.1, 7.2), "linen", 0.8, 0.5, 2.5, 2, turn=props_lib.around(("y" if a else "x", -22 if a else -24, (x, y, 6))))
    s.scan(tex["croissant"], (-3.5, -2.6, 4.6), 420, scale=0.72, yaw=24, fine=1.6)
    s.scan(tex["croissant"], (-1.0, 3.6, 5.0), 420, scale=0.70, yaw=-12, fine=1.6)
    s.lump((7.6, 0.6, 7.4), (4.4, 4.0, 3.0), "roll", 5, 0.08, 1.2, 2, fine=1.5)
    s.lump((6.0, -5.0, 6.8), (3.9, 3.6, 2.7), "roll", 6, 0.08, 1.2, 2, fine=1.5)
    return s, {**s.looks, "linen": cloth(tex["linen"], 27, "#d2cdc1", 0.92), "roll": Look("#b9793a", 0.5, vary=0.3, speckle=("#8a4c1c", 3.0, 0.45), grit=0.6, grit_size=0.6, dirt=0.3)}, (512, 512)


def wine_bucket(tex):
    """A steel bucket on a stand beside the table, a bottle leaning in the ice."""
    s = Shape(112)
    for k in range(3):
        a = math.radians(90 + 120 * k)
        c, d = math.cos(a), math.sin(a)
        s.pipe(bent([(11.4 * c, 11.4 * d, 62), (9.4 * c, 9.4 * d, 40), (8.2 * c, 8.2 * d, 24), (12.5 * c, 12.5 * d, 7), (17.5 * c, 17.5 * d, 0.6)], 3), 0.6, "steel", 8)
    for z, r in ((62, 11.4), (24, 7.9)):
        s.pipe([(r * math.cos(k * math.pi / 14), r * math.sin(k * math.pi / 14), z) for k in range(29)], 0.55, "steel", 6)
    s.lathe((0, 0, 48.5), [(0, 0), (8.6, 0), (9.2, 0.6), (10.6, 19.6), (11.3, 20.4), (11.3, 21.0), (10.7, 21.2), (10.3, 20.0), (10.2, 17.0), (0, 16.6)], "bucket", 28, fine=1.2)
    for x in (-1, 1):
        s.pipe(bent([(x * 10.5, -2.2, 65.5), (x * 13.0, -2.0, 66.0), (x * 13.6, 0, 66.0), (x * 13.0, 2.0, 66.0), (x * 10.5, 2.2, 65.5)], 3), 0.5, "steel", 6)
    r = random.Random(3)
    for _ in range(15):
        x, y = r.uniform(-7.6, 7.6), r.uniform(-7.6, 7.6)
        if math.hypot(x, y) < 8.6:
            s.box((x - 1.5, y - 1.5, 63.9), (x + 1.5, y + 1.5, 66.7), "ice", 0.5, 1, turn=("xyz"[r.randrange(3)], r.uniform(-50, 50), (x, y, 65.3)))
    first = marks(s)
    bottle(s, 0, 0, 0, "burgundy", (0.035, 0.06, 0.015), 5, (0.42, 0.30, 0.10), 16, fine=1.3)
    turned(s, first, 1.4, 0.6, 57.6, 200, 15)
    s.cushion((-8, 9.6, 58), (6, 11.4, 70.4), "linen", 0.6, 0.0, 0.8, 2)
    return s, {**bottle_looks(), "steel": steel("z", rough=0.26), "bucket": steel("z", "#bcbec0", 0.22, smudge=0.16), "ice": Look("#b9c6ca", 0.08, vary=0.06, dirt=0.1), "linen": cloth(tex["linen"], 27, "#d2cdc1", 0.92)}, (512, 1024)


def host_stand(tex):
    """Where guests are met: panels of dark wood, a sloping top with the book of the evening, a small brass lamp."""
    s = Shape(113)
    s.box((-29, -21, 0), (29, 21, 8), "wood", 0.5, 2, grain="x", skip="-z")
    s.box((-26, -18, 8), (26, 18, 100), "wood", 0.3, 1, skip="-z+z")
    for z0, z1 in ((12, 52), (56, 96)):
        s.box((-22, 17.4, z0), (22, 18.5, z1), "deep", 0.2)
        for a, b in (((-23.5, z0 - 1.5), (23.5, z0 + 0.8)), ((-23.5, z1 - 0.8), (23.5, z1 + 1.5))):
            s.box((a[0], 17.8, a[1]), (b[0], 19.6, b[1]), "trim", 0.5, 2, grain="x")
        for x in (-23.5, 21.2):
            s.box((x, 17.8, z0 - 1.5), (x + 2.3, 19.6, z1 + 1.5), "trim", 0.5, 2)
    s.profile([(-22, 99.5), (22, 99.5), (22, 113), (21, 114.2), (19.6, 114.4), (-22, 105.4)], -29, 29, "wood", "x", 0.5, 2)
    s.box((-28, -21.6, 105.2), (28, -20.4, 107.4), "trim", 0.3, turn=("x", 12, (0, -21, 105.2)))
    slope = ("x", 12.2, (0, 0, 109.9))
    for side, tint in ((-1, 1.0), (1, 0.96)):  # the open book
        rows = []
        for y in (-15, 13):
            rows.append([(side * u, y, 110.2 + 1.7 * math.sin(min(1, u / 5.5) * math.pi / 2) * (1 - 0.35 * u / 20)) for u in (0, 1.2, 3, 6, 11, 16, 20)])
        s.grid(rows, "paper", tint=(tint,) * 3, turn=props_lib.around(slope), fit=(0, 0 if side > 0 else -20.5, 20.5 if side > 0 else 0, 1, 13, -15), fine=1.6)
    s.box((-20.8, -15.6, 109.9), (20.8, 13.6, 110.5), "cover", 0.2, turn=slope)
    s.rod((5, -8, 112.7), (15, 1, 114.6), 0.42, "black", 8)
    s.lathe((22.5, 13, 113.6), [(0, 0.6), (4.6, 0), (4.6, 0.9), (3.4, 1.5), (0.7, 2.0)], "brass", 20)
    s.pipe(bent([(22.5, 13, 115), (22.5, 13, 127), (21.5, 11.6, 133), (18, 7.6, 135.5), (14.5, 3.6, 133.4)], 4), 0.45, "brass", 8)
    s.lathe((14.0, 3.0, 128.6), [(5.0, 0), (4.6, 1.8), (2.4, 4.2), (1.2, 5.0), (0, 5.2)], "brass", 20)
    s.lathe((14.0, 3.0, 128.4), [(4.8, 0.3), (0, 0.25)], "glow", 18, node="Glow")
    page = Image.new("RGB", (400, 560), "#ded6c2")
    d = ImageDraw.Draw(page)
    r = random.Random(3)
    for k in range(19):
        y = 50 + k * 26
        d.line((24, y, 376, y), fill="#a8a192", width=1)
        if r.random() < 0.8:
            x = 34
            for _ in range(r.randint(2, 5)):
                w = r.randint(20, 62)
                d.line([(x + q * w / 8, y - 8 + r.uniform(-5, 4)) for q in range(9)], fill="#2b3550", width=2)
                x += w + 10
    d.line((90, 30, 90, 530), fill="#b4564a", width=1)
    wood = dict(across=True, dirt=0.35, scratch=0.15)
    looks = {"wood": stuff(tex["wood"], 110, "#c9b8ac", 0.32, 0.6, **wood), "deep": stuff(tex["wood"], 110, "#a8978c", 0.36, 0.6, **wood), "trim": stuff(tex["wood"], 110, "#dccabd", 0.3, 0.6, **wood), "brass": BRASS, "black": BLACK, "paper": Look("#ffffff", 0.8, picture=keep("book", page), dirt=0.1), "cover": Look("#26201c", 0.5)}
    return s, looks, (1024, 1024)


def serving_trolley(tex):
    """Two trays of wood in a frame of brass tubes; a dome and plates for the next course."""
    s = Shape(114)
    for x in (-39, 39):
        for y in (-20, 20):
            s.rod((x, y, 9), (x, y, 82), 1.1, "brass", 12, 0.2)
            s.lathe((x, y, 0), [(0, 5), (0.7, 5), (0.7, 9.4)], "black", 8)
            s.lathe((x - 1.3, y + 1.2, 3.9), [(0, 0), (3.6, 0), (3.9, 0.5), (3.9, 2.1), (3.6, 2.6), (0, 2.6)], "black", 16, "x")
        s.pipe(bent([(x, -20, 82), (x, -20, 85.5), (x, -17, 87.5), (x, 17, 87.5), (x, 20, 85.5), (x, 20, 82)], 3), 1.1, "brass", 10)
    for z in (28, 72):
        s.box((-40, -21, z), (40, 21, z + 2), "wood", 0.4, 2, grain="x", fine=1.2)
        for y in (-20.6, 20.6):
            s.rod((-39, y, z + 6), (39, y, z + 6), 0.55, "brass", 8)
        for x in (-39, 39):
            s.rod((x, -20, z + 6), (x, 20, z + 6), 0.55, "brass", 8)
    s.lathe((-16, 0, 74), [(0, 0.3), (14.6, 0.2), (15.6, 1.0), (15.2, 1.4), (13.6, 1.0), (13.4, 2.2), (12.9, 6.5), (10.8, 10.4), (7.0, 13.2), (2.6, 14.6), (1.0, 15.0), (0.9, 16.2), (1.5, 17.2), (1.2, 18.3), (0, 18.7)], "dome", 32, fine=1.2)
    for k in range(6):
        s.lathe((18, 0, 74 + k * 1.05), [(0, 0.3), (7, 0.2), (13.0, 1.6), (13.2, 1.9), (12.6, 1.95), (8, 0.8), (0, 0.6)], "china", 28 if k == 5 else 20, fine=1.0 if k == 5 else 0.4)
    for k in range(4):
        s.cushion((-34 + k * 0.4, -14, 30 + k * 1.4), (-10, 12 - k * 0.5, 31.6 + k * 1.4), "linen", 0.6, 0.2, 1.0, 2)
    for x, y in ((6, -8), (14.5, -8), (23, -8), (6, 1), (14.5, 1), (23, 1), (31, -8), (31, 1)):
        s.lathe((x, y, 30), [(3.2, 0), (3.3, 0.5), (2.9, 9.4), (2.6, 9.9), (0, 9.8)], "tumbler", 12, fine=0.7)
    return s, {"brass": BRASS, "black": BLACK, "wood": stuff(tex["wood"], 110, "#d8c8bc", 0.32, 0.6, across=True), "dome": steel("z", "#c4c6c8", 0.14, brushed=None, smudge=0.16), "china": CHINA, "linen": cloth(tex["linen"], 27, "#cfcabd", 0.92), "tumbler": Look("#a9b4b4", 0.08, dirt=0.3, vary=0.08)}, (1024, 1024)


def wine_shelf(tex):
    """A tall rack of dark wood: bottles lie neck first in square cells, some stand on the ledge below."""
    s = Shape(115)
    r = random.Random(21)
    for x in (-60, 57.4):
        s.box((x, 0, 0), (x + 2.6, 34, 210), "wood", 0.25)
    s.box((-60, 0, 206), (60, 35, 210), "wood", 0.4, 2, grain="x")
    s.box((-57.4, 0.4, 8), (57.4, 1.6, 206), "back", 0, grain="x", fine=0.35)
    s.box((-57.4, 2, 0), (57.4, 32, 8), "wood", 0.2, grain="x")
    s.box((-57.4, 1, 44), (57.4, 35, 47), "wood", 0.4, 2, grain="x")
    for k, x in enumerate((-57.0, -18.9, 19.2)):  # drawers under the ledge
        s.box((x, 31, 9), (x + 37.8, 33.4, 43.4), "wood", 0.3, 2, grain="x", tint=(1 + 0.08 * (k - 1),) * 3)
        s.pipe([(x + 13, 33.2, 38), (x + 13, 35, 38), (x + 24.8, 35, 38), (x + 24.8, 33.2, 38)], 0.5, "brass", 8)
    cols, rows, x0, z0, wide, high = 8, 11, -57.4, 76.0, 114.8, 130.0
    cw, ch = wide / cols, high / rows
    for i in range(1, cols):
        s.box((x0 + i * cw - 0.5, 2, z0), (x0 + i * cw + 0.5, 32, z0 + high), "wood", 0.1, skip="-y-z+z", fine=0.7)
    for j in range(rows):
        s.box((x0, 2, z0 + j * ch - 0.55), (x0 + wide, 32.4, z0 + j * ch + 0.55), "wood", 0.1, grain="x", skip="-y", fine=0.7)
    for j in range(rows):
        for i in range(cols):
            if r.random() < 0.09:
                continue
            x, z = x0 + (i + 0.5) * cw + r.uniform(-0.6, 0.6), z0 + j * ch + 4.5
            foil = r.choice(((0.20, 0.02, 0.03), (0.38, 0.27, 0.09), (0.03, 0.03, 0.035), (0.05, 0.11, 0.05), (0.35, 0.33, 0.30), (0.06, 0.05, 0.16), (0.20, 0.02, 0.03)))
            out = r.uniform(-1.4, 0.8)
            s.lathe((x, 4 + out, z), [(3.7, 0), (3.72, 14.5), (3.2, 16.6), (1.75, 18.8), (1.5, 20.4)], "glass", 8, "y", tint=(0.02, 0.035, 0.012) if r.random() < 0.7 else (0.10, 0.09, 0.03), fine=0.8)
            s.lathe((x, 4 + out, z), [(1.55, 20.0), (1.6, 25.6), (1.75, 26.0), (1.7, 27.4), (0, 27.4)], "cap", 8, "y", tint=foil, fine=1.3)
    x = -52.0
    for kind in ("bordeaux", "burgundy", "bordeaux", "sparkling", "burgundy", "bordeaux", "bordeaux", "sparkling", "burgundy", "bordeaux"):
        bottle(s, x, 20 + r.uniform(-3, 3), 47, kind, (0.02, 0.035, 0.012) if r.random() < 0.75 else (0.14, 0.12, 0.03), r.randrange(LABELS), r.choice(((0.20, 0.02, 0.03), (0.40, 0.28, 0.09), (0.03, 0.03, 0.035))), 10)
        x += 11.4 + r.uniform(-0.8, 0.8)
    looks = {**bottle_looks(), "wood": stuff(tex["wood"], 110, "#cdbdb2", 0.4, 0.6, across=True, dirt=0.5), "back": stuff(tex["wood"], 110, "#7d6f66", 0.55, 0.4, across=True, dirt=0.5), "brass": BRASS}
    return s, looks, (1024, 2048)


def table_runner(tex):
    """A coarse woven strip for the length of a table, with fringes."""
    s = Shape(116)
    r = random.Random(4)
    nx, ny = 34, 5
    rows = [[(-64 + 128 * i / nx, (-17.5 + 35 * j / ny) + 0.25 * math.sin(i * 0.7 + (0 if j < 3 else 2)) * abs(j / ny * 2 - 1), 0.34 + 0.13 * math.sin(i * 0.55) * math.sin(j * 1.1 + i * 0.1)) for i in range(nx + 1)] for j in range(ny + 1)]
    s.grid(rows, "weave")
    for y in (0, ny):
        s.grid([rows[y], [(x, yy, 0.0) for x, yy, _ in rows[y]]], "weave")
    for side in (-1, 1):
        s.grid([[row[0 if side < 0 else nx] for row in rows], [(row[0 if side < 0 else nx][0], row[0 if side < 0 else nx][1], 0) for row in rows]], "weave")
        for k in range(26):
            y = -16.9 + k * 1.35
            s.box((min(side * 64, side * 69), y - 0.32, 0.03), (max(side * 64, side * 69), y + 0.32, 0.22), "weave", 0, turn=("z", r.uniform(-6, 6), (side * 64, y, 0)), skip="-z")
    return s, {"weave": stuff(tex["hessian"], 27, "#ffffff", 0.95, 1.2, dirt=0.1, picture_mix=0.75)}, (1024, 512)


# ---------------------------------------------------------------- bar


def _slab_front(s, x0, x1, z0, z1, y, seed, material="stone", deep=3.0, turned_to=None):
    """Flat blocks of stone of many sizes with narrow joints, filling a rectangle to its very edges."""
    r = random.Random(seed)
    z = z0
    rows = [0.34, 0.27, 0.39] if z1 - z0 > 60 else [0.5, 0.5]
    for k, share in enumerate(rows):
        h = (z1 - z0) * share
        x = x0
        cuts = []
        while x < x1 - 1:
            w = r.uniform(24, 46)
            if x1 - (x + w) < 20:
                w = x1 - x
            cuts.append((x, x + w))
            x += w
        for a, b in cuts:
            t = r.uniform(0.80, 1.18)
            hue = r.uniform(-0.06, 0.06)
            out = r.uniform(-0.5, 0.6)
            left, right = 0.0 if a == x0 else 0.35, 0.0 if b == x1 else 0.35
            s.box((a + left, y - deep, z + 0.3), (b - right, y + out, z + h - 0.3), material, 0.9, 2, tint=(t * (1 + hue), t, t * (1 - hue)), grain="x", skip="-y")
        z += h


def _counter_top(s, x0, x1, fine=1.6):
    """Three boards as thick as a hand, the front edge round. Their grain meets that of the next module."""
    edge = [(-32.5, 104.2), (-32.5, 109.6), (-32.0, 110)]
    lip = [(29.6, 110)] + [(29.6 + 2.9 * math.sin(a), 107.1 + 2.9 * math.cos(a)) for a in [math.pi / 2 * k / 4 for k in range(1, 5)]] + [(32.4, 105.6), (31.4, 104.2)]
    for out, tint in (([(-32.5, 104.2), (-32.5, 109.6), (-32.0, 110), (-11.35, 110), (-11.2, 109.8), (-11.2, 104.2)], 0.94), ([(-11.0, 104.2), (-11.0, 109.8), (-10.85, 110), (10.25, 110), (10.4, 109.8), (10.4, 104.2)], 1.08), ([(10.6, 104.2), (10.6, 109.8), (10.75, 110)] + lip, 1.0)):
        s.profile(out, x0, x1, "top", "x", 0, tint=(tint,) * 3, fine=fine)


def bar_counter(tex):
    """One length of the bar: stone in front, a thick varnished top, a rail of brass for the feet; shelves on the other side."""
    s = Shape(151)
    _counter_top(s, -60, 60)
    s.shift = None
    _slab_front(s, -60, 60, 9, 100.5, 12, 8)
    s.box((-60, 6, 0), (60, 10.6, 9.2), "dark", 0.1, skip="-z")
    s.box((-60, 9.0, 8.8), (60, 10.4, 100.8), "joint", 0, skip="-x+x")
    s.box((-60, 8.5, 100.4), (60, 14.2, 104.4), "trim", 0.0, grain="x")
    s.box((-60, 6.8, 9), (60, 9.2, 104.4), "inside", 0, grain="x")
    # The side of the people who work here: a steel shelf, then boards with what they need.
    s.box((-60, -31.5, 84), (60, 7, 87), "steel", 0.0)
    s.box((-60, -31.5, 78.5), (60, -30.3, 84.2), "steel", 0.0)
    for z in (9, 45):
        s.box((-60, -29, z), (60, 7, z + 2.4), "inside", 0.0, grain="x")
    for x in (-60, 57.6):
        s.box((x, -30, 0), (x + 2.4, 7, 104.4), "inside", 0.0)
    s.box((-60, -26, 0), (60, -24, 9), "dark", 0.0)
    r = random.Random(4)
    for i in range(7):  # clean glasses upside down
        for j in range(2):
            x, y = -52 + i * 7.4 + r.uniform(-0.3, 0.3), -22 + j * 7.6
            s.lathe((x, y, 47.4), [(3.3, 0), (3.1, 0.6), (2.75, 10.5), (2.4, 11), (0, 10.8)], "tumbler", 10, fine=0.7)
    s.box((8, -27, 47.4), (50, -2, 62), "crate", 0.6, 1, tint=(0.8, 0.25, 0.12))
    s.box((9.4, -25.6, 61), (48.6, -3.4, 62.2), "dark", 0)
    s.box((-54, -27, 11.4), (-14, 0, 38), "crate", 0.6, 1, tint=(0.25, 0.32, 0.4))
    s.box((-8, -27, 11.4), (32, 0, 38), "crate", 0.6, 1, tint=(0.4, 0.38, 0.33))
    s.box((36, -26, 11.4), (54, -4, 30), "box", 0.2)
    for i in range(3):
        s.cushion((-6 + i * 0.3, -24, 87.0 + i * 1.3), (16, -8 - i * 0.4, 88.4 + i * 1.3), "rag", 0.5, 0.2, 1.0, 2, tint=((0.75, 0.75, 0.72), (0.35, 0.45, 0.55), (0.75, 0.74, 0.7))[i])
    # The rail.
    s.rod((-60, 24, 21), (60, 24, 21), 2.1, "brass", 16, 0, fine=1.0)
    for x in (-30, 30):
        s.pipe(bent([(x, 11.5, 30), (x, 18, 29.4), (x, 22.6, 26), (x, 24, 21)], 3), 1.15, "brass", 10)
        s.lathe((x, 12.2, 30), [(3.2, -0.6), (3.2, 0.4), (1.5, 1.1)], "brass", 14, "y")
        s.lathe((x, 24, 21), [(2.35, -2.0), (2.55, -1.6), (2.55, 1.6), (2.35, 2.0)], "brass", 16, "x")
    looks = {"top": stuff(tex["wood"], 120, "#ffe9d6", 0.17, 0.3, across=True, dirt=0.12, scratch=0.25, smudge=0.1, uneven=0.12), "trim": stuff(tex["wood"], 120, "#9a8578", 0.35, 0.6, across=True), "inside": stuff(tex["wood"], 120, "#8b7a70", 0.55, 0.6, across=True, dirt=0.45),
             "stone": stuff(tex["stone"], 100, "#ffffff", 0.82, 1.2, dirt=0.45, vary=0.12), "joint": Look("#4a4137", 0.95, grit=0.8, grit_size=0.4), "dark": Look("#19181a", 0.6, dirt=0.5, scratch=0.5), "steel": steel("x", scratch=0.6), "brass": Look("#b98f45", 0.22, 1.0, vary=0.05, smudge=0.25, dirt=0.4, scratch=0.2, brushed="x"),
             "tumbler": Look("#a9b4b4", 0.08, dirt=0.3, vary=0.08), "crate": Look("#ffffff", 0.6, dirt=0.4, grit=0.2, scratch=0.4), "box": Look("#8a6a45", 0.85, dirt=0.4, vary=0.08), "rag": cloth(tex["linen"], 27, "#ffffff", 0.95)}
    return s, looks, (2048, 2048)


def bar_counter_end(tex):
    """A slab that closes the bar on either side: as thick, dark and glossy as the top."""
    s = Shape(152)
    rings = [[(x, y, z) for x, y in oblong(-4.5 + i, 4.5 - i, -33 + i, 33 - i, 1.6, 3)] for z, i in ((0, 0.4), (0.4, 0), (109.4, 0), (110.2, 0.35), (110.6, 1.2))]
    s.loft(rings, "top", grain="z")
    s.box((-4.7, -33.2, 0), (4.7, 33.2, 6), "foot", 0.4, 2)
    return s, {"top": stuff(tex["wood"], 120, "#ffe9d6", 0.2, 0.3, across=True, dirt=0.15, scratch=0.3, uneven=0.12, wear=0.12, wear_colour="#8a5433"), "foot": Look("#19181a", 0.5, dirt=0.5, scratch=0.8)}, (512, 1024)


def bar_stool_wood(tex):
    """A thick square seat worn hollow, four legs that spread, rungs."""
    s = Shape(153)
    rings = []
    for z, inset, r in ((70.6, 1.2, 4.4), (71.0, 0.3, 5.0), (72.4, 0, 5.2), (74.2, 0, 5.2), (75.4, 0.45, 5.0), (76.0, 1.6, 4.4), (75.75, 5, 4), (75.2, 11, 3)):
        rings.append([(x, y, z + (0.35 * abs(x / 19) ** 2 if z > 75 else 0)) for x, y in oblong(-19 + inset, 19 - inset, -18 + inset, 18 - inset, r, 3)])
    s.loft(rings, "seat", grain="x", fine=1.3)
    foot = lambda x, y, z: (x * (13.2 + (70.8 - z) / 70.8 * 6.2), y * (12.2 + (70.8 - z) / 70.8 * 5.6), z)
    for x in (-1, 1):
        for y in (-1, 1):
            a, b = foot(x, y, 0), foot(x, y, 71)
            s.loft([[(p[0] + u, p[1] + v, p[2]) for u, v in oblong(-w, w, -w, w, 0.6, 2)] for p, w in ((a, 1.95), (foot(x, y, 0.5), 2.1), (foot(x, y, 35), 2.35), (b, 2.5))], "leg")
    for z, sides in ((22, "x"), (30, "y"), (52, "x")):
        for side in (-1, 1):
            p, q = (foot(-1, side, z), foot(1, side, z)) if sides == "x" else (foot(side, -1, z), foot(side, 1, z))
            lo = [min(a, b) - (0 if (k == 0) == (sides == "x") and k < 2 else 1.1) for k, (a, b) in enumerate(zip(p, q))]
            hi = [max(a, b) + (0 if (k == 0) == (sides == "x") and k < 2 else 1.1) for k, (a, b) in enumerate(zip(p, q))]
            hi[2] += 1.0
            s.box(lo, hi, "leg", 0.45, 2, grain=sides)
    wood = dict(across=True, wear=0.45, wear_colour="#7d5434", wear_rough=0.4, grime=0.15, dirt=0.4, scratch=0.4)
    return s, {"seat": stuff(tex["wood"], 110, "#d6c9bf", 0.3, 0.8, **wood), "leg": stuff(tex["wood"], 110, "#b5a294", 0.4, 0.8, **wood)}, (1024, 1024)


def pendant_bulb(tex):
    """A bulb with glowing threads on a cloth cable, 80 cm in all."""
    s = Shape(154)
    s.lathe((0, 0, 0), [(0, 0), (4.8, 0), (5.0, -0.6), (4.6, -2.0), (1.4, -2.6), (0.7, -3.2)], "brass", 24)
    s.rod((0, 0, -3), (0, 0, -60.5), 0.33, "cable", 8, 0)
    s.lathe((0, 0, -60), [(0.5, 0), (0.95, -0.4), (1.05, -1.4), (1.9, -2.2), (2.05, -2.8), (2.05, -6.6), (1.85, -7.0), (1.7, -7.1)], "brass", 20)
    for z in (-63.4, -65.8):
        s.lathe((0, 0, z), [(2.05, 0.18), (2.2, 0.1), (2.2, -0.1), (2.05, -0.18)], "brass", 20)
    bulb = [(1.35, -66.9), (1.5, -67.6), (2.1, -69.5), (2.9, -72.0), (3.2, -74.4), (3.0, -76.6), (2.1, -78.7), (0.9, -79.8), (0, -80)]
    s.lathe((0, 0, 0), bulb, "clear", 20, node="Glass")
    s.lathe((0, 0, 0), [(0, -67.6), (0.35, -67.7), (0.45, -69.0), (0.2, -69.6), (0, -69.7)], "stem", 8)
    for i in range(8):  # the threads, thick enough to be seen from across the room
        a, b = i * math.pi / 4, (i + 0.55) * math.pi / 4
        s.pipe([(0.35 * math.cos(a), 0.35 * math.sin(a), -69.4), (1.55 * math.cos(a), 1.55 * math.sin(a), -72.4), (1.75 * math.cos(b), 1.75 * math.sin(b), -75.2), (0.45 * math.cos(b), 0.45 * math.sin(b), -77.4)], 0.17, "thread", 4, node="Glow")
    return s, {"brass": BRASS, "cable": Look("#2a2320", 0.9, weave=0.2, dirt=0.1), "stem": Look("#8a8a80", 0.3)}, (256, 512)
