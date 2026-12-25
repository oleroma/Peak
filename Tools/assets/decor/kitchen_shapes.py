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

    def __init__(self, *numbers, relief=None, deep=0.05, normals=None, steep=1.0, across=False, arm=None, uneven=0.25, hair=1.0, **more):
        super().__init__(*numbers, **more)
        self.hair = hair  # how strongly brushed metal shows its lines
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
        hair = get("hair", 1.0)
        rough += _ramp(lines, 0.3, 0.7, -0.07 * hair, 0.07 * hair)
        colour = colour * (1 + 0.5 * hair * (lines - 0.5))[:, None]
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
        s.lathe((x, y, z), [(at(top) - 0.2, top + 0.12), (at(top) - 0.5, top), (0, top - 0.02)] if clear else [(0, 1.06), (at(1.2) - 0.26, 1.26), (at(top) - 0.26, top), (0, top - 0.02)], liquid, sides, node=node if clear else "")  # of water one sees only its surface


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


EMPTY = (0.30, 0.33, 0.32)  # glass with nothing behind it


def _filled(body, level):
    """The outline of a bottle, cut where the drink ends."""
    top = body[-1][1] * level
    at = float(numpy.interp(top, [h for _, h in body], [r for r, _ in body]))
    return [q for q in body if q[1] < top - 0.2] + [(at, top)], [(at, top)] + [q for q in body if q[1] > top + 0.2]


def bottle(s, x, y, z, kind, tint=(0.02, 0.03, 0.015), label=None, cap=(0.05, 0.05, 0.05), sides=12, fill=None, liquid=(0.45, 0.16, 0.02), scale=1.0, fine=1.0, clear=False, lid=True, level=None):
    """A bottle whose glass is baked, or with `clear` a shell of real glass round what is left in it. `level` is how high a baked one of
    colourless glass is filled, as a share of its height below the shoulder."""
    body, high, (l0, l1) = BOTTLES[kind]
    k = scale
    body = [(r * k, h * k) for r, h in body]
    high, l0, l1 = high * k, l0 * k, l1 * k
    if clear:
        s.lathe((x, y, z), [(0, 0.1)] + body + [(body[-1][0], high - 1.2)], "clear", sides, node="Glass")
        if fill:
            top = body[2][1] * fill
            s.lathe((x, y, z), [(0, 0.5), (body[1][0] * 0.93, 0.6)] + [(r * 0.94, h) for r, h in body[2:] if h < top] + [(numpy.interp(top, [h for _, h in body[1:]], [r for r, _ in body[1:]]) * 0.94, top), (0, top - 0.02)], "liquid", sides, tint=liquid, fine=fine * 0.7)
    elif level:
        wet, dry = _filled(body, level)
        s.lathe((x, y, z), [(0, 0.1)] + wet, "glass", sides, tint=tint, fine=fine)
        s.lathe((x, y, z), dry, "glass", sides, tint=EMPTY, fine=fine)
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
    # What is in it, or with None the colour of dark glass, which hides how full it is.
    looks = [("whisky", (0.20, 0.062, 0.010), 1), ("vodka", (0.34, 0.38, 0.38), 1), ("gin", (0.20, 0.32, 0.31), 1), ("round", (0.24, 0.10, 0.018), 1), ("tall", (0.34, 0.20, 0.03), 1), ("whisky", (0.085, 0.022, 0.006), 1), ("vodka", (0.018, 0.045, 0.12), None), ("bordeaux", (0.014, 0.022, 0.010), None),
             ("gin", (0.36, 0.39, 0.38), 1), ("tall", (0.24, 0.016, 0.014), 1), ("whisky", (0.28, 0.13, 0.024), 1), ("burgundy", (0.022, 0.034, 0.012), None), ("vodka", (0.38, 0.41, 0.40), 1), ("round", (0.055, 0.014, 0.005), None), ("sparkling", (0.010, 0.022, 0.012), None), ("gin", (0.040, 0.085, 0.045), None)]
    last = None
    while True:
        n = r.randrange(len(looks))
        if n == last:
            continue
        last = n
        kind, glass, seen = looks[n]
        yield dict(kind=kind, tint=tuple(c * r.uniform(0.75, 1.2) for c in glass), label=r.randrange(LABELS), cap=r.choice(((0.03, 0.03, 0.03), (0.45, 0.30, 0.10), (0.30, 0.04, 0.03), (0.40, 0.40, 0.40), (0.08, 0.05, 0.03))), scale=r.uniform(0.92, 1.05), sides=sides, level=r.choice((0.86, 0.80, 0.66, 0.5, 0.36)) if seen else None)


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
    k = 0.66
    fold = lambda u, v, w: ((u + 2.2 * math.sin(v * 0.34 + seed)) * k, (v + 2.2 * math.sin(u * 0.31 + seed * 2)) * k, 3.5 + 2.6 * math.sin(u * 0.27 + seed) * math.cos(v * 0.24 + 2 * seed))
    o = s.drape(wide, wide, wide / 34, (x, y, z + 1.5), [table, *balls, *on], material, frames=40, turn=turn, tris=round(tris * 1.25), thick=0.3, bend=0.5, weight=0.2, fold=fold, tint=tint, soft=4)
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


def _pedestal(s, high, foot=24.0, x=0.0):
    s.lathe((x, 0, 0), [(0, 0.2), (foot, 0.0), (foot, 1.0), (foot - 1.2, 1.7), (8, 3.0), (4.4, 4.4), (3.7, 6.5), (3.7, high)], "iron", 28, fine=0.6)


def _corner_round(size, z0, z1, r, inset=0.0):
    return [[(x, y, z) for x, y in oblong(-size / 2 + i, size / 2 - i, -size / 2 + i, size / 2 - i, r, 4)] for z, i in ((z0, inset), (z1 - 0.8, 0), (z1 - 0.2, 0.25), (z1, 0.9))]


def table_cloth(tex):
    """A white cloth over a square table: it lies on the top and hangs as it fell, corners in folds."""
    s = Shape(102)
    top = s.loft(_corner_round(80, 70, 74.6, 3), "wood", fine=0.3)
    s.drape(139, 139, 1.7, (0.8, -0.5, 77), [top], "cloth", frames=70, turn=1.6, tris=5200, thick=0.35, bend=0.5)
    _pedestal(s, 70.5)
    return s, {"cloth": cloth(tex["linen"], 27, "#d9d6ce", 0.88, 0.7, dirt=0.1), "wood": Look("#5a4634", 0.6), "iron": IRON}, (1024, 1024)


def table_cloth_long(tex):
    """The same cloth over a table for four, on two feet."""
    s = Shape(118)
    top = s.loft([[(x, y, z) for x, y in oblong(-70 + i, 70 - i, -40 + i, 40 - i, 3, 4)] for z, i in ((70, 0), (73.8, 0), (74.4, 0.25), (74.6, 0.9))], "wood", fine=0.3)
    s.drape(196, 137, 1.9, (0.7, -0.6, 77), [top], "cloth", frames=75, turn=1.1, tris=6800, thick=0.35, bend=0.5)
    for x in (-40, 40):
        _pedestal(s, 70.5, 21, x)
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
        s.profile([(0, 26), (19, 26), (19, 46), (17.2, 58), (15.4, 74), (13.8, 90), (12.6, 101), (11.0, 107.4), (7.0, 111), (0, 111)], x, x + 1.2, "shell", "x", 0.25, grain="z")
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


def thicken(o, cm):
    """Gives a sheet, just made with `grid` or `loft`, a second side."""
    props_lib.select([o])
    two = o.modifiers.new("two", "SOLIDIFY")
    two.thickness, two.offset, two.use_even_offset = cm / 100, 0.0, False
    bpy.ops.object.modifier_apply(modifier="two")
    return o


def cake(tex):
    """A round one with cream and cherries on a glass plate, one piece gone, the candles just blown out."""
    s = Shape(118)
    r = random.Random(12)
    first, last = math.radians(-26), math.radians(278)
    steps = 40
    turns = [first + (last - first) * k / steps for k in range(steps + 1)]
    arc = lambda q, z: [(q * math.cos(a), q * math.sin(a), z) for a in turns]
    wedge = lambda q, z: arc(q, z) + [(0, 0, z)]
    z = 1.6
    s.lathe((0, 0, 0), [(6.5, 0), (6.5, 0.5), (2.2, 1.0), (2.2, 1.1), (16.4, 1.2), (16.8, 1.5), (16.4, 1.6), (0, 1.6)], "china", 40, fine=0.7)
    for high, word in ((2.3, "sponge"), (0.55, "cream"), (2.2, "dark"), (0.55, "cream"), (2.1, "sponge")):
        s.loft([wedge(11.5, z), wedge(11.5, z + high)], word, fine=1.5)
        z += high
    top = z + 0.7
    s.loft([wedge(12.0, z - 0.02), wedge(12.1, z + 0.35), wedge(11.7, top)], "cream", fine=1.2)
    s.grid([[p for p in arc(q, h)] for q, h in ((12.0, 1.6), (12.25, 3.4), (12.05, 5.2), (12.2, 7.4), (12.0, z + 0.05))], "cream", fine=1.2)
    for edge in (first, last):  # the coat has a thickness where the knife went through
        c, q = math.cos(edge), math.sin(edge)
        s.grid([[(11.4 * c, 11.4 * q, h), (12.1 * c, 12.1 * q, h)] for h in (1.6, z)], "cream")
    n = 13
    for k in range(n):
        a = first + (last - first) * (k + 0.5) / n
        x, y = 10.2 * math.cos(a), 10.2 * math.sin(a)
        s.lathe((x, y, top - 0.1), [(1.45, 0), (1.6, 0.35), (1.3, 0.75), (1.35, 1.05), (0.95, 1.45), (0.9, 1.7), (0.35, 2.2), (0, 2.35)], "cream", 10, fine=1.1)
        if k % 2 == 0:
            s.lump((x, y, top + 2.5), (0.95, 0.95, 0.9), "cherry", k, 0.05, 0.6, 2)
            s.pipe([(x, y, top + 3.2), (x + 0.5, y + 0.2, top + 4.6), (x + 1.3, y + 0.3, top + 5.6)], 0.07, "stalk", 5)
    for k in range(9):  # chocolate shaved over the middle
        a, q = r.uniform(first + 0.2, last - 0.2), r.uniform(1.5, 7.6)
        s.lump((q * math.cos(a), q * math.sin(a), top + 0.12), (r.uniform(0.5, 1.1), 0.22, 0.16), "dark", k, 0.3, 0.6, 1, turn=r.uniform(0, 180))
    for k in range(7):
        a = first + (last - first) * (k + 0.5) / 7
        x, y = 5.6 * math.cos(a), 5.6 * math.sin(a)
        lean = (r.uniform(-0.25, 0.25), r.uniform(-0.25, 0.25))
        high = r.uniform(3.6, 5.4)
        s.rod((x, y, top - 0.3), (x + lean[0], y + lean[1], top + high), 0.28, "candle", 10, 0.06, tint=r.choice(((0.75, 0.75, 0.72), (0.55, 0.10, 0.10), (0.12, 0.28, 0.50))))
        s.rod((x + lean[0], y + lean[1], top + high), (x + lean[0] * 1.3, y + lean[1] * 1.3, top + high + 0.75), 0.05, "wick", 5, 0)
    for k in range(16):  # crumbs where the piece was
        a, q = math.radians(r.uniform(284, 328)), r.uniform(3, 14)
        s.lump((q * math.cos(a), q * math.sin(a), 1.7), (r.uniform(0.15, 0.4),) * 3, "sponge" if k % 3 else "dark", k, 0.3, 0.6, 1)
    knife(s, 14.0, -13.5, 1.75, 38)
    looks = {"china": CHINA, "steel": steel("y", "#c4c6c8", 0.2, brushed=None), "cream": Look("#e6dcc8", 0.5, vary=0.05, grit=0.25, grit_size=0.5, dirt=0.12), "sponge": Look("#c99a52", 0.9, vary=0.16, speckle=("#8f6428", 0.5, 0.42), grit=1.2, grit_size=0.3, dirt=0.2),
             "dark": Look("#3a1d10", 0.85, vary=0.2, speckle=("#1f0e07", 0.5, 0.45), grit=1.2, grit_size=0.3, dirt=0.2), "cherry": Look("#8c0f14", 0.12, vary=0.1, dirt=0.1), "stalk": Look("#4a5a24", 0.6), "candle": Look("#ffffff", 0.4, dirt=0.05), "wick": BLACK}
    return s, looks, (512, 512)


def bread_basket(tex):
    """A small basket lined with a napkin whose tips hang over the rim, rolls and croissants in it."""
    s = Shape(111)
    colour, height = wicker(9, 9)
    ring = lambda k, z: [(x, y, z) for x, y in oblong(-15 * k, 15 * k, -10.5 * k, 10.5 * k, 4.5 * k, 5)]
    s.loft([ring(0.80, 0), ring(0.83, 0.8), ring(0.92, 4.5), ring(1.0, 8.4)], "wicker", caps=False, follow=True, fine=1.2)
    s.loft([ring(0.97, 8.4), ring(0.89, 4.5), ring(0.80, 1.2)], "wicker", caps=False, follow=True, fine=0.6)
    s.loft([ring(0.80, 0), ring(0.80, 1.2)], "wicker", fine=0.3)
    for k, z, q in ((0.985, 8.5, 0.55), (0.815, 0.4, 0.5)):
        edge = ring(k, z)
        s.pipe(edge + edge[:1], q, "band", 6)
    n = 40
    rows = []
    for level in range(8):  # from the middle of the floor up the side, over the rim and down
        row = []
        for i in range(n + 1):
            a = 2 * math.pi * (i % n) / n
            c, d = math.cos(a), math.sin(a)
            reach = min(15 / max(abs(c), 1e-6), 10.5 / max(abs(d), 1e-6), 1 / math.sqrt((c / 16.6) ** 2 + (d / 12.0) ** 2))
            tip = 0.6 + 5.0 * max(0.0, math.cos(4 * a)) ** 2.5
            fold = math.sin(a * 11 + 0.7) * 0.5 + math.sin(a * 17 + 2) * 0.3
            k, z = ((0.02, 2.4), (0.55, 2.3), (0.84, 3.2), (0.93, 6.8), (0.985, 9.3), (1.065, 8.9), (1.09, 8.6 - tip * 0.5), (1.10, 8.6 - tip))[level]
            k += fold * (0, 0.0, 0.012, 0.02, 0.008, 0.012, 0.016, 0.022)[level]
            row.append((c * reach * k, d * reach * k, z + fold * (0.0, 0.15, 0.2, 0.2, 0.12, 0.1, 0.1, 0.25)[level]))
        rows.append(row)
    thicken(s.grid(rows, "linen", grain="x"), 0.16)
    s.scan(tex["croissant"], (-5.2, -3.0, 3.2), 420, scale=0.72, yaw=24, fine=1.6)
    s.scan(tex["croissant"], (-3.0, 3.9, 3.6), 420, scale=0.70, yaw=-12, fine=1.6)
    s.lump((7.4, 2.4, 5.4), (4.3, 3.9, 2.9), "roll", 5, 0.08, 1.2, 2, fine=1.5)
    s.lump((5.6, -4.2, 5.2), (3.9, 3.6, 2.7), "roll", 6, 0.08, 1.2, 2, fine=1.5)
    return s, {**s.looks, "linen": cloth(tex["linen"], 27, "#d2cdc1", 0.92), "roll": Look("#a8682c", 0.55, vary=0.3, speckle=("#7a4218", 3.0, 0.45), grit=0.6, grit_size=0.6, dirt=0.3), "wicker": Look("#a5835a", 0.75, picture=colour, picture_cm=13, relief=height, deep=0.2, dirt=0.5, vary=0.06), "band": Look("#80603c", 0.7, vary=0.15, dirt=0.4, grit=0.8)}, (512, 512)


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
    rings = []
    for k in range(13):  # a napkin folded over the rim
        a = math.radians(-44 + 78 * k / 12)
        wave = 0.22 * math.sin(k * 1.7) + 0.12 * math.sin(k * 3.1)
        low = 56.5 + 0.8 * math.sin(k * 0.45 + 0.6)
        section = [(11.9 + wave, low), (12.3 + wave, 63), (12.35 + wave * 0.6, 68.4), (12.1, 70.6), (11.2, 71.7), (10.3, 71.2), (9.7, 69.6), (9.6, 65), (10.2, 65), (10.25, 69.4), (10.8, 70.7), (11.3, 70.7), (11.55, 69.6), (11.6, 68), (11.4 + wave, 63), (11.1 + wave, low)]
        rings.append([(q * math.sin(a), q * math.cos(a), z) for q, z in section])
    s.loft(rings, "linen", grain="z")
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
            s.box((x, 17.8, z0 - 1.2), (x + 2.3, 19.45, z1 + 1.2), "trim", 0.5, 2)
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
        s.box((x, 0, 0), (x + 2.6, 34, 206), "wood", 0.25, skip="+z-z")
    s.box((-60, 0, 206), (60, 35, 210), "wood", 0.4, 2, grain="x")
    s.box((-57.4, 0.4, 8), (57.4, 1.6, 206), "back", 0, grain="x", fine=0.35, skip="-y")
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
            foil = r.choice(((0.075, 0.008, 0.012), (0.075, 0.008, 0.012), (0.014, 0.014, 0.016), (0.014, 0.014, 0.016), (0.014, 0.014, 0.016), (0.015, 0.032, 0.016), (0.016, 0.018, 0.035), (0.17, 0.115, 0.04), (0.10, 0.095, 0.09)))
            out = r.uniform(-1.4, 0.8)
            s.lathe((x, 4 + out, z), [(3.7, 15.0), (1.55, 19.6), (1.5, 20.4)], "glass", 8, "y", tint=(0.02, 0.035, 0.012) if r.random() < 0.7 else (0.10, 0.09, 0.03), fine=0.8)
            s.lathe((x, 4 + out, z), [(1.55, 20.0), (1.7, 26.2), (1.7, 27.0), (1.35, 27.5), (0, 27.3)], "cap", 12, "y", tint=foil, fine=1.3)
    x = -52.0
    for kind in ("bordeaux", "burgundy", "bordeaux", "sparkling", "burgundy", "bordeaux", "bordeaux", "sparkling", "burgundy", "bordeaux"):
        bottle(s, x, 20 + r.uniform(-3, 3), 47, kind, (0.02, 0.035, 0.012) if r.random() < 0.75 else (0.14, 0.12, 0.03), r.randrange(LABELS), r.choice(((0.20, 0.02, 0.03), (0.40, 0.28, 0.09), (0.03, 0.03, 0.035))), 10)
        x += 11.4 + r.uniform(-0.8, 0.8)
    looks = {**bottle_looks(), "wood": stuff(tex["wood"], 110, "#83898a", 0.46, 0.6, across=True, dirt=0.5), "back": stuff(tex["wood"], 110, "#565a5a", 0.55, 0.4, across=True, dirt=0.5), "brass": BRASS}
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


# ---------------------------------------------------------------- small things that stand in cupboards, on shelves and on worktops


def swing(s, first, degrees, pivot, axis="Z"):
    """Turns everything added since `first` (what `marks` said) where it is. About an upright line, plus opens a door that hangs on its left."""
    c = props_lib.place(pivot)
    sign = {"Z": -1, "X": 1, "Y": -1}[axis]
    m = mathutils.Matrix.Translation(c) @ mathutils.Matrix.Rotation(math.radians(sign * degrees), 4, axis) @ mathutils.Matrix.Translation(-c)
    for node, parts in s.parts.items():
        for o in parts[first.get(node, 0):]:
            o.data.transform(m)


class Large:
    """Draws with the coordinates of a small picture on one that is `k` times as large."""

    def __init__(self, image, k):
        self.pen, self.k = ImageDraw.Draw(image), k

    def __getattr__(self, name):
        def draw(points, *angles, **more):
            flat = [tuple(v * self.k for v in p) for p in points] if isinstance(points[0], (tuple, list)) else [v * self.k for v in points]
            if "width" in more:
                more["width"] = max(1, round(more["width"] * self.k))
            return getattr(self.pen, name)(flat, *angles, **more)
        return draw


def _quilt(side=256):
    """Kitchen paper: a tile of small pillows in rows."""
    y, x = numpy.mgrid[0:side, 0:side] / side * 2 * math.pi * 3
    a = numpy.clip((numpy.cos(x + y) + numpy.cos(x - y)) * 0.5 + 0.35, 0, 1) ** 0.6
    return keep("quilt", Image.fromarray((a * 255).astype(numpy.uint8)), "L")


def _print(image, x, y, high, count, colour, r, face="Inter-Black.otf"):
    """Letters of no alphabet: they stand on their heads, so that nobody can read them. The middle of the line is at x, y."""
    word = "".join(r.choice("HNEKRUSAVMXTPLOCB") + r.choice(("", "", " " if count > 9 else "")) for _ in range(count))[:count + 3].strip()
    font = letters(round(high * 1.32), face)
    box = font.getbbox(word)
    line = Image.new("L", (box[2] - box[0] + 4, box[3] - box[1] + 4), 0)
    ImageDraw.Draw(line).text((2 - box[0], 2 - box[1]), word, fill=255, font=font)
    line = line.transpose(Image.FLIP_TOP_BOTTOM)
    if line.width > image.width * 0.84:
        line = line.resize((round(image.width * 0.84), line.height))
    image.paste(Image.new("RGB", line.size, colour), (round(x - line.width / 2), round(y - line.height / 2)), line)


def _scrawl(d, cx, cy, wide, high, letters, ink, thick, r):
    """A name in flowing handwriting that is only loops: it looks like a trade name and is none."""
    points, x = [], 0.0
    for n in range(letters):
        tall = 1.9 if n == 0 else r.choice((1, 1, 1, 1.75, -0.8))
        for q in range(12):
            a = 2 * math.pi * q / 12
            up = (1 - math.cos(a)) / 2
            y = up * tall if tall > 0 else up * 0.95 - max(0.0, math.sin(a * 0.5 + 0.4)) * 0.9 * (q > 6)
            points.append((x + q / 12 * 0.72 - 0.42 * math.sin(a) + 0.28 * y, y))
        x += 0.72 * (1.5 if n == 0 else r.uniform(0.85, 1.15))
    low, far = min(p[0] for p in points), max(p[0] for p in points)
    d.line([(cx - wide / 2 + (p - low) / (far - low) * wide, cy + high * (0.5 - q)) for p, q in points], fill=ink, width=thick, joint="curve")


def packs():
    """Sixteen fronts of boxes, bags and cartons in two rows: colours, a simple picture and print that nobody can read."""
    r, w, h, k = random.Random(31), 160, 240, 3
    blend = lambda a, b, t: "#" + "".join("%02x" % round(int(a[i:i + 2], 16) * (1 - t) + int(b[i:i + 2], 16) * t) for i in (1, 3, 5))
    themes = [("#c98a2e", "#f1e3c4", "bowl"), ("#2f5d8a", "#e9e6da", "ears"), ("#e8e4d8", "#5a8f4d", "leaf"), ("#8f2f27", "#f0e2c8", "round"), ("#e6e8ea", "#3a78b0", "wave"), ("#e2a53a", "#f7efdc", "fruit"), ("#3f6b4a", "#e6e0c6", "leaf"), ("#4a3428", "#d9b98a", "beans"),
              ("#d9cfba", "#7a5a3c", "ears"), ("#b8453a", "#f2e9d6", "fruit"), ("#5d4a78", "#e8def0", "round"), ("#efece2", "#c0603a", "wave"), ("#27566b", "#bfe0e2", "wave"), ("#c6b04a", "#4a4326", "beans"), ("#d7dde0", "#8a2c3c", "fruit"), ("#8aa39a", "#f3efe2", "bowl")]
    whole = Image.new("RGB", (w * 8 * k, h * 2 * k))
    for n, (paper, ink, what) in enumerate(themes):
        i = Image.new("RGB", (w * k, h * k), paper)
        d = Large(i, k)
        band = h * (0.36 + 0.06 * (n % 3))
        if n % 2:
            d.rectangle((0, band, w, h), fill=blend(paper, ink, 0.18))
        elif n % 4 == 0:
            d.polygon([(0, band + 16), (w, band - 12), (w, band - 4), (0, band + 24)], fill=blend(paper, ink, 0.6))
        cx, cy = w / 2, h * 0.65
        if what == "bowl":
            d.pieslice((cx - 56, cy - 44, cx + 56, cy + 52), 0, 180, fill=ink)
            d.pieslice((cx - 56, cy - 44, cx + 56, cy + 52), 100, 180, fill=blend(ink, paper, 0.16))
            for _ in range(60):
                x = cx + r.uniform(-48, 48)
                y, q = cy + r.uniform(-20 * (1 - abs(x - cx) / 60), 7), r.uniform(5, 8)
                c = r.choice(("#d9a24a", "#c98836", "#e8bd6c"))
                d.ellipse((x - q, y - q * 0.8, x + q, y + q * 0.8), fill=c, outline=blend(c, "#5a3410", 0.5), width=1)
                d.ellipse((x - q * 0.35, y - q * 0.3, x + q * 0.35, y + q * 0.3), fill=blend(c, "#5a3410", 0.35))
        elif what == "ears":
            for q in range(-2, 3):
                x = cx + q * 20
                d.line((x, cy + 52, x + q * 5, cy - 40), fill=ink, width=2)
                for j in range(7):
                    y = cy - 44 + j * 9
                    d.ellipse((x + q * 4 - 8, y - 5, x + q * 4 - 1, y + 7), fill=blend(ink, paper, 0.12 * (j % 2)))
                    d.ellipse((x + q * 4 + 1, y - 5, x + q * 4 + 8, y + 7), fill=ink)
        elif what == "leaf":
            for a in range(0, 360, 45):
                q = math.radians(a)
                x, y = cx + 30 * math.cos(q), cy + 30 * math.sin(q)
                d.ellipse((x - 17, y - 17, x + 17, y + 17), fill=blend(ink, paper, 0.18 * (a // 45 % 2)))
            d.ellipse((cx - 15, cy - 15, cx + 15, cy + 15), fill=paper)
        elif what == "round":
            for j, q in enumerate((52, 45, 31, 26, 12)):
                d.ellipse((cx - q, cy - q, cx + q, cy + q), fill=ink if j % 2 == 0 else paper)
        elif what == "wave":
            for j in range(5):
                d.line([(x, cy - 36 + j * 19 + 8 * math.sin(x / 15 + j)) for x in range(-4, w + 6, 3)], fill=blend(ink, paper, 0.13 * j), width=8 - j)
        elif what == "fruit":
            for x, y, q, c in ((-22, 8, 30, "#c8402c"), (24, 14, 27, "#d86a2a"), (2, -22, 25, "#a8b83c")):
                d.ellipse((cx + x - q, cy + y - q, cx + x + q, cy + y + q), fill=c)
                d.ellipse((cx + x - q * 0.75, cy + y - q * 0.8, cx + x + q * 0.55, cy + y + q * 0.5), fill=blend(c, "#f2d8c0", 0.16))
                d.ellipse((cx + x - q * 0.5, cy + y - q * 0.6, cx + x - q * 0.2, cy + y - q * 0.3), fill=blend(c, "#f2d8c0", 0.6))
        else:
            for _ in range(40):
                x, y, a, c = cx + r.uniform(-50, 50), cy + r.uniform(-40, 44), r.uniform(0, 3), blend(ink, paper, r.uniform(0, 0.4))
                d.ellipse((x - 8, y - 5, x + 8, y + 5), fill=c)
                d.line((x - 6, y, x + 6, y + r.uniform(-2, 2)), fill=blend(c, "#1a100a", 0.5), width=1)
        _scrawl(d, w / 2, 40, 104, 17, r.randint(5, 7), ink, 5, r)
        d.line((w / 2 - 34, 62, w / 2 + 34, 62), fill=blend(ink, paper, 0.25), width=2)
        for j in range(3):
            _print(i, (24 + r.uniform(18, 26)) * k, (h - 21 + j * 6) * k, 3.2 * k, r.randint(16, 24), ink, r, "Inter-Regular.otf")
        d.ellipse((w - 32, h - 24, w - 16, h - 8), fill=blend(ink, paper, 0.2))
        d.ellipse((w - 28, h - 20, w - 20, h - 12), fill=paper)
        whole.paste(i.filter(ImageFilter.GaussianBlur(0.8)), (n % 8 * w * k, n // 8 * h * k))
    return keep("packs", whole)


def _cell(cell, x, z, w, h):
    """Which part of `packs` fills the front from x to x + w and z to z + h. A hair less than all of it, so that the sides have its colour too."""
    column, row = cell % 8, cell // 8
    x, z, w, h = x - w * 0.012, z - h * 0.008, w * 1.024, h * 1.016
    return (0, x - column * w, x + (8 - column) * w, 2, z - (1 - row) * h, z + (1 + row) * h)


def things(*more):
    """What the small things are made of. Parts bring their own colour as a tint where the look is white."""
    looks = {"china": CHINA, "glaze": Look("#ffffff", 0.2, dirt=0.15, vary=0.04, smudge=0.06), "pot": Look("#b9bbbd", 0.24, 1.0, vary=0.04, smudge=0.16, dirt=0.3, scratch=0.2), "coat": Look("#1c1d1f", 0.42, vary=0.08, smudge=0.12, dirt=0.15, scratch=0.25), "black": BLACK, "chrome": CHROME, "steel": CUTLERY,
             "pack": Look("#ffffff", 0.55, picture=packs(), dirt=0.12, vary=0.02), "plastic": Look("#ffffff", 0.36, dirt=0.15, vary=0.03), "paper": Look("#ffffff", 0.85, dirt=0.15, vary=0.04), "jar": Look("#ffffff", 0.1, dirt=0.1, vary=0.1, smudge=0.05), "egg": Look("#c99a72", 0.5, vary=0.1, dirt=0.1), "coffee": Look("#1d0f08", 0.08, dirt=0, vary=0.05, smudge=0),
             "beech": Look("#b98a55", 0.55, vary=0.12, dirt=0.3, scratch=0.2), "gap": GAP}
    return {**bottle_looks(), **food_looks(), **looks}


def pack(s, x, y, z, w, d, h, cell, turn=0, bevel=0.2, **more):
    """A box with one of the printed fronts of `packs`."""
    first = marks(s)
    s.box((x - w / 2, y - d / 2, z), (x + w / 2, y + d / 2, z + h), "pack", bevel, skip="-z", fit=_cell(cell, x - w / 2, z, w, h), **more)
    if turn:
        swing(s, first, turn, (x, y, z))


def carton(s, x, y, z, cell, w=7.0, h=19.0, turn=0, cap=(0.1, 0.25, 0.5), fine=1.5):
    """Milk or juice: a box with a pitched top and a screw cap."""
    first = marks(s)
    fit = _cell(cell, x - w / 2, z, w, h * 1.27)
    q = w / 2
    s.box((x - q, y - q, z), (x + q, y + q, z + h), "pack", 0.12, skip="-z+z", fit=fit, fine=fine)
    s.profile([(y - q, z + h), (y + q, z + h), (y + 0.25, z + h + w * 0.42), (y + 0.25, z + h + w * 0.42 + 1.6), (y - 0.25, z + h + w * 0.42 + 1.6), (y - 0.25, z + h + w * 0.42)], x - q, x + q, "pack", "x", 0, fit=fit, fine=fine * 0.7)
    n = V((0, w * 0.42, q)).normalized()
    c = V((x, y + q * 0.5, z + h + w * 0.21))
    s.rod(c, c + n * 1.3, 1.35, "plastic", 12, 0.12, tint=cap)
    if turn:
        swing(s, first, turn, (x, y, z))


def mug(s, x, y, z=0.0, r=4.1, h=9.4, turn=0, tint=(0.72, 0.71, 0.68), fill=None, sides=20, material="glaze", fine=1.0):
    """A mug with its ear; `fill` is how full of coffee it still is."""
    first = marks(s)
    s.lathe((x, y, z), [(0, 0.3), (r - 0.7, 0.25), (r - 0.4, 0), (r - 0.05, 0.6), (r, 1.4), (r, h - 0.4), (r - 0.15, h), (r - 0.35, h - 0.25), (r - 0.42, 1.6), (r - 1.2, 0.8), (0, 0.75)], material, sides, tint=tint, fine=fine)
    s.pipe(bent([(x + r - 0.2, y, z + h * 0.80), (x + r + 1.7, y, z + h * 0.82), (x + r + 2.6, y, z + h * 0.58), (x + r + 1.9, y, z + h * 0.32), (x + r - 0.2, y, z + h * 0.24)], 3 if sides > 16 else 2), 0.52, material, 8 if sides > 16 else 6, tint=tint, fine=fine)
    if fill:
        at = 0.8 + fill * (h - 1.4)
        s.lathe((x, y, z), [(r - 0.4, at), (0, at + 0.02)], "coffee", sides, fine=fine)
    if turn:
        swing(s, first, turn, (x, y, z))


def bowl(s, x, y, z=0.0, r=7.5, h=6.2, tint=(0.72, 0.71, 0.68), sides=24, material="glaze", fine=1.0, inside=True):
    k = r / 7.5
    rim = [(0, 0.3), (r * 0.42, 0.25), (r * 0.46, 0), (r * 0.52, 0.3), (r * 0.80, h * 0.36), (r * 0.97, h * 0.80), (r, h - 0.1), (r - 0.18 * k, h + 0.05)]
    s.lathe((x, y, z), rim + ([(r - 0.4 * k, h - 0.3), (r * 0.90, h * 0.76), (r * 0.72, h * 0.36), (r * 0.42, h * 0.13), (0, h * 0.1)] if inside else []), material, sides, tint=tint, fine=fine)


def pot(s, x, y, z=0.0, r=11.0, h=12.5, lid=True, turn=0, material="pot", sides=28, knob="black", fine=1.0):
    """A pan with two ears and a lid."""
    first = marks(s)
    s.lathe((x, y, z), [(0, 0), (r - 0.9, 0), (r - 0.1, 0.7), (r, 1.6), (r, h - 0.3), (r + 0.35, h), (r + 0.3, h + 0.25)] + ([] if lid else [(r - 0.25, h + 0.1), (r - 0.3, 1.6), (r - 1.2, 0.8), (0, 0.75)]), material, sides, fine=fine)
    for side in (-1, 1):
        ear = [(x + side * (r - 0.2), y - 3.4, z + h * 0.80), (x + side * (r + 2.4), y - 3.0, z + h * 0.84), (x + side * (r + 3.3), y, z + h * 0.85), (x + side * (r + 2.4), y + 3.0, z + h * 0.84), (x + side * (r - 0.2), y + 3.4, z + h * 0.80)]
        s.pipe(bent(ear, 3 if sides > 24 else 2), 0.48, material, 6 if sides > 24 else 5, fine=fine)
    if lid:
        s.lathe((x, y, z + h), [(r + 0.15, 0.2), (r + 0.4, 0.35), (r + 0.35, 0.6), (r * 0.86, 1.4), (r * 0.5, 2.3), (0, 2.7)], material, sides, fine=fine)
        s.lathe((x, y, z + h + 2.6), [(0.8, 0), (0.7, 0.9), (1.9, 1.5), (2.1, 2.1), (1.6, 2.7), (0, 2.9)], knob, 14 if sides > 20 else 8, fine=fine)
    if turn:
        swing(s, first, turn, (x, y, z))


def pan(s, x, y, z=0.0, r=13.0, h=4.8, turn=0, tip=0.0, sides=30, long=18.0, fine=1.0, covered=False):
    """A frying pan, black inside, its handle towards +x. A `covered` one has another in it that hides its floor."""
    first = marks(s)
    s.lathe((x, y, z), [(r * 0.74, 0), (r, h), (r - 0.42, h - 0.1), (r * 0.80, 0.9)] if covered else [(0, 0.0), (r * 0.74, 0), (r * 0.80, 0.35), (r * 0.97, h * 0.8), (r, h), (r - 0.2, h + 0.15), (r - 0.42, h - 0.1), (r * 0.78, 0.7), (r * 0.72, 0.42), (0, 0.4)], "coat", sides, fine=fine)
    s.loft([[(x + u, y + a * wide, z + q + b * thick) for a, b in ((1, 0), (0.7, 0.7), (-0.7, 0.7), (-1, 0), (-0.7, -0.7), (0.7, -0.7))] for u, wide, thick, q in ((r - 1.0, 1.5, 0.35, h * 0.62), (r + 3.0, 1.2, 0.55, h * 0.9), (r + 7, 1.35, 0.8, h + 0.9), (r + long - 1.5, 1.6, 0.85, h + 1.9), (r + long, 1.2, 0.6, h + 2.0))], "black", fine=fine)
    if tip:
        swing(s, first, tip, (x, y, z), "Y")
    if turn:
        swing(s, first, turn, (x, y, z))


def jar(s, x, y, z=0.0, r=4.4, h=13.0, what=(0.55, 0.36, 0.14), lid="beech", full=0.8, sides=16, label=None, fine=1.0):
    """A jar of glass with what is in it drawn on, a lid of wood or tin."""
    top = 0.6 + (h - 2.2) * full
    s.lathe((x, y, z), [(0, 0.2), (r - 0.4, 0), (r, 0.6), (r, top)], "jar", sides, tint=what, fine=fine)
    s.lathe((x, y, z), [(r, top), (r, h - 1.6), (r - 0.5, h - 0.9), (r - 0.55, h)], "jar", sides, tint=(0.42, 0.45, 0.44), fine=fine * 0.7)
    s.lathe((x, y, z + h - 0.6), [(r - 0.1, 0), (r, 0.3), (r, 1.7), (r - 0.4, 2.1), (0, 2.1)], lid, sides, tint=(1, 1, 1) if lid == "beech" else (0.45, 0.42, 0.36), fine=fine)
    if label is not None:
        _band(s, x, y, z + h * 0.28, z + h * 0.62, r, label, spread=50, steps=6, fine=fine * 1.6)


def tin(s, x, y, z=0.0, r=3.8, h=11.0, cell=0, sides=16, fine=1.2, plain=False):
    """A can with a printed paper round it."""
    s.lathe((x, y, z), [(r, 0), (r, h), (r - 0.5, h - 0.4), (0, h - 0.4)] if plain else [(r - 0.2, 0), (r, 0.3), (r - 0.12, 0.7), (r - 0.12, h - 0.7), (r, h - 0.4), (r - 0.2, h), (r - 0.5, h - 0.4), (0, h - 0.4)], "pot", sides, fine=0.6)
    _band(s, x, y, z + 0.8, z + h - 0.8, r - 0.12, cell, spread=100, steps=9, fine=fine)


def tub(s, x, y, z=0.0, r=4.6, h=5.0, tint=(0.70, 0.70, 0.68), lid=(0.10, 0.28, 0.45), sides=14):
    s.lathe((x, y, z), [(0, 0.1), (r * 0.82, 0), (r * 0.86, 0.4), (r, h - 0.6)], "plastic", sides, tint=tint)
    s.lathe((x, y, z), [(r + 0.15, h - 0.8), (r + 0.2, h - 0.1), (r - 0.2, h), (0, h - 0.15)], "plastic", sides, tint=lid)


def pile(s, x, y, z=0.0, count=6, r=13.5, tint=(1, 1, 1), step=1.05, seed=1, sides=30, material="china"):
    """Plates on top of each other, never quite in line; only the uppermost shows its middle."""
    q = random.Random(seed)
    for k in range(count):
        dx, dy = q.uniform(-0.3, 0.3), q.uniform(-0.3, 0.3)
        if k == count - 1:
            plate(s, x + dx, y + dy, z + k * step, r, material, sides, tint=tint)
        else:
            c = r / 13.5
            s.lathe((x + dx, y + dy, z + k * step), [(8.0 * c, 0.2), (13.5 * c, 2.15), (13.2 * c, 2.4), (10.0 * c, 1.5)], material, sides if count < 8 else max(14, round(sides * 0.75)), tint=tint, fine=0.6)


# ---------------------------------------------------------------- a kitchen at home: units that stand side by side
#
# 60 deep, back to the wall: plinth to 10, fronts to 86.8, the worktop from 87 to 91. Worktops are cut flat at their ends and meet without a seam.
# Fronts are matt and light, because rooms give them their colour.


def home_looks(tex=None):
    return {**things(), "front": paint("#cbc8c1", 0.46, dirt=0.35, smudge=0.14), "shell": paint("#bcbab5", 0.52, dirt=0.55), "top": Look("#353536", 0.27, vary=0.10, speckle=("#5e5c58", 0.4, 0.40), dirt=0.2, smudge=0.18), "plinth": Look("#8a8b8d", 0.38, 0.85, vary=0.04, dirt=0.4, smudge=0.15, brushed="x"),
            "handle": steel("x", "#b0b2b4", 0.26), "sheet": steel("x", "#b8babc", 0.28, smudge=0.12, hair=0.5), "pane": Look("#0b0b0c", 0.06, vary=0.02, smudge=0.10, dirt=0.05)}


def _front(s, x0, x1, z0, z1, y=57.4, out=0.0, thick=1.9, material="front", gap=0.17, **more):
    s.box((x0 + gap, y + out, z0 + gap), (x1 - gap, y + thick + out, z1 - gap), material, 0.16, 1, grain="x", **more)


def _pull(s, x, z, long=17.0, y=59.3, upright=False, material="handle", r=0.5, out=2.9):
    """A slim bar on two feet."""
    d = long / 2
    a = lambda u, far: (x, y + far, z + u) if upright else (x + u, y + far, z)
    s.rod(a(-d, out), a(d, out), r, material, 10, 0.1, fine=1.8)
    for u in (-d + 1.8, d - 1.8):
        s.rod(a(u, -0.1), a(u, out), r * 0.8, material, 8, 0)


def _top(s, x0, x1, hole=None, material="top", blind=None):
    """Four centimetres of stone with an eased front edge. `hole` is (x0, x1, y0, y1), `blind` the stretch where another row meets it."""
    edge = [(0, 87.0), (59.75, 87.0), (60.0, 87.25), (60.0, 90.7), (59.7, 91.0), (0, 91.0)]
    flat = [(0, 87.0), (60.0, 87.0), (60.0, 91.0), (0, 91.0)]
    if blind:
        s.profile(flat, blind[0], blind[1], material, "x", 0, fine=1.3)
        x0, x1 = (blind[1], x1) if blind[0] == x0 else (x0, blind[0])
    if not hole:
        s.profile(edge, x0, x1, material, "x", 0, fine=1.3)
        return
    a, b, c, d = hole
    s.profile(edge, x0, a, material, "x", 0, fine=1.3)
    s.profile(edge, b, x1, material, "x", 0, fine=1.3)
    s.profile([(d, 87.0)] + edge[1:5] + [(d, 91.0)], a, b, material, "x", 0, fine=1.3)
    s.profile([(0, 87.0), (c, 87.0), (c, 91.0), (0, 91.0)], a, b, material, "x", 0, fine=1.3)


def _body(s, half, z0=10.0, z1=87.0, deep=57.2, plinth=True, ends=0.4):
    """The closed box behind the fronts, its front dark where the joints let one look in."""
    if plinth:
        s.box((-half, 2, 0), (half, 52, 10), "plinth", 0, skip="-z+z-y", grain="x")
    s.box((-half, 0, z0), (half, deep, z1), "shell", 0, skip="-y+y" + ("+z" if plinth else ""), fine=ends)
    s.box((-half + 0.05, deep - 0.5, z0 + 0.05), (half - 0.05, deep, z1 - 0.05), "gap", 0, skip="-y-x+x-z+z", fine=0.2)


def _hollow(s, half, z0, z1, deep, shelves=(), plinth=False, board=1.8):
    """A cupboard one can look into: sides, floor, top, back and shelves."""
    if plinth:
        s.box((-half, 2, 0), (half, 52, 10), "plinth", 0, skip="-z+z-y", grain="x")
    for x in (-half, half - board):
        s.box((x, 0, z0), (x + board, deep, z1), "shell", 0.1, skip="-y")
    s.box((-half + board, 0, z0), (half - board, deep, z0 + board), "shell", 0, skip="-y-x+x")
    s.box((-half + board, 0, z1 - board), (half - board, deep, z1), "shell", 0, skip="-y-x+x")
    s.box((-half + board, 0.2, z0 + board), (half - board, 1.0, z1 - board), "shell", 0, skip="-y-x+x-z+z")
    for z in shelves:
        s.box((-half + board, 1, z), (half - board, deep - 3, z + board), "shell", 0.1, skip="-y-x+x")


def _hinges(s, x, y, zs):
    """What holds an open door: two steel arms."""
    for z in zs:
        s.box((x, y - 5.5, z - 0.9), (x + 1.4, y - 0.6, z + 0.9), "chrome", 0.2)
        s.box((x + 0.2, y - 1.6, z - 0.7), (x + 1.0, y + 1.4, z + 0.7), "chrome", 0.15)


def kitchen_base(tex):
    """One door, a cupboard of 60."""
    s = Shape(201)
    _body(s, 30)
    _front(s, -30, 30, 10, 87)
    _pull(s, 0, 82)
    _top(s, -30, 30)
    return s, home_looks(tex), (1024, 1024)


def kitchen_drawers60(tex):
    """Three drawers; somebody did not push the middle one home."""
    s = Shape(202)
    _body(s, 30)
    for z0, z1, out in ((10, 41.4, 0), (41.4, 72.8, 2.3), (72.8, 87, 0)):
        _front(s, -30, 30, z0, z1, out=out)
        _pull(s, 0, z1 - 5.0, y=59.3 + out)
        if out:
            s.box((-27, 50, z0 + 3), (27, 57.5 + out, z1 - 6), "shell", 0, skip="-y+y-z", fine=0.3)
    _top(s, -30, 30)
    return s, home_looks(tex), (1024, 1024)


def kitchen_open(tex):
    """The cupboard with its door wide open: pans, plates, boxes."""
    s = Shape(203)
    _hollow(s, 30, 10, 87, 57.2, (49,), True)
    first = marks(s)
    _front(s, -30, 30, 10, 87)
    _pull(s, 0, 82)
    swing(s, first, 92, (-29.6, 58.4, 0))
    _hinges(s, -28.2, 57.4, (21, 76))
    _top(s, -30, 30)
    pot(s, -13.5, 27, 11.8, 12.5, 15.0, True, 25, sides=22)
    pot(s, 14.5, 23, 11.8, 9.4, 10.0, True, -35, sides=18)
    pan(s, 10.5, 42, 11.8, 11.5, 4.2, 78, sides=24)
    pack(s, 23.0, 10, 11.8, 6, 16, 24, 8, 4)
    pile(s, -13.5, 30, 50.8, 7, 12.6, seed=3, sides=24)
    pile(s, -13.0, 30.5, 50.8 + 7 * 1.05 + 1.3, 5, 9.6, (0.62, 0.70, 0.66), seed=4, sides=18)
    for k in range(4):
        bowl(s, 13.0 + 0.2 * k, 38 - 0.2 * k, 50.8 + k * 2.3, 7.4, 6.0, ((0.72, 0.71, 0.68), (0.10, 0.17, 0.26))[k % 2], 15, fine=0.8, inside=k == 3)
    bowl(s, 14.5, 16, 50.8, 10.5, 9.0, (0.42, 0.30, 0.17), 20, "beech")
    return s, home_looks(tex), (1024, 1024)


def _basin(s, x0, x1, y0, y1, deep=17.5, z=91.0, rim=1.7, r=3.2, material="sheet", drain=(0.5, 0.42), steps=4):
    """A steel bowl let into a worktop, its rim on top."""
    ring = lambda inset, h, q=None: [(x, y, h) for x, y in oblong(x0 + inset, x1 - inset, y0 + inset, y1 - inset, r + (0.8 if q is None else q), steps)]
    cx, cy = x0 + (x1 - x0) * drain[0], y0 + (y1 - y0) * drain[1]
    small = lambda q, h: [(cx + q * math.cos(a), cy + q * math.sin(a), h) for a in [math.radians(45 + (k // (steps + 1)) * 90 - 45 + 90 * (k % (steps + 1)) / steps) for k in range(4 * (steps + 1))]]
    s.loft([ring(-rim, z), ring(-rim + 0.15, z + 0.28), ring(-0.15, z + 0.3), ring(0.05, z - 0.05), ring(0.3, z - 1.2), ring(0.9, z - deep + 2.4), ring(1.5, z - deep + 0.9), ring(3.0, z - deep + 0.25), small(5.0, z - deep - 0.15), small(4.3, z - deep - 0.3), small(4.1, z - deep - 0.9)], material, caps=False, fine=1.4)
    s.lathe((cx, cy, z - deep - 1.0), [(4.2, 0.1), (3.9, 0.35), (3.0, 0.2), (1.0, 0.15), (0.8, 1.1), (0, 1.2)], "chrome", 18)
    return cx, cy, z - deep


def _tap(s, x, y, z=91.0, high=27.0, reach=19.5, side=1):
    """A mixer with a high bow and one lever."""
    s.lathe((x, y, z), [(2.75, 0), (2.75, 0.5), (2.35, 0.8), (2.2, 1.2), (2.15, 8.6), (1.9, 9.3), (1.3, 9.6)], "chrome", 20, fine=1.6)
    s.pipe(bent([(x, y, z + 9), (x, y, z + high * 0.62), (x, y + reach * 0.12, z + high * 0.88), (x, y + reach * 0.5, z + high), (x, y + reach * 0.88, z + high * 0.90), (x, y + reach, z + high * 0.66), (x, y + reach, z + high * 0.60)], 4), 1.1, "chrome", 12, fine=1.6)
    s.rod((x, y + reach, z + high * 0.52), (x, y + reach, z + high * 0.62), 1.4, "chrome", 14, 0.15, fine=1.6)
    s.rod((x + side * 1.6, y, z + 6.2), (x + side * 4.4, y, z + 6.2), 1.45, "chrome", 14, 0.2, fine=1.6)
    s.rod((x + side * 3.6, y + 0.3, z + 6.8), (x + side * 5.6, y + 0.8, z + 14.2), 0.5, "chrome", 8, 0.15, fine=1.6)


def kitchen_sink80(tex):
    """Two doors under a steel sink; what somebody had for lunch still lies in it."""
    s = Shape(204)
    _body(s, 40)
    for x0, x1, h in ((-40, 0, -8.5), (0, 40, 8.5)):
        _front(s, x0, x1, 10, 87)
        _pull(s, (x0 + x1) / 2, 82)
    _top(s, -40, 40, (-26, 26, 12.5, 51.5))
    cx, cy, low = _basin(s, -25.6, 25.6, 13.0, 51.0)
    _tap(s, 0, 7.0)
    first = marks(s)
    plate(s, 0, 0, 0, 12.8, "china", 26)
    turned(s, first, -13.5, 34, low + 1.6, 0, 13)
    mug(s, 14.5, 40, low + 0.35, turn=40, tint=(0.12, 0.20, 0.24), sides=16)
    fork(s, -11.5, 33, low + 3.2, 60)
    return s, home_looks(tex), (1024, 1024)


def _hob_picture():
    i = Image.new("RGB", (1160, 1020), "#0c0c0d")
    d = ImageDraw.Draw(i)
    for x, y, q in ((290, 300, 150), (850, 270, 190), (300, 720, 190), (850, 710, 150)):  # y from the wall towards the cook
        for k in (q, q - 9, q * 0.62):
            d.ellipse((x - k, y - k, x + k, y + k), outline="#8b8d90", width=3 if k > q * 0.7 else 2)
        d.line((x - 14, y, x + 14, y), fill="#8b8d90", width=2)
        d.line((x, y - 14, x, y + 14), fill="#8b8d90", width=2)
    for k in range(9):
        x = 340 + k * 60
        d.ellipse((x - 9, 955, x + 9, 973), outline="#a9abad", width=2) if k % 2 else d.rectangle((x - 8, 963, x + 8, 966), fill="#a9abad")
    return keep("hob", i.filter(ImageFilter.GaussianBlur(0.8)))


def _clock_picture(text="21:47", colour="#dfeaff", size=(256, 64)):
    i = Image.new("RGB", size, "#000000")
    face = letters(round(size[1] * 0.78), "Inter-Medium.otf")
    ImageDraw.Draw(i).text((size[0] / 2, size[1] / 2), text, fill=colour, font=face, anchor="mm")
    return i


def kitchen_hob60(tex):
    """An oven under a black glass hob, its clock still running."""
    s = Shape(205)
    _body(s, 30)
    _front(s, -30, 30, 10, 26.4)
    _pull(s, 0, 21.4)
    s.box((-29.8, 57.3, 26.7), (29.8, 59.0, 86.7), "gap", 0, skip="-y", fine=0.3)
    s.box((-29.7, 57.4, 76.6), (29.7, 59.5, 86.6), "sheet", 0.2, 1, grain="x")
    s.box((-29.7, 57.4, 26.9), (29.7, 59.9, 76.1), "pane", 0.25, 1)
    s.box((-22.5, 59.9, 32.5), (22.5, 59.93, 66.0), "window", 0, skip="-y")
    s.box((-29.7, 57.6, 26.9), (29.7, 60.1, 28.6), "sheet", 0.2, 1, grain="x")
    s.rod((-25.5, 63.6, 71.6), (25.5, 63.6, 71.6), 0.85, "handle", 14, 0.2, fine=1.6)
    for x in (-23, 23):
        s.rod((x, 59.6, 71.6), (x, 63.6, 71.6), 0.65, "handle", 10, 0)
    for x in (-21.5, 21.5):
        s.lathe((x, 59.4, 81.6), [(2.5, 0), (2.5, 0.25), (2.05, 0.4), (1.95, 2.2), (1.7, 2.5), (0, 2.5)], "handle", 20, "y", fine=1.8)
        s.box((x - 0.14, 61.8, 81.8), (x + 0.14, 62.0, 83.4), "black", 0)
    s.box((-7.5, 59.3, 79.0), (7.5, 59.62, 84.2), "pane", 0.1)
    s.box((-4.4, 59.6, 80.3), (4.4, 59.66, 82.9), "clock", 0, node="Glow", skip="-y-x+x-z+z", fit=(0, -4.4, 4.4, 2, 80.3, 82.9))
    s.pictures = {"Glow": {"emissive": _clock_picture()}}
    _top(s, -30, 30)
    s.box((-29.0, 4.5, 91.0), (29.0, 55.5, 91.45), "hob", 0.12, 1, fit=(0, -29, 29, 1, 55.5, 4.5), skip="-z", fine=1.3)
    return s, {**home_looks(tex), "hob": Look("#ffffff", 0.06, picture=_hob_picture(), smudge=0.12, dirt=0.05, vary=0.02), "window": Look("#1a1817", 0.1, vary=0.3, smudge=0.12, dirt=0)}, (1024, 1024)


def _corner(side):
    """A corner of 100: over 60 of it the row along the other wall runs into it, a narrow door opens the rest. `side` -1: that row stands at the left."""
    s = Shape(206)
    _body(s, 50, ends=0.35)
    a, b = (10, 50) if side < 0 else (-50, -10)
    _front(s, a, a + 5, 10, 87) if side < 0 else _front(s, b - 5, b, 10, 87)
    x0, x1 = (a + 5, b) if side < 0 else (a, b - 5)
    _front(s, x0, x1, 10, 87)
    s.box((-50, 57.1, 10.2) if side < 0 else (b, 57.1, 10.2), (a, 57.5, 86.8) if side < 0 else (50, 57.5, 86.8), "shell", 0, skip="-y", fine=0.4)
    _pull(s, (x0 + x1) / 2, 82)
    _top(s, -50, 50, blind=(-50, 10) if side < 0 else (-10, 50))
    return s


def kitchen_corner(tex):
    return _corner(-1), home_looks(tex), (1024, 1024)


def kitchen_corner_right(tex):
    return _corner(1), home_looks(tex), (1024, 1024)


def kitchen_end(tex):
    """Closes a row: 2 cm of board and the end of the worktop."""
    s = Shape(207)
    s.box((-1, 0, 0), (1, 59.3, 87), "front", 0.12, 1, skip="-z")
    s.profile([(0, 87.0), (59.75, 87.0), (60.0, 87.25), (60.0, 90.7), (59.7, 91.0), (0, 91.0)], -1, 1, "top", "x", 0.12)
    return s, home_looks(tex), (256, 512)


def kitchen_wall(tex):
    """A cupboard on the wall, 145 to 215."""
    s = Shape(208)
    _body(s, 30, 145, 215, 33.0, False)
    _front(s, -30, 30, 145, 215, y=33.1)
    _pull(s, 0, 150, y=35.0)
    return s, home_looks(tex), (1024, 1024)


def kitchen_wall_open(tex):
    """The same with its door open: glasses, crockery, boxes."""
    s = Shape(209)
    _hollow(s, 30, 145, 215, 33.0, (168, 191))
    first = marks(s)
    _front(s, -30, 30, 145, 215, y=33.1)
    _pull(s, 0, 150, y=35.0)
    swing(s, first, 92, (-29.6, 34.0, 0))
    _hinges(s, -28.2, 33.2, (155, 205))
    r = random.Random(12)
    for i, x in enumerate((-22, -12.5, -3)):
        for y in (22, 12):
            if (i, y) != (2, 22):
                mug(s, x + r.uniform(-0.6, 0.6), y, 146.8, 4.0, 9.0, r.uniform(20, 160), ((0.72, 0.71, 0.68), (0.62, 0.66, 0.60), (0.14, 0.20, 0.28), (0.55, 0.30, 0.18))[r.randrange(4)], sides=14, fine=0.9)
    for x, y in ((8, 21), (16.2, 21.5), (24, 20.5), (8.5, 12), (16.6, 12), (24, 12)):
        s.lathe((x, y, 146.8), [(0, 0.1), (3.0, 0), (3.3, 0.5), (3.6, 11.4), (3.35, 11.4), (3.1, 1.2), (0, 1.1)], "tumbler", 14, fine=0.8)
    pile(s, -14.5, 17, 169.8, 6, 12.8, seed=6, sides=24)
    pile(s, 13.8, 17, 169.8, 5, 9.8, (0.62, 0.70, 0.66), seed=7, sides=22)
    for k in range(3):
        bowl(s, 13.8, 17, 176.4 + k * 2.2, 7.2, 5.8, (0.72, 0.71, 0.68), 18, fine=0.8, inside=k == 2)
    x = -25.0
    for w, h, cell in ((6.5, 17, 0), (5.5, 15, 8), (8, 18.5, 5), (7, 14, 6)):
        pack(s, x + w / 2, 21 + r.uniform(-2, 2), 192.8, w, 9, h, cell, r.uniform(-7, 7))
        x += w + 1.0
    jar(s, 9.5, 21, 192.8, 4.2, 13, (0.62, 0.45, 0.20))
    jar(s, 19.4, 22, 192.8, 4.2, 15, (0.30, 0.14, 0.06), full=0.6)
    return s, {**home_looks(tex), "tumbler": Look("#a9b4b4", 0.08, dirt=0.3, vary=0.08)}, (1024, 1024)


def kitchen_hood60(tex):
    """A cupboard with an extractor in its floor: a steel visor, filters and two lamps that light the hob."""
    s = Shape(210)
    _body(s, 30, 162, 215, 33.0, False)
    _front(s, -30, 30, 162, 215, y=33.1)
    _pull(s, 0, 167, y=35.0)
    s.box((-29.9, 0, 156.4), (29.9, 35.5, 162), "sheet", 0.15, 1, grain="x", skip="-z-y+z")
    s.box((-29.9, 27, 155.0), (29.9, 41.5, 157.6), "sheet", 0.3, 2, grain="x", fine=1.4)
    s.box((-29.6, 0.3, 156.3), (29.6, 27.2, 156.6), "mesh", 0, skip="+z")
    s.box((-0.4, 0.3, 156.0), (0.4, 27, 156.4), "sheet", 0)
    for k in range(4):
        s.box((19 + k * 2.2, 41.4, 156.0), (20.3 + k * 2.2, 41.75, 156.8), "black", 0.1)
    for x in (-17, 17):
        s.lathe((x, 33.5, 154.9), [(2.9, 0.15), (3.1, -0.05), (2.8, -0.15), (2.5, 0.05)], "chrome", 18)
        s.lathe((x, 33.5, 154.9), [(2.55, 0.0), (0, -0.02)], "lamp", 18, node="Glow")
    return s, {**home_looks(tex), "mesh": Look("#77797b", 0.45, 0.9, speckle=("#17181a", 0.22, 0.5), dirt=0.4)}, (1024, 1024)


def kitchen_tall(tex):
    """A tall cupboard for brooms and stores, as high as the wall cupboards."""
    s = Shape(211)
    _body(s, 30, 10, 215, 57.2, True, 0.4)
    _front(s, -30, 30, 10, 87)
    _pull(s, 0, 82)
    _front(s, -30, 30, 87, 215)
    _pull(s, 0, 92)
    s.box((-30, 0, 213.4), (30, 57.2, 215), "shell", 0, skip="-z", fine=0.4)
    return s, home_looks(tex), (1024, 2048)


def _notes():
    """What sticks on the door of a fridge: a list, a holiday picture, a child's drawing, side by side."""
    r = random.Random(77)
    whole = Image.new("RGB", (768, 256), "#e8e2d2")
    d = ImageDraw.Draw(whole)
    for k in range(9):  # the list
        y = 26 + k * 24
        d.line((12, y + 12, 244, y + 12), fill="#b9c4d4", width=1)
        x = 24
        for _ in range(r.randint(1, 3)):
            w = r.randint(26, 66)
            d.line([(x + q * w / 9, y + r.uniform(-6, 7)) for q in range(10)], fill="#2a3560", width=3)
            x += w + 12
        if r.random() < 0.5:
            d.line((18, y + 1, x, y - 1), fill="#2a3560", width=2)
    sea = Image.new("RGB", (256, 256), "#7fb2d6")
    p = ImageDraw.Draw(sea)
    p.rectangle((0, 120, 256, 190), fill="#2f7f9c")
    p.rectangle((0, 185, 256, 256), fill="#d9c08e")
    p.polygon([(0, 120), (60, 70), (120, 112), (170, 88), (256, 124), (256, 130), (0, 130)], fill="#5f7a5a")
    for x, c in ((84, "#c24a3a"), (122, "#e8d9b0"), (150, "#38507a")):
        p.ellipse((x - 10, 150, x + 10, 172), fill="#caa283")
        p.rounded_rectangle((x - 15, 172, x + 15, 226), 8, fill=c)
    p.rectangle((0, 0, 255, 255), outline="#f0efe9", width=14)
    whole.paste(sea.filter(ImageFilter.GaussianBlur(1.0)), (256, 0))
    d.rectangle((512, 0, 768, 256), fill="#ece9e0")
    for k in range(12):  # the drawing: a house, a sun, three people
        a = k * math.pi / 6
        d.line((720 + 20 * math.cos(a), 44 + 20 * math.sin(a), 720 + 36 * math.cos(a), 44 + 36 * math.sin(a)), fill="#e0a21c", width=5)
    d.ellipse((702, 26, 738, 62), fill="#ecb52a")
    d.line([(560, 208), (560, 120), (610, 76), (660, 120), (660, 208), (560, 208)], fill="#b03a2e", width=6)
    d.line([(560, 120), (660, 120)], fill="#b03a2e", width=6)
    d.rectangle((598, 160, 622, 208), outline="#2e5aa0", width=5)
    for x, h, c in ((684, 40, "#2e5aa0"), (710, 52, "#2f7f46"), (736, 34, "#a0408a")):
        d.line((x, 208, x, 208 - h), fill=c, width=5)
        d.line((x - 11, 208 - h * 0.62, x + 11, 208 - h * 0.62), fill=c, width=5)
        d.ellipse((x - 9, 208 - h - 18, x + 9, 208 - h), outline=c, width=4)
    d.line([(516 + k * 8, 212 + r.uniform(-4, 4)) for k in range(32)], fill="#4a9a3a", width=8)
    return keep("notes", whole)


def _greens():
    """Vegetables behind the clouded front of a drawer."""
    r = random.Random(5)
    i = Image.new("RGB", (512, 192), "#aeb6b2")
    d = ImageDraw.Draw(i)
    for _ in range(70):
        x, y, q = r.uniform(0, 512), r.uniform(50, 192), r.uniform(18, 46)
        d.ellipse((x - q, y - q * 0.8, x + q, y + q * 0.8), fill=r.choice(("#5f8f3c", "#7fa84a", "#c8642a", "#b8382c", "#d8b23a", "#8fae62", "#4c7a38")))
    return keep("greens", Image.blend(i.filter(ImageFilter.GaussianBlur(9)), Image.new("RGB", i.size, "#c9d0ce"), 0.42))


def fridge_looks(tex=None):
    return {**home_looks(tex), "door": steel("z", "#bdbfc1", 0.32, smudge=0.12, dirt=0.15, hair=0.4), "case": paint("#8f9193", 0.45, dirt=0.35), "liner": Look("#cfd2d3", 0.34, dirt=0.25, vary=0.02), "note": Look("#ffffff", 0.75, picture=_notes(), dirt=0.05, vary=0.02), "greens": Look("#ffffff", 0.28, picture=_greens(), dirt=0.1, vary=0.02)}


def _fridge_door(s, z0, z1, grip):
    s.profile(oblong(-30, 30, 58.6, 65.0, 1.5, 3), z0, z1, "door", "z", 0.18, 1)
    _pull(s, 25.0, (grip[0] + grip[1]) / 2, grip[1] - grip[0], 65.0, True, "handle", 0.85, 3.8)


def _stuck(s):
    """The notes and their magnets, on the upper door."""
    for n, (x, z, w, h, tilt) in enumerate(((-14, 146, 10.5, 14.5, -3), (3.5, 151, 10, 10, 4), (-8.5, 118, 21, 15, 2))):
        first = marks(s)
        s.box((x - w / 2, 65.0, z - h / 2), (x + w / 2, 65.12, z + h / 2), "note", 0, skip="-y", fit=(0, x - w / 2 - n * w, x - w / 2 + (3 - n) * w, 2, z - h / 2, z + h / 2), fine=2.2)
        s.lathe((x + 0.4, 65.0, z + h / 2 - 1.2), [(1.25, 0), (1.25, 0.55), (1.0, 0.75), (0, 0.8)], "plastic", 12, "y", tint=((0.45, 0.05, 0.04), (0.06, 0.16, 0.36), (0.55, 0.36, 0.04))[n])
        swing(s, first, tilt, (x, 65, z), "Y")


def fridge_shut(tex):
    """A tall fridge above a freezer, brushed steel, with what a family sticks on it."""
    s = Shape(212)
    s.box((-29.6, 2, 3.4), (29.6, 57.6, 189.6), "case", 0.35, 1, skip="-z-y", fine=0.5)
    s.box((-29.0, 57.5, 4.0), (29.0, 58.8, 189.4), "gap", 0, skip="-y", fine=0.2)
    s.box((-28.5, 6, 0), (28.5, 55, 3.6), "black", 0, skip="-z+z-y", fine=0.5)
    _fridge_door(s, 4.0, 69.4, (30, 60))
    _fridge_door(s, 70.2, 190.0, (82, 136))
    s.box((-29, 48, 189.5), (-19, 60, 191.4), "black", 0.4, 1, skip="-z")
    _stuck(s)
    return s, fridge_looks(tex), (1024, 1024)


def fridge_open(tex):
    """The same, wide open and lit, full of food."""
    s = Shape(213)
    r = random.Random(9)
    s.box((-29.6, 2, 3.4), (29.6, 57.6, 69.8), "case", 0.35, 1, skip="-z-y", fine=0.5)
    s.box((-29.0, 57.5, 4.0), (29.0, 58.8, 69.4), "gap", 0, skip="-y", fine=0.2)
    s.box((-28.5, 6, 0), (28.5, 55, 3.6), "black", 0, skip="-z+z-y", fine=0.5)
    _fridge_door(s, 4.0, 69.4, (30, 60))
    for x0, x1, a, b in ((-29.6, -29.0, -29.0, -26.5), (29.0, 29.6, 26.5, 29.0)):
        s.box((x0, 2, 69.8), (x1, 57.6, 189.6), "case", 0, skip="-y", fine=0.5)
        s.box((a, 2, 69.8), (b, 57.5, 187.0), "liner", 0.3, 1, skip="-y-z+z", fine=0.8)
    s.box((-29.6, 2, 189.0), (29.6, 57.6, 189.6), "case", 0, skip="-y", fine=0.4)
    s.box((-29.0, 2, 185.6), (29.0, 57.5, 189.0), "liner", 0.3, 1, skip="-y+z", fine=0.8)
    s.box((-26.6, 2, 69.7), (26.6, 57.5, 71.6), "liner", 0.3, 1, skip="-y-z", fine=0.8)
    s.box((-26.6, 2.0, 71.6), (26.6, 6.0, 185.7), "liner", 0, skip="-y-x+x-z+z", fine=0.8)
    s.box((-29, 48, 189.5), (-19, 60, 191.4), "black", 0.4, 1, skip="-z")
    s.box((-11, 24, 184.9), (11, 31, 185.8), "lamp", 0.2, 1, skip="+z", node="Glow")
    for x in (-13.2, 13.2):  # two drawers, frosted
        s.box((x - 12.8, 9, 72.4), (x + 12.8, 49, 90.4), "greens", 0.6, 2, skip="-y+z", fit=(0, x - 12.8, x + 12.8, 2, 72.4, 90.4), fine=1.2)
        s.box((x - 12.9, 48.6, 88.2), (x + 12.9, 50.6, 91.0), "liner", 0.5, 2)
    for z in (92.0, 113.0, 134.0, 157.0):
        s.box((-26.4, 6.5, z), (26.4, 46, z + 0.5), "clear", 0, node="Glass")
        s.box((-26.4, 45.8, z - 0.6), (26.4, 47.0, z + 1.0), "liner", 0.25, 1)
    pot(s, -12.5, 26, 92.6, 10.5, 10.5, True, 30, sides=18)
    for k, c in enumerate(((0.10, 0.30, 0.42), (0.50, 0.12, 0.08))):
        s.box((5.5 + k * 0.6, 14, 92.6 + k * 7.0), (24.5 + k * 0.4, 38 - k, 98.6 + k * 7.0), "plastic", 1.2, 2, tint=(0.55, 0.52, 0.44), fine=0.8)
        s.box((5.0 + k * 0.6, 13.5, 98.0 + k * 7.0), (25.0 + k * 0.4, 38.5 - k, 99.2 + k * 7.0), "plastic", 0.4, 1, tint=c, fine=0.8)
    s.box((-25, 16, 113.6), (-3, 40, 119.6), "paper", 0.6, 2, tint=(0.30, 0.33, 0.32), skip="+z")
    for i in range(5):
        for j in range(4):
            if (i, j) not in ((4, 3), (3, 3), (4, 2), (2, 3), (4, 0)):
                s.lathe((-22.4 + i * 4.2, 19.6 + j * 5.2, 117.2), [(2.1, 1.0), (2.15, 2.4), (1.6, 4.5), (0, 5.6)], "egg", 8, fine=0.7)
    s.box((-24.9, 16.1, 117.2), (-3.1, 39.9, 117.6), "paper", 0, tint=(0.24, 0.27, 0.26), skip="-z")
    plate(s, 13, 28, 113.5, 11.0, "china", 22)
    s.loft([[(13 + 7.8 * math.cos(a) * k, 28 + 7.8 * math.sin(a) * k, 114.4 + h) for a in [math.radians(20 + 290 * q / 11) for q in range(12)]] + [(13, 28, 114.4 + h)] for h, k in ((0, 1), (0.4, 1.03), (4.2, 1.03), (4.6, 0.98))], "cheese")
    for k, x in enumerate((-21, -11.5, -2)):
        tub(s, x, 38 - (k % 2) * 3, 134.6, 4.4, 8.6, (0.68, 0.68, 0.66), ((0.10, 0.30, 0.44), (0.55, 0.10, 0.14), (0.60, 0.42, 0.05))[k], 12)
        tub(s, x + 0.6, 26, 134.6, 4.4, 8.6, (0.68, 0.68, 0.66), ((0.55, 0.10, 0.14), (0.10, 0.30, 0.44), (0.10, 0.30, 0.44))[k], 10)
    for k in range(3):
        pack(s, 14.0 + 0.5 * k, 26 + k, 134.6 + k * 3.1, 19, 24, 3.0, (4, 13, 1)[k], (k - 1) * 5)
    jar(s, 7.5, 40, 134.6, 3.6, 9.5, (0.32, 0.03, 0.03), "pot", label=3, sides=10)
    jar(s, 20, 41, 134.6, 3.6, 10.5, (0.40, 0.42, 0.08), "pot", label=9, sides=10)
    s.scan(tex["lime"], (-19, 36, 157.6), 110, scale=0.95, fine=0.8)
    s.scan(tex["lemon"], (-11.5, 38, 157.6), 120, size=(8.4, 6.0, 6.0), yaw=30, fine=0.8)
    s.scan(tex["apple"], (-20, 26, 157.6), 130, scale=0.9, fine=0.8)
    s.scan(tex["apple"], (-10.5, 27, 157.6), 130, scale=0.85, yaw=110, fine=0.8)
    first = marks(s)
    bottle(s, 0, 0, 0, "bordeaux", (0.03, 0.05, 0.02), 7, (0.20, 0.02, 0.03), 10)
    swing(s, first, 90, (0, 0, 0), "X")
    for node, parts in s.parts.items():
        for o in parts[first.get(node, 0):]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((9, 12, 161.3))))
    pack(s, 20, 28, 157.6, 9.5, 14, 13, 14, 6)
    # The door, built shut and then opened.
    first = marks(s)
    _fridge_door(s, 70.2, 190.0, (82, 136))
    _stuck(s)
    s.box((-26.8, 55.8, 73), (26.8, 58.7, 187), "liner", 0.6, 1, skip="+y")
    for z, deep, high in ((76, 11, 10), (111, 9.5, 8), (146, 9.5, 8)):
        s.box((-26, 55.8 - deep, z), (26, 56, z + 0.9), "liner", 0.2, 1)
        s.box((-26, 55.8 - deep, z), (26, 56.6 - deep, z + high), "liner", 0.25, 1, fine=0.8)
        for x in (-26, 25.2):
            s.box((x, 55.8 - deep, z), (x + 0.8, 56, z + high), "liner", 0.2, 1, fine=0.8)
    carton(s, -20.5, 50.4, 76.9, 4, turn=180)
    carton(s, -11.5, 50.4, 76.9, 5, turn=176, cap=(0.5, 0.2, 0.03))
    bottle(s, -2.0, 50.4, 76.9, "water", (0.32, 0.44, 0.46), 4, (0.05, 0.2, 0.5), 9, scale=0.98)
    bottle(s, 8.0, 50.4, 76.9, "burgundy", (0.14, 0.15, 0.04), 1, (0.4, 0.3, 0.1), 9)
    bottle(s, 18.5, 50.4, 76.9, "beer", (0.10, 0.035, 0.008), 11, (0.4, 0.3, 0.1), 8)
    for x, rr, h, c, lab in ((-21, 3.4, 13, (0.45, 0.03, 0.02), 8), (-13, 3.0, 15, (0.55, 0.38, 0.03), 14), (-5, 3.6, 10.5, (0.50, 0.46, 0.34), 2), (4, 3.6, 10, (0.30, 0.12, 0.03), 13), (13, 3.3, 11.5, (0.10, 0.16, 0.05), 5), (21, 3.2, 9.5, (0.36, 0.04, 0.06), 0)):
        jar(s, x, 51.2, 111.9, rr, h, c, "pot", label=lab, sides=9, fine=0.8)
        if x < 8:
            tub(s, x * 0.9 + 1.5, 51.4, 146.9, 3.6, 6.5 + r.uniform(0, 2), (0.66, 0.66, 0.62), (r.uniform(0.05, 0.5), 0.18, r.uniform(0.05, 0.4)), 10)
    swing(s, first, 92, (-29.7, 61.5, 0))
    return s, {**fridge_looks(tex), **s.looks, "cheese": Look("#c99a35", 0.5, vary=0.08, dirt=0.15)}, (1024, 1024)


# ---------------------------------------------------------------- bathroom

CERAMIC = Look("#d6d6d2", 0.09, vary=0.015, dirt=0.18, smudge=0.05)


def bath_looks(tex=None):
    return {**things(), "ceramic": CERAMIC, "front": paint("#cbc8c1", 0.42, dirt=0.3), "shell": paint("#b9b7b2", 0.5, dirt=0.45), "seat": Look("#d3d3cf", 0.2, vary=0.015, dirt=0.2, smudge=0.06), "dark": Look("#17181a", 0.5, dirt=0.3), "sheet": steel("x", "#b8babc", 0.28, smudge=0.12, hair=0.5),
            **({"terry": cloth(tex["terry"], 26, "#ffffff", 0.97, 1.3, dirt=0.3)} if tex and "terry" in tex else {}), "pane": Look("#0b0b0c", 0.06, vary=0.02, smudge=0.10, dirt=0.05)}


def dee(half, y0, y1, z, r=4.0, n=8, square=0.86):
    """An outline that is straight at the back and round in front, as (x, y, z)."""
    yc = max(y0 + r + 0.5, y1 - half * 1.35)
    bow = lambda q: math.copysign(abs(q) ** square, q)
    out = [(half * bow(math.cos(math.pi * k / (2 * n))), yc + (y1 - yc) * bow(math.sin(math.pi * k / (2 * n))), z) for k in range(2 * n + 1)]
    return out + [(-half, y0 + r, z), (-half + r * 0.3, y0 + r * 0.3, z), (-half + r, y0, z), (half - r, y0, z), (half - r * 0.3, y0 + r * 0.3, z), (half, y0 + r, z)]


def toilet(tex):
    """A bowl with closed sides, its cistern behind, the lid down."""
    s = Shape(221)
    s.loft([dee(h, a, b, z, 3) for h, a, b, z in ((13.0, 1, 45, 0), (13.2, 1, 45.4, 0.6), (13.4, 1, 46, 8), (14.6, 1, 51, 20), (17.0, 1, 58.5, 31), (18.2, 1, 62.6, 37), (18.4, 1, 63.0, 39.2), (17.9, 1.4, 62.5, 40.0))], "ceramic")
    s.loft([dee(h, a, b, z, 3) for h, a, b, z in ((18.2, 17.5, 63.4, 40.3), (18.8, 17, 64.0, 40.9), (18.8, 17, 64.0, 41.9), (18.4, 17.4, 63.6, 42.3))], "seat")
    s.loft([dee(h, a, b, z, 3) for h, a, b, z in ((18.3, 17.2, 63.6, 42.6), (18.9, 16.6, 64.2, 43.0), (18.9, 16.6, 64.2, 43.9), (18.2, 17.2, 63.5, 44.8), (14.5, 21, 58, 45.3), (6, 30, 46, 45.5))], "seat")
    for x in (-7.5, 7.5):
        s.rod((x - 2, 17.6, 43.2), (x + 2, 17.6, 43.2), 1.0, "chrome", 10, 0.15)
    ring = lambda inset, z: [(x, y, z) for x, y in oblong(-18.6 + inset, 18.6 - inset, 0.6 + inset * 0.3, 15.8 - inset, 3.4, 4)]
    s.loft([ring(1.0, 39.5), ring(0.4, 41), ring(0.1, 55), ring(0, 76.5)], "ceramic")
    s.loft([ring(-0.3, 76.8), ring(-0.7, 77.2), ring(-0.7, 79.4), ring(-0.1, 80.2), ring(4.0, 80.6)], "ceramic")
    s.lathe((0, 8.2, 80.4), [(3.1, 0), (3.1, 0.5), (2.8, 0.7), (0, 0.75)], "chrome", 20)
    s.box((-0.12, 5.6, 81.0), (0.12, 10.8, 81.2), "gap", 0)
    s.pipe(bent([(-22, 0.4, 22), (-22, 4, 22), (-21.5, 6.5, 26), (-19, 7.5, 36), (-16.5, 8, 42)], 3), 0.55, "chrome", 8)
    s.lathe((-22, 0.2, 22), [(2.6, 0), (2.4, 0.5), (1.4, 1.0), (1.4, 3.4), (0, 3.4)], "chrome", 14, "y")
    return s, bath_looks(tex), (512, 512)


def basin_cabinet(tex):
    """Two drawers that hang on the wall under a basin of china, 80 wide."""
    s = Shape(222)
    s.box((-39.4, 0, 30), (39.4, 43.0, 80), "shell", 0, skip="-y+z", fine=0.5)
    s.box((-39.2, 42.6, 30.2), (39.2, 43.1, 79.8), "gap", 0, skip="-y-x+x-z+z", fine=0.2)
    for z0, z1 in ((30, 54.4), (55.8, 79.4)):
        _front(s, -39.4, 39.4, z0, z1, y=43.2)
    s.box((-39.2, 40.5, 54.4), (39.2, 43.6, 55.8), "dark", 0, skip="-y")
    ring = lambda x0, x1, y0, y1, z, q: [(x, y, z) for x, y in oblong(x0, x1, y0, y1, q, 4)]
    s.loft([ring(-40, 40, 0, 46, 80.0, 1.0), ring(-40.4, 40.4, 0, 46.6, 80.4, 1.2), ring(-40.4, 40.4, 0, 46.6, 83.0, 1.2), ring(-40, 40, 0.2, 46.2, 83.6, 1.2), ring(-28.4, 28.4, 12.2, 43.2, 83.5, 6), ring(-27.6, 27.6, 12.9, 42.5, 82.9, 6), ring(-25.5, 25.5, 14.5, 40.6, 76, 7), ring(-20, 20, 18, 37, 72.6, 8), ring(-5, 5, 23.5, 31, 71.8, 3.4), ring(-2.4, 2.4, 25, 29.6, 71.4, 2.2)], "ceramic", caps=False, fine=1.2)
    s.lathe((0, 27.3, 71.4), [(2.6, 0.2), (2.5, 0.55), (0.9, 0.7), (0, 0.75)], "chrome", 16)
    s.lathe((0, 6.8, 83.5), [(2.7, 0), (2.7, 0.4), (2.3, 0.7), (2.25, 11.0), (2.0, 12.0), (0, 12.2)], "chrome", 20, fine=1.6)
    s.loft([[(u, y, z + v) for u, v in oblong(-w, w, -t, t, t * 0.7, 2)] for y, z, w, t in ((7.5, 92.6, 1.7, 1.2), (14, 92.0, 1.6, 0.9), (19.6, 91.0, 1.55, 0.75))], "chrome", fine=1.6)
    s.loft([[(u, y, z + v) for u, v in oblong(-w, w, -0.35, 0.35, 0.25, 2)] for y, z, w in ((5.4, 96.2, 1.5), (9, 97.4, 1.3), (15, 99.4, 0.9))], "chrome", fine=1.6)
    # A cake of soap in its dish, a tube that nobody closed.
    s.loft([ring(26.5, 37.0, 4.0, 11.4, 83.6, 2.5), ring(26, 37.5, 3.6, 11.8, 84.4, 2.8), ring(26.4, 37.1, 4.0, 11.4, 84.6, 2.6), ring(27.6, 35.9, 5.0, 10.4, 84.1, 2.2)], "ceramic")
    s.cushion((28.4, 5.4, 84.1), (35.2, 10.0, 86.4), "plastic", 1.0, 0.2, 1.8, 2, tint=(0.62, 0.55, 0.42))
    return s, bath_looks(tex), (1024, 1024)


def bathtub(tex):
    """A tub of enamel in a plain apron, 170 along the wall, mixer and hand shower on its rim."""
    s = Shape(223)
    ring = lambda ix, iy, z, q, n=6: [(x, y, z) for x, y in oblong(-85 + ix, 85 - ix, iy, 75 - iy, q, n)]
    s.loft([ring(1.2, 0.4, 0, 1.5), ring(1.0, 0.4, 53.2, 1.5)], "ceramic", caps=False, fine=0.7)
    s.loft([ring(1.0, 0.4, 53.2, 1.5), ring(0.0, 0.0, 53.6, 2.0), ring(0.0, 0.0, 56.8, 2.0), ring(0.6, 0.5, 57.6, 2.2), ring(5.0, 5.6, 57.7, 12), ring(6.4, 7.0, 56.6, 13), ring(8.6, 8.6, 45, 15), ring(12.5, 11.0, 26, 17), ring(18, 14, 17.0, 18), ring(28, 20, 14.2, 16), ring(60, 33, 13.6, 4), ring(84, 36.8, 13.5, 0.5)], "ceramic", caps=False)
    s.lathe((-52, 37.5, 13.7), [(3.4, 0), (3.2, 0.4), (1.2, 0.5), (0, 0.55)], "chrome", 18)
    s.lathe((-73.4, 37.5, 44), [(3.9, -0.5), (3.8, 1.2), (3.3, 1.7), (0, 1.8)], "chrome", 20, "x", fine=1.4)
    s.box((-13, 0.8, 63.0), (13, 5.6, 67.6), "chrome", 1.8, 3, fine=1.6)  # the mixer on two feet
    for x in (-8, 8):
        s.lathe((x, 3.2, 57.6), [(2.6, 0), (2.4, 0.5), (1.3, 1.0), (1.3, 5.6)], "chrome", 14)
    s.lathe((13, 3.2, 65.3), [(2.3, 0), (2.3, 3.2), (1.9, 3.6), (0, 3.7)], "chrome", 16, "x", fine=1.4)
    s.lathe((-16.7, 3.2, 65.3), [(0, 0), (1.9, 0.1), (2.3, 0.5), (2.3, 3.7)], "chrome", 16, "x", fine=1.4)
    s.pipe(bent([(0, 5, 65), (0, 11, 64.6), (0, 15.4, 62.8), (0, 16.4, 60.0)], 3), 1.3, "chrome", 12, fine=1.4)
    s.pipe(bent([(6, 3.4, 63), (8, 4.6, 59.2), (20, 7, 58.6), (33, 4.6, 58.7), (43, 6.6, 58.8), (50, 5.0, 59.2)], 5), 0.62, "chrome", 8)
    s.loft([[(x, 5.0 + b * w, z + c * h) for b, c in ((1, 0), (0.7, 0.7), (0, 1), (-0.7, 0.7), (-1, 0), (-0.7, -0.7), (0, -1), (0.7, -0.7))] for x, z, w, h in ((49.5, 59.0, 0.9, 0.9), (56, 59.6, 1.2, 1.2), (64, 60.4, 1.5, 1.2), (67, 60.3, 4.0, 1.2), (71, 60.0, 5.2, 1.5), (75.5, 59.6, 3.6, 1.2))], "chrome", fine=1.4)
    return s, bath_looks(tex), (1024, 1024)


def shower_cabin(tex):
    """A tray with glass round it, the door in front; rain shower, hand shower and a mixer on the wall."""
    s = Shape(224)
    ring = lambda inset, z, q=2.0: [(x, y, z) for x, y in oblong(-45 + inset, 45 - inset, inset, 90 - inset, q, 3)]
    s.loft([ring(0, 0), ring(0, 5.2), ring(0.5, 5.8), ring(4.4, 5.8), ring(5.2, 5.2), ring(7.5, 3.6, 3), ring(38, 3.0, 5)], "tray")
    s.lathe((0, 45, 3.0), [(5.6, 0), (5.5, 0.5), (0, 0.7)], "chrome", 24)
    for x in (-44.6, 42.4):
        for y in (0, 87.8):
            s.box((x, y, 5.8), (x + 2.2, y + 2.0, 200), "chrome", 0.3, 1, skip="-z")
        s.box((x + 0.3, 2, 197.6), (x + 1.9, 87.8, 199.6), "chrome", 0.3, 1)
        s.box((x + 0.3, 2, 5.8), (x + 1.9, 87.8, 7.6), "chrome", 0.2, 1)
        s.box((x + 0.8, 1.5, 7), (x + 1.4, 88.2, 198), "clear", 0, node="Glass")
    s.box((-42.4, 88.0, 197.6), (42.4, 89.6, 199.6), "chrome", 0.3, 1)
    s.box((-42.4, 88.0, 5.8), (42.4, 89.6, 7.4), "chrome", 0.2, 1)
    s.box((-42.6, 88.5, 7), (-14.4, 89.1, 198), "clear", 0, node="Glass")
    s.box((-14.0, 88.5, 7.8), (42.2, 89.1, 197.2), "clear", 0, node="Glass")
    for z in (30, 170):
        s.box((40.4, 87.9, z), (43.2, 90.4, z + 7), "chrome", 0.4, 1)
    s.pipe([(-9.5, 89.2, 92), (-9.5, 92.8, 92), (-9.5, 92.8, 118), (-9.5, 89.2, 118)], 0.85, "chrome", 10)
    # On the wall.
    s.box((-13, 1.6, 104), (13, 6.0, 108.4), "chrome", 1.8, 3)
    for x, a in ((-16.6, 0), (13, 0)):
        s.lathe((x, 3.8, 106.2), [(0, 0), (2.0, 0.1), (2.35, 0.5), (2.35, 3.2), (2.0, 3.6), (0, 3.6)], "chrome", 16, "x")
    s.pipe(bent([(0, 3.4, 108), (0, 3.4, 160), (0, 3.4, 203), (0, 6.5, 210.5), (0, 14, 212.5), (0, 36, 212.5)], 3), 1.05, "chrome", 10)
    s.lathe((0, 38, 208.4), [(0, 0), (12.2, 0.0), (12.4, 0.3), (12.2, 0.7), (3.0, 1.6), (1.3, 3.0), (1.2, 4.2)], "chrome", 32)
    s.box((-2.0, 1.2, 171), (2.0, 6.8, 175), "chrome", 0.8, 2)
    s.rod((0, 6.4, 170), (0, 10.4, 180.5), 1.15, "chrome", 12, 0.2)
    s.lathe((0, 0, 0), [(0, 0), (4.6, 0.0), (4.8, 0.5), (4.4, 1.6), (1.6, 2.6), (0, 2.8)], "chrome", 24, turn=mathutils.Matrix.Translation((0, 14.6, 180.4)) @ mathutils.Matrix.Rotation(math.radians(28), 4, "X"))
    s.pipe(bent([(0, 6.0, 169.5), (3.5, 6.5, 150), (9, 6.8, 118), (8, 6.4, 88), (3, 5.6, 82), (0.5, 4.6, 92), (0, 4.0, 104)], 4), 0.62, "chrome", 8)
    s.box((-40, 0.2, 118), (-22, 11, 118.8), "sheet", 0.3, 1)
    for x, q, h, c in ((-36.5, 3.0, 19, (0.05, 0.16, 0.20)), (-29.6, 3.2, 16.5, (0.62, 0.60, 0.52)), (-24.6, 1.9, 14, (0.48, 0.16, 0.10))):
        s.lathe((x, 6, 118.8), [(0, 0.1), (q - 0.3, 0), (q, 0.4), (q, h * 0.78), (q * 0.5, h * 0.84), (q * 0.5, h), (0, h)], "plastic", 14, tint=c)
    return s, {**bath_looks(tex), "tray": Look("#c9c9c5", 0.32, vary=0.03, dirt=0.35, smudge=0.12, grit=0.2)}, (1024, 1024)


def mirror_cabinet(tex):
    """Two mirror doors, a strip of light above them, a ledge of glass below."""
    s = Shape(225)
    s.box((-39.6, 0, -33), (39.6, 12.4, 33), "shell", 0.2, 1, skip="-y")
    s.box((-39.2, 12.3, -32.8), (39.2, 12.7, 32.8), "gap", 0, skip="-y", fine=0.3)
    for x0, x1 in ((-39.8, -0.15), (0.15, 39.8)):
        s.box((x0, 12.7, -33.2), (x1, 13.4, 33.2), "shell", 0, skip="+y", fine=0.4)
        s.box((x0, 13.4, -33.2), (x1, 14.0, 33.2), "mirror", 0.35, 1, skip="-y", node="Mirror")
    s.box((-39.6, 1, 33.4), (39.6, 11.0, 35.2), "sheet", 0.3, 1, grain="x")
    s.box((-37, 10.8, 33.6), (37, 12.2, 35.0), "lamp", 0.3, 1, skip="-y", node="Glow")
    return s, bath_looks(tex), (512, 512)


def _towel_over(s, x0, x1, y, z, front, back, tint, r=1.3, thick=0.9, seed=1, steps=16, material="terry", waves=1.0):
    """A towel over a bar: it hangs `front` cm towards the room and `back` cm behind."""
    q = random.Random(seed)
    a, b = q.uniform(0, 6), q.uniform(0, 6)
    rings = []
    for k in range(steps + 1):
        x = x0 + (x1 - x0) * k / steps
        lean = waves * (0.55 * math.sin(k * 0.9 + a) + 0.3 * math.sin(k * 1.9 + b))
        low = 0.5 * math.sin(k * 0.35 + a) + 0.012 * front * math.sin(k * 0.21 + b)
        o, i = r + thick, r
        rings.append([(x, y + u, z + v) for u, v in ((o + 0.5 + lean, -front + low), (o + 0.25 + lean * 0.8, -front * 0.6), (o + 0.1 + lean * 0.4, -front * 0.25), (o, -1.2), (o * 0.75, o * 0.62), (0, o), (-o * 0.75, o * 0.62), (-o, -1.2), (-o - 0.15, -back * 0.5), (-o - 0.1 + lean * 0.3, -back),
                                                     (-i - 0.1 + lean * 0.3, -back), (-i - 0.1, -back * 0.5), (-i, -1.2), (-i * 0.7, i * 0.6), (0, i), (i * 0.7, i * 0.6), (i, -1.2), (i + 0.1 + lean * 0.4, -front * 0.25), (i + 0.2 + lean * 0.8, -front * 0.6), (i + 0.4 + lean, -front + low))])
    s.loft(rings, material, grain="z", tint=tint)


def towel_rail(tex):
    """A radiator like a ladder, two towels over its rungs."""
    s = Shape(226)
    for x in (-24, 24):
        s.rod((x, 6.5, -60), (x, 6.5, 60), 1.5, "white", 14, 0.4)
        for z in (-50, 50):
            s.rod((x, 0, z), (x, 6, z), 1.0, "white", 10, 0)
            s.lathe((x, 0, z), [(2.2, 0), (2.1, 0.8), (1.0, 1.1)], "white", 14, "y")
    for z in (-56, -51.5, -47, -42.5, -30, -25.5, -21, -16.5, -4, 0.5, 5, 9.5, 22, 26.5, 31, 35.5, 48, 52.5, 57):
        s.rod((-24, 7.2, z), (24, 7.2, z), 1.0, "white", 10, 0, fine=0.8)
    _towel_over(s, -20.5, 13, 7.2, 35.5, 56, 34, (0.52, 0.60, 0.60), 1.15, 1.0, 3)
    _towel_over(s, -8, 20, 7.2, -16.5, 34, 30, (0.68, 0.64, 0.57), 1.15, 0.9, 8)
    s.lathe((24, 6.5, -64), [(0, 0), (1.8, 0.1), (1.9, 0.6), (1.7, 4.4), (0, 4.4)], "chrome", 14)
    return s, {**bath_looks(tex), "white": paint("#d0d0cc", 0.28, dirt=0.3)}, (1024, 1024)


def washing_machine(tex):
    """A front loader that still has 38 minutes to go."""
    s = Shape(227)
    s.box((-29.8, 0.5, 1.6), (29.8, 57.5, 82.6), "case", 0.5, 2, skip="-z-y")
    s.box((-29.9, 0.3, 82.8), (29.9, 58.6, 85), "case", 0.6, 2, skip="-y")
    s.box((-29.6, 57.4, 71.6), (29.6, 58.7, 82.5), "panel", 0.4, 1)
    s.box((-29.6, 57.4, 2.2), (29.6, 58.2, 71.2), "case", 0.4, 1)
    s.box((-28.6, 58.5, 73.2), (-11.6, 59.3, 81.2), "case", 0.5, 2)
    s.box((-26.5, 59.2, 73.6), (-13.7, 59.5, 74.6), "dark", 0)
    s.lathe((-2.5, 58.6, 77.1), [(3.7, 0), (3.6, 0.5), (3.0, 0.8), (2.8, 2.6), (2.5, 2.9), (0, 2.9)], "chrome", 24, "y", fine=1.5)
    s.box((5.5, 58.6, 74.0), (27.5, 58.95, 80.4), "pane", 0.15)
    s.box((7, 58.9, 75.2), (16, 59.0, 79.2), "clock", 0, node="Glow", skip="-y-x+x-z+z", fit=(0, 7, 16, 2, 75.2, 79.2))
    s.pictures = {"Glow": {"emissive": _clock_picture("0:38", "#eaf0ff", (256, 112))}}
    c = (0, 58.2, 40.5)
    s.lathe(c, [(23.4, 0), (23.2, 1.2), (22.4, 1.9), (20.0, 2.4), (17.6, 2.2), (16.6, 1.2), (16.2, 0.2)], "door", 40, "y", fine=1.2)
    wash = Image.new("RGB", (384, 384), "#0d0e10")
    d = ImageDraw.Draw(wash)
    q = random.Random(4)
    for _ in range(34):
        a, b = q.uniform(0, 6.28), q.uniform(20, 150)
        x, y, w = 192 + b * math.cos(a), 230 + b * 0.7 * math.sin(a), q.uniform(24, 60)
        d.ellipse((x - w, y - w * 0.5, x + w, y + w * 0.5), fill=q.choice(("#4a5560", "#6b6f70", "#5a3038", "#2f4a5e", "#7d776a", "#3d4a40")))
    wash = Image.composite(wash.filter(ImageFilter.GaussianBlur(5)), Image.new("RGB", wash.size, "#08090a"), Image.radial_gradient("L").resize(wash.size).point(lambda v: max(0, min(255, int(300 - v * 1.7)))))
    s.lathe(c, [(16.8, 0.3), (15.4, 1.2), (12.0, 1.7), (7.0, 1.5), (0, 1.3)], "drum", 32, "y", fit=(0, -17, 17, 2, 23.5, 57.5), fine=1.2)
    s.box((19.0, 59.9, 36.0), (22.6, 61.6, 45), "door", 0.6, 2)
    s.box((14.5, 58.1, 5), (26.5, 58.5, 13), "case", 0.3)
    for x in (-24, 24):
        for y in (8, 50):
            s.lathe((x, y, 0), [(2.2, 0), (2.2, 1.0), (1.0, 1.2), (1.0, 2.2)], "dark", 10)
    return s, {**bath_looks(tex), "case": paint("#d2d4d4", 0.3, dirt=0.25, grit=0), "panel": paint("#c3c6c7", 0.32, grit=0), "door": Look("#8d9093", 0.24, 0.9, vary=0.03, dirt=0.25, smudge=0.12), "drum": Look("#ffffff", 0.05, picture=keep("wash", wash), dirt=0, smudge=0.06, vary=0.02)}, (1024, 1024)


def laundry_basket(tex):
    """A tall wicker basket, clothes over its rim."""
    s = Shape(228)
    colour, height = wicker(22, 9)
    ring = lambda k, z: [(x, y, z) for x, y in oblong(-21 * k, 21 * k, -16.5 * k, 16.5 * k, 7 * k, 4)]
    s.loft([ring(0.84, 0), ring(0.86, 1.5), ring(0.93, 28), ring(1.0, 55)], "wicker", caps=False, follow=True, fine=1.1)
    s.loft([ring(0.96, 55), ring(0.80, 6), ring(0.4, 5.5)], "wicker", caps=False, follow=True, fine=0.5)
    s.pipe([(x, y, 55.2) for x, y, _ in ring(0.985, 0)] + [ring(0.985, 0)[0][:2] + (55.2,)], 1.15, "band", 8)
    s.pipe([(x, y, 1.2) for x, y, _ in ring(0.86, 0)] + [ring(0.86, 0)[0][:2] + (1.2,)], 1.0, "band", 6)
    balls = [s.lathe((x, y, z), [(0, -9), (q * 0.8, -6), (q, 0), (q * 0.75, q * 0.55), (0, q * 0.8)], "nothing", 12) for x, y, z, q in ((-6, 2, 48, 11), (8, -3, 47, 10), (4, 7, 45, 8))]
    rim = s.loft([ring(0.98, 40), ring(0.985, 56.2), ring(0.93, 56.2), ring(0.93, 40)], "nothing", caps=False)
    s.drape(52, 44, 1.9, (-5, 3, 63), [*balls, rim], "cotton", frames=46, turn=28, tris=1100, thick=0.35, bend=0.12, weight=0.2, tint=(0.36, 0.45, 0.55), fold=lambda u, v, w: (u * 0.86 + 1.6 * math.sin(v * 0.4), v * 0.86 + 1.4 * math.sin(u * 0.37), 2.2 * math.sin(u * 0.3) * math.cos(v * 0.27)), soft=3)
    _towel_over(s, 1.5, 15.5, 16.3, 54.6, 23, 15, (0.70, 0.66, 0.58), 1.6, 0.8, 4, 12, "cotton", 1.0)
    s.forget(*balls, rim)
    return s, {**bath_looks(tex), "wicker": Look("#c9a878", 0.75, picture=colour, picture_cm=42, relief=height, deep=0.45, dirt=0.5, vary=0.06), "band": Look("#a07a4c", 0.7, vary=0.15, dirt=0.4, grit=0.8), "cotton": cloth(tex["cotton"], 24, "#ffffff", 0.95)}, (1024, 1024)


def bath_mat(tex):
    """A thick mat in soft ribs with a flat hem, one corner turned up a little."""
    s = Shape(229)
    r = random.Random(3)
    up = lambda x, y: 3.2 * max(0.0, (x + y * 1.1 - 50) / 17) ** 1.7 + 0.35 * max(0.0, math.sin(x * 0.09 + y * 0.05 + 1))
    ribs, across = 19, 10
    rows = [[(-41.5 + 83 * i / across, -25.6, 0.05 + up(-41.5 + 83 * i / across, -25.6)) for i in range(across + 1)]]
    for j in range(ribs * 2 + 1):
        y = -24.4 + 48.8 * j / (ribs * 2)
        high = 0.75 if j % 2 == 0 else 2.15
        row = []
        for i in range(across + 1):
            x = -41.5 + 83 * i / across + 0.35 * math.sin(y * 0.4 + 1)
            edge = i in (0, across)
            row.append((x, y + 0.25 * math.sin(x * 0.13 + 1), (0.1 if edge else high * r.uniform(0.92, 1.06)) + up(x, y)))
        rows.append(row)
    rows.append([(-41.5 + 83 * i / across, 25.6, 0.05 + up(-41.5 + 83 * i / across, 25.6)) for i in range(across + 1)])
    s.grid(rows, "terry", tint=(0.20, 0.27, 0.31))
    s.grid([[(x, y, max(0.0, up(x, y) - 0.05)) for x in (-41.5, -20, 0, 14, 28, 41.5)] for y in (-25.6, -8, 8, 25.6)], "terry", tint=(0.14, 0.18, 0.2), fine=0.2)
    return s, {**bath_looks(tex), "terry": cloth(tex["terry"], 18, "#ffffff", 0.98, 2.2, dirt=0.3)}, (1024, 512)

def _folded(s, x, y, z, w, d, h, tint, seed=1, material="terry", turn=0.0):
    """A towel folded in three: its folds look towards the room."""
    q = random.Random(seed)
    first = marks(s)
    for k in range(2):
        a, b = z + h * k / 2, z + h * (k + 1) / 2 + 0.1
        o = q.uniform(-0.4, 0.4)
        s.cushion((x - w / 2 + o, y - d / 2, a), (x + w / 2 + o, y + d / 2 + q.uniform(-0.5, 0.4), b), material, h * 0.23, 0.25 if k else 0.0, h * 0.4, 2, tint=tint)
    if turn:
        swing(s, first, turn, (x, y, z))


def towel_stack(tex):
    """Five folded towels, not quite in line."""
    s = Shape(230)
    z = 0
    for k, (w, d, h, tint) in enumerate(((40, 27, 5.4, (0.46, 0.54, 0.54)), (39, 27, 5.2, (0.68, 0.65, 0.58)), (39.5, 26, 5.0, (0.68, 0.65, 0.58)), (30, 21, 4.0, (0.46, 0.54, 0.54)), (29, 21, 3.8, (0.70, 0.69, 0.66)))):
        _folded(s, (-1) ** k * 0.6, 0.4 * (k % 3), z, w, d, h, tint, k + 1, turn=(-2, 1.5, 3, -4, 2)[k])
        z += h
    return s, bath_looks(tex), (512, 512)


def toilet_paper(tex):
    """A roll on its holder, one sheet hanging."""
    s = Shape(231)
    s.lathe((-8.2, 0, 4), [(2.5, 0), (2.4, 0.8), (1.0, 1.1), (0.75, 1.4), (0.75, 6.0)], "chrome", 16, "y")
    s.pipe(bent([(-8.2, 5.4, 4), (-8.2, 7.0, 3.6), (-7.2, 7.6, 2.0), (-6.0, 7.6, 1.4), (6.6, 7.6, 1.4)], 3), 0.62, "chrome", 8)
    s.lathe((5.4, 7.6, 1.4), [(0.65, 0), (0.95, 0.2), (0.95, 1.0), (0, 1.1)], "chrome", 10, "x")
    s.lathe((-5.0, 7.6, 0.0), [(2.1, 0), (5.3, 0), (5.5, 0.2), (5.5, 9.6), (5.3, 9.8), (2.1, 9.8), (2.1, 0)], "tissue", 28, "x")
    rings = [[(-4.9, y, z), (4.7, y, z), (4.7, y + 0.12, z), (-4.9, y + 0.12, z)] for y, z in ((12.9, 1.6), (13.06, 0), (13.02, -4), (12.8, -8.2), (12.95, -11.4))]
    s.loft(rings, "tissue")
    return s, {**bath_looks(tex), "tissue": Look("#d9d7d1", 0.95, relief=_quilt(), picture_cm=2.4, deep=0.08, dirt=0.35, vary=0.03)}, (256, 256)


def bottles_bath(tex):
    """Shampoo, soap with a pump, a tube on its cap, a small jar."""
    s = Shape(232)
    def flask(x, y, w, d, h, tint, cap, capped, cell):
        rings = [[(x + u * k, y + v * k, z) for u, v in oblong(-w, w, -d, d, d * 0.8, 3)] for z, k in ((0, 0.92), (0.5, 1.0), (h * 0.72, 1.0), (h * 0.80, 0.86), (h * 0.84, 0.5))]
        s.loft(rings, "plastic", tint=tint)
        s.lathe((x, y, 0), [(d * 0.55, h * 0.83), (d * 0.62, h * 0.85), (d * 0.62, capped), (d * 0.5, capped + 0.3), (0, capped + 0.3)], "plastic", 14, tint=cap)
        c, row = cell % 8, cell // 8
        ww, z0, hh = w * 1.5, h * 0.12, h * 0.52
        s.box((x - ww / 2, y + d - 0.02, z0), (x + ww / 2, y + d + 0.05, z0 + hh), "pack", 0, skip="-y", fit=(0, x - ww / 2 - c * ww, x - ww / 2 + (8 - c) * ww, 2, z0 - (1 - row) * hh, z0 + (1 + row) * hh), fine=1.6)
    flask(-9.5, 0.5, 3.4, 2.1, 22, (0.05, 0.17, 0.20), (0.62, 0.62, 0.60), 21.5, 12)
    flask(-1.2, -1.0, 3.1, 2.2, 19, (0.64, 0.62, 0.55), (0.06, 0.06, 0.07), 18.6, 6)
    flask(12.2, -0.4, 2.7, 1.9, 17.5, (0.46, 0.17, 0.12), (0.60, 0.58, 0.54), 17.4, 9)
    s.lathe((5.6, 2.2, 0), [(0, 0.1), (3.2, 0), (3.5, 0.5), (3.5, 10.6), (3.0, 11.6), (1.4, 12.2), (1.4, 13.2)], "jar", 20, tint=(0.24, 0.10, 0.03))  # soap with a pump
    s.lathe((5.6, 2.2, 13.1), [(1.6, 0), (1.6, 1.4), (0.5, 1.6), (0.5, 3.6), (1.3, 3.8), (1.3, 5.0), (0, 5.2)], "black", 14)
    s.box((5.1, 2.2, 17.2), (6.1, 6.6, 18.0), "black", 0.25)
    s.lathe((-4.2, 5.8, 0), [(0, 0.1), (2.9, 0), (3.1, 0.4), (3.1, 2.8), (3.3, 2.9), (3.3, 4.4), (3.0, 4.7), (0, 4.7)], "plastic", 20, tint=(0.66, 0.64, 0.58))
    return s, bath_looks(tex), (512, 512)


def toothbrush_cup(tex):
    """A cup with two brushes and a tube."""
    s = Shape(233)
    s.lathe((0, 0, 0), [(0, 0.3), (3.3, 0.2), (3.6, 0.0), (3.8, 0.6), (4.0, 9.8), (3.85, 10.1), (3.6, 9.8), (3.4, 1.2), (0, 1.0)], "glaze", 22, tint=(0.62, 0.63, 0.60))
    for a, b, tint, up in (((-1.6, 1.4, 1.2), (3.6, -1.8, 18.6), (0.06, 0.32, 0.40), -0.8), ((1.8, 0.6, 1.2), (-3.9, 1.0, 18.2), (0.55, 0.14, 0.16), 1.0)):
        a, b = V(a), V(b)
        d = (b - a).normalized()
        s.pipe([a, a + d * 7, a + d * 12, a + d * 14.5, b + d * 0.8], [0.62, 0.68, 0.38, 0.42, 0.5], "plastic", 8, tint=tint)
        side = V((0, 1, 0)) - d * d.y
        for k in range(5):
            p = b - d * (0.2 + k * 0.55)
            s.rod(p, p + side * 1.25, 0.32, "plastic", 5, 0, tint=(0.70, 0.71, 0.70) if k % 2 else (0.25, 0.45, 0.6))
    first = marks(s)
    s.loft([[(u * w, v * t, z) for u, v in ((1, 0), (0.7, 0.8), (0, 1), (-0.7, 0.8), (-1, 0), (-0.7, -0.8), (0, -1), (0.7, -0.8))] for z, w, t in ((0, 1.2, 1.2), (2.6, 1.25, 1.25), (2.7, 1.7, 1.6), (4.4, 1.85, 1.6), (9, 2.0, 1.0), (13.6, 2.05, 0.25), (14.6, 2.05, 0.15))], "pack", fit=(0, -2.2 - 4 * 4.4, -2.2 + 4 * 4.4, 2, -14.6, 14.6))
    swing(s, first, 14, (0, 0, 0), "Y")
    for parts in s.parts.values():
        for o in parts[first.get("", 0):]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((-1.2, -1.6, 1.2))))
    return s, bath_looks(tex), (256, 256)


# ---------------------------------------------------------------- behind the bar


def _flask(s, x, y, z, kind, tint, label, cap, sides=8, scale=1.0, level=None, fine=1.0):
    """A bottle with few faces, for shelves full of them. Returns its radius."""
    body, high, (l0, l1) = BOTTLES[kind]
    k = scale
    thin = [body[0], body[2], body[3], body[4], body[-1]]
    thin = [(r * k, h * k) for r, h in thin]
    wet, dry = _filled(thin, level) if level else (thin, None)
    s.lathe((x, y, z), wet, "glass", sides, tint=tint, fine=fine)
    if dry:
        s.lathe((x, y, z), dry, "glass", sides, tint=EMPTY, fine=fine)
    r, h = body[-1][0] * k + 0.12, body[-1][1] * k
    s.lathe((x, y, z), [(r, h - 0.6), (r, high * k), (0, high * k)], "cap", max(6, sides - 2), tint=cap, fine=fine)
    if label is not None:
        _band(s, x, y, z + l0 * k, z + l1 * k, body[2][0] * k, label, steps=max(3, sides // 2), fine=fine * 1.8)
    return body[2][0] * k


def _warm_panel(rows, size=(256, 1024)):
    """Frosted glass that is lit from the shelf under each compartment: heights from 0 to 1."""
    a = numpy.zeros((size[1], size[0]), numpy.float32)
    y = 1 - (numpy.arange(size[1]) + 0.5) / size[1]
    for lo, hi in rows:
        inside = (y >= lo) & (y <= hi)
        t = (y[inside] - lo) / (hi - lo)
        a[inside] = (0.16 + 0.84 * numpy.exp(-t * 2.6) + 0.25 * numpy.exp(-(1 - t) * 7))[:, None]
    x = numpy.abs((numpy.arange(size[0]) + 0.5) / size[0] * 2 - 1)
    a *= (1 - 0.35 * x ** 6)[None, :]
    return Image.fromarray((numpy.clip(a, 0, 1)[:, :, None] * numpy.array([255, 250, 244])).astype(numpy.uint8))


def bar_back(tex):
    """The wall behind a bar: cupboards of dark wood, above them bottles before a panel of warm light."""
    s = Shape(161)
    s.box((-100, 0, 0), (100, 40, 8), "dark", 0, skip="-z+z-y")
    s.box((-100, 0, 8), (100, 43, 90), "wood", 0, skip="-y+z", grain="z", fine=0.8)
    for k in range(4):
        x = -99.6 + k * 49.8
        s.box((x + 0.2, 43, 9), (x + 49.6, 45, 88.6), "wood", 0.3, 1, grain="z", tint=(1 + 0.05 * math.sin(k * 2.1),) * 3)
        s.box((x + 6.5, 44.9, 16), (x + 43.3, 45.35, 81.6), "deep", 0.1, 1, grain="z")
        side = x + (45.6 if k % 2 == 0 else 4.2)
        _pull(s, side, 66, 16, 45.0, True, "brass", 0.45, 2.6)
    s.box((-100, 0, 90), (100, 47, 94), "wood", 0.5, 2, grain="x", skip="-y", fine=1.2)
    for x in (-100, 96.5):
        s.box((x, 0, 94), (x + 3.5, 32, 236), "wood", 0.3, 1, skip="-y-z")
    s.box((-100, 0, 236), (100, 34, 241), "wood", 0.5, 2, grain="x", skip="-y")
    levels = (94.0, 131.0, 168.0, 203.0)
    for z in levels[1:]:
        s.box((-96.5, 3, z - 3.2), (96.5, 30, z), "wood", 0.25, 1, grain="x", skip="-y-x+x")
        s.box((-96.5, 30, z - 3.0), (96.5, 30.5, z - 0.2), "brass", 0, skip="-y")
    s.box((-96.5, 1.5, 94), (96.5, 3, 236), "panel", 0, node="Glow", skip="-y-x+x-z+z", fit=(0, -96.5, 96.5, 2, 94, 236))
    s.pictures = {"Glow": {"emissive": _warm_panel([((a - 94) / 142, (b - 94) / 142) for a, b in ((94, 127.8), (131, 164.8), (168, 199.8), (203, 236))])}}
    stock = spirits(17, 8)
    r = random.Random(17)
    for n, z in enumerate(levels):
        x = -92.0 + r.uniform(0, 3)
        while x < 90:
            b = next(stock)
            radius = BOTTLES[b["kind"]][0][2][0] * b["scale"]
            if x + 2 * radius > 95:
                break
            if r.random() < 0.13:
                x += r.uniform(7, 14)  # a gap where one is in use
                continue
            _flask(s, x + radius, 17 + r.uniform(-2.5, 3), z, b["kind"], b["tint"], b["label"], b["cap"], 8, b["scale"], b["level"])
            x += 2 * radius + r.uniform(0.5, 1.8)
    wood = dict(across=True, dirt=0.4)
    return s, {**bottle_looks(), "wood": stuff(tex["wood"], 110, "#c9bab0", 0.34, 0.6, **wood), "deep": stuff(tex["wood"], 110, "#a8998f", 0.38, 0.6, **wood), "dark": Look("#19181a", 0.6, dirt=0.4), "brass": BRASS}, (2048, 2048)


def bar_fridge(tex):
    """A cooler for bottles under the back bar: two doors of glass, light inside."""
    s = Shape(162)
    s.box((-45, 2, 0), (45, 50, 11), "black", 0.2, 1, skip="-z-y")
    for k in range(9):
        s.box((-40, 49.6, 2.2 + k * 0.95), (40, 50.4, 2.7 + k * 0.95), "gap", 0, skip="-y", fine=0.4)
    for x0, x1 in ((-45, -42.6), (42.6, 45)):
        s.box((x0, 0, 11), (x1, 49, 87), "case", 0.2, 1, skip="-y")
    s.box((-45, 0, 85), (45, 50, 88), "case", 0.4, 2, skip="-y")
    s.box((-42.6, 0, 11), (42.6, 49, 13.4), "liner", 0, skip="-y-z-x+x")
    s.box((-42.6, 0.5, 13.4), (42.6, 2, 85), "liner", 0, skip="-y-z-x+x+z")
    s.box((-42.6, 3, 83.6), (42.6, 46, 85), "liner", 0, skip="+z-x+x", fine=0.6)
    s.box((-41, 44.6, 82.6), (41, 46.0, 83.8), "lamp", 0, node="Glow", skip="+z")
    for z in (38, 61):
        s.box((-42.6, 4, z), (42.6, 44, z + 0.6), "wire", 0, skip="-x+x")
    r = random.Random(6)
    drinks = [("beer", (0.045, 0.014, 0.004), 0.98), ("beer", (0.012, 0.038, 0.012), 1.0), ("beer", (0.30, 0.24, 0.10), 0.96), ("water", (0.30, 0.37, 0.38), 0.78), ("beer", (0.045, 0.014, 0.004), 0.98), ("gin", (0.30, 0.10, 0.02), 0.62)]
    for row, z in enumerate((13.5, 38.7, 61.7)):
        for k in range(11):
            kind, tint, scale = drinks[(k // 2 + row * 2) % len(drinks)]
            if kind == "gin":
                scale = 0.74
            for y in (39, 30):
                if r.random() < 0.93:
                    _flask(s, -37.5 + k * 7.5 + r.uniform(-0.3, 0.3), y, z, kind, tint, (k // 2 + row * 2) % 6 + 3, ((0.5, 0.36, 0.1), (0.35, 0.05, 0.04), (0.5, 0.5, 0.5))[(k // 2 + row) % 3], 8 if y == 39 else 6, scale * 0.92, fine=1.0 if y == 39 else 0.5)
    for x0, x1, grip in ((-44.8, -0.2, -5.2), (0.2, 44.8, 5.2)):
        for a, b in (((x0, 12.0), (x1, 16.0)), ((x0, 81.0), (x1, 85.0))):
            s.box((a[0], 49.2, a[1]), (b[0], 52.2, b[1]), "case", 0.25, 1)
        for a, b in ((x0, x0 + 4), (x1 - 4, x1)):
            s.box((a, 49.2, 16), (b, 52.2, 81), "case", 0.25, 1, skip="-z+z")
        s.box((x0 + 4, 50.4, 16), (x1 - 4, 51.0, 81), "clear", 0, node="Glass", skip="-x+x-z+z")
        _pull(s, grip + math.copysign(0, grip), 60, 22, 52.1, True, "steel", 0.6, 3.0)
    return s, {**bottle_looks(), "black": BLACK, "gap": GAP, "case": Look("#232426", 0.42, vary=0.05, dirt=0.25, smudge=0.12), "liner": Look("#a9acad", 0.35, 0.7, dirt=0.35), "wire": steel("x", rough=0.3), "steel": steel("z", rough=0.26)}, (1024, 1024)


def beer_tap(tex):
    """A column of chrome with three taps over a grid that catches the drops."""
    s = Shape(163)
    s.cushion((-21, -4, 0), (21, 17, 2.4), "tray", 0.7, 0.0, 1.8, 2)
    for k in range(17):
        s.box((-19 + k * 2.3, -2.5, 2.4), (-17.9 + k * 2.3, 15.5, 2.9), "chrome", 0.1, skip="-z", fine=0.7)
    s.lathe((0, -8, 0), [(6.6, 0), (6.6, 0.8), (6.0, 1.3), (4.3, 2.0), (4.1, 3.0), (4.1, 27)], "chrome", 28, fine=1.3)
    s.loft([[(x, -8 + b * 4.3, 31.5 + c * 4.6) for b, c in ((1, 0), (0.87, 0.5), (0.5, 0.87), (0, 1), (-0.5, 0.87), (-0.87, 0.5), (-1, 0), (-0.87, -0.5), (-0.5, -0.87), (0, -1), (0.5, -0.87), (0.87, -0.5))] for x in (-20, -19.4, 19.4, 20)], "chrome", fine=1.3)
    for n, x in enumerate((-13.5, 0, 13.5)):
        s.lathe((x, -4.2, 31.5), [(2.3, 0), (2.3, 0.7), (1.35, 1.0), (1.35, 5.2)], "chrome", 16, "y", fine=1.2)
        s.lathe((x, 2.0, 28.2), [(1.5, 6.2), (1.7, 5.6), (1.75, 2.6), (1.2, 1.6)], "chrome", 16, fine=1.2)
        s.pipe(bent([(x, 2.2, 30), (x, 3.0, 26.5), (x, 4.3, 24.2), (x, 4.6, 20.6)], 3), 0.75, "chrome", 10, fine=1.2)
        s.lathe((x, 2.0, 34.0), [(0.7, 0), (0.7, 1.6), (1.5, 2.2), (1.75, 5.0), (2.0, 13.5), (1.8, 14.6), (0, 14.9)], "grip", 16, tint=((0.05, 0.05, 0.055), (0.35, 0.05, 0.04), (0.42, 0.26, 0.05))[n], fine=1.3)
        s.lathe((x, 0, 31.5), [(2.7, 0), (2.7, 0.5), (2.3, 0.7), (0, 0.72)], "badge", 20, "y", tint=((0.5, 0.42, 0.25), (0.6, 0.58, 0.5), (0.12, 0.2, 0.14))[n], turn=mathutils.Matrix.Translation((0, 6.0 - 4.2 - 3.4, 0)) if False else None)
    s.pipe([(x, 5.0, 2.95) for x in (-1.0, 1.0)], 0.3, "wet", 6)
    return s, {"chrome": Look("#c6c8ca", 0.12, 1.0, vary=0.02, smudge=0.16, dirt=0.3), "tray": steel("x", rough=0.3, dirt=0.4), "grip": Look("#ffffff", 0.22, vary=0.02, dirt=0.15, smudge=0.08), "badge": Look("#ffffff", 0.35, vary=0.02), "wet": Look("#b8902a", 0.06)}, (512, 512)


def _stem(s, x, y, z, down=True, high=20.0, bowl=4.0, sides=10):
    """A wine glass with few faces; `down` hangs it by its foot."""
    k, f = bowl / 4.1, -1 if down else 1
    out = [(0, 0), (3.6 * k, 0.1), (3.4 * k, 0.4), (0.4, 1.0), (0.4, high * 0.42), (2.6 * k, high * 0.50), (4.1 * k, high * 0.68), (3.7 * k, high * 0.86), (3.3 * k, high), (3.15 * k, high), (3.9 * k, high * 0.68), (2.3 * k, high * 0.52), (0, high * 0.46)]
    s.lathe((x, y, z), [(r, f * h) for r, h in out], "clear", sides, node="Glass")


def glass_rack_hanging(tex):
    """A shelf on four rods from the ceiling, wine glasses under it by their feet, bottles on it. 110 cm in all."""
    s = Shape(164)
    for x in (-54, 54):
        for y in (-13, 13):
            s.lathe((x, y, 0), [(2.6, 0), (2.5, -0.6), (0.9, -1.0)], "black", 14)
            s.rod((x, y, -0.5), (x, y, -88), 0.7, "black", 10, 0)
    s.box((-60, -17, -84), (60, 17, -80.6), "wood", 0.35, 2, grain="x")
    for y in (-16.4, 16.4):
        s.rod((-58, y, -76), (58, y, -76), 0.5, "black", 8)
        for x in (-57, 0, 57):
            s.rod((x, y, -81), (x, y, -76), 0.5, "black", 8, 0)
    for k in range(9):
        s.box((-54.5 + k * 13.4, -15, -86.2), (-52.7 + k * 13.4, 15, -85.4), "black", 0.1, skip="+z")
        s.box((-54.0 + k * 13.4, -15, -85.4), (-53.2 + k * 13.4, 15, -84), "black", 0, skip="+z-z")
    r = random.Random(7)
    for k in range(8):
        for y in (-9.5, 0, 9.5):
            if r.random() < 0.86:
                _stem(s, -46.9 + k * 13.4, y + r.uniform(-0.5, 0.5), -85.2, True, 20 + 1.5 * (k % 3 == 0), 3.9 + 0.35 * (k % 3 == 0), 9)
    stock = spirits(23, 8)
    x = -52
    while x < 46:
        b = next(stock)
        q = _flask(s, x + 4, r.uniform(-5, 5), -80.6, b["kind"], b["tint"], b["label"], b["cap"], 8, b["scale"] * 0.95, b["level"])
        x += 2 * q + r.uniform(1, 9)
    return s, {**bottle_looks(), "black": BLACK, "wood": stuff(tex["wood"], 110, "#d8c9be", 0.4, 0.6, across=True)}, (1024, 1024)


def bottles_row(tex):
    """Ten bottles in two close rows, none like the other, on 60 cm."""
    s = Shape(165)
    r, stock, chosen = random.Random(3), spirits(41, 12), []
    while len(chosen) < 10:
        b = next(stock)
        if sum(b["kind"] == c["kind"] for c in chosen) < 2 and b["tint"] not in [c["tint"] for c in chosen]:
            chosen.append(b)
    for i, b in enumerate(chosen):  # two rows, those behind in the gaps of those in front
        first = marks(s)
        bottle(s, 0, 0, 0, b["kind"], b["tint"], b["label"], b["cap"], 12, scale=b["scale"] * 0.94, level=b["level"])
        turned(s, first, -26.0 + i * 5.8 + r.uniform(-0.3, 0.3), (-4.0 if i % 2 else 4.0) + r.uniform(-0.5, 0.5), 0, r.uniform(-14, 14))
    return s, bottle_looks(), (512, 512)


def bottles_beer(tex):
    """Five beers of an evening: brown and green, one tipped over, two crown caps."""
    s = Shape(166)
    for x, y, tint, label, turn in ((-8.5, 2.5, (0.042, 0.013, 0.003), 3, 10), (-1.2, -3.0, (0.010, 0.034, 0.010), 10, -30), (6.4, 3.4, (0.042, 0.013, 0.003), 3, 50), (0.4, 6.0, (0.042, 0.013, 0.003), 3, 160)):
        first = marks(s)
        bottle(s, 0, 0, 0, "beer", tint, label, sides=14, lid=False)
        turned(s, first, x, y, 0, turn)
    first = marks(s)
    bottle(s, 0, 0, 0, "beer", (0.010, 0.034, 0.010), 10, sides=14, lid=False)
    swing(s, first, 200, (0, 0, 0))
    swing(s, first, 90, (0, 0, 0), "X")
    for parts in s.parts.values():
        for o in parts[first.get("", 0):]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((11.5, -4.0, 3.05))) @ mathutils.Matrix.Rotation(math.radians(24), 4, "Z"))
    for x, y in ((-4.5, 8.5), (12.8, 6.4)):
        s.lathe((x, y, 0), [(1.6, 0), (1.45, 0.25), (1.35, 0.6), (0, 0.65)], "cap", 14, tint=(0.45, 0.33, 0.1))
    return s, bottle_looks(), (512, 512)


BEER = Look("#c07a14", 0.05, vary=0.04, dirt=0, smudge=0)


def glass_beer(tex):
    """A tall beer, a third of it drunk, foam on top."""
    s = Shape(167)
    s.lathe((0, 0, 0), [(0, 0.1), (3.2, 0.0), (3.35, 0.4), (3.1, 2.0), (3.35, 6), (3.95, 13.5), (4.0, 17.6), (3.82, 17.6), (3.77, 13.5), (3.16, 6), (2.9, 2.2), (2.6, 1.3), (0, 1.1)], "clear", 20, node="Glass")
    s.lathe((0, 0, 0), [(0, 1.2), (2.5, 1.4), (2.8, 2.3), (3.05, 6), (3.45, 10.4), (0, 10.4)], "beer", 18)
    s.lathe((0, 0, 0), [(3.46, 10.3), (3.56, 11.6), (3.3, 12.1), (1.8, 11.9), (0, 12.2)], "foam", 18)
    s.lathe((0, 0, 0), [(3.66, 12.3), (3.69, 13.2), (3.62, 13.2), (3.6, 12.3)], "foam", 18, fine=0.5)
    return s, {"beer": BEER, "foam": Look("#d9cfb4", 0.8, vary=0.05, grit=0.5, dirt=0.05)}, (256, 256)


def glass_wine(tex):
    s = Shape(168)
    goblet(s, 0, 0, 0, fill=0.42, sides=20)
    return s, {"wine": WINE}, (128, 128)


def glass_water(tex):
    s = Shape(169)
    tumbler(s, 0, 0, 0, 11.5, 3.7, 0.55, sides=18)
    s.lathe((0, 0, 0), [(0, 0.02), (3.1, -0.0), (3.1, 0.12), (0, 0.14)], "coaster", 18)
    return s, {"coaster": Look("#7a5c3e", 0.8, vary=0.1, dirt=0.1)}, (128, 128)


def glass_short(tex):
    """Whisky over two cubes of ice."""
    s = Shape(170)
    tumbler(s, 0, 0, 0, 9.0, 4.2, 0.0, sides=16, slope=0.94)
    s.lathe((0, 0, 0), [(0, 1.1), (3.7, 1.3), (3.78, 3.9), (0, 3.92)], "whisky", 16)
    for x, y, z, a in ((-1.2, 0.6, 3.6, 24), (1.3, -0.8, 3.3, 70)):
        s.box((x - 1.25, y - 1.25, z - 1.25), (x + 1.25, y + 1.25, z + 1.25), "ice", 0.35, 1, turn=("z", a, (x, y, z)))
    return s, {"whisky": Look("#8f4a10", 0.05, vary=0.03, dirt=0, smudge=0), "ice": Look("#c9b18a", 0.08, vary=0.18, grit=0.6, grit_size=0.7, dirt=0, smudge=0)}, (128, 128)


def shaker_set(tex):
    """What a bartender needs on a rubber mat: shaker, jigger, strainer, a long spoon, half a lemon."""
    s = Shape(171)
    s.box((-17, -9.5, 0), (17, 9.5, 0.7), "mat", 0.25, 1)
    s.lathe((-9.5, -1.5, 0.7), [(0, 0.1), (3.6, 0), (3.8, 0.4), (4.5, 11.5), (4.6, 13.0), (4.5, 13.2), (4.3, 14.2), (3.7, 16.4), (2.6, 17.8), (2.5, 18.2), (2.5, 20.6), (2.2, 21.4), (0, 21.6)], "chrome", 28, fine=1.2)
    s.lathe((2.2, 2.0, 0.7), [(0, 0.4), (2.4, 0.1), (2.5, 0), (2.45, 0.2), (0.75, 4.4), (0.75, 4.8), (2.0, 8.8), (1.88, 8.9), (0.65, 5.0), (0, 4.9)], "chrome", 20, fine=1.2)
    s.lathe((9.4, -3.6, 0.8), [(0, 0.1), (4.4, 0), (4.5, 0.2), (4.4, 0.35), (0, 0.4)], "chrome", 22)
    s.pipe([(9.4 + 3.6 * math.cos(a), -3.6 + 3.6 * math.sin(a), 1.4 + 0.25 * math.sin(a * 11)) for a in [k * math.pi / 18 for k in range(19)]], 0.32, "chrome", 5)
    s.box((8.3, 0.2, 0.9), (10.5, 9.8, 1.3), "chrome", 0.3, 1)
    s.pipe(bent([(-15, 7.6, 1.0), (-6, 7.0, 1.0), (6, 6.4, 1.0), (15.5, 5.6, 1.1)], 4), 0.28, "chrome", 6)
    s.cushion((-16.6, 6.5, 0.8), (-13.8, 8.7, 1.4), "chrome", 0.3, 0.1, 0.9, 2)
    s.lump((13.4, 6.6, 0.9), (2.6, 2.6, 2.4), "zest", 3, 0.05, 1.0, 2, flat=0.8)
    s.lathe((13.4, 6.6, 0.7), [(2.65, 0.0), (2.65, 0.25)], "zest", 14)
    return s, {"mat": Look("#1a1b1c", 0.75, dirt=0.3, grit=1.0, grit_size=0.5), "chrome": Look("#c2c4c6", 0.16, 1.0, vary=0.03, smudge=0.16, dirt=0.3), "zest": Look("#d8b22c", 0.42, vary=0.1, grit=0.8, grit_size=0.25)}, (512, 512)


def _ice(s, r, x, y, radius, z, count, size=1.3, node=""):
    for _ in range(count):
        a, d = r.uniform(0, 6.28), radius * math.sqrt(r.random())
        p = (x + d * math.cos(a), y + d * math.sin(a), z + r.uniform(-0.8, 1.0))
        s.box(tuple(v - size for v in p), tuple(v + size for v in p), "ice", 0.4, 1, turn=("xyz"[r.randrange(3)], r.uniform(-60, 60), p), node=node)


def ice_bucket(tex):
    """A steel bucket with ears, full of cubes, tongs in it."""
    s = Shape(172)
    s.lathe((0, 0, 0), [(0, 0.2), (6.6, 0.1), (7.0, 0), (7.3, 0.6), (9.0, 15.4), (9.4, 15.8), (9.4, 16.4), (8.9, 16.5), (8.7, 15.4), (8.3, 12.0), (0, 11.6)], "bucket", 30, fine=1.2)
    for x in (-1, 1):
        s.pipe(bent([(x * 8.7, -2.6, 13.4), (x * 10.6, -2.2, 13.8), (x * 11.1, 0, 13.8), (x * 10.6, 2.2, 13.8), (x * 8.7, 2.6, 13.4)], 3), 0.45, "bucket", 6)
    r = random.Random(2)
    _ice(s, r, 0, 0, 6.6, 13.4, 24, 1.45)
    for side in (-1, 1):
        s.pipe(bent([(3.0 + side * 1.0, 1.0, 10.5), (4.6 + side * 1.5, 2.4, 17), (6.4 + side * 0.9, 4.2, 23), (6.9 + side * 0.2, 4.9, 25.4)], 3), 0.4, "bucket", 6)
    return s, {"bucket": steel("z", "#bcbec0", 0.2, smudge=0.16), "ice": Look("#a9bcc4", 0.07, vary=0.08, dirt=0.15)}, (512, 512)


def _till_picture():
    r = random.Random(14)
    i = Image.new("RGB", (512, 340), "#12161c")
    d = ImageDraw.Draw(i)
    d.rectangle((0, 0, 512, 26), fill="#1f2833")
    for k in range(4):
        d.rounded_rectangle((8 + k * 60, 5, 60 + k * 60, 21), 5, fill=("#3f8fd0" if k == 1 else "#2c3a49"))
    colours = ("#c26a3c", "#3f8f6a", "#4c78b8", "#a8842e", "#8a4f86", "#4a5a68")
    for j in range(5):
        for k in range(5):
            x, y = 10 + k * 64, 36 + j * 60
            d.rounded_rectangle((x, y, x + 58, y + 53), 6, fill=colours[(j * 2 + k // 2) % 6])
            for q, w in enumerate((r.uniform(24, 44), r.uniform(12, 32))):
                d.rectangle((x + 7, y + 11 + q * 11, x + 7 + w, y + 15 + q * 11), fill="#f0f2f4")
    d.rectangle((336, 36, 504, 332), fill="#e9ecef")
    for k in range(9):
        y = 48 + k * 21
        d.rectangle((346, y, 346 + r.uniform(50, 92), y + 6), fill="#4a5560")
        d.rectangle((468, y, 494, y + 6), fill="#4a5560")
    d.line((346, 244, 494, 244), fill="#8a939c", width=2)
    d.text((494, 262), "48.60", fill="#1a2027", font=letters(26, "Inter-Bold.otf"), anchor="rm")
    d.rounded_rectangle((346, 284, 494, 324), 7, fill="#2f9a5c")
    d.rectangle((392, 301, 448, 307), fill="#eaf6ee")
    return i


def cash_register(tex):
    """A touch screen on its foot, a small printer, a drawer for cash that stands a little open."""
    s = Shape(173)
    s.box((-21, -20, 0), (21, 20, 10.4), "case", 0.5, 2, skip="-z")
    s.box((-20.4, 19.9, 1.0), (20.4, 23.2, 9.4), "case", 0.4, 1)
    s.box((-20.0, 15, 1.4), (20.0, 23.0, 8.8), "dark", 0, skip="+y")
    s.lathe((12.5, 23.1, 5.4), [(1.3, 0), (1.3, 0.4), (0.9, 0.6), (0, 0.6)], "chrome", 14, "y")
    s.box((-4, -14, 10.4), (18, 4, 11.8), "case", 0.6, 2)
    s.loft([[(7 + u, y + v, z) for u, v in oblong(-5, 5, -1.8, 1.8, 1.0, 2)] for y, z in ((-6, 11.5), (-6, 20), (-4.6, 26), (-3.4, 29))], "case")
    first = marks(s)
    s.box((-10.8, -1.4, -9.5), (24.8, 1.0, 13.5), "case", 0.7, 2)
    s.box((-10.2, 1.0, -8.9), (24.2, 1.25, 12.9), "pane", 0.1)
    s.box((-9.2, 1.24, -7.9), (23.2, 1.3, 11.9), "screen", 0, node="Glow", skip="-y-x+x-z+z", fit=(0, -9.2, 23.2, 2, -7.9, 11.9))
    swing(s, first, 24, (0, 0, 0), "X")
    for node, parts in s.parts.items():
        for o in parts[first.get(node, 0):]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((0, -1.0, 28.5))))
    s.pictures = {"Glow": {"emissive": _till_picture()}}
    s.box((-20, -14, 10.4), (-6.5, 4, 23.5), "case", 1.0, 2)
    s.box((-19, 1, 23.4), (-7.5, 1.8, 23.7), "dark", 0)
    s.loft([[(-17.2, y, z), (-9.3, y, z), (-9.3, y + 0.12, z + 0.05), (-17.2, y + 0.12, z + 0.05)] for y, z in ((1.4, 22.8), (1.5, 26), (2.3, 30), (4.4, 33.6), (7.2, 35.4))], "paper")
    s.box((-9.2, 3.95, 13), (-8.2, 4.1, 14), "led", 0)
    return s, {"case": Look("#2a2c2f", 0.45, vary=0.04, grit=0.3, dirt=0.25, smudge=0.12), "dark": GAP, "pane": Look("#0b0b0c", 0.08, smudge=0.12), "chrome": CHROME, "paper": Look("#d6d5d0", 0.8, dirt=0.05), "led": Look("#2f9a5c", 0.4)}, (512, 512)


def neon_bar(tex):
    """A cocktail glass drawn with neon tubes on a clear board, 60 x 78."""
    s = Shape(174)
    pink, blue = (0, -1e6, 1e6, 2, -1e6, 1e6), None
    colours = Image.new("RGB", (4, 1))
    for k, c in enumerate(("#ff2f86", "#ff2f86", "#39c9ff", "#ffb02e")):
        colours.putpixel((k, 0), Image.new("RGB", (1, 1), c).getpixel((0, 0)))
    of_ = lambda k: (0, -1e5 - (2e5 * (k + 0.5) / 4 - 1e5) , 1e5 - (2e5 * (k + 0.5) / 4 - 1e5), 2, -1e5, 1e5)
    tube = lambda points, k, close=False: s.pipe(points, 0.62, "neon", 8, node="Glow", fit=of_(k))
    y = 4.2
    tube(bent([(-24, y, 26), (-12.5, y, 13.6), (-1.0, y, 1.2)], 3), 0)
    tube(bent([(24, y, 26), (12.5, y, 13.6), (1.0, y, 1.2)], 3), 0)
    tube([(-24, y, 27.4), (24, y, 27.4)], 0)
    tube([(0, y, 0.2), (0, y, -30.0)], 0)
    tube(bent([(-15, y, -33.5), (-9, y, -32.0), (0, y, -31.4), (9, y, -32.0), (15, y, -33.5)], 3), 0)
    tube(bent([(-17.0, y + 1.5, 20.0), (-11, y + 1.5, 21.4), (-5, y + 1.5, 20.0), (1, y + 1.5, 18.8), (7, y + 1.5, 20.0), (12, y + 1.5, 21.0), (17.0, y + 1.5, 20.0)], 3), 2)
    tube([(3.0, y + 2.8, 8.0), (20.0, y + 2.8, 38.0)], 3)
    tube([(11.2 + 4.6 * math.cos(a), y + 3.4, 22.6 + 4.6 * math.sin(a)) for a in [k * math.pi / 8 for k in range(17)]], 3)
    s.pictures = {"Glow": {"emissive": colours.resize((256, 16), Image.NEAREST)}}
    s.box((-30, 0.9, -39), (30, 1.4, 41), "clear", 0, node="Glass")
    for x in (-27.5, 27.5):
        for z in (-36.5, 38.5):
            s.lathe((x, 0, z), [(1.1, 0), (1.1, 2.0), (0.8, 2.3), (0, 2.3)], "steel", 12, "y")
    for x, z in ((-18, 19.6), (18, 19.6), (-6.6, 7.2), (6.6, 7.2), (0, -8), (0, -24), (-10, -32.2), (10, -32.2), (-12, 27.4), (12, 27.4)):
        s.rod((x, 1.3, z), (x, y - 0.4, z), 0.3, "clip", 6, 0)
    s.pipe(bent([(0, 1.8, -31.4), (3, 2.0, -36), (8, 2.0, -39.4), (9, 1.6, -46)], 3), 0.3, "cable", 6)
    return s, {"steel": CHROME, "clip": Look("#9a9ea0", 0.3), "cable": BLACK}, (128, 128)


def coffee_machine_bar(tex):
    """An espresso machine with two groups; cups warm on its roof."""
    s = Shape(175)
    s.box((-37, -24, 4), (37, 4, 11), "sheet", 0.6, 2, grain="x", skip="-z")
    s.box((-37, -24, 11), (37, -4, 34), "sheet", 0.4, 1, grain="x", fine=0.9)
    for x in (-38.5, 36.5):
        s.profile([(-25, 3), (24, 3), (25.5, 5), (25.5, 9.5), (8, 12), (4.5, 16), (4.5, 27), (13, 31.5), (17, 37), (15.5, 45), (-25, 45)], x, x + 2.0, "side", "x", 0.4, 1)
    s.box((-36.6, -24, 33.5), (36.6, 14, 43.5), "sheet", 1.2, 2, grain="x", fine=1.2)
    s.box((-36.4, -23, 43.4), (36.4, 13, 44.6), "sheet", 0.2, 1, grain="x")
    for y in (-22.5, 13.2):
        s.rod((-36, y, 48), (36, y, 48), 0.45, "chrome", 8)
        for x in (-35, 0, 35):
            s.rod((x, y, 44), (x, y, 48), 0.4, "chrome", 8, 0)
    s.box((-36, 3.8, 6), (36, 24.5, 9.4), "sheet", 0.5, 1, grain="x")
    for k in range(24):
        s.box((-34.6 + k * 2.95, 5.5, 9.3), (-33.2 + k * 2.95, 23.4, 9.8), "chrome", 0, skip="-z", fine=0.6)
    s.box((-35.2, 4.8, 9.35), (35.2, 24, 9.45), "gap", 0, skip="-z", fine=0.4)
    for x in (-31, 31):
        for y in (-19, 18):
            s.lathe((x, y, 0), [(2.2, 0), (2.4, 1), (1.6, 2), (1.6, 6)], "side", 12)
    for x in (-17, 17):
        s.lathe((x, 6.5, 33.8), [(4.9, 0), (4.9, -3.0), (4.4, -3.6), (4.4, -5.2), (0, -5.2)], "chrome", 24, fine=1.2)
        s.lathe((x, 6.5, 28.6), [(4.0, 0.3), (4.1, -2.4), (3.6, -3.4), (1.2, -3.8), (0, -3.8)], "chrome", 22, fine=1.2)
        s.pipe([(x, 10, 27.4), (x, 14, 27.2)], 0.8, "chrome", 10)
        s.pipe(bent([(x, 13.5, 27.2), (x, 18, 26.8), (x, 24.5, 25.8)], 3), [1.1, 1.25, 1.35, 1.45, 1.5, 1.45, 1.2], "grip", 12, fine=1.2)
        for q in (-1.6, 1.6):
            s.pipe(bent([(x, 6.5, 24.8), (x + q * 0.8, 6.5, 24.0), (x + q, 6.5, 22.6)], 3), 0.5, "chrome", 8)
        s.box((x - 7.5, 14.0, 35.6), (x + 7.5, 14.7, 41.4), "side", 0.3, 1)
        for k in range(5):
            s.lathe((x - 5.6 + k * 2.8, 14.6, 38.5), [(1.0, 0), (1.0, 0.35), (0.8, 0.5), (0, 0.5)], "chrome" if k % 2 else "lit", 12, "y")
    s.lathe((0, 14.0, 38.5), [(3.4, 0), (3.4, 0.8), (3.0, 1.1)], "chrome", 24, "y")
    face = Image.new("RGB", (128, 128), "#e6e3da")
    d = ImageDraw.Draw(face)
    for k in range(13):
        a = math.radians(225 - k * 22.5)
        d.line((64 + 46 * math.cos(a), 64 - 46 * math.sin(a), 64 + 56 * math.cos(a), 64 - 56 * math.sin(a)), fill="#23262a", width=3)
    d.line((64, 64, 92, 38), fill="#b3261e", width=5)
    d.ellipse((57, 57, 71, 71), fill="#23262a")
    s.lathe((0, 14.9, 38.5), [(3.05, 0), (0, 0.02)], "dial", 24, "y", fit=(0, -3.05, 3.05, 2, 35.45, 41.55), fine=2)
    for side in (-1, 1):  # the pipes for steam
        s.lathe((side * 32, 14.2, 36), [(1.9, 0), (2.2, 0.5), (2.2, 2.4), (1.8, 2.9), (0, 2.9)], "grip", 14, "y")
        s.pipe(bent([(side * 32, 12, 33.6), (side * 32.5, 15, 31), (side * 33.2, 17.5, 24), (side * 32.4, 18.8, 14.5)], 4), 0.5, "chrome", 8)
    r = random.Random(3)
    for i in range(8):
        for j in range(3):
            if r.random() < 0.8:
                x, y = -30 + i * 8.4, -16 + j * 9.4
                n = r.choice((1, 1, 2))
                for k in range(n):
                    s.lathe((x, y, 44.6 + k * 4.2), [(3.4, 0), (3.6, 0.4), (3.3, 3.8), (2.2, 5.6), (1.9, 6.0), (0, 5.9)], "china", 12, fine=0.7)
    s.lathe((-17, 13.5, 9.8), [(0, 0.2), (2.0, 0.1), (2.2, 0), (2.9, 2.4), (3.3, 5.8), (3.15, 5.8), (2.7, 2.4), (0, 0.9)], "china", 18)
    s.lathe((-17, 13.5, 9.8), [(3.0, 4.6), (0, 4.65)], "crema", 16)
    return s, {"sheet": steel("x", "#bdbfc1", 0.2, smudge=0.14, dirt=0.3, hair=0.6), "chrome": Look("#c8cacc", 0.1, 1.0, vary=0.02, smudge=0.12, dirt=0.3), "side": Look("#1c1d1f", 0.3, vary=0.04, dirt=0.25, smudge=0.12), "grip": Look("#17181a", 0.42, dirt=0.15), "gap": GAP, "china": CHINA, "lit": Look("#c9d6e0", 0.3), "dial": Look("#ffffff", 0.25, picture=keep("dial", face), dirt=0), "crema": Look("#8a4f1c", 0.35, vary=0.2)}, (1024, 1024)


# ---------------------------------------------------------------- small things of a kitchen


def _wood(tex, tone="#ffffff", cm=70, rough=0.5, **more):
    return stuff(tex["wood"], cm, tone, rough, 0.6, across=True, **{"dirt": 0.35, "scratch": 0.3, **more})


TOMATO = Look("#6f1f0c", 0.3, vary=0.25, speckle=("#8f3a18", 0.8, 0.36), dirt=0.2, grit=1.2, grit_size=0.4)


def microwave(tex):
    """50 wide, a dark glass door, its clock still running."""
    s = Shape(241)
    s.box((-25, -17, 1), (25, 16.4, 29), "body", 0.5, 2, skip="-z")
    s.box((-24.8, 16.2, 1.2), (13.4, 18.4, 28.8), "pane", 0.4, 2)
    s.box((-20.5, 18.38, 5.0), (8.2, 18.43, 25.0), "window", 0, skip="-y")
    s.box((13.7, 16.2, 1.2), (24.8, 18.2, 28.8), "body", 0.4, 2)
    s.box((14.8, 18.15, 22.0), (23.7, 18.35, 26.8), "pane", 0.05)
    s.box((15.4, 18.34, 22.8), (23.1, 18.38, 26.0), "clock", 0, node="Glow", skip="-y-x+x-z+z", fit=(0, 15.4, 23.1, 2, 22.8, 26.0))
    s.pictures = {"Glow": {"emissive": _clock_picture("21:47", "#bfe6d2", (256, 104))}}
    for i in range(3):
        for j in range(4):
            s.box((15.2 + i * 2.85, 18.1, 10.4 + j * 2.6), (17.6 + i * 2.85, 18.42, 12.5 + j * 2.6), "key", 0.12)
    s.lathe((19.25, 18.1, 6.0), [(2.7, 0), (2.7, 0.4), (2.3, 0.7), (2.2, 1.9), (1.9, 2.2), (0, 2.2)], "metal", 22, "y")
    s.rod((11.2, 21.2, 4.5), (11.2, 21.2, 25.5), 0.7, "metal", 12, 0.15)
    for z in (6, 24):
        s.rod((11.2, 18.2, z), (11.2, 21.2, z), 0.5, "metal", 8, 0)
    for x in (-21, 21):
        for y in (-13, 12):
            s.lathe((x, y, 0), [(1.4, 0), (1.4, 1.2)], "pane", 10)
    return s, {"body": steel("x", "#b0b2b4", 0.3, smudge=0.12, hair=0.5), "pane": Look("#0c0c0d", 0.07, smudge=0.12, vary=0.02, dirt=0.05), "window": Look("#1d1b19", 0.12, speckle=("#0b0b0b", 0.16, 0.5), vary=0.1, dirt=0), "key": Look("#3a3c3f", 0.4, dirt=0.2), "metal": steel("z", rough=0.24)}, (512, 512)


def kettle_electric(tex):
    """A kettle of steel on its foot, black handle."""
    s = Shape(242)
    s.lathe((0, 0, 0), [(0, 0), (7.6, 0), (7.8, 0.3), (7.7, 1.6), (7.0, 2.0), (0, 2.0)], "black", 26)
    s.lathe((0, 0, 0), [(7.3, 2.2), (7.6, 2.5), (7.6, 4.4)], "black", 26)
    s.lathe((0, 0, 0), [(7.5, 4.4), (7.55, 5.0), (7.1, 10.0), (6.3, 17.0), (5.9, 20.0), (5.7, 20.4)], "steel", 28, fine=1.3)
    s.lathe((0, 0, 0), [(5.75, 20.3), (5.6, 21.0), (4.4, 21.9), (1.6, 22.4), (1.4, 23.2), (0, 23.4)], "black", 26)
    s.loft([[(-5.0 - u, v, z) for u, v in ((0, -w), (o * 0.6, -w * 0.6), (o, 0), (o * 0.6, w), (0, w))] for z, w, o in ((15.4, 1.4, 0.9), (18.0, 2.2, 2.4), (20.3, 2.7, 4.2), (20.6, 2.5, 4.3))], "steel")
    grip = bent([(5.6, 0, 19.8), (8.4, 0, 20.8), (11.2, 0, 19.4), (11.9, 0, 14.6), (11.1, 0, 9.0), (9.2, 0, 6.2), (7.2, 0, 5.6)], 3)
    s.loft([[(p.x + b * n.x, a, p.z + b * n.z) for a, b in ((1.25, 0), (0.95, 0.62), (0, 0.8), (-0.95, 0.62), (-1.25, 0), (-0.95, -0.62), (0, -0.8), (0.95, -0.62))] for p, n in [(q, V((grip[min(i + 1, len(grip) - 1)].z - grip[max(i - 1, 0)].z, 0, -(grip[min(i + 1, len(grip) - 1)].x - grip[max(i - 1, 0)].x))).normalized()) for i, q in enumerate(grip)]], "black", fine=1.2)
    s.box((6.6, -0.9, 21.2), (9.4, 0.9, 22.0), "black", 0.3, 1, turn=("y", 12, (8, 0, 21.5)))
    s.box((-0.7, 7.05, 6.5), (0.7, 7.5, 15.5), "level", 0.2, turn=("x", 6, (0, 7.2, 6.5)))
    s.pipe(bent([(4, -7, 0.6), (7, -10, 0.4), (4, -14, 0.35), (10, -17, 0.35)], 3), 0.32, "black", 6)
    return s, {"steel": steel("z", "#bbbdbf", 0.22, smudge=0.10, dirt=0.12, hair=0.35), "black": Look("#1c1d1f", 0.38, dirt=0.2, grit=0.1), "level": Look("#7d8d92", 0.12)}, (512, 512)


def toaster(tex):
    """Two slices, one still in it."""
    s = Shape(243)
    s.loft([[(x, y * 8.0, 1.6 + z) for y, z in ((1, 1.0), (1.02, 4), (1.0, 12), (0.93, 15.2), (0.72, 17.2), (0.4, 17.8), (-0.4, 17.8), (-0.72, 17.2), (-0.93, 15.2), (-1.0, 12), (-1.02, 4), (-1, 1.0), (-0.9, 0), (0.9, 0))] for x in (-13.0, -12.4, 12.4, 13.0)], "steel", fine=1.2)
    for x0, x1 in ((-14.6, -12.8), (12.8, 14.6)):
        s.loft([[(x, y * k, 1.2 + z * k) for y, z in ((8.2, 1.0), (8.4, 4), (8.2, 12.4), (7.6, 15.8), (5.9, 17.8), (3.2, 18.4), (-3.2, 18.4), (-5.9, 17.8), (-7.6, 15.8), (-8.2, 12.4), (-8.4, 4), (-8.2, 1.0), (-7.4, 0), (7.4, 0))] for x, k in ((x0, 0.97 if x0 < 0 else 1.0), (x0 + 0.4, 1.0), (x1 - 0.4, 1.0), (x1, 1.0 if x0 < 0 else 0.97))], "black")
    for y in (-3.3, 3.3):
        s.box((-10.4, y - 1.6, 19.2), (10.4, y + 1.6, 19.56), "black", 0.15)
        s.box((-9.6, y - 1.1, 19.5), (9.6, y + 1.1, 19.62), "slot", 0, skip="-z")
    s.box((-5.4, 2.6, 14), (5.4, 3.9, 22.4), "toast", 0.6, 2, fine=1.4)
    s.box((14.4, -1.8, 12.6), (17.2, 1.8, 13.9), "black", 0.45, 2)
    s.box((14.55, -0.3, 6), (14.75, 0.3, 15.6), "slot", 0)
    s.lathe((14.6, 4.6, 5.6), [(1.4, 0), (1.35, 0.9), (1.1, 1.2), (0, 1.2)], "steel", 16, "x")
    for x in (-11.5, 11.5):
        for y in (-5.6, 5.6):
            s.lathe((x, y, 0), [(1.1, 0), (1.1, 1.6)], "black", 8)
    return s, {"steel": steel("x", "#bbbdbf", 0.24, smudge=0.08, dirt=0.12, hair=0.35), "black": Look("#1d1e20", 0.42, dirt=0.2, grit=0.1), "slot": GAP, "toast": Look("#c08a48", 0.85, vary=0.3, speckle=("#7a4a1e", 1.6, 0.42), grit=1.3, grit_size=0.3, dirt=0.2)}, (512, 512)


def coffee_machine_home(tex):
    """A small machine for capsules, a cup under its spout."""
    s = Shape(244)
    s.cushion((-8.2, -20, 0), (8.2, 14.5, 3.2), "black", 0.8, 0.0, 4.0, 3)
    s.box((-6.4, 1.0, 3.1), (6.4, 13.0, 3.5), "steel", 0.2, 1)
    for k in range(7):
        s.box((-5.6 + k * 1.75, 1.8, 3.45), (-4.9 + k * 1.75, 12.2, 3.56), "gap", 0, skip="-z")
    side = [(-19, 3), (0.5, 3), (0.5, 15.6), (11.8, 17.4), (12.4, 18.4), (12.2, 24.0), (10.4, 26.6), (-1, 28.4), (-12, 27.6), (-18.6, 23), (-19.6, 14)]
    s.profile(side, -7.6, 7.6, "red", "x", 0.9, 3, fine=1.2)
    s.profile([(-18.8, 4), (-9, 4), (-9, 26.4), (-14, 25.6), (-18.8, 21)], -8.1, 8.1, "tank", "x", 0.6, 2)
    s.lathe((0, 7.6, 17.2), [(2.2, 0), (2.0, -1.4), (0.9, -2.2), (0.8, -3.0), (0, -3.0)], "black", 14)
    s.loft([[(u, y, z + v) for u, v in oblong(-w, w, -0.7, 0.7, 0.5, 2)] for y, z, w in ((-7, 28.4, 3.6), (2, 29.2, 4.2), (10.4, 27.6, 4.0), (13.4, 26.6, 3.4))], "chrome")
    for x in (-2.4, 2.4):
        s.lathe((x, -2.0, 28.0), [(1.3, 0), (1.3, 1.0), (0, 1.1)], "chrome", 12)
    first = marks(s)
    mug(s, 0, 7.4, 3.6, 3.2, 6.2, 60, (0.70, 0.69, 0.66), 0.8, 18)
    return s, {**things(), "red": Look("#7d1512", 0.16, vary=0.02, dirt=0.2, smudge=0.08), "tank": Look("#4c5558", 0.1, dirt=0.15, vary=0.04), "steel": steel("x", rough=0.26)}, (512, 512)


def knife_block(tex):
    """A sloping block of wood with five black handles, one slot empty."""
    s = Shape(245)
    s.profile([(-8.5, 0), (6.5, 0), (9.0, 11.5), (-1.5, 21.5), (-9.5, 12.5)], -5.2, 5.2, "wood", "x", 0.5, 2, grain="z")
    n = V((0, 10.0, 10.5)).normalized()
    along = V((0, -10.5, 10.0)).normalized()
    for x, t, long, wide in ((-3.0, 3.0, 11.5, 1.25), (0.2, 3.0, 11.0, 1.15), (3.2, 3.0, 9.6, 1.0), (-3.0, 7.6, 9.4, 0.95), (3.2, 7.6, 8.6, 0.9)):
        p = V((x, 9.0, 11.5)) + along * t
        s.loft([[tuple(p + n * q + V((1, 0, 0)) * (a * thick) + along * (b * w + lean)) for a, b in ((1, 0), (0.75, 0.75), (0, 1), (-0.75, 0.75), (-1, 0), (-0.75, -0.75), (0, -1), (0.75, -0.75))] for q, w, thick, lean in ((-0.6, wide * 0.8, 0.5, 0), (0.6, wide * 0.8, 0.62, 0), (1.0, wide, 0.85, 0), (long * 0.5, wide * 0.92, 0.95, 0.12), (long - 1, wide * 1.1, 0.9, -0.1), (long, wide * 0.8, 0.6, -0.1))], "black")
        for q in (long * 0.25, long * 0.55, long * 0.82):
            for side in (-1, 1):
                c = p + n * q + V((side * 0.82, 0, 0))
                s.rod(c, c + V((side * 0.16, 0, 0)), 0.22, "steel", 6, 0)
    for x, t in ((-3.0, 3.0), (0.2, 3.0), (3.2, 3.0), (-3.0, 7.6), (0.2, 7.6), (3.2, 7.6), (-1.5, 11.4), (1.8, 11.4)):
        p = V((x, 9.0, 11.5)) + along * t
        s.loft([[tuple(p + n * 0.03 + V((a, 0, 0)) + along * b) for a, b in ((0.2, 1.3), (-0.2, 1.3), (-0.2, -1.3), (0.2, -1.3))], [tuple(p + n * 0.06 + V((a, 0, 0)) + along * b) for a, b in ((0.2, 1.3), (-0.2, 1.3), (-0.2, -1.3), (0.2, -1.3))]], "gap")
    return s, {"wood": _wood(tex, "#e2c9a8", 60), "black": Look("#1b1c1e", 0.4, dirt=0.2), "steel": CUTLERY, "gap": GAP}, (512, 512)


def utensil_jar(tex):
    """A stoneware jar with wooden spoons, a ladle, a whisk and a spatula."""
    s = Shape(246)
    s.lathe((0, 0, 0), [(0, 0.3), (5.2, 0.2), (5.6, 0), (6.0, 0.8), (6.2, 13.6), (6.4, 14.4), (6.1, 14.7), (5.7, 14.2), (5.5, 2), (0, 1.6)], "glaze", 26, tint=(0.52, 0.55, 0.50))
    r = random.Random(4)
    for a, lean, kind in ((20, 15, "spoon"), (95, 12, "spatula"), (160, 17, "ladle"), (230, 14, "spoon"), (300, 16, "whisk")):
        first = marks(s)
        if kind == "spoon":
            s.pipe([(0, 0, 0), (0, 0, 12), (0, 0, 22)], [0.55, 0.6, 0.55], "beech", 8)
            s.loft([[(math.cos(q) * w, math.sin(q) * t, z) for q in [k * math.pi / 5 for k in range(10)]] for z, w, t in ((21.6, 0.7, 0.55), (23.5, 2.0, 0.6), (26.5, 2.7, 0.7), (29.5, 2.2, 0.6), (31, 0.9, 0.4))], "beech")
        elif kind == "spatula":
            s.pipe([(0, 0, 0), (0, 0, 21)], 0.55, "black", 8)
            s.box((-3.2, -0.25, 21), (3.2, 0.25, 31), "black", 0.4, 2)
        elif kind == "ladle":
            s.pipe([(0, 0, 0), (0, 0, 22)], 0.4, "steel", 8)
            s.loft([[(math.cos(q) * w, math.sin(q) * t + bow, z) for q in [k * math.pi / 6 for k in range(12)]] for z, w, t, bow in ((21.6, 0.5, 0.35, 0), (23.2, 1.9, 0.4, -0.3), (26.2, 3.1, 0.5, -0.8), (29.4, 3.0, 0.5, -0.7), (31.8, 1.8, 0.4, -0.2), (32.6, 0.6, 0.25, 0))], "steel")
        else:
            s.pipe([(0, 0, 0), (0, 0, 14)], 0.75, "steel", 8)
            for k in range(5):
                q = k * math.pi / 5
                s.pipe(bent([(0.4 * math.cos(q), 0.4 * math.sin(q), 14), (2.4 * math.cos(q), 2.4 * math.sin(q), 21), (2.7 * math.cos(q), 2.7 * math.sin(q), 26), (0, 0, 29.6), (-2.7 * math.cos(q), -2.7 * math.sin(q), 26), (-2.4 * math.cos(q), -2.4 * math.sin(q), 21), (-0.4 * math.cos(q), -0.4 * math.sin(q), 14)], 2), 0.13, "steel", 4)
        swing(s, first, lean, (0, 0, 2), "X")
        swing(s, first, a, (0, 0, 0))
        for o in s.parts[""][first[""]:]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((2.2 * math.sin(math.radians(a)), -2.2 * math.cos(math.radians(a)), 1.8))))
    return s, things(), (512, 512)


def pot_large(tex):
    s = Shape(247)
    pot(s, 0, 0, 0, 12.0, 16.0, True, 20, sides=32)
    return s, things(), (512, 512)


def pot_small(tex):
    """A saucepan with a long handle, sauce in it, a spoon."""
    s = Shape(248)
    r = random.Random(8)
    for _ in range(9):  # it simmers
        a, q = r.uniform(0, 6.28), 7.2 * math.sqrt(r.random())
        s.lathe((q * math.cos(a), q * math.sin(a), 5.6), [(r.uniform(0.5, 1.1), 0), (0.4, 0.32), (0, 0.38)], "tomato", 8)
    s.lathe((0, 0, 0), [(0, 0), (8.0, 0), (8.8, 0.6), (9.0, 1.4), (9.0, 9.4), (9.3, 9.7), (9.25, 9.95), (8.75, 9.8), (8.7, 5.4), (0, 5.2)], "pot", 28)
    s.lathe((0, 0, 0), [(8.7, 5.45), (6, 5.6), (0, 5.7)], "tomato", 24)
    s.loft([[(u, a * w, z + b * t) for a, b in ((1, 0), (0.7, 0.7), (-0.7, 0.7), (-1, 0), (-0.7, -0.7), (0.7, -0.7))] for u, w, t, z in ((8.6, 1.4, 0.3, 8.2), (11, 1.0, 0.45, 8.6), (15, 1.1, 0.6, 9.4), (24, 1.4, 0.65, 10.6), (26, 1.0, 0.4, 10.8))], "black")
    s.pipe([(-3.4, 1.0, 5.8), (-9.5, 3.4, 11.5), (-15.5, 5.7, 16.6)], [0.6, 0.55, 0.6], "beech", 8)
    s.lump((-2.4, 0.6, 5.7), (2.6, 1.9, 0.7), "beech", 2, 0.03, 1, 1)
    return s, {**things(), "tomato": TOMATO}, (512, 512)


def pan_frying(tex):
    """A pan with two eggs that were nearly done."""
    s = Shape(249)
    pan(s, -8.0, 0, 0, 14.0, 5.0)
    r = random.Random(5)
    for x, y, q, seed in ((-12.0, 2.2, 5.0, 3), (-4.6, -3.0, 4.7, 8)):
        pool(s, splash(x, y, q, seed, 1.05, 30, 24, 0.32), 0.45, "white", 0.45)
        s.lathe((x + 0.4, y + 0.2, 0.75), [(2.05, 0), (1.9, 0.7), (1.1, 1.25), (0, 1.4)], "yolk", 14)
    return s, {**things(), "white": Look("#d9d5c8", 0.3, vary=0.05, speckle=("#b98a4c", 1.4, 0.33), grit=0.3), "yolk": Look("#d68a12", 0.16, vary=0.05)}, (512, 512)


def dish_rack(tex):
    """A rack of wire on a tray: plates on edge, two glasses, cutlery in its cup."""
    s = Shape(250)
    s.cushion((-22, -16, 0), (22, 16, 1.6), "tray", 0.6, 0.0, 2.0, 2)
    for z, k in ((4.0, 0.93), (13.0, 1.0)):
        o = oblong(-20.5 * k, 20.5 * k, -14.5 * k, 14.5 * k, 3, 2)
        s.pipe([(x, y, z) for x, y in o] + [(*o[0], z)], 0.32, "wire", 6)
    for k in range(13):
        x = -18 + k * 3.0
        s.pipe([(x, -14.4, 13), (x * 0.95, -13.4, 4), (x * 0.95, 13.4, 4), (x, 14.4, 13)], 0.2, "wire", 4)
    for y in (-3.5, 5.5):
        s.rod((-19, y, 4.2), (19, y, 4.2), 0.2, "wire", 4, 0)
    for k, (radius, x) in enumerate(((12.8, -15.2), (12.8, -12.2), (12.8, -9.2), (10.0, -5.6), (10.0, -2.7))):
        first = marks(s)
        plate(s, 0, 0, 0, radius, "china", 19, tint=(1, 1, 1) if k < 3 else (0.80, 0.90, 0.88))
        swing(s, first, 78 + k % 2, (0, 0, 0), "Y")
        for o in s.parts[""][first[""]:]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((x, 0.6 - 0.4 * k, 3.6 + radius))))
    for x, y in ((6.5, -6.0), (15.0, -6.4)):
        s.lathe((x, y, 4.4), [(3.6, 0), (3.4, 0.2), (3.15, 9.6), (2.7, 10.3), (0, 10.2)], "tumbler", 16)
    bowl(s, 7.4, 6.6, 4.6, 6.6, 5.4, (0.10, 0.17, 0.26), 20)
    s.box((13.6, 2.4, 4.2), (20.0, 12.6, 14.6), "wire", 0.5, 1, skip="+z")
    s.box((14.0, 2.8, 12.6), (19.6, 12.2, 12.8), "gap", 0, skip="-z")
    for k, (x, y, kind) in enumerate(((15.4, 4.6, fork), (18.0, 6.0, knife), (16.2, 8.2, spoon), (18.2, 10.6, fork), (15.2, 11.2, knife))):
        first = marks(s)
        kind(s, 0, 0, 0)
        swing(s, first, 84 - 5 * (k % 3), (0, 0, 0), "X")
        swing(s, first, 60 * k, (0, 0, 0))
        for o in s.parts[""][first[""]:]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((x, y, 13.2))))
    return s, {**things(), "tray": Look("#7d8183", 0.45, dirt=0.3), "wire": Look("#b9bbbd", 0.25, 1.0, dirt=0.3), "tumbler": Look("#a9b4b4", 0.08, dirt=0.3, vary=0.08)}, (512, 512)


def plate_stack(tex):
    s = Shape(251)
    pile(s, 0, 0, 0, 6, 13.4, seed=2, sides=26)
    pile(s, 0.5, -0.4, 6 * 1.05 + 1.25, 4, 10.2, (0.80, 0.90, 0.88), seed=5, sides=22)
    return s, things(), (512, 512)


def plate_dinner(tex):
    """Pasta, half eaten; fork and spoon where they were dropped."""
    s = Shape(252)
    plate(s, 0, 0, 0, 14.0, "china", 28)
    pool(s, splash(-1.0, 0.4, 7.6, 4, 1.1, 20, 26, 0.3), 0.75, "tomato", 0.4)
    r = random.Random(12)
    for k in range(20):  # strands in loops
        a, q = r.uniform(0, 6.28), r.uniform(0.6, 4.4)
        cx, cy = -2.2 + r.uniform(-1.6, 1.6), 1.0 + r.uniform(-1.5, 1.5)
        lift = 1.3 + r.uniform(0, 2.2) * (1 - q / 6)
        s.pipe([(cx + q * math.cos(a + t * 0.62) * (1 + 0.1 * t), cy + q * math.sin(a + t * 0.62), lift + 0.35 * math.sin(t * 1.4 + k)) for t in range(7)], 0.24, "pasta", 4, tint=(1, 1, 1) if k % 3 else (1.0, 0.72, 0.5))
    s.lump((-2.4, 1.2, 1.6), (4.2, 3.8, 1.6), "pasta", 4, 0.12, 0.6, 2, flat=0.9)
    for x, y, q in ((-1.0, 2.0, 1.3), (-4.4, 0.0, 1.1), (1.4, -1.0, 1.0), (4.6, 3.2, 0.9), (-2.6, -2.6, 1.0)):
        s.lump((x, y, 3.0 if abs(x) < 3 else 1.6), (q, q * 0.9, q * 0.75), "crust", int(q * 10), 0.18, 0.7, 1)
    for x, y, a in ((-1.6, 0.6, 20), (0.8, 2.4, 100)):
        s.cushion((x - 1.1, y - 0.7, 3.9), (x + 1.1, y + 0.7, 4.1), "leaf", 0.08, 0.15, 0.6, 1, turn=props_lib.around(("z", a, (x, y, 4))))
    fork(s, 7.6, 1.2, 1.9, -28, 5)
    first = marks(s)
    return s, {**things(), "tomato": TOMATO, "pasta": Look("#d2a04a", 0.34, vary=0.12, dirt=0.35, smudge=0.05)}, (512, 512)


def bowl_stack(tex):
    s = Shape(253)
    for k in range(4):
        bowl(s, 0.15 * k, -0.2 * (k % 2), k * 2.3, 7.6, 6.4, ((0.72, 0.71, 0.68), (0.10, 0.17, 0.26), (0.72, 0.71, 0.68), (0.55, 0.60, 0.54))[k], 24, inside=k == 3)
    return s, things(), (256, 256)


def mug_a(tex):
    """A plain white mug, half a coffee in it."""
    s = Shape(254)
    mug(s, 0, 0, fill=0.45, sides=24)
    return s, things(), (256, 256)


def mug_b(tex):
    """A low cup in two glazes with its spoon."""
    s = Shape(255)
    s.lathe((0, 0, 0), [(0, 0.3), (3.0, 0.2), (3.2, 0), (4.0, 1.6), (4.5, 4.0)], "glaze", 24, tint=(0.30, 0.23, 0.17))
    s.lathe((0, 0, 0), [(4.5, 4.0), (4.55, 7.4), (4.35, 7.7), (4.15, 7.4), (4.1, 3.6), (0, 3.4)], "glaze", 24, tint=(0.42, 0.52, 0.52))
    s.lathe((0, 0, 0), [(4.12, 5.6), (0, 5.62)], "coffee", 22)
    s.pipe(bent([(4.4, 0, 6.4), (6.6, 0, 6.6), (7.3, 0, 4.6), (6.3, 0, 2.6), (4.2, 0, 2.6)], 3), 0.55, "glaze", 8, tint=(0.42, 0.52, 0.52))
    s.pipe([(-1.5, -1.0, 3.8), (-3.9, -2.7, 7.8), (-6.4, -4.4, 11.6)], [0.3, 0.28, 0.42], "steel", 6)
    return s, things(), (256, 256)


def cutting_board(tex):
    """A board with a loaf that is cut open, two slices, crumbs, the knife."""
    s = Shape(256)
    s.loft([[(x, y, z) for x, y in oblong(-20 + i, 20 - i, -13 + i, 13 - i, 2.5, 3)] for z, i in ((0, 0.3), (0.3, 0), (1.7, 0), (2.0, 0.3))], "board", grain="x", fine=1.2)
    s.lathe((17.2, 0, 1.96), [(1.5, 0.05), (1.4, 0.06), (0, 0.06)], "gap", 14)
    half = [(7.0 * math.cos(a) * 0.86, 5.6 + 5.2 * math.sin(a) * (1.0 if math.sin(a) > 0 else 0.92)) for a in [k * math.pi / 8 for k in range(16)]]
    ring = lambda x, k, w=1.0: [(x, y * k * w - 1.5, 2.0 + max(0.0, (z - 0.85) * k + 0.0)) for y, z in half]
    s.loft([ring(-17.4, 0.35), ring(-16.6, 0.62), ring(-14.6, 0.86), ring(-11.0, 1.0), ring(-6.0, 1.02), ring(-1.2, 1.0)], "loaf", fine=1.3)
    s.loft([[(p[0] + 0.05, p[1], p[2]) for p in ring(-1.2, 0.93)], [(p[0] + 0.12, p[1], p[2]) for p in ring(-1.2, 0.92)]], "crumb", fine=1.3)
    for x, tip, dy in ((3.4, 74, 0.4), (7.2, 82, 1.6)):
        first = marks(s)
        s.loft([ring(0, 0.96), ring(0.9, 0.97)], "loaf")
        s.loft([ring(-0.03, 0.90), ring(0.93, 0.90)], "crumb", fine=1.2)
        swing(s, first, -tip, (0, 0, 2.0), "Y")
        for o in s.parts[""][first[""]:]:
            o.data.transform(mathutils.Matrix.Translation(props_lib.place((x - 7.0, dy, 0.15 if x < 5 else 0.75))))
    r = random.Random(8)
    for _ in range(22):
        x, y, q = r.uniform(-4, 15), r.uniform(-10, 10), r.uniform(0.12, 0.34)
        s.lump((x, y, 2.05 + q * 0.4), (q, q, q * 0.7), "crumb", r.randrange(99), 0.3, 0.5, 0)
    first = marks(s)
    _sheet(s, [(0, 0, 1.4, 0.35, 0), (0, -10, 1.7, 0.3, 0), (0.15, -18, 1.5, 0.25, 0), (0.7, -21.5, 0.35, 0.2, 0)], "steel", 0.16)
    s.loft([[(a * w, y, 0.35 + b * t) for a, b in ((1, 0), (0.7, 0.8), (-0.7, 0.8), (-1, 0), (-0.7, -0.6), (0.7, -0.6))] for y, w, t in ((-0.4, 1.1, 0.7), (3, 1.2, 0.8), (9, 1.25, 0.8), (12.0, 1.0, 0.6))], "black")
    turned(s, first, 11.0, 6.4, 2.25, 62)
    return s, {**things(), "board": _wood(tex, "#e8cfae", 60), "loaf": Look("#a8662a", 0.6, vary=0.3, speckle=("#6d3a14", 2.2, 0.45), grit=1.0, grit_size=0.5, dirt=0.3), "crumb": Look("#d9c096", 0.9, vary=0.1, speckle=("#b08a52", 0.5, 0.4), grit=1.6, grit_size=0.3)}, (512, 512)


def fruit_bowl(tex):
    """Apples, pears, lemons, bananas and a lime in a wooden bowl."""
    s = Shape(257)
    s.lathe((0, 0, 0), [(0, 0.3), (6.0, 0.2), (6.3, 0), (6.8, 0.5), (11.2, 3.2), (13.9, 6.6), (14.6, 8.6), (14.35, 8.95), (14.0, 8.6), (13.2, 6.6), (10.4, 3.6), (6.0, 1.5), (0, 1.2)], "turned", 32, grain="x")
    s.scan(tex["banana"], (3.4, -4.4, 5.4), 420, scale=0.36, yaw=20, fine=1.4)
    s.scan(tex["apple"], (-6.4, 3.6, 3.2), 230, scale=0.92, fine=1.2)
    s.scan(tex["apple"], (0.8, 6.4, 3.0), 230, scale=0.88, yaw=120, fine=1.2)
    s.scan(tex["apple"], (-6.8, -5.0, 3.2), 200, scale=0.86, yaw=220, fine=1.1)
    s.scan(tex["pear"], (7.4, 4.4, 3.2), 260, scale=0.50, yaw=40, fine=1.2)
    s.scan(tex["lemon"], (-1.4, 0.0, 6.6), 200, size=(8.6, 6.2, 6.2), yaw=65, fine=1.2)
    s.scan(tex["lime"], (5.6, 0.4, 6.4), 150, scale=0.95, yaw=10, fine=1.2)
    return s, {**s.looks, "turned": _wood(tex, "#c49a70", 50, 0.42)}, (512, 512)


def pizza_box(tex):
    """An open box with two slices left, grease on the board."""
    s = Shape(258)
    r = random.Random(3)
    inside = Image.new("RGB", (512, 512), "#a98c63")
    d = ImageDraw.Draw(inside)
    for _ in range(26):
        x, y, q = r.uniform(90, 420), r.uniform(90, 420), r.uniform(8, 60)
        d.ellipse((x - q, y - q * 0.8, x + q, y + q * 0.8), fill=r.choice(("#8a6a3e", "#94744a", "#9a7c52")))
    inside = inside.filter(ImageFilter.GaussianBlur(4))
    d = ImageDraw.Draw(inside)
    for _ in range(60):
        x, y, q = r.uniform(70, 440), r.uniform(70, 440), r.uniform(1, 5)
        d.ellipse((x - q, y - q, x + q, y + q), fill=r.choice(("#8a2f16", "#c9a24e", "#5f3a1a")))
    s.box((-16.5, -16.5, 0), (16.5, 16.5, 0.35), "card", 0, skip="-z")
    s.box((-16.2, -16.2, 0.34), (16.2, 16.2, 0.4), "inner", 0, skip="-z", fit=(0, -16.2, 16.2, 1, -16.2, 16.2), fine=1.4)
    for a, b in (((-16.5, -16.5), (16.5, -16.15)), ((-16.5, 16.15), (16.5, 16.5)), ((-16.5, -16.15), (-16.15, 16.15)), ((16.15, -16.15), (16.5, 16.15))):
        s.box((*a, 0), (*b, 4.2), "card", 0)
    first = marks(s)
    s.box((-16.6, 0, 0), (16.6, 33.0, 0.35), "card", 0)
    for a, b in (((-16.6, 0), (-16.25, 33.0)), ((16.25, 0), (16.6, 33.0)), ((-16.6, 32.65), (16.6, 33.0))):
        s.box((*a, -3.7), (*b, 0.05), "card", 0)
    s.lathe((0, 16.5, 0.36), [(9.5, 0), (8.6, 0.01), (0, 0.02)], "print", 28)
    swing(s, first, -106, (0, 0, 0), "X")
    for o in s.parts[""][first[""]:]:
        o.data.transform(mathutils.Matrix.Translation(props_lib.place((0, -16.4, 4.2))))
    def crust(first, last, out, seed):  # the raised edge of a round of 15 cm between two directions
        q = random.Random(seed)
        rings, n = [], max(3, round((last - first) / 7))
        for j in range(n + 1):
            a, puff = math.radians(first + (last - first) * j / n), q.uniform(0.85, 1.12)
            rings.append([((u + out) * math.cos(a), (u + out) * math.sin(a), 0.42 + v * (puff if v > 1 else 1)) for u, v in ((12.6, 0), (12.7, 0.7), (13.3, 1.15), (14.1, 1.85), (14.8, 1.6), (15.2, 0.75), (14.8, 0))])
        s.loft(rings, "crust2", fine=1.2)
    for first, last, out, seed in ((52, 95, 0.5, 1), (98, 142, 1.3, 2)):  # two of eight slices where they always lay
        arc = [math.radians(first + (last - first) * j / 6) for j in range(7)]
        ring = lambda q, z: [((0.4 + out) * math.cos(arc[3]), (0.4 + out) * math.sin(arc[3]), z)] + [((q + out) * math.cos(a), (q + out) * math.sin(a), z) for a in arc]
        s.loft([ring(12.9, 0.42), ring(12.9, 1.0)], "crust2")
        s.loft([ring(12.95, 1.0), ring(12.8, 1.28)], "cheese", fine=1.4)
        crust(first, last, out, seed)
        for q, a in ((10.6, 0.25), (10.4, 0.76), (6.6, 0.5)):
            a = math.radians(first + (last - first) * a)
            s.lathe(((q + out) * math.cos(a), (q + out) * math.sin(a), 1.24), [(1.75, 0), (1.65, 0.28), (1.25, 0.2), (0, 0.15)], "salami", 14, fine=1.3)
        for q, a, turn in ((8.5, 0.62, 20), (11.6, 0.5, 100), (4.4, 0.4, 60)):
            a = math.radians(first + (last - first) * a)
            s.lump(((q + out) * math.cos(a), (q + out) * math.sin(a), 1.4), (1.25, 0.75, 0.22), "leaf", turn, 0.25, 0.6, 1, turn=turn)
    first = marks(s)
    crust(-20, 16, 0, 5)  # and the crust of an eaten one
    turned(s, first, -17.5, 1.5, 0, 14)
    s.lathe((11.6, 11.6, 0.4), [(0, 0), (2.6, 0), (3.0, 2.2), (2.8, 2.2), (2.4, 0.6), (0, 0.6)], "plastic", 14, tint=(0.62, 0.62, 0.58))
    s.lathe((11.6, 11.6, 0.4), [(2.66, 1.5), (0, 1.52)], "dip", 14)
    return s, {**things(), "card": Look("#a98a60", 0.9, vary=0.05, dirt=0.3, grit=0.3), "inner": Look("#ffffff", 0.88, picture=keep("grease", inside), dirt=0.25), "print": Look("#8f3324", 0.8, vary=0.05), "crust2": Look("#c48b45", 0.75, vary=0.2, speckle=("#6d3d17", 1.3, 0.38), grit=0.9, grit_size=0.4), "cheese": Look("#d3a03f", 0.32, vary=0.2, speckle=("#a5421c", 1.1, 0.40), grit=1.0, grit_size=0.6, dirt=0.1), "salami": Look("#8f2a1c", 0.32, vary=0.2, speckle=("#c98a78", 0.35, 0.36)), "dip": Look("#d8ccaa", 0.25)}, (512, 512)


def takeaway_box(tex):
    """A paper box of noodles with sticks in it, another one closed."""
    s = Shape(259)
    def pail(x, y, turn, open_):
        first = marks(s)
        ring = lambda k, z: [(u, v, z) for u, v in ((-k, -k * 0.86), (k, -k * 0.86), (k, k * 0.86), (-k, k * 0.86))]
        s.loft([ring(3.9, 0), ring(5.3, 9.6)], "paper", caps=False, tint=(0.70, 0.68, 0.62))
        s.loft([ring(3.9, 0), ring(3.89, 0.02)], "paper", tint=(0.5, 0.48, 0.42), fine=0.3)
        if open_:
            s.loft([ring(5.15, 9.6), ring(4.9, 7.6)], "paper", caps=False, tint=(0.62, 0.60, 0.54))
            for side, a in ((1, 38), (-1, 52)):
                m = marks(s)
                s.profile([(-5.3, 0), (5.3, 0), (3.2, 5.0), (-3.2, 5.0)], -0.1, 0.1, "paper", "y", 0, tint=(0.70, 0.68, 0.62))
                swing(s, m, -side * a, (0, 0, 0), "X")
                for o in s.parts[""][m[""]:]:
                    o.data.transform(mathutils.Matrix.Translation(props_lib.place((0, side * 4.5, 9.6))))
            r = random.Random(7)
            s.lump((0, 0, 7.4), (4.6, 4.0, 1.8), "noodle", 3, 0.12, 0.8, 2)
            for k in range(16):
                a, q = r.uniform(0, 6.28), r.uniform(0.8, 3.2)
                s.pipe([(q * math.cos(a + t * 0.6) + 0.5, q * math.sin(a + t * 0.6), 8.6 + r.uniform(-0.2, 0.7)) for t in range(6)], 0.22, "noodle", 4)
            for x_, y_, c in ((1.6, 1.4, "bean"), (-2.0, 0.6, "carrot"), (0.2, -2.0, "carrot"), (-0.6, 2.4, "bean")):
                s.box((x_ - 0.9, y_ - 0.35, 8.9), (x_ + 0.9, y_ + 0.35, 9.5), c, 0.15, 1, turn=("z", x_ * 50, (x_, y_, 9)))
            for d in (0, 0.9):
                s.pipe([(-1.0 + d, 0.6, 6.5), (4.2 + d * 0.6, -5.2, 17.4), (6.6 + d * 0.4, -7.9, 22.4)], [0.22, 0.32, 0.38], "beech", 6)
        else:
            s.loft([ring(5.3, 9.6), [(u, v * 0.04, 12.4) for u, v, _ in ring(5.3, 0)]], "paper", tint=(0.70, 0.68, 0.62))
            s.box((-1.6, -0.35, 12.0), (1.6, 0.35, 13.8), "paper", 0.1, tint=(0.66, 0.64, 0.58))
        s.box((-2.6, 4.02, 3.0), (2.6, 4.12, 7.2), "seal", 0, turn=("x", 7.0, (0, 4.0, 3)))
        turned(s, first, x, y, 0, turn)
    pail(-6.4, 1.0, 12, True)
    pail(6.6, -1.6, -20, False)
    return s, {**things(), "noodle": Look("#c08a3a", 0.35, vary=0.15, dirt=0.45, grit=0.6), "seal": Look("#8f2a22", 0.7, vary=0.05)}, (512, 512)


def bottle_wine(tex):
    s = Shape(260)
    bottle(s, 0, 0, 0, "bordeaux", (0.022, 0.035, 0.014), 0, (0.20, 0.02, 0.03), 20)
    return s, bottle_looks(), (256, 256)


def bottle_water(tex):
    """Clear glass, half full."""
    s = Shape(261)
    bottle(s, 0, 0, 0, "water", label=4, cap=(0.05, 0.18, 0.42), sides=18, clear=True)
    body = BOTTLES["water"][0]
    s.lathe((0, 0, 0), [(0, 0.5), (3.7, 0.7), (3.72, 11.5), (0, 11.52)], "clear", 16, node="Glass")
    return s, bottle_looks(), (256, 256)


def jars_row(tex):
    """Five jars with pasta, rice, lentils, flour and coffee."""
    s = Shape(262)
    x = -24
    for r, h, what, full in ((5.2, 24, (0.62, 0.42, 0.14), 0.86), (5.2, 19, (0.60, 0.57, 0.48), 0.72), (5.0, 15, (0.34, 0.12, 0.05), 0.8), (5.2, 19, (0.62, 0.60, 0.55), 0.55), (4.6, 13, (0.055, 0.025, 0.012), 0.82)):
        jar(s, x + r, 0.4 * math.sin(x), 0, r, h, what, "beech", full, 20)
        x += 2 * r + 0.8
    return s, {**things(), "jar": Look("#ffffff", 0.1, dirt=0.1, vary=0.18, grit=0.5, grit_size=0.35, smudge=0.05)}, (512, 512)


def milk_carton(tex):
    s = Shape(263)
    carton(s, 0, 0, 0, 4, 7.2, 19.5, fine=1.0)
    return s, things(), (256, 256)


def cereal_box(tex):
    s = Shape(264)
    pack(s, 0, 0, 0, 19.5, 6.5, 29.5, 0, bevel=0.12)
    return s, things(), (512, 512)


def spice_rack(tex):
    """Two steps of wood with twelve small jars."""
    s = Shape(265)
    s.box((-18, -5.5, 0), (18, 5.5, 1.2), "wood", 0.2, 1, grain="x")
    s.box((-18, -5.5, 1.2), (18, -0.4, 6.0), "wood", 0.2, 1, grain="x")
    s.box((-18, 4.6, 1.2), (18, 5.5, 3.4), "wood", 0.2, 1, grain="x")
    s.box((-18, -6.4, 0), (18, -5.5, 15.0), "wood", 0.2, 1, grain="x")
    tones = ((0.42, 0.06, 0.02), (0.50, 0.30, 0.03), (0.12, 0.16, 0.04), (0.20, 0.09, 0.03), (0.52, 0.42, 0.20), (0.05, 0.035, 0.03), (0.34, 0.15, 0.04), (0.16, 0.18, 0.06), (0.55, 0.22, 0.03), (0.40, 0.34, 0.24), (0.09, 0.05, 0.03), (0.46, 0.08, 0.03))
    r = random.Random(5)
    for k in range(12):
        if k == 9:
            continue
        x, y, z = -14.8 + (k % 6) * 5.9 + r.uniform(-0.3, 0.3), 2.2 if k < 6 else -2.9, 1.2 if k < 6 else 6.0
        jar(s, x, y, z, 2.35, 8.6, tones[k], "black", r.uniform(0.45, 0.95), 11, label=r.randrange(LABELS))
    return s, {**things(), "wood": _wood(tex, "#d9bf9c", 60)}, (512, 512)


def bin_kitchen(tex):
    """A tall bin of brushed steel with a pedal, 65 high."""
    s = Shape(266)
    s.lathe((0, 0, 0), [(0, 0.2), (14.2, 0), (14.8, 0.4), (14.8, 3.4), (14.5, 3.6)], "black", 36)
    s.lathe((0, 0, 0), [(14.5, 3.4), (14.5, 56.0), (14.8, 56.4), (14.8, 57.6)], "steel", 36, fine=1.1)
    s.lathe((0, 0, 0), [(14.8, 57.6), (15.0, 57.9), (15.0, 59.2), (14.2, 61.4), (10.0, 63.8), (0, 64.8)], "steel", 36, fine=1.1)
    s.lathe((0, 0, 0), [(14.65, 57.2), (14.62, 57.9)], "black", 36, fine=0.5)
    s.box((-4.0, 13.8, 0.8), (4.0, 19.2, 1.9), "black", 0.5, 2)
    s.box((-4.5, -16.0, 54.5), (4.5, -13.6, 60.0), "black", 0.6, 2)
    return s, {"steel": steel("z", "#babcbe", 0.28, smudge=0.14, hair=0.5), "black": Look("#1c1d1f", 0.5, dirt=0.35)}, (1024, 512)


def paper_towel(tex):
    """A roll of kitchen paper on an upright holder."""
    s = Shape(267)
    s.lathe((0, 0, 0), [(0, 0.1), (8.0, 0), (8.2, 0.4), (8.0, 1.5), (7.4, 1.8), (0, 1.8)], "wood", 28)
    s.rod((0, 0, 1.6), (0, 0, 31), 0.7, "steel", 12, 0)
    s.lathe((0, 0, 31), [(0.7, 0), (1.5, 0.5), (1.7, 1.4), (1.1, 2.2), (0, 2.4)], "steel", 14)
    s.lathe((0, 0, 1.9), [(2.1, 0), (5.7, 0), (5.9, 0.2), (5.9, 25.6), (5.7, 25.8), (2.1, 25.8), (2.1, 0)], "tissue", 30)
    s.loft([[(5.9 * math.cos(a) * k + dx, 5.9 * math.sin(a) * k + dy, z) for z, k in ((2.1, 1.0), (27.5, 1.0), (27.5, 1.02), (2.1, 1.02))] for a, k, dx, dy in ((0.5, 1.0, 0, 0), (0.2, 1.02, 0, 0), (-0.1, 1.06, 0.2, 0), (-0.35, 1.12, 0.9, -0.6), (-0.5, 1.2, 1.4, -1.8))], "tissue")
    return s, {"wood": _wood(tex, "#e0c6a2", 60), "steel": CHROME, "tissue": Look("#d8d6d0", 0.95, relief=_quilt(), picture_cm=3.2, deep=0.12, dirt=0.25, vary=0.03)}, (512, 512)


def dish_soap(tex):
    """Washing-up liquid, a sponge, a brush."""
    s = Shape(268)
    s.loft([[(-6.5 + u * k, v * k, z) for u, v in oblong(-3.3, 3.3, -1.9, 1.9, 1.7, 3)] for z, k in ((0, 0.94), (0.5, 1), (9, 1.0), (12, 0.86), (15.5, 0.92), (17.6, 0.66), (18.4, 0.42))], "liquid2", tint=(0.35, 0.50, 0.08))
    s.lathe((-6.5, 0, 18.2), [(1.35, 0), (1.35, 1.8), (0.9, 2.2), (0.7, 3.8), (0, 3.9)], "plastic", 14, tint=(0.62, 0.62, 0.58))
    s.box((-8.9, 1.88, 2.4), (-4.1, 1.96, 9.2), "pack", 0, skip="-y", fit=(0, -8.9 - 6 * 4.8, -8.9 + 2 * 4.8, 2, 2.4 - 6.8, 9.2), fine=1.5)
    s.box((0.2, -3.0, 0), (9.6, 3.4, 2.4), "sponge", 0.5, 2, turn=("z", 14, (5, 0, 0)))
    s.box((0.2, -3.0, 2.4), (9.6, 3.4, 3.2), "scour", 0.25, 1, turn=("z", 14, (5, 0, 0)))
    s.lathe((13.6, 1.5, 2.0), [(2.9, 0), (3.1, 0.4), (3.1, 1.4), (1.2, 2.4), (0, 2.6)], "beech", 18)
    s.lathe((13.6, 1.5, 0), [(0, 0), (2.8, 0.0), (2.7, 2.1)], "bristle", 18)
    s.pipe(bent([(13.6, 1.5, 4.2), (13.2, -1.0, 7.0), (12.4, -6.0, 9.2), (11.6, -11.6, 10.6)], 3), [0.8] * 3 + [0.7] * 6 + [0.9], "beech", 8)
    return s, {**things(), "liquid2": Look("#ffffff", 0.12, dirt=0.1, vary=0.04), "sponge": Look("#c9a53a", 0.95, vary=0.1, speckle=("#8a6c1c", 0.35, 0.36), grit=1.8, grit_size=0.35), "scour": Look("#35603a", 0.95, vary=0.15, grit=1.6, grit_size=0.2), "bristle": Look("#c4b896", 0.9, vary=0.12, grit=2.0, grit_size=0.25, dirt=0.5)}, (512, 512)


def tea_towel(tex):
    """A checked towel that hangs over the bar of an oven or a drawer: the origin is the middle of the bar, the wall behind it."""
    s = Shape(269)
    side = 512
    y, x = numpy.mgrid[0:side, 0:side] / side
    line = lambda t, n, w: ((t * n) % 1 < w).astype(float)
    a = 0.5 * line(x, 6, 0.42) + 0.5 * line(y, 6, 0.42)
    fine = 0.35 * line(x + 0.052, 6, 0.05) + 0.35 * line(y + 0.052, 6, 0.05)
    k = numpy.clip(a * 0.8 + fine, 0, 1)[:, :, None]
    tile = keep("check", Image.fromarray(((1 - k) * numpy.array([222, 216, 202]) + k * numpy.array([66, 92, 122])).astype(numpy.uint8)))
    _towel_over(s, -20, 20, 0, 0, 34, 25, (1, 1, 1), 1.0, 0.45, 5, 18, "check", 0.8)
    return s, {"check": Look("#ffffff", 0.95, picture=tile, picture_cm=24, normals=of(tex["linen"], "nor_gl"), steep=0.6, dirt=0.25, vary=0.04)}, (512, 512)


# ---------------------------------------------------------------- the kitchen of a restaurant: folded steel, nothing that is not needed


def pro_looks(tex=None):
    return {**things(), "sheet": steel("x", "#bcbec0", 0.30, smudge=0.07, dirt=0.25, vary=0.015, hair=0.4), "upright": steel("z", "#b8babc", 0.31, smudge=0.07, dirt=0.25, vary=0.015, hair=0.4), "bowl": steel("x", "#bbbdbf", 0.25, smudge=0.09, dirt=0.25, hair=0.4), "dark": Look("#17181a", 0.55, dirt=0.35), "iron": Look("#1c1c1d", 0.62, 0.2, grit=0.5, vary=0.12, dirt=0.3),
            "gn": steel("x", "#b2b4b6", 0.24, smudge=0.14, dirt=0.35), "board_green": Look("#3f7a4a", 0.6, scratch=0.6, dirt=0.2), "board_red": Look("#a3382c", 0.6, scratch=0.6, dirt=0.2), "board_white": Look("#cfcdc4", 0.6, scratch=0.5, dirt=0.25), "crate": Look("#ffffff", 0.6, dirt=0.4, grit=0.2, scratch=0.4)}


def _leg(s, x, y, top, size=2.0):
    s.box((x - size, y - size, 4.5), (x + size, y + size, top), "upright", 0.25, 1, skip="-z+z")
    s.lathe((x, y, 0), [(0, 0.1), (2.3, 0), (2.3, 1.2), (1.3, 1.8), (1.3, 4.8)], "dark", 10)


def _steel_top(s, x0, x1, deep, z=90.0, upstand=10.0, holes=()):
    """A worktop folded from one sheet, its front edge round, a rim against the wall."""
    front = [(deep - 1.6, z), (deep - 0.5, z - 0.45), (deep, z - 1.6), (deep, z - 4.6), (deep - 0.4, z - 5.0), (deep - 1.2, z - 5.0)]
    lines = [x0] + [v for h in holes for v in h[:2]] + [x1]
    for k in range(0, len(lines), 2):  # between the holes the whole depth
        s.profile([(0, z - 5.0), (0, z)] + front, lines[k], lines[k + 1], "sheet", "x", 0, fine=1.2)
    for a, b, c, d in holes:
        s.profile([(d, z - 5.0), (d, z)] + front, a, b, "sheet", "x", 0, fine=1.2)
        s.box((a, 0, z - 5.0), (b, c, z), "sheet", 0, grain="x", skip="-y-x+x", fine=1.2)
    if upstand:
        s.box((x0, 0, z), (x1, 1.6, z + upstand), "sheet", 0.3, 1, grain="x", skip="-z")


def _tray(s, x, y, z, w, d, h, lip=1.0, full=None, turn=0, covered=False):
    """A deep tray of steel as every restaurant kitchen has them, `full` is the material of what is in it, a `covered` one shows only its edge."""
    first = marks(s)
    ring = lambda i, q, r: [(x + u, y + v, q) for u, v in oblong(-w / 2 + i, w / 2 - i, -d / 2 + i, d / 2 - i, r, 2)]
    s.loft([ring(1.2, z, 2.6), ring(-lip + 0.9, z + h, 3.2), ring(-lip + 0.9, z + h + 0.25, 3.2), ring(1.15, z + h + 0.1, 2.7)] if covered else [ring(1.6, z, 2.5), ring(1.2, z + 0.6, 2.8), ring(0.9, z + h - 0.3, 2.8), ring(-lip + 0.9, z + h, 3.2), ring(-lip + 0.9, z + h + 0.25, 3.2), ring(1.15, z + h + 0.1, 2.7), ring(1.5, z + (h * 0.62 if full else 0.9), 2.6)], "gn", caps=False)
    if not covered:
        s.loft([ring(1.45, z + (h * 0.62 if full else 0.9), 2.6), ring(w * 0.3, z + (h * 0.62 if full else 0.9) + (0.9 if full else 0), 2.0)], full or "gn")
    if turn:
        swing(s, first, turn, (x, y, z))


def steel_counter(tex):
    """150 wide, a shelf below with trays and a crate."""
    s = Shape(281)
    _steel_top(s, -75, 75, 70)
    for x in (-71.5, 71.5):
        for y in (4, 65):
            _leg(s, x, y, 85.2)
    s.box((-72, 3, 22.5), (72, 67, 26), "sheet", 0.4, 1, grain="x")
    s.box((-73, 62, 80), (73, 64, 85.5), "sheet", 0, grain="x", skip="+z-x+x")
    for k in range(4):
        _tray(s, -46 + 0.4 * k, 34, 26 + k * 2.6, 53, 32.5, 10.0 if k == 3 else 2.4)
    for k in range(2):
        _tray(s, 4.5, 34 - 0.5 * k, 26 + k * 6.2, 32.5, 26.5, 6.0, turn=90)
    x0, x1, y0, y1 = 28, 66, 14, 58
    s.box((x0, y0, 26), (x1, y1, 27.5), "crate", 0.2, tint=(0.22, 0.30, 0.42))
    for a, b in (((x0, y0), (x1, y0 + 1.2)), ((x0, y1 - 1.2), (x1, y1)), ((x0, y0), (x0 + 1.2, y1)), ((x1 - 1.2, y0), (x1, y1))):
        s.box((*a, 27), (*b, 47), "crate", 0.2, tint=(0.22, 0.30, 0.42))
        s.box((a[0] - 0.4, a[1] - 0.4, 44.6), (b[0] + 0.4, b[1] + 0.4, 47.4), "crate", 0.3, tint=(0.20, 0.28, 0.40))
    r = random.Random(4)
    for _ in range(22):
        x, y, q = r.uniform(33, 61), r.uniform(19, 53), r.uniform(3.0, 4.4)
        s.lump((x, y, 38 + r.uniform(-1, 4)), (q * 1.25, q, q * 0.9), "spud", r.randrange(99), 0.10, 0.8, 1, turn=r.uniform(0, 180), fine=0.8)
    return s, {**pro_looks(tex), "spud": Look("#a8824e", 0.8, vary=0.2, speckle=("#6d5230", 0.8, 0.38), grit=0.5, dirt=0.4)}, (1024, 1024)


def steel_sink(tex):
    """Two deep bowls and a draining board, a spring hose above them."""
    s = Shape(282)
    holes = ((-65, -20, 14, 60), (-14, 31, 14, 60))
    _steel_top(s, -70, 70, 70, holes=holes)
    for a, b, c, d in holes:
        _basin(s, a + 0.4, b - 0.4, c + 0.4, d - 0.4, 26, 90.0, 0.7, 4, "bowl", (0.5, 0.4), 3)
        s.box((a - 1, c - 1, 61.5), (b + 1, d + 1, 85.5), "sheet", 1.2, 2, grain="x", skip="+z", fine=0.5)
        cx, cy = (a + b) / 2, c + (d - c) * 0.4
        s.pipe([(cx, cy, 62), (cx, cy, 50), (cx, cy - 6, 46), (cx, 6, 46)], 2.2, "dark", 8, fine=0.5)
    for k in range(9):
        s.box((36 + k * 3.4, 12, 89.96), (37.4 + k * 3.4, 60, 90.3), "sheet", 0.15, 1, skip="-z")
    for x in (-66.5, 66.5):
        for y in (4, 65):
            _leg(s, x, y, 85.2)
    s.box((-67, 3, 16.5), (67, 67, 19), "sheet", 0.4, 1, grain="x")
    # The tap: an upright, a spring and the spray head.
    s.lathe((-17, 7.5, 90), [(3.2, 0), (3.2, 1.0), (2.2, 1.6), (2.2, 8)], "chrome", 18)
    s.rod((-17, 7.5, 97), (-17, 7.5, 150), 1.2, "chrome", 12, 0)
    s.pipe(bent([(-17, 7.5, 104), (-17, 14, 106.5), (-17, 24, 106.5), (-17, 27, 103)], 3), 1.1, "chrome", 10)
    curve = bent([(-17, 7.5, 150), (-17, 9, 160), (-17, 17, 166), (-17, 27, 160), (-17, 30, 148), (-17, 30.5, 132)], 8)
    s.pipe(curve, [1.75 if k % 2 else 1.25 for k in range(len(curve))], "chrome", 8)
    s.lathe((-17, 30.5, 118), [(0, 0), (2.6, 0.2), (2.8, 1.2), (2.0, 3.2), (1.6, 8), (1.6, 14)], "dark", 16)
    s.pipe([(-17, 31.6, 129), (-17, 34, 126), (-17, 34, 121.5)], 0.5, "chrome", 6)
    s.pipe([(-17, 7.5, 138), (-17, 20, 138), (-17, 29, 137)], 0.45, "chrome", 6)
    for x in (-20.6, -13.4):
        s.rod((-17, 7.5, 96), (x, 7.5, 96), 1.1, "chrome", 10)
        s.rod((x, 7.5, 96), (x + (x + 17) * 0.4, 11, 98), 0.55, "chrome", 8)
    for k in range(2):
        _tray(s, -30, 34, 19 + k * 2.4, 53, 32.5, 6.4 if k else 2.2)
    s.lathe((20, 34, 19), [(0, 0.2), (12.5, 0), (13.2, 0.5), (15.2, 25), (15.8, 25.6), (15.2, 26), (14.6, 25.2), (12.4, 1.2), (0, 1.0)], "crate", 22, tint=(0.50, 0.10, 0.07))
    return s, pro_looks(tex), (1024, 1024)


def range_pro(tex):
    """Six gas burners over two ovens, one still burning, a pan on another."""
    s = Shape(283)
    s.box((-60, 2, 14), (60, 70, 80), "sheet", 0.3, 1, grain="x", skip="-y+z", fine=0.6)
    for x in (-55, 55):
        for y in (8, 64):
            s.lathe((x, y, 0), [(0, 0.1), (3, 0), (3, 1.4), (2.1, 2.2), (2.1, 14)], "upright", 12)
    s.box((-60, 0, 80), (60, 72, 88), "sheet", 0.5, 2, grain="x", skip="-y")
    s.box((-60, 0, 88), (60, 2.4, 106), "sheet", 0.4, 1, grain="x", skip="-z")
    s.box((-57.5, 5, 88), (57.5, 67, 88.3), "dark", 0, skip="-z")
    s.profile([(70, 77), (72, 80), (72, 88), (70.2, 88)], -60, 60, "sheet", "x", 0.2)
    for k in range(8):
        x = -50.5 + k * 14.4
        s.lathe((x, 71.9, 83.6), [(2.9, 0), (2.9, 0.35), (2.3, 0.6), (2.2, 3.4), (1.9, 3.8), (0, 3.8)], "dark", 18, "y", fine=1.3)
        s.box((x - 0.16, 75.6, 83.8), (x + 0.16, 75.85, 85.5), "mark", 0)
    for x0, x1 in ((-59, -0.4), (0.4, 59)):
        s.box((x0 + 0.4, 69.8, 18), (x1 - 0.4, 73, 76), "sheet", 0.5, 2, grain="x", fine=1.1)
        s.rod((x0 + 6, 77.4, 70.5), (x1 - 6, 77.4, 70.5), 1.25, "chrome", 14, 0.2)
        for x in (x0 + 9, x1 - 9):
            s.rod((x, 72.8, 70.5), (x, 77.4, 70.5), 0.8, "chrome", 10, 0)
        s.box((x0 + 14, 72.9, 32), (x1 - 14, 73.15, 60), "pane", 0.05)
    for i in range(3):
        for j in range(2):
            x, y = -38.3 + i * 38.3, 21 + j * 30.5
            s.lathe((x, y, 88.3), [(7.4, 0), (7.2, 0.6), (5.4, 1.0), (5.2, 2.4), (4.6, 2.9), (0, 3.0)], "iron", 20, fine=0.8)
            half = 18.6
            for a in (-1, 1):
                s.box((x - half, y + a * 14.6 - 0.7, 90.2), (x + half, y + a * 14.6 + 0.7, 92.4), "iron", 0.25, 1, skip="-z")
                s.box((x + a * (half - 0.7) - 0.7, y - 14.6, 90.2), (x + a * (half - 0.7) + 0.7, y + 14.6, 92.4), "iron", 0.25, 1, skip="-z")
                s.box((x + a * 4.0 if a > 0 else x - half, y - 0.65, 90.6), (x + half if a > 0 else x - 4.0, y + 0.65, 92.4), "iron", 0.2, 1, skip="-z")
                s.box((x - 0.65, y + 4.0 if a > 0 else y - 14.6, 90.6), (x + 0.65, y + 14.6 if a > 0 else y - 4.0, 92.4), "iron", 0.2, 1, skip="-z")
                for b in (-1, 1):
                    s.box((x + a * 9.5 - 0.6, y + b * 9 - 5.4, 90.8), (x + a * 9.5 + 0.6, y + b * 9 + 5.4, 92.4), "iron", 0.2, 1, skip="-z")
    for k in range(18):  # the burner in front on the right was never turned off
        a = k * math.pi / 9
        x, y = 38.3 + 5.4 * math.cos(a), 51.5 + 5.4 * math.sin(a)
        s.lathe((x, y, 90.4), [(0.42, 0), (0.5, 0.6), (0.25, 1.7), (0, 2.6)], "flame", 5, node="Glow")
    first = marks(s)
    s.lathe((0, 0, 0), [(0, 0.0), (10.0, 0), (10.8, 0.5), (13.2, 4.8), (13.4, 5.2), (13.0, 5.2), (10.4, 0.9), (0, 0.6)], "coat", 28)
    s.pipe(bent([(12.6, 0, 4.2), (17, 0, 6.6), (24, 0, 8.6), (33, 0, 9.4)], 3), 0.75, "iron", 8)
    s.lathe((0, 0, 0), [(11.2, 1.5), (6, 1.7), (0, 1.6)], "tomato", 22)
    turned(s, first, -38.3, 51.5, 92.4, 118)
    return s, {**pro_looks(tex), "pane": Look("#0c0c0d", 0.08, smudge=0.14), "mark": Look("#c9c9c4", 0.5), "tomato": TOMATO}, (1024, 1024)


def _baffles(count=24):
    """The filters of a hood: upright slats, dark between them."""
    x = (numpy.arange(768) + 0.5) / 768 * count % 1
    a = numpy.where(x < 0.62, 150 + 60 * numpy.sin(x / 0.62 * math.pi), 24)
    i = Image.fromarray(numpy.tile(a[None, :], (256, 1)).astype(numpy.uint8), "L").convert("RGB")
    d = ImageDraw.Draw(i)
    for k in range(5):
        d.line((k * 192, 0, k * 192, 256), fill="#3a3c3e", width=10)
    d.rectangle((0, 0, 767, 255), outline="#8a8c8e", width=10)
    return keep("baffles", i)


def hood_pro(tex):
    """A canopy 200 x 110 that hangs a metre below the ceiling, filters inside, two long lamps."""
    s = Shape(284)
    s.box((-30, -78, -52), (30, -32, 0), "sheet", 0.3, 1, grain="z", skip="+z-z", fine=0.7)
    s.box((-32, -80, -3), (32, -30, 0), "sheet", 0.2, 1, skip="+z", fine=0.5)
    outer = [(-110, -52), (-40, -52), (0, -78), (0, -100), (-1.4, -100), (-1.4, -79), (-40.6, -53.4), (-108.6, -53.4), (-108.6, -100), (-110, -100)]
    for x in (-100, 98.6):
        s.profile([(-110, -100), (-110, -52), (-40, -52), (0, -78), (0, -100)], x, x + 1.4, "sheet", "x", 0, grain="z", fine=0.8)
    s.profile([(-40, -52), (0, -78), (0, -100), (-1.4, -100), (-1.4, -78.8), (-40.5, -53.4), (-108.6, -53.4), (-108.6, -100), (-110, -100), (-110, -52)], -98.6, 98.6, "sheet", "x", 0, grain="x")
    s.box((-98.6, -108.6, -99.2), (98.6, -100, -97.4), "sheet", 0.2, 1, grain="x")  # the gutter for the fat
    s.box((-98.6, -10, -99.2), (98.6, -1.4, -97.4), "sheet", 0.2, 1, grain="x")
    s.profile([(-100, -98), (-60, -72), (-59, -73.2), (-99, -99.2)], -98.6, 98.6, "filter", "x", 0, fit=(0, -98.6, 98.6, 1, -100, -60))
    s.profile([(-60, -72), (-12, -80), (-12, -81.4), (-60.6, -73.4)], -98.6, 98.6, "sheet", "x", 0, fine=0.7)
    for x in (-50, 50):
        s.box((x - 34, -34, -80.2), (x + 34, -22, -78.0), "sheet", 0.3, 1, turn=("x", -9.5, (x, -28, -79)))
        s.box((x - 32, -32.4, -80.9), (x + 32, -23.6, -80.0), "lamp", 0.2, 1, node="Glow", turn=("x", -9.5, (x, -28, -79)))
    for x in (-92, 92):
        for y in (-104, -36):
            s.rod((x, y, -53), (x, y, 0), 0.5, "upright", 6, 0)
    swing(s, {}, 180, (0, 0, 0))  # drawn from the wall outwards, but the room lies the other way
    return s, {**pro_looks(tex), "filter": Look("#d0d2d4", 0.32, 0.85, picture=_baffles(), dirt=0.4)}, (1024, 1024)


def _colander(s, x, y, z, r=14, h=11):
    s.lathe((x, y, z), [(r * 0.5, 0), (r * 0.55, 1.6), (r * 0.86, h * 0.45), (r, h), (r + 0.8, h + 0.1), (r - 0.3, h + 0.2), (r * 0.82, h * 0.45), (r * 0.5, 2.0), (0, 1.8)], "holes", 22)


def steel_shelf_pots(tex):
    """An open rack, 140 x 50 x 185: pots, trays, bowls, boards and a sieve. Shelves at 25, 70, 115 and 160."""
    s = Shape(285)
    for x in (-68, 68):
        for y in (3, 47):
            s.box((x - 1.7, y - 1.7, 3), (x + 1.7, y + 1.7, 185), "upright", 0.25, 1, skip="-z")
            s.lathe((x, y, 0), [(0, 0), (2.0, 0), (2.0, 1.4), (1.2, 3.2)], "dark", 10)
    for z in (22, 67, 112, 157):
        s.box((-70, 1, z), (70, 49, z + 3), "sheet", 0.35, 1, grain="x")
    pot(s, -48, 26, 25, 17.5, 26, True, 20, sides=17, knob="pot")
    pot(s, -8, 25, 25, 16, 21, True, -15, sides=17, knob="pot")
    pot(s, 27, 26, 25, 13, 16, True, 40, sides=15, knob="pot")
    pot(s, 54, 24, 25, 10, 12, False, 10, sides=14)
    for k in range(4):
        _tray(s, -40 + 0.5 * (k % 2), 25, 70 + k * 3.2, 53, 32.5, 9.5 if k == 3 else 3.0, covered=k < 3)
    for k in range(3):
        _tray(s, 6.0, 25 + 0.4 * (k % 3), 70 + k * 3.2, 32.5, 26.5, 14 if k == 2 else 3.0, turn=90, covered=k < 2)
    for k, m in enumerate(("board_green", "board_red", "board_white", "board_white")):
        s.box((30 + k * 2.6, 4, 70), (31.8 + k * 2.6, 44, 98 - (k == 3) * 4), m, 0.3, 1, turn=("y", 5, (30 + k * 2.6, 24, 70)))
    _colander(s, 55, 24, 70)
    for k in range(4):  # bowls inside each other
        q = 20 - k * 2.4
        s.lathe((-46, 25, 115 + k * 1.6), ([(0, 0.2), (q * 0.35, 0), (q * 0.7, q * 0.16)] if k == 0 else []) + [(q * 0.94, q * 0.42), (q, q * 0.62), (q + 0.6, q * 0.63), (q - 0.3, q * 0.60), (q * 0.9, q * 0.42)] + ([(q * 0.6, q * 0.14), (0, 0.8)] if k == 3 else [(q * 0.74, q * 0.24)]), "bowl", 17)
    pan_at = marks(s)
    for k in range(4):
        first = marks(s)
        pan(s, 0, 0, 0, 14 - k * 0.9, 4.4, sides=14, long=19, covered=k < 3)
        turned(s, first, 2 + k * 0.6, 22, 115 + k * 2.2, 62 - 5 * k)
    pile(s, 37, 24, 115, 9, 13.6, seed=9, sides=16)
    for k in range(3):
        jar(s, 57 + (k % 2) * 1.5, 11 + k * 13, 115, 5.2, 19 - k, ((0.55, 0.42, 0.20), (0.32, 0.10, 0.04), (0.60, 0.57, 0.50))[k], "pot", 0.8, 12, label=(3, 9, 6)[k])
    for x, w, h, cell in ((-52, 30, 24, 8), (-19, 28, 20, 12)):
        s.box((x - w / 2, 8, 160), (x + w / 2, 42, 160 + h), "card", 0.3, 1)
        s.box((x - 2.6, 7.95, 160 + h - 0.02), (x + 2.6, 42.05, 160 + h + 0.08), "tape", 0, skip="-z")
    pot(s, 19, 25, 160, 14, 17, False, 70, sides=16)
    for k in range(6):
        tin(s, 44 + (k % 3) * 9.4, 14 + (k // 3) * 11 + (k % 2), 160, 4.6, 11.5, (3, 3, 11)[k % 3], 12, plain=True)
    return s, {**pro_looks(tex), "holes": Look("#b9bbbd", 0.24, 1.0, speckle=("#1a1b1c", 0.7, 0.36), dirt=0.2), "card": Look("#a8865a", 0.9, vary=0.06, dirt=0.3, grit=0.2), "tape": Look("#c2a877", 0.3)}, (1024, 1024)


def pass_counter(tex):
    """Where plates wait for the waiters: a counter of steel, above it a shelf with warm lamps and a rail with orders."""
    s = Shape(286)
    s.box((-100, -40, 85), (100, 40, 90), "sheet", 0.6, 2, grain="x", fine=1.1)
    s.box((-98, -37, 12), (98, 37, 85), "sheet", 0.2, 1, grain="x", skip="-z+z", fine=0.7)
    s.box((-96, -34, 0), (96, 34, 12), "dark", 0, skip="-z+z")
    for side in (-1, 1):
        for k in range(4):
            x = -97.5 + k * 48.8
            s.box((x + 0.4, side * 37, 14), (x + 48.4, side * 38.2, 83), "sheet", 0.3, 1, grain="x", tint=(1 - 0.03 * (k % 2),) * 3, fine=0.8) if side > 0 else s.box((x + 0.4, -38.2, 14), (x + 48.4, -37, 83), "sheet", 0.3, 1, grain="x", fine=0.8)
            s.box((x + 16, side * 38.0 if side > 0 else -40.2, 74), (x + 33, 40.2 if side > 0 else -38.0, 75.6), "chrome", 0.5, 1)
    for x in (-94, 94):
        s.box((x - 1.8, -1.8, 90), (x + 1.8, 1.8, 140), "upright", 0.3, 1, skip="-z+z")
    s.box((-98, -20, 140), (98, 20, 143), "sheet", 0.5, 2, grain="x")
    s.box((-90, -7, 136.0), (90, 7, 140), "sheet", 0.4, 1, grain="x", skip="+z")
    for x in (-60, -20, 20, 60):
        s.rod((x, 0, 136), (x, 0, 128), 0.4, "dark", 8, 0)
        s.lathe((x, 0, 117), [(9.0, 0), (8.6, 2.6), (6.0, 7.0), (2.4, 9.6), (1.6, 11.6), (0, 11.8)], "copper", 20)
        s.lathe((x, 0, 117), [(9.0, 0), (8.2, 2.6), (5.6, 6.4), (0, 7.0)], "glowside", 20)
        s.lathe((x, 0, 118.4), [(0, 0), (2.6, 0.6), (3.4, 2.4), (2.4, 4.4)], "lamp", 12, node="Glow")
    s.box((-88, 20, 140.6), (88, 21.4, 142.8), "chrome", 0.3, 1)
    r = random.Random(6)
    for k, x in enumerate((-72, -61, -47, -38, -8, 3, 41)):
        h = r.uniform(10, 17)
        s.loft([[(x - 3.8, 21.45 + b, z), (x + 3.8, 21.45 + b, z), (x + 3.8, 21.6 + b, z), (x - 3.8, 21.6 + b, z)] for z, b in ((141.4, 0), (141.4 - h * 0.5, 0.1), (141.4 - h, 0.9 + 0.5 * (k % 2)))], "order", fit=(0, x - 3.8, x + 3.8, 2, 141.4 - h, 141.4), fine=1.5)
    for x, y, kind in ((-58, 6, 0), (-20, -2, 1), (21, 5, 0)):
        plate(s, x, y, 90, 14, "china", 26)
        if kind == 0:
            pool(s, splash(x + 0.6, y, 6.2, 3 + x * 0.01, 1.0, 10, 22, 0.25), 90.75, "sauce", 0.25)
            _steak(s, x - 0.5, y + 1.4, 90.9, 20, 3, 4)
            for k in range(6):
                _bean(s, x - 4.0 + k * 0.7, y - 4.6 + (k % 3) * 0.5, 91.0 + (k // 3) * 0.7, 10 + k * 9)
            for k in range(3):
                s.lump((x + 5.4 - k * 1.6, y - 3.6 - k * 0.8, 92.0), (1.9, 1.6, 1.4), "potato", k + 2, 0.12, 0.8, 1)
        else:
            for k in range(9):
                a, q = r.uniform(0, 6.28), r.uniform(0, 5)
                s.lump((x + q * math.cos(a), y + q * math.sin(a), 91.4 + k * 0.25), (2.6, 1.6, 0.55), "leaf", k + 1, 0.3, 0.8, 1, turn=r.uniform(0, 180))
            for a in (0.4, 2.0, 3.9, 5.2):
                s.lump((x + 4 * math.cos(a), y + 4 * math.sin(a), 93.2), (1.5, 1.5, 1.4), "tomato", int(a * 9), 0.03, 1, 1)
    pile(s, 66, -4, 90, 10, 13.8, seed=3, sides=22)
    for k in range(3):
        s.cushion((-94 + 0.3 * k, -14, 90 + k * 1.1), (-78, 10 - k * 0.6, 91.2 + k * 1.1), "linen", 0.5, 0.2, 0.9, 2)
    paper = Image.new("RGB", (96, 192), "#dcdad2")
    d = ImageDraw.Draw(paper)
    for k in range(12):
        d.rectangle((10, 14 + k * 14, 10 + r.uniform(24, 72), 19 + k * 14), fill="#3a3c42")
    return s, {**pro_looks(tex), "copper": Look("#b06a42", 0.24, 1.0, vary=0.04, smudge=0.12, dirt=0.3), "glowside": Look("#d8b58a", 0.4), "order": Look("#ffffff", 0.8, picture=keep("order", paper), dirt=0.05), "linen": cloth(tex["linen"], 27, "#cfcabd", 0.92)}, (1024, 1024)


def stock_pots(tex):
    """Two tall pots for stock, one open with a ladle in it."""
    s = Shape(287)
    pot(s, -19, -2, 0, 17.5, 34, True, 15, sides=32, knob="pot")
    s.lathe((17, 4, 0), [(0, 0), (13.4, 0), (14.3, 0.8), (14.4, 1.6), (14.4, 25.6), (14.8, 26), (14.7, 26.3), (14.1, 26.1), (14.0, 19.5), (0, 19.3)], "pot", 30)
    s.lathe((17, 4, 0), [(14.0, 19.55), (7, 19.7), (0, 19.8)], "stock", 26)
    for side in (-1, 1):
        s.pipe(bent([(17 + side * 14.2, 0.4, 21), (17 + side * 17, 0.9, 21.6), (17 + side * 18, 4, 21.7), (17 + side * 17, 7.1, 21.6), (17 + side * 14.2, 7.6, 21)], 3), 0.55, "pot", 6)
    s.pipe(bent([(13, 0, 14), (9, -4, 24), (4.6, -8, 34.5), (3.0, -9.4, 38), (3.6, -10.4, 39)], 3), 0.5, "steel", 8)
    return s, {**pro_looks(tex), "stock": Look("#8a5a22", 0.12, vary=0.25, dirt=0.1)}, (512, 512)


def fridge_pro(tex):
    """Two tall doors of steel, a grille above them with a small display. 140 x 80 x 205."""
    s = Shape(288)
    s.box((-70, 0, 14), (70, 74, 205), "upright", 0.4, 1, skip="-z-y", fine=0.5)
    for x in (-63, 63):
        for y in (8, 68):
            s.lathe((x, y, 0), [(0, 0.1), (3, 0), (3, 1.4), (2.2, 2.2), (2.2, 14.5)], "upright", 12)
    s.box((-69.6, 73.8, 187), (69.6, 76.4, 204.6), "upright", 0.4, 1)
    for k in range(6):
        s.box((-64, 76.2, 189.2 + k * 2.3), (18, 76.8, 190.2 + k * 2.3), "dark", 0, skip="-y", fine=0.6)
    s.box((34, 76.3, 191.5), (60, 76.8, 200), "pane", 0.15)
    s.box((36, 76.75, 193), (50, 76.85, 198.5), "clock", 0, node="Glow", skip="-y-x+x-z+z", fit=(0, 36, 50, 2, 193, 198.5))
    s.pictures = {"Glow": {"emissive": _clock_picture("3 °C", "#ff5a4a", (256, 100))}}
    s.box((-69, 73.8, 15), (69, 74.8, 186.5), "gap", 0, skip="-y", fine=0.2)
    for x0, x1, grip in ((-69.6, -0.3, -7.5), (0.3, 69.6, 7.5)):
        s.box((x0, 74.8, 15.4), (x1, 80, 186.2), "upright", 0.7, 2, fine=1.1)
        _pull(s, grip, 104, 44, 80.0, True, "chrome", 0.95, 4.4)
        out = x0 + 1.2 if x0 < -1 else x1 - 1.2
        for z in (24, 178):
            s.box((out - 1.4, 78.0, z - 4), (out + 1.4, 81.2, z + 4), "chrome", 0.5, 1)
    s.box((14, 80.0, 128), (28, 80.1, 147), "note", 0, skip="-y", fit=(0, 14, 14 + 42, 2, 128, 147), fine=2)
    return s, {**pro_looks(tex), "pane": Look("#0b0b0c", 0.08), "note": Look("#ffffff", 0.75, picture=_notes(), dirt=0.05, vary=0.02)}, (1024, 1024)


def knife_rail(tex):
    """Seven knives on a magnetic strip of 60."""
    s = Shape(289)
    s.box((-30, 0, -2.4), (30, 1.8, 2.4), "rail", 0.3, 1, grain="x")
    s.box((-29, 1.75, -0.8), (29, 1.95, 0.8), "dark", 0.05, grain="x")
    for k, (x, long, wide, grip, tone) in enumerate(((-25, 24, 2.6, 12.5, 0), (-17.5, 21, 2.3, 12, 0), (-10.5, 26, 1.7, 12.5, 0), (-4.0, 16, 1.6, 11, 1), (3.0, 20, 4.6, 12, 0), (13.0, 14, 1.4, 10.5, 1), (20.0, 23, 2.4, 12.5, 0))):
        first = marks(s)
        s.loft([[(x + u, 2.0 + v, z) for u, v in ((-wide / 2 + q, 0.05), (wide / 2 - e, 0.18), (wide / 2 - e, 0.24), (-wide / 2 + q, 0.40))] for z, q, e in ((4.5, 0.0, 0.1), (1.0, 0, 0.0), (4.5 - long * 0.62, 0, wide * 0.12), (4.5 - long * 0.9, 0, wide * 0.5), (4.5 - long, 0, wide * 0.92))], "blade", fine=1.3)
        s.loft([[(x - wide * 0.1 + u * 1.15 * w, 2.25 + v * 0.95, z) for u, v in ((1, 0), (0.7, 0.75), (-0.7, 0.75), (-1, 0), (-0.7, -0.75), (0.7, -0.75))] for z, w in ((4.3, 0.95), (5.2, 1.05), (4.5 + grip * 0.55, 0.95), (4.0 + grip, 1.2), (4.6 + grip, 0.85))], "black" if tone == 0 else "beech")
        swing(s, first, (-2, 1, 0, 2, -1, 1, 0)[k], (x, 2, 1), "Y")
    return s, {**pro_looks(tex), "rail": steel("x", rough=0.3), "blade": steel("z", "#c2c4c6", 0.16, smudge=0.12, dirt=0.15)}, (512, 512)
