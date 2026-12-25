"""Builds the ground floors of the street's houses: shops with what is behind their panes and before their doors, house doors,
and the small things that hang and stand there. Runs in Blender's Python, after fronts_signs.py has drawn the sheets:

    /opt/bl/bin/python -I fronts_signs.py a b shutter paint
    /opt/bl/bin/python -I build_fronts_shops.py Deli Bar Coffee      # or without names: all

Centimetres, x to the right as seen from the street, y towards the street, z up; the wall plane is y = 0. A ground floor is
406.4 high (`fronts_lib.GROUND`) and fills its whole rectangle.
"""
import contextlib
import functools
import json
import math
import pathlib
import random
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import fronts_lib as fronts
import fronts_signs as signs

import bmesh
import bpy
import mathutils
import numpy

street, lib = fronts.street, fronts.lib
V = mathutils.Vector
GROUND = fronts.GROUND
PACKAGE = "fronts_shops"
LIGHTS = {}  # name: [(middle, half size, "warm" or "cold")], where light comes out of a lit shop
SOLID = {}  # name: [(low corner, high corner, material)], what stands on the pavement


# ---------------------------------------------------------------- many small things in one mesh


class Batch:
    """Collects faces that take their picture from a sheet: goods, papers, tubes, crates. A key names the place on the sheet,
    keys with a dot are plain colours."""

    def __init__(self, sheet):
        self.sheet, self.points, self.faces, self.uvs, self.soft = sheet, [], [], [], []
        self.frame = None  # (origin, degrees around z or a matrix): what follows is built around its own zero point

    def _put(self, p):
        if not self.frame:
            return p
        (ox, oy, oz), yaw = self.frame
        if isinstance(yaw, mathutils.Matrix):
            q = yaw @ V(p)
            return (ox + q.x, oy + q.y, oz + q.z)
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        return (ox + p[0] * c - p[1] * s, oy + p[0] * s + p[1] * c, oz + p[2])

    def face(self, points, uvs, way=None, soft=False):
        """`way` is a direction the face looks to; the order of the points is turned to fit."""
        if way is not None:
            a, b, c = V(points[0]), V(points[1]), V(points[2])
            n = (b - a).cross(c - a)
            if n.length < 1e-9 and len(points) > 3:
                n = (V(points[2]) - a).cross(V(points[3]) - a)
            if n.dot(V(way)) < 0:
                points, uvs = list(reversed(points)), list(reversed(uvs))
        at = len(self.points)
        self.points += [self._put(p) for p in points]
        self.faces.append(tuple(range(at, at + len(points))))
        self.uvs.append(list(uvs))
        self.soft.append(soft)

    def mesh(self, points, faces, uvs, soft=True):
        """A piece with shared points: `uvs` holds a list for each face."""
        at = len(self.points)
        self.points += [self._put(p) for p in points]
        self.faces += [tuple(i + at for i in f) for f in faces]
        self.uvs += uvs
        self.soft += [soft] * len(faces)

    def sheet_of(self, x0, z0, x1, z1, y, key, back=False):
        """Paper on the plane y, seen from the street (or from inside)."""
        u0, v0, u1, v1 = self.sheet.uv(key)
        p, uv = [(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
        if back:
            uv = [(u1, v0), (u0, v0), (u0, v1), (u1, v1)]
        self.face(p, uv, (0, -1 if back else 1, 0))

    def paper(self, x, z, w, key, y, tilt=0.0, h=None, bend=0.0):
        """A poster or sticker of width w around (x, z), its height from the picture, turned a little."""
        _, _, pw, ph = self.sheet.layout()[key]
        h = h or w * ph / pw
        c, s = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
        p = [(x + a * w / 2 * c - b * h / 2 * s, y + (bend if b > 0 else 0), z + a * w / 2 * s + b * h / 2 * c) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        u0, v0, u1, v1 = self.sheet.uv(key)
        self.face(p, [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], (0, 1, 0))

    def box(self, lo, hi, key, side=None, top=None, yaw=0.0, skip="", front_only=False):
        """A box whose front carries the picture. Its sides take the colour of the picture's edge, or `side`."""
        (x0, y0, z0), (x1, y1, z1) = lo, hi
        u0, v0, u1, v1 = self.sheet.uv(key)
        plain = key.startswith(".")
        e = (u1 - u0) * 0.03
        cx, cy, c, s = (x0 + x1) / 2, (y0 + y1) / 2, math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        t = (lambda x, y, z: (cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c, z)) if yaw else (lambda x, y, z: (x, y, z))
        turn = (lambda w: (w[0] * c - w[1] * s, w[0] * s + w[1] * c, w[2])) if yaw else (lambda w: w)
        full = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
        S = self.sheet.uv(side) if side else (u0, v0, u1, v1) if plain else (u0 + e * .3, v0, u0 + e, v1)
        T = self.sheet.uv(top or side) if (top or side) else (u0, v0, u1, v1) if plain else (u0, v1 - (v1 - v0) * .02, u1, v1 - (v1 - v0) * .004)
        edge = lambda r: [(r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])]
        sides = (("+y", [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], full, (0, 1, 0)),
                 ("-x", [(x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1)], edge(S), (-1, 0, 0)),
                 ("+x", [(x1, y1, z0), (x1, y0, z0), (x1, y0, z1), (x1, y1, z1)], edge(S), (1, 0, 0)),
                 ("+z", [(x0, y1, z1), (x1, y1, z1), (x1, y0, z1), (x0, y0, z1)], edge(T), (0, 0, 1)),
                 ("-z", [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], edge(T), (0, 0, -1)),
                 ("-y", [(x1, y0, z0), (x0, y0, z0), (x0, y0, z1), (x1, y0, z1)], full if plain else edge(S), (0, -1, 0)))
        for name, p, uv, way in sides:
            if name not in skip and not (front_only and name != "+y"):
                self.face([t(*q) for q in p], uv, turn(way))

    def lathe(self, at, profile, key, sides=8, sweep=360, start=0, cap=None, u=(0, 1)):
        """A round thing. `profile` is (radius, height, v on the picture 0..1); with sweep 180 only the half towards the street."""
        u0, v0, u1, v1 = self.sheet.uv(key)
        n = sides + (0 if sweep == 360 else 1)
        angle = lambda i: math.radians(start + sweep * i / sides)
        points = [(at[0] + r * math.cos(angle(i)), at[1] + r * math.sin(angle(i)), at[2] + h) for r, h, _ in profile for i in range(n)]
        faces, uvs = [], []
        pu = lambda i: u0 + (u1 - u0) * ((1 - i / sides) if sweep != 360 else abs(((i / sides) * 2) % 2 - 1))
        for k in range(len(profile) - 1):
            for i in range(sides):
                j = (i + 1) % n if sweep == 360 else i + 1
                va, vb = v0 + (v1 - v0) * profile[k][2], v0 + (v1 - v0) * profile[k + 1][2]
                a, b, c, d = k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i
                fa, ua = (a, b, c, d), [(pu(i), va), (pu(i + 1), va), (pu(i + 1), vb), (pu(i), vb)]
                if profile[k][0] < 1e-6:
                    fa, ua = (a, c, d), [ua[0], ua[2], ua[3]]
                elif profile[k + 1][0] < 1e-6:
                    fa, ua = (a, b, c), ua[:3]
                faces.append(fa)
                uvs.append(ua)
        self.mesh(points, faces, uvs)
        if cap:
            r, h, _ = profile[-1]
            q = self.sheet.uv(cap)
            m = ((q[0] + q[2]) / 2, (q[1] + q[3]) / 2)
            self.face([(at[0] + r * math.cos(angle(i)), at[1] + r * math.sin(angle(i)), at[2] + h) for i in range(n)], [m] * n, (0, 0, 1))

    def tube(self, points, radius, key, sides=6, ends=True):
        """A bent round bar through the points."""
        points = [V(p) for p in points]
        q = self.sheet.uv(key)
        rings, up, n = [], None, len(points)
        for i, p in enumerate(points):
            d = points[min(i + 1, n - 1)] - points[max(i - 1, 0)]
            if d.length < 1e-6:
                d = V((0, 0, 1))
            d.normalize()
            if up is None:
                up = d.orthogonal().normalized()
            up = up - d * up.dot(d)
            up = up.normalized() if up.length > 1e-6 else d.orthogonal().normalized()
            side = d.cross(up)
            rings.append([tuple(p + (up * math.cos(2 * math.pi * k / sides) + side * math.sin(2 * math.pi * k / sides)) * radius) for k in range(sides)])
        faces, uvs = [], []
        at = lambda a, b: (q[0] + (q[2] - q[0]) * a, q[1] + (q[3] - q[1]) * b)
        for i in range(n - 1):
            for k in range(sides):
                j = (k + 1) % sides
                faces.append((i * sides + k, i * sides + j, (i + 1) * sides + j, (i + 1) * sides + k))
                uvs.append([at(k / sides, i / n), at((k + 1) / sides, i / n), at((k + 1) / sides, (i + 1) / n), at(k / sides, (i + 1) / n)])
        if ends:
            faces += [tuple(reversed(range(sides))), tuple((n - 1) * sides + k for k in range(sides))]
            uvs += [[at(.5, .5)] * sides] * 2
        self.mesh([p for r in rings for p in r], faces, uvs)

    def cloth(self, rows, key, thick=0.5, part=(0, 0, 1, 1), under=None):
        """A sheet of cloth through rows of points, from the upper edge down; both sides show the picture, the lower one darker
        when `under` names another colour. Rows run from left to right as seen from the street."""
        U0, V0, U1, V1 = self.sheet.uv(key)
        u0, v0, u1, v1 = U0 + (U1 - U0) * part[0], V0 + (V1 - V0) * part[1], U0 + (U1 - U0) * part[2], V0 + (V1 - V0) * part[3]
        n, m = len(rows), len(rows[0])
        P = [[V(p) for p in r] for r in rows]
        N = [[None] * m for _ in range(n)]
        for i in range(n):
            for j in range(m):
                a, b = P[min(i + 1, n - 1)][j] - P[max(i - 1, 0)][j], P[i][min(j + 1, m - 1)] - P[i][max(j - 1, 0)]
                k = b.cross(a)
                k = k.normalized() if k.length > 1e-6 else V((0, 0, 1))
                N[i][j] = k if k.z > 0 or (abs(k.z) < .2 and k.y > 0) else -k
        length = [0.0]
        for i in range(1, n):
            length.append(length[-1] + sum((P[i][j] - P[i - 1][j]).length for j in range(m)) / m)
        uv = lambda i, j: (u0 + (u1 - u0) * j / (m - 1), v1 - (v1 - v0) * length[i] / length[-1])
        points = [tuple(P[i][j]) for i in range(n) for j in range(m)] + [tuple(P[i][j] - N[i][j] * thick) for i in range(n) for j in range(m)]
        faces, uvs, low = [], [], n * m
        q = self.sheet.uv(under) if under else None
        for i in range(n - 1):
            for j in range(m - 1):
                f = (i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1)
                t = [uv(i, j), uv(i + 1, j), uv(i + 1, j + 1), uv(i, j + 1)]
                if (P[i + 1][j] - P[i][j]).cross(P[i][j + 1] - P[i][j]).dot(N[i][j]) < 0:
                    f, t = tuple(reversed(f)), list(reversed(t))
                faces.append(f)
                uvs.append(t)
                faces.append(tuple(low + x for x in reversed(f)))
                uvs.append(list(reversed(t)) if not q else [(q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3])])
        self.mesh(points, faces, uvs)
        rim = [(0, j) for j in range(m)] + [(i, m - 1) for i in range(1, n)] + [(n - 1, j) for j in range(m - 2, -1, -1)] + [(i, 0) for i in range(n - 2, 0, -1)]
        middle = sum((P[i][j] for i, j in rim), V()) / len(rim)
        for a, b in zip(rim, rim[1:] + rim[:1]):
            pa, pb = P[a[0]][a[1]], P[b[0]][b[1]]
            self.face([tuple(pa), tuple(pb), tuple(pb - N[b[0]][b[1]] * thick), tuple(pa - N[a[0]][a[1]] * thick)], [uv(*a), uv(*b), uv(*b), uv(*a)], (pa + pb) / 2 - middle)

    def triangles(self):
        return sum(len(f) - 2 for f in self.faces)


# ---------------------------------------------------------------- pieces made by others, painted from the sheet


@functools.lru_cache(None)
def shape_of(name, target, size=None, part=None):
    """A free model as points, faces and texture coordinates in cm around the middle of its foot, made of about `target` triangles."""
    was = {o.name for o in bpy.data.objects}
    objects = lib.load(signs.model(name))
    if part:
        for o in [o for o in objects if part not in o.name]:
            objects.remove(o)
            bpy.data.objects.remove(o)
    o = lib.join(objects, f"piece {name}")
    now = lib.triangles(o)
    if now > target:
        m = o.modifiers.new("slim", "DECIMATE")
        m.ratio = target / now
        lib.select([o])
        bpy.ops.object.modifier_apply(modifier="slim")
    me = o.data
    p = numpy.empty(len(me.vertices) * 3, numpy.float32)
    me.vertices.foreach_get("co", p)
    p = p.reshape(-1, 3) * (100, -100, 100)
    lo, hi = p.min(0), p.max(0)
    p -= [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]]
    if size:
        p *= size / max(hi - lo)
    uv = me.uv_layers[0].data
    faces = [tuple(reversed(f.vertices)) for f in me.polygons]
    uvs = [[tuple(uv[i].uv) for i in reversed(f.loop_indices)] for f in me.polygons]
    for x in [x for x in bpy.data.objects if x.name not in was]:
        bpy.data.objects.remove(x)
    return p, faces, uvs


def piece(batch, shape, key, at, turn=(0, 0, 0), scale=1.0):
    """Puts a free model down, turned by degrees around x, y and z."""
    p, faces, uvs = shape
    u0, v0, u1, v1 = batch.sheet.uv(key)
    m = numpy.array(mathutils.Euler([math.radians(t) for t in turn]).to_matrix())
    middle = numpy.array([0, 0, (p[:, 2].max()) / 2])
    q = ((p - middle) @ m.T + middle) * scale + numpy.array(at)
    batch.mesh([tuple(map(float, x)) for x in q], faces, [[(u0 + (u1 - u0) * (a % 1.00001), v0 + (v1 - v0) * (b % 1.00001)) for a, b in f] for f in uvs])


# ---------------------------------------------------------------- lines of light: the middle lines of letters


@functools.lru_cache(None)
def strokes(text, face, high=170):
    """The middle lines of a text as lists of points, 1 high."""
    from PIL import Image, ImageDraw
    from skimage.morphology import skeletonize
    f = signs.font(face, high)
    b = f.getbbox(text)
    im = Image.new("L", (b[2] - b[0] + 20, b[3] - b[1] + 20))
    ImageDraw.Draw(im).text((10 - b[0], 10 - b[1]), text, font=f, fill=255)
    thin = skeletonize(numpy.asarray(im) > 110)
    on = {(x, y) for y, x in zip(*numpy.nonzero(thin))}

    def near(p):
        x, y = p
        straight = [q for q in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)) if q in on]
        slanted = [q for q in ((x + 1, y + 1), (x - 1, y + 1), (x + 1, y - 1), (x - 1, y - 1)) if q in on and not ((q[0], y) in on or (x, q[1]) in on)]
        return straight + slanted
    ways = {p: near(p) for p in on}
    nodes = {p for p, n in ways.items() if len(n) != 2}
    used, lines = set(), []

    def follow(a, b):
        line = [a, b]
        while b not in nodes:
            following = [q for q in ways[b] if q != line[-2]]
            if not following or following[0] == line[0]:
                line += following[:1]
                break
            b = following[0]
            line.append(b)
        return line
    for p in sorted(nodes):
        for q in ways[p]:
            if (p, q) not in used:
                line = follow(p, q)
                used.add((line[-1], line[-2]))
                used.add((p, q))
                lines.append(line)
    seen = {p for l in lines for p in l}
    for p in sorted(on):  # closed rings without any crossing
        if p not in seen and ways[p]:
            line = follow(p, ways[p][0])
            seen.update(line)
            lines.append(line)
    out, h = [], im.height - 20
    for line in lines:
        if len(line) < 9:
            continue
        a = numpy.array(line, numpy.float32)
        closed = (a[0] == a[-1]).all()
        for _ in range(6):  # pixels are stairs
            b = a.copy()
            b[1:-1] = (a[:-2] + a[1:-1] * 2 + a[2:]) / 4
            if closed:
                b[0] = b[-1] = (a[-2] + a[0] * 2 + a[1]) / 4
            a = b
        steps = max(2, int(len(a) / 7))
        a = a[numpy.linspace(0, len(a) - 1, steps + 1).round().astype(int)]
        out.append([((x - 10) / h, 1 - (y - 10) / h) for x, y in a])
    return out, (im.width - 20) / h


# ---------------------------------------------------------------- the shop kit


class Shop(fronts.Kit):
    """Parts of old shop fronts. Slots: Front (paint in the shop's colour), Sheet (everything drawn; its emissive picture says what shines)."""

    def __init__(self, name, width, seed=1, sheet="a"):
        super().__init__(name, seed)
        self.width, self.x0, self.x1 = width, -width / 2, width / 2
        self.page = signs.sheet(sheet)
        f = self.page.files()
        self.own("Sheet", dict(f), glow=[signs.GLOW] * 3)
        self.things = self.shine = Batch(self.page)
        self.slide = self.random.random() * 400
        self.lights, self.solid = [], []

    def coat(self, slot, colour, rough=1.0, tinted=False):
        """The paint of old shop fronts in a colour: dirt climbs from the pavement, so its picture is fixed to the height."""
        self.own(slot, {k: signs.OUT / f"paint_{k}.jpg" for k in ("color", "normal", "orm")}, tint=[round(min(1.0, c / signs.PAINT_LEVEL), 4) for c in lib.rgb(colour)], roughness=rough)
        self.slots[slot]["high"] = True
        if tinted:
            self.slots[slot]["factors"]["tinted"] = True
        return self

    def add(self, bm, material, **more):
        o = super().add(bm, material, **more)
        if self.slots.get(material, {}).get("high"):
            me = o.data
            uv = me.uv_layers[0].data
            for f in me.polygons:
                n = [abs(c) for c in f.normal]
                flat = n.index(max(n))
                for i in f.loop_indices:
                    x, y, z = me.vertices[me.loops[i].vertex_index].co
                    x, y, z = x * 100 + self.slide, -y * 100, z * 100
                    uv[i].uv = ((x if flat else y + self.slide) / 400, (z + (y if flat == 2 else 0)) / GROUND)
        return o

    def _emit(self, batch, slot):
        if not batch.faces:
            return
        me = bpy.data.meshes.new("part")
        me.from_pydata([(x / 100, -y / 100, z / 100) for x, y, z in batch.points], [], [tuple(reversed(f)) for f in batch.faces])
        layer = me.uv_layers.new(name="UVMap")
        layer.data.foreach_set("uv", [c for f in batch.uvs for p in reversed(f) for c in p])
        me.polygons.foreach_set("use_smooth", batch.soft)
        o = bpy.data.objects.new("part", me)
        bpy.context.scene.collection.objects.link(o)
        me.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
        self.parts.setdefault("", []).append(o)

    def done(self, title, max_texture=4096, **more):
        self._emit(self.things, "Sheet")
        if self.lights:
            LIGHTS[self.name] = self.lights
        if self.solid:
            SOLID[self.name] = self.solid
        return self.finish(PACKAGE, title=title, max_texture=max_texture, **more)

    # ------------------------------------------------------------ the front itself

    def behind(self, slot="Front", top=292):
        """What closes the wall over the shop, and the posts at both ends."""
        self.box((self.x0, -30, top), (self.x1, 0, GROUND), slot, bevel=0, skip="+x-x")
        for a, b in ((self.x0, self.x0 + 12), (self.x1 - 12, self.x1)):
            self.box((a, -34, 0), (b, 0, GROUND), slot, bevel=0, skip="-z")

    def shell(self, top, slot="Front"):
        """What closes the wall over the shop, from `top` upwards."""
        self.box((self.x0, -30, top), (self.x1, 0, GROUND), slot, bevel=0, skip="+x-x")

    def pier(self, x0, x1, top, out=4.0, slot="Front", foot=None, low=16, joints=(), back=-34):
        """A plain pillar at the end of a shop, of slabs with open joints, on a foot of its own."""
        cuts = [0 if not foot else low, *joints, top]
        for a, b in zip(cuts, cuts[1:]):
            self.box((x0, back, a), (x1, out, b), slot, bevel=.8, skip="-z" if a == 0 else "")
        if foot:
            self.box((x0, back, 0), (x1, out + 1.4, low), foot, bevel=.7, skip="-z")

    def cornice(self, z, style="classic", slot="Front", out=21, breaks=()):
        """The storefront's own cornice from z up to the end of the ground floor."""
        h, k = GROUND - z, out / 21
        if style == "classic":
            line = [(-6, 0), (3, 0), (3, .10), (5, .12), (5, .16), (2.4, .19), (2.4, .46), (4, .48), (6.5, .54), (6.5, .57), (16 * k, .59), (16 * k, .76), (17 * k, .77), (19 * k, .84), (21 * k, .89), (21 * k, .935), (19.6 * k, .945), (0, 1), (-6, 1)]
        elif style == "steel":
            line = [(-6, 0), (4, 0), (4, .12), (6, .14), (6, .72), (10 * k, .74), (21 * k, .80), (21 * k, .95), (20 * k, .965), (0, 1), (-6, 1)]
        elif style == "round":
            line = [(-6, 0), (4, 0), (4, .08), (7, .10), (7, .20), (4, .24), (4, .50), (5, .52)] + [(5 + 14 * k * math.sin(t), .52 + .36 * (1 - math.cos(t))) for t in (.3, .6, .9, 1.2, 1.5)] + [(21 * k, .88), (21 * k, .95), (19.5 * k, .96), (0, 1), (-6, 1)]
        else:  # flat
            line = [(-6, 0), (5, 0), (5, .06), (3, .08), (3, .80), (12 * k, .83), (12 * k, .95), (11 * k, .965), (0, 1), (-6, 1)]
        self.run([(y, z + h * t) for y, t in line], self.x0, self.x1, slot, bevel=.35)
        if style == "classic":
            self.teeth(self.x0 + 1, self.x1 - 1, z + h * .575, z + h * .66, 5.5, 5.5 + 7 * k, slot, wide=4.6, gap=3.6, bevel=.25)
        elif style == "round":
            n = max(3, round(self.width / 60))
            for i in range(n + 1):
                x = min(max(self.x0 + self.width * i / n, self.x0 + 5), self.x1 - 5)
                self.run([(3, z + h * .24), (8, z + h * .27), (12 * k, z + h * .62), (16 * k, z + h * .86), (3, z + h * .86)], x - 4.2, x + 4.2, slot, bevel=.5)

    def pilaster(self, x0, x1, top, style="iron", slot="Front", base=None, out=7.0, low=34):
        """A pillar at the end of a shop. `iron`: panels and a little capital, `tile`: plain with metal corners, `flute`: grooves."""
        base = base or slot
        w = x1 - x0
        if style in ("iron", "flute"):
            self.box((x0, -30, 0), (x1, out - 2.4, top), slot, bevel=.5, skip="-z")
            self.box((x0 - .0, -4, 0), (x1, out + 1.6, low), base, bevel=.9, skip="-z")
            self.box((x0, -4, low), (x1, out + .5, low + 5), slot, bevel=1.2)
            hi = top - 26
            if style == "iron":
                e = 4.2
                self.box((x0, -4, low + 4.5), (x0 + e, out, hi), slot, bevel=.5)
                self.box((x1 - e, -4, low + 4.5), (x1, out, hi), slot, bevel=.5)
                cuts = [low + 5, low + 5 + (hi - low - 5) * .42, hi]
                for a in cuts:
                    self.box((x0 + e - .3, -4, a - (0 if a == cuts[0] else 3.2)), (x1 - e + .3, out - .1, a + (6 if a == cuts[0] else 3.2 if a != hi else 0)), slot, bevel=.5)
                self.panel(x0 + e + 1.4, cuts[0] + 8, x1 - e - 1.4, cuts[1] - 5, out - 2.4, slot, depth=1.5, edge=2.4)
                self.panel(x0 + e + 1.4, cuts[1] + 5, x1 - e - 1.4, hi - 5, out - 2.4, slot, depth=1.5, edge=2.4)
            else:
                n = max(3, int(w // 5.2))
                step = (w - 3) / n
                for i in range(n + 1):
                    x = x0 + 1.5 + i * step
                    self.lathe((x, out - 2.6, 0), [(0, low + 6), (1.25, low + 6), (1.25, hi), (0, hi)], slot, sides=8)
            self.run([(-4, hi), (out + .4, hi), (out + 1.8, hi + 2), (out + 1.8, hi + 4), (out - .6, hi + 6), (out - .6, hi + 15), (out + 1.4, hi + 17), (out + 3.6, hi + 21), (out + 3.6, top), (-4, top)], x0, x1, slot, bevel=.4)
        else:
            self.box((x0, -30, 0), (x1, out, top), slot, bevel=.7, skip="-z")
            self.box((x0 - .0, -4, 0), (x1, out + 1.2, 14), base, bevel=.6, skip="-z")

    def bulkhead(self, x0, x1, top, y=-2.0, style="panel", slot="Front", foot=None, fields=0, sill=None):
        """The low wall under a shop window."""
        foot = foot or slot
        self.box((x0, -22, 0), (x1, y - 2.2 if style == "panel" else y, top - 3), slot, bevel=.3, skip="-z")
        self.box((x0, -20, 0), (x1, y + 1.2, 11), foot, bevel=.7, skip="-z")
        if style == "panel":
            n = fields or max(1, round((x1 - x0) / 75))
            e, step = 5.5, (x1 - x0) / n
            self.box((x0, -20, 10.5), (x1, y, 17), slot, bevel=.5, grain="x")
            self.box((x0, -20, top - 11), (x1, y, top - 3), slot, bevel=.5, grain="x")
            for i in range(n + 1):
                a = min(max(x0 + step * i - e / 2, x0), x1 - e)
                self.box((a, -20, 16.5), (a + e, y - .05, top - 10.5), slot, bevel=.5)
            for i in range(n):
                self.panel(x0 + step * i + e / 2 + 2.4, 19.5, x0 + step * (i + 1) - e / 2 - 2.4, top - 13.5, y - 2.2, slot, depth=1.6, edge=3.2)
        self.box((x0, -24, top - 3.4), (x1, y + 3.2, top), sill or slot, bevel=.8, grain="x", turn=("x", -2.0, (0, -24, top)))

    def window(self, x0, z0, x1, z1, y=-6.0, wide=4.6, deep=8.0, slot="Front", posts=(), rails=(), thin=None, glass=True):
        """Plate glass in its frame, with posts at the given x and rails at the given z."""
        thin = thin or wide
        self.frame(x0, z0, x1, z1, y - deep, y, wide, slot, bevel=.45)
        for p in posts:
            self.box((p - thin / 2, y - deep + .3, z0 + wide - .3), (p + thin / 2, y - .15, z1 - wide + .3), slot, bevel=.45)
        for r in rails:
            self.box((x0 + wide - .3, y - deep + .4, r - thin / 2), (x1 - wide + .3, y - .3, r + thin / 2), slot, bevel=.45, grain="x")
        if glass:
            xs = [x0 + wide - .6, *[p for p in sorted(posts)], x1 - wide + .6]
            zs = [z0 + wide - .6, *[r for r in sorted(rails)], z1 - wide + .6]
            for a, b in zip(xs, xs[1:]):
                for c, d in zip(zs, zs[1:]):
                    self.pane(a, c, b, d, y - deep * .55, "Glass")
        return y - deep * .55  # the plane of the glass

    def pane_side(self, x, y0, z0, y1, z1, way):
        """Glass across x, in the side of a door's recess, looking towards `way` (+1 or -1)."""
        self.quad([(x, y0, z0), (x, y1, z0), (x, y1, z1), (x, y0, z1)], (way, 0, 0), "Glass")

    def side_window(self, x, y0, z0, y1, z1, way, wide=4.6, slot="Front", rails=()):
        """The window in the side of a recess; x is its face towards the door."""
        a, b = sorted((x, x - way * 6))
        self.box((a, y0, z0), (b, y0 + wide, z1), slot, bevel=.4)
        self.box((a, y1 - wide, z0), (b, y1, z1), slot, bevel=.4)
        for c, d in ((z0, z0 + wide), (z1 - wide, z1), *[(r - wide / 2, r + wide / 2) for r in rails]):
            self.box((a + .1, y0 + wide - .3, c), (b - .1, y1 - wide + .3, d), slot, bevel=.4, grain="y")
        self.pane_side(x - way * 3, y0 + wide - .5, z0 + wide - .5, y1 - wide + .5, z1 - wide + .5, way)

    def leaf(self, x0, x1, z0, z1, y, slot="Front", stile=10.5, kick=26, top=11, middle=None, metal=".aluminium", handle="bar", hinge="left", glass="Glass", mail=False, closer=True, plate=True):
        """A door with a pane, 4.5 cm thick, its front on the plane y."""
        t = self.things
        self.box((x0, y - 4.5, z0), (x0 + stile, y, z1), slot, bevel=.4)
        self.box((x1 - stile, y - 4.5, z0), (x1, y, z1), slot, bevel=.4)
        self.box((x0 + stile - .2, y - 4.4, z0), (x1 - stile + .2, y - .1, z0 + kick), slot, bevel=.4, grain="x")
        self.box((x0 + stile - .2, y - 4.4, z1 - top), (x1 - stile + .2, y - .1, z1), slot, bevel=.4, grain="x")
        if middle:
            self.box((x0 + stile - .2, y - 4.4, middle - 5), (x1 - stile + .2, y - .1, middle + 5), slot, bevel=.4, grain="x")
        for a, b in ([(z0 + kick, z1 - top)] if not middle else [(z0 + kick, middle - 5), (middle + 5, z1 - top)]):
            for c in ((x0 + stile, x0 + stile + 1.4), (x1 - stile - 1.4, x1 - stile)):  # beads that hold the glass
                self.box((c[0], y - 3.2, a), (c[1], y - .9, b), slot, bevel=.3)
            self.box((x0 + stile + 1.2, y - 3.2, a), (x1 - stile - 1.2, y - .9, a + 1.4), slot, bevel=.3)
            self.box((x0 + stile + 1.2, y - 3.2, b - 1.4), (x1 - stile - 1.2, y - .9, b), slot, bevel=.3)
            if glass:
                self.pane(x0 + stile, a, x1 - stile, b, y - 2.2, glass)
        s = 1 if hinge == "left" else -1
        hx = x1 - stile / 2 if hinge == "left" else x0 + stile / 2
        if plate:
            t.box((x0 + stile * .25, y, z0 + 2), (x1 - stile * .25, y + .25, z0 + min(kick - 4, 21)), metal)
        if handle == "bar":
            for z in (z0 + 88, z0 + 118):
                t.tube([(hx, y, z), (hx, y + 5.5, z)], .8, metal, 8)
            t.tube([(hx, y + 5.5, z0 + 80), (hx, y + 5.5, z0 + 126)], 1.3, metal, 10)
        elif handle == "push":
            t.tube([(x0 + 3, y + 6, z0 + 100), (x1 - 3, y + 6, z0 + 100)], 1.3, metal, 10)
            for x in (x0 + 4, x1 - 4):
                t.tube([(x, y, z0 + 100), (x, y + 6, z0 + 100)], 1.0, metal, 8)
        else:  # knob with a plate behind it
            t.box((hx - 3, y, z0 + 88), (hx + 3, y + .5, z0 + 116), metal)
            t.lathe((hx, y + 5.0, z0 + 98), [(0, -2.8, 0), (1.9, -2.2, .2), (2.8, 0, .5), (1.9, 2.2, .8), (0, 2.8, 1)], metal, 10)
            t.tube([(hx, y, z0 + 98), (hx, y + 4, z0 + 98)], 1.0, metal, 8)
            t.lathe((hx, y + .2, z0 + 110), [(1.4, 0, 0), (1.4, .1, 1)], metal, 8)
        for z in (z0 + 22, (z0 + z1) / 2, z1 - 22):  # hinges
            x = x0 if hinge == "left" else x1
            t.tube([(x - s * .4, y + .3, z - 5), (x - s * .4, y + .3, z + 5)], .8, metal, 6)
        if closer:
            a = x0 + 6 if hinge == "left" else x1 - 6
            t.box((min(a, a + s * 24), y, z1 - 8.5), (max(a, a + s * 24), y + 4.5, z1 - 3), ".dark_steel")
            t.tube([(a + s * 20, y + 5, z1 - 3.5), (a + s * 36, y + 13, z1 - 1.5), (a + s * 13, y + 2, z1 + 1.5)], .7, ".dark_steel", 6)
        if mail:
            x = (x0 + x1) / 2
            z = z0 + kick * .62 if middle is None else middle
            t.box((x - 13, y, z - 3), (x + 13, y + .6, z + 3), metal)
            t.box((x - 11, y + .6, z - 1.6), (x + 11, y + 1.2, z + 1.8), metal)

    def letters(self, text, face, high, at, depth=2.0, key=".brass", lit=False, spacing=1.0, bevel=.12, width=None, detail=2):
        """Letters with a body. `at` is the middle of their foot on the wall, `high` the height of the whole line."""
        c = bpy.data.curves.new("letters", "FONT")
        c.body, c.font = text, bpy.data.fonts.load(signs.font_file(face), check_existing=True)
        c.size, c.resolution_u, c.space_character, c.extrude, c.bevel_depth, c.bevel_resolution = 1, detail, spacing, .5, 0, 0
        o = bpy.data.objects.new("letters", c)
        bpy.context.scene.collection.objects.link(o)
        me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        p = numpy.empty(len(me.vertices) * 3, numpy.float32)
        me.vertices.foreach_get("co", p)
        p = p.reshape(-1, 3)
        lo, hi = p.min(0), p.max(0)
        k = high / (hi[1] - lo[1])
        kx = k if width is None else width / (hi[0] - lo[0])
        batch = self.shine if lit else self.things
        q = self.page.uv(key)
        points = [(at[0] + float((x - (lo[0] + hi[0]) / 2) * kx), at[1] + float((z - lo[2]) / (hi[2] - lo[2]) * depth), at[2] + float((y - lo[1]) * k)) for x, y, z in p]
        spot = lambda i: (q[0] + (q[2] - q[0]) * ((points[i][0] / 40) % 1), q[1] + (q[3] - q[1]) * ((points[i][2] / 40) % 1))
        faces = [tuple(reversed(f.vertices)) for f in me.polygons]
        batch.mesh(points, faces, [[spot(i) for i in f] for f in faces], soft=False)
        bpy.data.objects.remove(o)
        return (hi[0] - lo[0]) * kx

    def neon(self, text, face, high, at, key=".neon_red", radius=.55, back=None, double=False):
        """A glass tube bent along the letters. `at` is the lower left corner."""
        lines, wide = strokes(text, face)
        for line in lines:
            self.shine.tube([(at[0] + x * high, at[1], at[2] + z * high) for x, z in line], radius, key, 6)
            a = line[len(line) // 2]
            self.things.tube([(at[0] + a[0] * high, at[1], at[2] + a[1] * high), (at[0] + a[0] * high, at[1] - 2.2, at[2] + a[1] * high)], .25, ".glass_clear", 4)
        if back:
            w = wide * high
            self.things.box((at[0] - 3, at[1] - 3.2, at[2] - 3), (at[0] + w + 3, at[1] - 2.2, at[2] + high + 3), back)
        return wide * high

    def gooseneck(self, x, z, out=62, key=".black", light=True, high=26):
        """A lamp on a bent arm over a sign: from the wall at z up, out and down again."""
        t = self.things
        t.box((x - 4, 0, z - 5), (x + 4, 1.4, z + 5), key)
        path = [(x, 1, z), (x, 10, z + 4)] + [(x, 10 + (out - 10) * i / 6, z + high * math.sin(math.pi * (.18 + .62 * i / 6))) for i in range(1, 7)]
        end = path[-1]
        path.append((x, out + 4, end[2] - 8))
        t.tube(path, 1.0, key, 8)
        y, top = out + 4, end[2] - 7
        t.lathe((x, y, top), [(1.4, 0, 0), (4.6, -1.5, .2), (6.0, -7, .4), (13.5, -14.5, .7), (15.5, -17.5, .8), (15.7, -18.3, 1)], key, 20)
        t.lathe((x, y, top), [(15.2, -18.3, 1), (13.0, -14.6, .7), (5.6, -7.6, .4), (0, -5, 0)], ".plastic_white", 20)
        if light:
            self.shine.lathe((x, y, top - 11.5), [(0, -4.4, 0), (3.0, -3.4, .2), (4.2, 0, .5), (3.0, 3.4, .8), (0, 4.8, 1)], ".warm", 10)

    def gate_box(self, x0, x1, z0, z1, y0=-4, y1=17, slot="Front", key=".galvanised"):
        """The housing of a rolled-up gate, with its rails."""
        r = min(z1 - z0, y1 - y0) * .35
        self.run([(y0, z0), (y1 - 2, z0), (y1, z0 + 2), (y1, z1 - r), (y1 - r * .3, z1 - r * .3), (y1 - r, z1), (y0, z1)], x0, x1, slot, bevel=.3)

    def camera(self, x, y, z, yaw=20):
        shape = shape_of("security_camera_01", 900)
        piece(self.things, shape, "camera_white" if "camera_white" in self.page.items else ".plastic_white", (x, y, z), (0, 0, yaw))

    def conduit(self, points, radius=1.1, key=".galvanised"):
        self.things.tube(points, radius, key, 8)
        for a, b in zip(points, points[1:]):
            long = (V(b) - V(a)).length
            for i in range(1, int(long // 90) + 1):
                p = V(a).lerp(V(b), i / (int(long // 90) + 1))
                self.things.box((p.x - 2.6, p.y - radius - .2, p.z - .8), (p.x + 2.6, p.y + radius + .15, p.z + .8), key)

    def recess(self, a, b, deep, sill, head, slot="Front", low=None, floor="Floor", rail=None, sides="glass", jamb=5.0, wide=4.2, transom=None, soffit=None):
        """A door set back between two panes: threshold, sides, ceiling and the frame of the door. Returns (x0, x1, y) for the leaf."""
        low, transom = low or slot, transom or (rail or 236)
        self.quad([(a, -deep, 1.0), (b, -deep, 1.0), (b, 0.5, .6), (a, 0.5, .6)], (0, 0, 1), floor)
        for x, way in ((a, 1), (b, -1)):
            p, q = (x - 6, x) if way > 0 else (x, x + 6)
            if sides == "glass":
                self.box((p, -deep, 0), (q, -10, sill), low, bevel=.4, skip="-z")
                self.side_window(x, -deep, sill, -9, head, way, wide, slot, rails=[rail] if rail else ())
            else:
                self.box((p, -deep, 0), (q, -8, head), slot, bevel=.4, skip="-z")
            self.box((p, -12, 0 if sides != "glass" else sill), (q, -5, head), slot, bevel=.5)
        self.box((a, -deep - 6, head - 2), (b, -4, head + 5), soffit or slot, bevel=.4)
        self.box((a + jamb - 1, -deep - 6, transom), (b - jamb + 1, -deep, transom + 6.5), slot, bevel=.4)
        self.box((a, -deep - 6, 0), (a + jamb, -deep, head), slot, bevel=.4)
        self.box((b - jamb, -deep - 6, 0), (b, -deep, head), slot, bevel=.4)
        self.pane(a + jamb - .5, transom + 6, b - jamb + .5, head - 1, -deep - 3, "Glass")
        return a + jamb + .4, b - jamb - .4, -deep - .5

    def curtain(self, x0, x1, z0, z1, y, key=".curtain", rail=".brass", folds=7.0, seed=0):
        """A half curtain on a rod, as in old taverns."""
        r, n = random.Random(seed), int((x1 - x0) / 1.9)
        phase = [0.0]
        for _ in range(n):
            phase.append(phase[-1] + 1.9 / folds * 6.283 * r.uniform(.7, 1.35))
        rows = [[(x0 + (x1 - x0) * j / n, y + math.sin(phase[j]) * (.7 + 1.3 * v), z1 + (z0 - z1) * v + (.5 * math.sin(phase[j] * .5) if v == 1 else 0)) for j in range(n + 1)] for v in (0, .3, 1)]
        self.things.cloth(rows, key, .3)
        self.things.tube([(x0 - 3, y, z1 + 1), (x1 + 3, y, z1 + 1)], .9, rail, 8)

    def pendant(self, x, y, top, z, kind="dome", key=".black", light=".warm", size=17):
        """A lamp on a cable: `z` is its lower edge."""
        t = self.things
        t.tube([(x, y, top), (x, y, z + size * .9)], .25, ".black", 4)
        t.lathe((x, y, top - 2.5), [(0, 0, 0), (5, .2, .3), (5, 2.4, 1)], key, 10)
        if kind == "dome":
            t.lathe((x, y, z), [(size, 0, 0), (size * .98, size * .18, .2), (size * .72, size * .52, .5), (size * .25, size * .74, .8), (size * .16, size, 1), (0, size, 1)], key, 18)
            t.lathe((x, y, z), [(0, size * .62, 1), (size * .60, size * .46, .7), (size * .95, 0, 0)], ".plastic_white", 18)
            self.shine.lathe((x, y, z + size * .25), [(0, -4, 0), (3.4, -2.6, .2), (4.4, 0, .5), (2.4, 4, .9), (0, 5, 1)], light, 10)
        elif kind == "globe":
            self.shine.lathe((x, y, z + size * .5), [(0, -size * .5, 0), (size * .36, -size * .36, .2), (size * .5, 0, .5), (size * .36, size * .36, .8), (size * .15, size * .48, 1)], light, 14)
        else:  # shade of coloured glass, open below
            self.shine.lathe((x, y, z), [(size, 0, 0), (size * .8, size * .30, .4), (size * .3, size * .62, .9), (size * .1, size * .7, 1)], ".stain_amber", 16)
            t.lathe((x, y, z - .6), [(size * 1.02, 0, 0), (size * 1.02, 1.2, 1)], ".brass", 16)
            self.shine.lathe((x, y, z + 3), [(0, -4, 0), (3.4, -2.6, .2), (4.4, 0, .5), (2.4, 4, .9), (0, 5, 1)], light, 8)

    # ------------------------------------------------------------ what is inside

    def interior(self, x0, x1, back=-195, front=-14, floor=0.8, top=292, wall=".wall_white", ground="Floor", ceiling=".ceiling", side=None):
        """The room behind the panes: floor, ceiling and three walls that look inwards."""
        t = self.things
        q = lambda key: (lambda r: [(r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])])(self.page.uv(key))
        t.face([(x0, back, floor), (x1, back, floor), (x1, back, top), (x0, back, top)], q(wall), (0, 1, 0))
        t.face([(x0, back, floor), (x0, front, floor), (x0, front, top), (x0, back, top)], q(side or wall), (1, 0, 0))
        t.face([(x1, back, floor), (x1, front, floor), (x1, front, top), (x1, back, top)], q(side or wall), (-1, 0, 0))
        t.face([(x0, back, top), (x1, back, top), (x1, front, top), (x0, front, top)], q(ceiling), (0, 0, -1))
        self.quad([(x0, back, floor), (x1, back, floor), (x1, front, floor), (x0, front, floor)], (0, 0, 1), ground)
        t.box((x0, back, floor), (x1, back + 1.5, floor + 10), ".black", skip="-y-z-x+x")

    def tubes(self, xs, y0, y1, z, key=".cold", wide=26):
        """Lamps under the ceiling: white trays with two tubes each, across the shop."""
        for x in xs:
            self.things.box((x - wide / 2, y0, z), (x + wide / 2, y1, z + 5), ".plastic_white")
            for d in (-wide * .24, wide * .24):
                self.shine.tube([(x + d, y0 + 3, z - 1.4), (x + d, y1 - 3, z - 1.4)], 1.5, key, 8)

    def rack(self, x0, x1, z0, z1, y, deep=32, shelves=5, kinds=("box", "can", "bag"), key=".plastic_white", seed=0, sides=True, full=.96, back=".wall_white", low=0.0, goods=None):
        """Shelves full of goods that look towards +y; `y` is the front edge."""
        t, r = self.things, random.Random(seed)
        gap = (z1 - z0) / shelves
        if sides:
            for a, b in ((x0 - 2.2, x0), (x1, x1 + 2.2)):
                t.box((a, y - deep, low), (b, y + .4, z1 + 3), key, skip="-z-y")
        if back:
            t.sheet_of(x0, z0, x1, z1 + 3, y - deep + .6, back)
        for s in range(shelves):
            z = z0 + s * gap
            t.box((x0, y - deep, z - 2.2), (x1, y, z), key, skip="-y-x+x")
            t.box((x0, y, z - 3.2), (x1, y + .5, z + .4), r.choice((".paper", ".plastic_yellow", ".paper")), skip="-y-x+x")  # price rail
            self.goods(x0 + .5, x1 - .5, z, gap - 4, y - 1.5, deep - 4, r.choice(kinds) if isinstance(kinds, tuple) else kinds[s % len(kinds)], r, full, goods)

    def goods(self, x0, x1, z, room, y, deep, kind, r, full=.96, choice=None):
        """One shelf: things of the same sort stand side by side, here and there one is missing."""
        t, x = self.things, x0
        while x < x1 - 4:
            if kind == "box":
                n = r.choice(choice["box"]) if choice and "box" in choice else r.randrange(self.page.count("box"))
                _, _, pw, ph = self.page.layout()[f"box{n}"]
                h = min(room * r.uniform(.72, .97), 34)
                w = h * pw / ph
                many = r.randint(1, 3) if w > 14 else r.randint(2, 5)
                for _ in range(many):
                    if x + w > x1:
                        x = x1
                        break
                    if r.random() < full:
                        d, back = min(w * .42, 9), r.uniform(0, 1.6) if r.random() < .8 else r.uniform(2, 8)
                        t.box((x + .15, y - back - d, z), (x + w - .15, y - back, z + h), f"box{n}", yaw=r.gauss(0, 1.6), skip="-z-y")
                    x += w + .25
            elif kind == "can":
                n, rad, h = r.randrange(self.page.count("can")), r.choice((3.7, 4.0, 4.6)), r.choice((10.5, 11.5, 8.0))
                for _ in range(r.randint(2, 5)):
                    if x + rad * 2 > x1:
                        x = x1
                        break
                    for level in range(1 + (room > 2.2 * h) * (r.random() < .8)):
                        if r.random() < full:
                            t.lathe((x + rad, y - rad - r.uniform(0, 1.2), z + level * (h + .1)), [(rad, 0, 0), (rad, h, 1)], f"can{n}", 7, 180, 0, cap=".aluminium")
                    x += rad * 2 + .3
            elif kind == "bag":
                n, w = r.randrange(self.page.count("bag")), r.uniform(15, 20)
                h = min(w * 1.36, room)
                for _ in range(r.randint(1, 3)):
                    if x + w > x1:
                        x = x1
                        break
                    if r.random() < full:
                        self.bag(x, y - r.uniform(0, 2), z, w, h, n, r)
                    x += w * .97
            elif kind == "paint":  # cans with a lid
                n = r.randrange(self.page.count("paint"))
                for _ in range(r.randint(2, 4)):
                    if x + 17 > x1:
                        x = x1
                        break
                    if r.random() < full:
                        paint_can(t, x + 8.5, y - 9, z, n, 8.0, min(18.6, room))
                    x += 17
            elif kind in ("pill", "screw", "suds"):  # small boxes of one sort side by side and on each other
                n = r.randrange(self.page.count(kind))
                _, _, pw, ph = self.page.layout()[f"{kind}{n}"]
                h = min(room, {"pill": r.choice((6.5, 7.5, 9.0)), "screw": r.choice((8.0, 10.0)), "suds": r.uniform(19, 26)}[kind])
                w, back = h * pw / ph, r.uniform(0, 1.4)
                many, up = r.randint(2, 4) if kind != "suds" else r.randint(1, 4), max(1, min(3, int(room * .94 // h)))
                many = min(many, int((x1 - x) / w))
                if many < 1:
                    break
                tall = [r.randint(max(1, up - 1), up) if r.random() < full else 0 for _ in range(many)]
                for i, c in enumerate(tall):
                    for level in range(c):  # faces that a neighbour hides are left out
                        gone = "-z-y" + ("-x" if i and tall[i - 1] > level else "") + ("+x" if i + 1 < many and tall[i + 1] > level else "") + ("+z" if level + 1 < c else "")
                        t.box((x + w * i, y - back - min(w * .6, 8), z + h * level), (x + w * (i + 1) - .12, y - back, z + h * (level + 1) - .1), f"{kind}{n}", skip=gone)
                x += w * many + r.uniform(.4, 1.4)
            elif kind in ("drink", "bottle"):
                n = r.randrange(self.page.count("drink" if kind == "drink" else "liquor"))
                rad = r.uniform(3.0, 3.5) if kind == "drink" else r.uniform(3.6, 4.3)
                for _ in range(r.randint(2, 4) if kind == "drink" else 1):
                    if x + rad * 2 > x1:
                        x = x1
                        break
                    if r.random() < full:
                        self.bottle(x + rad, y - rad - r.uniform(0, 1), z, rad, min(room * .94, 24 if kind == "drink" else 31), n, kind, r)
                    x += rad * 2 + (.35 if kind == "drink" else r.uniform(.4, 1.8))
            else:
                raise ValueError(kind)
            x += r.choice((0, .4, 1.2))

    def bag(self, x, y, z, w, h, n, r):
        """A bag of crisps: flat above and below, round in the middle."""
        u0, v0, u1, v1 = self.page.uv(f"bag{n}")
        lean = r.uniform(-.06, .02)
        points, faces, uvs = [], [], []
        for i in range(5):
            for j in range(4):
                a, b = j / 3, i / 4
                out = math.sin(math.pi * min(max(b, 0), 1)) ** .7 * (1 if 0 < j < 3 else 0) * w * .26 * r.uniform(.8, 1.1)
                points.append((x + w * (.03 + .94 * a), y - w * .28 + out + lean * h * b, z + h * b))
        for i in range(4):
            for j in range(3):
                faces.append((i * 4 + j, (i + 1) * 4 + j, (i + 1) * 4 + j + 1, i * 4 + j + 1))
                uvs.append([(u0 + (u1 - u0) * (j + c) / 3, v0 + (v1 - v0) * (i + d) / 4) for c, d in ((0, 0), (0, 1), (1, 1), (1, 0))])
        # x to the right, y to the viewer, z up: seen from the front this order runs the right way round.
        if (V(points[4]) - V(points[0])).cross(V(points[1]) - V(points[0])).y < 0:
            faces, uvs = [tuple(reversed(f)) for f in faces], [list(reversed(q)) for q in uvs]
        self.things.mesh(points, faces, uvs)

    def bottle(self, x, y, z, rad, h, n, kind, r, half=True):
        """A bottle or a can with its label, seen from the front."""
        t = self.things
        sweep, sides = (180, 6) if half else (360, 10)
        if kind == "drink":
            if n % 3 == 0:  # a can
                h = min(h, 12.5)
                t.lathe((x, y, z), [(rad * .86, 0, .05), (rad, .8, .1), (rad, h - 1.4, .9), (rad * .82, h, .98)], f"drink{n}", sides, sweep, 0, cap=".aluminium")
            else:
                t.lathe((x, y, z), [(rad, 0, .02), (rad, h * .60, .80), (rad * .9, h * .70, .9), (rad * .42, h * .86, .97), (rad * .42, h * .93, .99)], f"drink{n}", sides, sweep, 0)
                t.lathe((x, y, z + h * .92), [(rad * .5, 0, 0), (rad * .5, h * .06, 1)], r.choice((".plastic_white", ".plastic_red", ".plastic_blue", ".plastic_green", ".black")), sides, sweep, 0, cap=".plastic_white")
        else:
            glass = r.choice((".glass_green", ".glass_brown", ".glass_amber", ".glass_amber", ".glass_clear", ".glass_brown", ".glass_clear"))
            neck = r.choice((.30, .34, .38))
            t.lathe((x, y, z), [(rad, 0, 0), (rad, h * .58, .5), (rad * .92, h * .65, .6), (rad * neck, h * .76, .8), (rad * neck, h * .95, .9)], glass, sides, sweep, 0)
            t.lathe((x, y, z + h * .90), [(rad * (neck + .07), 0, 0), (rad * (neck + .07), h * .10, 1)], r.choice((".black", ".brass", ".plastic_red", ".wood_light", ".aluminium")), sides, sweep, 0, cap=".black")
            t.lathe((x, y, z + h * .12), [(rad * 1.012, 0, 0), (rad * 1.012, h * .36, 1)], f"liquor{n}", sides, 150, 15)

    def fridge(self, x0, x1, y, z1=204, deep=44, doors=3, seed=0, kind="drink", key=".black"):
        """A row of coolers with lit backs and glass doors; `y` is their front."""
        t, r = self.things, random.Random(seed)
        t.box((x0, y - deep, 0), (x1, y - 4, 14), key, skip="-z-y")
        t.box((x0, y - deep, z1), (x1, y, z1 + 24), key, skip="-y")
        self.shine.sheet_of(x0 + 3, z1 + 3, x1 - 3, z1 + 21, y + .4, ".fridge")
        w = (x1 - x0) / doors
        for a in (x0, x1 - 3):
            t.box((a, y - deep, 14), (a + 3, y - 5, z1), key, skip="-y")
        self.shine.sheet_of(x0, 14, x1, z1, y - deep + 1, ".fridge")
        for i in range(doors):
            a, b = x0 + w * i, x0 + w * (i + 1)
            for s in range(5):
                z = 18 + s * (z1 - 24) / 5
                t.box((a + 2, y - deep + 2, z - 1.2), (b - 2, y - 9, z), ".plastic_white", skip="-y")
                self.goods(a + 3, b - 3, z, (z1 - 24) / 5 - 3, y - 10, 20, kind, r, .97)
            for c in (a, b - 4.5):  # door
                t.box((c, y - 5, 14), (c + 4.5, y, z1), ".aluminium", skip="-y")
            for c in (14, z1 - 5):
                t.box((a + 4.4, y - 5, c), (b - 4.4, y - .1, c + 5), ".aluminium", skip="-y")
            t.box((b - 7.5 if i % 2 else a + 5, y, 95), (b - 5 if i % 2 else a + 7.5, y + 3.5, 130), ".plastic_grey", skip="-y")
            self.pane(a + 4, 18.6, b - 4, z1 - 4.6, y - 3, "Glass")


# ---------------------------------------------------------------- the first shops


def crate(k, x, y, z, w, d, h, fruit, r, heap=1.0, price=None):
    """A crate with fruit that leans towards the street: `y` is its front, seen from the pavement."""
    t = k.things
    wood = fruit[1] == "wood"
    key = ".wood_light" if wood else r.choice((".plastic_green", ".black", ".plastic_blue"))
    tilt = 12
    was = t.frame
    f = lambda a, b, c: (x + a, y - (d - b) * math.cos(math.radians(tilt)) , z + c + (d - b) * math.sin(math.radians(tilt)))
    # Boards: front, back, sides; the front is a little lower.
    def board(p0, p1, p2, p3, thick):
        a, b, c, e = (V(f(*p)) for p in (p0, p1, p2, p3))
        n = (b - a).cross(e - a).normalized() * thick
        q = t.sheet.uv(key)
        uv = [(q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3])]
        o = [a + n / 2, b + n / 2, c + n / 2, e + n / 2]
        i = [a - n / 2, b - n / 2, c - n / 2, e - n / 2]
        t.face([tuple(v) for v in o], uv, n)
        t.face([tuple(v) for v in i], uv, -n)
        for m in range(4):
            j = (m + 1) % 4
            t.face([tuple(o[m]), tuple(o[j]), tuple(i[j]), tuple(i[m])], uv, (o[m] + o[j]) / 2 - (a + c) / 2)
    slats = 2 if wood else 1
    for s in range(slats):
        lo, hi = h * s / slats + .5, h * (s + 1) / slats - (.6 if slats > 1 else 0)
        board((0, d, lo), (w, d, lo), (w, d, hi * .92), (0, d, hi * .92), 1.0)
        board((0, 0, lo), (w, 0, lo), (w, 0, hi), (0, 0, hi), 1.0)
        board((0, 0, lo), (0, d, lo), (0, d, hi * .95), (0, 0, hi), 1.0)
        board((w, 0, lo), (w, d, lo), (w, d, hi * .95), (w, 0, hi), 1.0)
    # The fruit: one layer on a hidden heap.
    name, _, size, squash = fruit
    source, _ = signs.FRUIT.get(name, {"orange": ("lemon", None), "tomato": ("food_apple_01", None), "mango": ("food_avocado_01", None)}.get(name))
    shape = shape_of(source, 58, size, PARTS.get(source))
    q = t.sheet.uv(f"fruit_{name}")
    nx, ny = max(2, int((w - 2) / (size * .93))), max(2, int((d - 2) / (size * .90)))
    base = V(f(w / 2, d / 2, h * .62))
    t.face([f(1, 1, h * .60), f(w - 1, 1, h * .60), f(w - 1, d - 1, h * .60), f(1, d - 1, h * .60)], [(q[0], q[1])] * 4, (0, 0, 1))
    for level in range(2):
        for i in range(nx - level):
            for j in range(ny - level):
                u, v = (i + .5 + level * .5 + r.uniform(-.12, .12)) / nx, (j + .5 + level * .5 + r.uniform(-.12, .12)) / ny
                if level and (r.random() < .22 or abs(u - .5) > .42 or abs(v - .5) > .42):
                    continue
                up = h * .60 + heap * size * .35 * (1 - (2 * u - 1) ** 2) * (1 - (2 * v - 1) ** 2) + level * size * .62 - size * .35
                turn = (r.uniform(0, 360), r.uniform(0, 360), r.uniform(0, 360)) if not squash else (r.uniform(-30, 30), r.uniform(-30, 30), r.uniform(0, 360))
                piece(t, shape, f"fruit_{name}", f(1 + (w - 2) * u, 1 + (d - 2) * v, up), turn, r.uniform(.92, 1.06))
    if price is not None:  # a card on a stick
        px, py, pz = f(w * r.uniform(.3, .7), d * .35, h * .9)
        t.tube([(px, py - .4, pz - 4), (px, py - .4, pz + 14)], .3, ".wood_light", 4)
        t.paper(px, pz + 16, 19, f"price{price}", py, r.uniform(-5, 5))
    t.frame = was


PARTS = {"food_pears_asian_01": "asian_01_a", "bananas": "bunch"}
FRUITS = [("apple", "wood", 8.0, 0), ("orange", "plastic", 8.6, 0), ("lemon", "wood", 7.4, 1), ("lime", "plastic", 6.4, 1), ("pear", "wood", 8.6, 0), ("mango", "plastic", 10.5, 1), ("tomato", "wood", 7.6, 0), ("avocado", "plastic", 9.0, 1)]


def fruit_stand(k, x0, x1, y0=6, y1=88, steps=3, seed=0, start=0, high=(34, 58, 82)):
    """Steps of planks on trestles before the window, a green cloth in front, crates on every step."""
    t, r = k.things, random.Random(seed)
    deep = (y1 - y0) / steps
    for s in range(steps):
        z, a, b = high[steps - 1 - s] if steps == len(high) else high[-1] - 24 * s, y0 + deep * s, y0 + deep * (s + 1)
        t.box((x0, a, z - 2.5), (x1, b + 1, z), ".wood", skip="-y")
        t.box((x0 + 1, b - 2, max(z - 24, 1)), (x1 - 1, b, z - 2.5), ".wood_dark", skip="-y-z")
        n = max(1, round((x1 - x0) / 52))
        w = (x1 - x0) / n
        for i in range(n):
            f = FRUITS[(start + s * n + i) % len(FRUITS)]
            crate(k, x0 + w * i + 1.2, b - 1.5, z, w - 2.4, deep - 1.5, 13, f, r, price=(start + s * n + i) % 8)
    for x in (x0 + 3, (x0 + x1) / 2, x1 - 3):
        for y in (y0 + 3, y1 - 6):
            t.box((x - 2, y - 2, 0), (x + 2, y + 2, high[-1] - 3 if y < 40 else high[0] - 3), ".wood_dark", skip="-z")
    k.solid.append(((x0, y0, 0), (x1, y1, high[1] + 14), "Wood"))


def awning(k, x0, x1, top, low, out, key, valance=20, wall=2.0, sag=2.6, bays=4, seed=0, scallop=0.0, frame=".galvanised"):
    """Cloth on a steel frame: it hangs a little between the arms, the valance falls from the front bar and moves in the wind."""
    r = random.Random(seed)
    t, n, rows = k.things, bays * 6, []
    droop = lambda u: sag * (math.sin(math.pi * ((u * bays) % 1)) ** 2) * (1 + .3 * math.sin(u * 17 + seed))
    waves = [(r.uniform(3, 9), r.uniform(0, 6), r.uniform(.3, .8)) for _ in range(3)]
    wave = lambda u: sum(a * math.sin(u * f * 6.283 + p) for f, p, a in waves)
    for i in range(9):  # the slope
        v = i / 8
        rows.append([(x0 + (x1 - x0) * j / n, wall + out * v, top + (low - top) * v - droop(j / n) * math.sin(math.pi * min(v * .9 + .05, 1)) * 1.0) for j in range(n + 1)])
    for i in range(1, 4):  # and the valance
        v = i / 3
        cut = lambda u: scallop * abs(math.sin(math.pi * u * (x1 - x0) / 24)) if i == 3 else 0
        rows.append([(x0 + (x1 - x0) * j / n, wall + out + .8 + wave(j / n) * v * 1.3, low - valance * v + cut(j / n) + (.6 * wave(j / n + .3) if i == 3 else 0)) for j in range(n + 1)])
    t.cloth(rows, key, .5)
    for i in range(bays + 1):  # arms, front bar, wall bar
        x = min(max(x0 + (x1 - x0) * i / bays, x0 + 1.5), x1 - 1.5)
        t.tube([(x, wall, top - 2.4), (x, wall + out - 1, low - 2.0)], 1.1, frame, 6)
        t.tube([(x, wall, low - 14), (x, wall + out * .72, low + (top - low) * .28 - 3)], .9, frame, 6)
    t.tube([(x0 + .5, wall + out - 1.2, low - 2.2), (x1 - .5, wall + out - 1.2, low - 2.2)], 1.4, frame, 8)
    t.box((x0, 0, top - 4), (x1, wall + 1.2, top + 1.5), frame)
    # Cloth at the ends.
    u0, v0, u1, v1 = k.page.uv(key)
    for x, way in ((x0 + .3, -1), (x1 - .3, 1)):
        p = [(x, wall, top - 1), (x, wall + out - .6, low - .6), (x, wall + out - .6, low - valance * .8), (x, wall, low - valance * .8)]
        e = u0 + (u1 - u0) * .02
        uv = [(e, v1), (e, v0 + (v1 - v0) * .3), (e + .002, v0 + (v1 - v0) * .1), (e + .002, v1)]
        for w in (way, -way):
            t.face([(q[0] + (.25 * w), q[1], q[2]) for q in p], uv, (w, 0, 0))


def deli():
    """A corner grocery that never closes."""
    k = Shop("FrontShopDeli600", 600, 11)
    k.coat("Front", "#5a5f5c")
    k.use("Stone", "granite_tile_03", tile=150, tint=(.62, .50, .48), roughness=.62)
    k.use("Floor", "floor_tiles_06", tile=240, roughness=.7)
    k.behind()
    x0, x1 = k.x0, k.x1
    t = k.things
    for a, b in ((x0, x0 + 20), (x1 - 20, x1)):
        k.pilaster(a, b, 294, "tile", "Stone")
        for e in (a, b - 1.6):  # steel corners
            t.box((e, 5.6, 14), (e + 1.6, 7.5, 230), ".aluminium", skip="-y")
    k.cornice(362, "steel", out=19)
    # The sign: a box of steel and coloured plastic, lit by tubes behind it.
    sx0, sx1, sz0, sz1 = x0 + 6, x1 - 6, 306, 361
    k.box((sx0, -2, sz0), (sx1, 15, sz1), "Front", bevel=.8)
    k.shine.sheet_of(sx0 + 2.5, sz0 + 2.5, sx1 - 2.5, sz1 - 2.5, 15.35, "deli_sign")
    for a, b in ((sz0, sz0 + 3), (sz1 - 3, sz1)):
        t.box((sx0, 15, a), (sx1, 16.4, b), ".aluminium", skip="-y")
    for a in (sx0, (sx0 + sx1) / 2 - 1.2, sx1 - 3):
        t.box((a, 15, sz0 + 3), (a + (3 if a != (sx0 + sx1) / 2 - 1.2 else 1.6), 16.3, sz1 - 3), ".aluminium", skip="-y")
    awning(k, x0 + 8, x1 - 8, 303, 254, 104, "deli_awning", valance=21, bays=5, seed=3)
    # Windows, door in a recess of 62 cm.
    l0, l1, r0, r1, sill, head = x0 + 20, -62, 44, x1 - 20, 46, 292
    k.bulkhead(l0, l1, sill, -2, "plain", "Stone", sill="Front")
    k.bulkhead(r0, r1, sill, -2, "plain", "Stone", sill="Front")
    yg = k.window(l0, sill, l1, head, -5, 4.2, 7, "Front", posts=[(l0 + l1) / 2], rails=[236])
    k.window(r0, sill, r1, head, -5, 4.2, 7, "Front", posts=[(r0 + r1) / 2 + 12], rails=[236])
    deep = 62
    d0, d1, dy = k.recess(l1, r0, deep, sill, head, "Front", "Stone", rail=236)
    k.leaf(d0, d1, 1.5, 235.4, dy, "Front", 9, 22, 9, handle="bar", hinge="right")
    yd = -deep - 2.2
    mid = (l1 + r0) / 2
    for x, z, w, key, a in ((mid + 14, 168, 21, "hours_deli", 0), (mid - 18, 172, 24, "cards", 2), (mid + 17, 138, 17, "pull", 0), (mid - 21, 150, 14, "nosmoke", -3), (mid - 20, 128, 16, "camera", 1), (mid + 15, 119, 12, "fdny", 4), (mid - 14, 200, 34, "open_card", -1), (mid - 24, 47, 12, "locksmith", 5)):
        t.paper(x, z, w, key, yd + .3, a)
    k.box((l1 - 4, -8, 292), (r0 + 4, 3, 306), "Front", bevel=.4)
    # What is taped to the panes, from inside, so behind the glass and close to it.
    g = yg - .5
    for x, z, w, key, a in ((l0 + 34, 204, 42, "poster_beer", .6), (l0 + 80, 206, 40, "poster_lotto", -.8), (l1 - 52, 214, 56, "poster_hero", .5), (l1 - 16, 168, 24, "poster_phone", 1.2), (r0 + 28, 203, 42, "poster_coffee", -.7), (r0 + 76, 214, 44, "poster_atm", 0), (r1 - 17, 163, 22, "inspection", 0)):
        t.paper(x, z, w, key, g, a)
    k.neon("OPEN", "righteous", 15, (r1 - 45 - strokes("OPEN", "righteous")[1] * 7.5, g - 1.5, 193), ".neon_red", .7)
    ring = [(r1 - 45 + 32 * math.cos(a / 20 * 6.2832), g - 1.5, 200.5 + 15 * math.sin(a / 20 * 6.2832)) for a in range(21)]
    k.shine.tube(ring, .6, ".neon_blue", 6, ends=False)
    # Inside.
    k.interior(x0 + 14, x1 - 14, -196, -13, top=291)
    k.fridge(x0 + 16, x0 + 316, -150, 200, 44, 4, seed=5)
    k.rack(x0 + 322, x1 - 18, 88, 270, -166, 26, 6, ("box", "can", "bag", "box"), seed=6)
    t.box((x0 + 318, -168, 0), (x1 - 16, -130, 84), ".wood")
    t.box((x0 + 316, -170, 84), (x1 - 14, -126, 88), ".steel")
    t.frame = ((x0 + 16, 0, 0), -90)  # shelves along the left side: their front looks to the right
    k.rack(14, 140, 12, 210, 30, 28, 6, ("box", "bag", "can"), seed=7)
    t.frame = ((x1 - 16, 0, 0), 90)
    k.rack(-140, -14, 90, 230, 24, 22, 5, ("box", "can", "bag"), seed=8)
    t.frame = None
    # A low rack right behind each window, its goods look at the street.
    k.rack(l0 + 6, l1 - 8, 78, 150, -18, 24, 3, ("box", "bag", "can"), seed=9, back=None, low=40)
    # The counter with the register, sweets before it.
    t.box((r0 + 34, -78, 0), (r1 - 4, -36, 98), ".wood_light")
    t.box((r0 + 32, -80, 98), (r1 - 4, -34, 101), ".plastic_grey")
    k.rack(r0 + 36, r1 - 8, 50, 96, -20, 14, 3, ("can", "box", "bag"), seed=10, back=None, low=46)
    t.box((r0 + 60, -66, 101), (r0 + 96, -40, 128), ".black")
    t.box((r0 + 62, -41, 118), (r0 + 82, -39, 134), ".plastic_grey")
    k.tubes((x0 + 90, x0 + 210, x0 + 330, x0 + 450, x1 - 50), -170, -40, 282, ".cold")
    # Outside.
    fruit_stand(k, l0 - 6, l1 + 2, 4, 84, 3, seed=12)
    ix0, ix1 = r0 + 26, r0 + 146  # the ice box
    k.box((ix0, 3, 6), (ix1, 66, 92), "Front", bevel=2.5, segments=2)
    k.box((ix0 - 1, 2, 91), (ix1 + 1, 68, 101), "Front", bevel=2.2, segments=2, turn=("x", 4, (0, 2, 91)))
    t.sheet_of(ix0 + 4, 15, ix1 - 4, 88, 66.4, "ice")
    t.box((ix0 + 2, 6, 0), (ix1 - 2, 62, 6), ".black", skip="-z")
    t.box(((ix0 + ix1) / 2 - 9, 67, 93), ((ix0 + ix1) / 2 + 9, 70, 96), ".chrome")
    k.solid.append(((ix0, 3, 0), (ix1, 68, 100), "Metal"))
    nx = r0 + 154  # newspapers in a wire rack
    for s in range(3):
        z, y = 20 + s * 30, 34 - s * 12
        t.box((nx, y - 9, z), (nx + 58, y, z + 2), ".dark_steel")
        for i in range(2):
            for j in range(3):
                t.paper(nx + 15 + i * 28, z + 16, 25, f"press{(s * 4 + i * 3) % 12}", y - 1.2 - j * 1.6, k.random.uniform(-2, 2))
        for x in (nx, nx + 29, nx + 57):
            t.tube([(x, y, z), (x, y + .5, z + 20)], .4, ".dark_steel", 5)
        t.tube([(nx, y + .5, z + 12), (nx + 58, y + .5, z + 12)], .4, ".dark_steel", 5)
    for x in (nx, nx + 58):
        t.tube([(x, 6, 0), (x, 6, 116)], 1.0, ".dark_steel", 6)
        t.tube([(x, 36, 0), (x, 36, 20), (x, 6, 100)], .8, ".dark_steel", 6)
    k.solid.append(((nx, 3, 0), (nx + 58, 38, 100), "Metal"))
    k.conduit([(x1 - 24, 1.5, 292), (x1 - 24, 1.5, 306)])
    k.lights += [((mid, -70, 200), (110, 20, 70), "cold"), (((l0 + l1) / 2, -14, 190), (95, 4, 90), "cold"), (((r0 + r1) / 2, -14, 190), (100, 4, 90), "cold"), ((0, 20, 333), (290, 3, 25), "warm")]
    k.done("Deli and grocery, lit, 600 wide")


def bar():
    """An old tavern: dark green wood, gold letters, coloured panes above, warm light and bottles behind."""
    k = Shop("FrontShopBar480", 480, 23)
    k.coat("Front", "#22352a")
    k.use("Wood", "dark_wood", tile=170, tint=(.62, .52, .46), roughness=.55)
    k.use("Floor", "marble_mosaic_tiles", tile=130, tint=(.75, .72, .66), roughness=.8)
    k.behind()
    x0, x1, t = k.x0, k.x1, k.things
    for a, b in ((x0, x0 + 24), (x1 - 24, x1)):
        k.pilaster(a, b, 356, "flute", "Front")
    k.cornice(356, "classic")
    # Sign board between two mouldings.
    k.box((x0 + 24, -2, 296), (x1 - 24, 3, 356), "Front", bevel=.3)
    k.run([(2, 297), (6, 297), (7, 299), (7, 301), (4.6, 303), (2, 303)], x0 + 24, x1 - 24, "Front", bevel=.3)
    k.run([(2, 351), (4.6, 351), (7, 353), (7, 355), (6, 357), (2, 357)], x0 + 24, x1 - 24, "Front", bevel=.3)
    t.sheet_of(x0 + 25, 303.2, x1 - 25, 350.6, 3.3, "bar_sign")
    for x in (-150, 0, 150):
        k.gooseneck(x, 366, 60)
    l0, l1, r0, r1, sill, head = x0 + 24, -34, 78, x1 - 24, 64, 296
    k.bulkhead(l0, l1, sill, 0, "panel", "Front", fields=2)
    k.bulkhead(r0, r1, sill, 0, "panel", "Front", fields=2)
    yg = 0
    for a, b, posts in ((l0, l1, [(l0 + l1) / 2]), (r0, r1, [])):
        yg = k.window(a, sill, b, head, -4, 5.4, 8, "Front", posts=posts, rails=[232], thin=5)
        cells = [a, *posts, b]
        for c, d in zip(cells, cells[1:]):  # leaded panes over the rail
            n = 4 if d - c < 100 else 6
            for i in range(n):
                p, q = c + 3 + (d - c - 6) * i / n, c + 3 + (d - c - 6) * (i + 1) / n
                for j, (z0, z1) in enumerate(((235, 262), (262, 290))):
                    k.shine.sheet_of(p + .5, z0 + .5, q - .5, z1 - .5, yg - .6, (".stain_clear", ".stain_amber", ".stain_green", ".stain_clear", ".stain_red", ".stain_clear", ".stain_amber")[(i * 3 + j * 2) % 7])
                    t.box((p - .4, yg - 1, z0), (p + .4, yg + .7, z1), ".dark_steel", skip="-y-z+z")
                t.box((p, yg - 1, 261.6), (q, yg + .7, 262.4), ".dark_steel", skip="-y-x+x")
    d0, d1, dy = k.recess(l1, r0, 74, sill, head, "Front", rail=232, wide=5.4)
    k.leaf(d0, d1, 1.5, 231.4, dy, "Wood", 13, 78, 13, metal=".brass", handle="bar", hinge="left", closer=True)
    k.panel(d0 + 17, 24, d1 - 17, 72, dy + .1, "Wood", depth=1.6, edge=3)
    mid = (d0 + d1) / 2
    for x, z, w, key, a in ((mid, 128, 24, "hours_bar", 0), (mid + 20, 200, 13, "fdny", 3), (mid - 22, 96, 13, "nosmoke", 0), (mid + 22, 90, 12, "tag2", -8)):
        t.paper(x, z, w, key, dy - 1.6, a)
    # Half curtains, neon, bills behind the panes.
    g = yg - 2.5
    for i, (a, b) in enumerate(((l0 + 6, (l0 + l1) / 2 - 3), ((l0 + l1) / 2 + 3, l1 - 6), (r0 + 6, r1 - 6))):
        k.curtain(a, b, sill + 5, 124, g - 6, seed=i)
    k.neon("BAR", "righteous", 30, (l0 + 9, g - 2, 168), ".neon_red", .75)
    k.neon("Brindle", "pacifico", 25, (r0 + 24, g - 2, 178), ".neon_yellow", .6)
    k.neon("ALE", "righteous", 12, (r0 + 54, g - 2, 158), ".neon_blue", .55)
    t.paper(l1 - 34, 182, 42, "poster_gig", g, 1.0)
    t.paper(r1 - 26, 146, 34, "poster_happy", g, -1.2)
    # Inside: the counter with stools, the wall of bottles behind it.
    k.interior(x0 + 14, x1 - 14, -196, -13, top=290, wall=".wall_dark", side=".wall_red", ceiling=".wall_dark")
    bx0, bx1 = x0 + 40, x1 - 60
    k.box((bx0, -190, 0), (bx1, -160, 96), "Wood", bevel=.5, skip="-z-y")
    k.box((bx0 - 2, -190, 96), (bx1 + 2, -156, 100), "Wood", bevel=.8, grain="x", skip="-y")
    t.sheet_of(bx0, 100, bx1, 262, -188, ".black_gloss")  # a mirror, old and dark
    k.shine.sheet_of(bx0 + 4, 104, bx1 - 4, 176, -187.4, ".glow_warm")
    for i in range(5):
        x = bx0 + (bx1 - bx0) * i / 4
        k.box((x - 5, -190, 100), (x + 5, -170, 262), "Wood", bevel=.6, skip="-y")
    k.run([(-190, 262), (-168, 262), (-164, 266), (-164, 270), (-158, 276), (-158, 280), (-190, 280)], bx0 - 6, bx1 + 6, "Wood", bevel=.4)
    r = random.Random(5)
    for s, z in enumerate((101, 139, 177)):
        if s:
            k.box((bx0, -188, z - 2.4), (bx1, -170, z), "Wood", bevel=.3, grain="x", skip="-y")
        for i in range(4):
            a, b = bx0 + (bx1 - bx0) * i / 4 + 7, bx0 + (bx1 - bx0) * (i + 1) / 4 - 7
            k.goods(a, b, z, 35, -172, 12, "bottle", r, .97)
    k.box((bx0 + 16, -118, 0), (bx1 + 8, -92, 106), "Wood", bevel=.5, skip="-z")
    for i in range(6):
        a = bx0 + 18 + (bx1 - bx0 - 12) * i / 6
        k.panel(a + 3, 14, a + (bx1 - bx0 - 12) / 6 - 3, 94, -92, "Wood", depth=1.5, edge=3)
    k.box((bx0 + 10, -126, 106), (bx1 + 14, -84, 111), "Wood", bevel=1.4, segments=2, grain="x")
    t.tube([(bx0 + 16, -80, 20), (bx1 + 8, -80, 20)], 1.9, ".brass", 8)
    stool = shape_of("bar_chair_round_01", 420, 74)
    for i, x in enumerate((-150, -96, -40, 24, 88, 140)):
        piece(t, stool, "ph_stool", (x + r.uniform(-4, 4), -66 + r.uniform(-4, 4), .8), (0, 0, r.uniform(0, 360)))
    for x in (-60, -48, -36):  # taps
        t.tube([(x, -104, 111), (x, -104, 134), (x, -98, 137), (x, -92, 134)], 1.5, ".brass", 8)
        t.box((x - 1.3, -106, 137), (x + 1.3, -103, 153), r.choice((".plastic_red", ".black", ".cream")))
    t.box((-68, -108, 111), (-28, -100, 128), ".brass")
    for x in (-130, -118, -8, 60, 72, 118):  # glasses somebody left
        t.lathe((x, -98 + r.uniform(-6, 6), 111), [(3.0, 0, 0), (3.9, 15, 1)], ".glass_amber" if r.random() < .6 else ".glass_clear", 8, cap=".cream")
    t.box((x1 - 112, -190, 206), (x1 - 34, -176, 252), ".black")
    k.shine.sheet_of(x1 - 109, 209, x1 - 37, 249, -175.6, "tv")
    for x in (-130, -40, 50, 130):
        k.pendant(x, -104, 290, 186, "tiffany", size=16)
    k.lights += [(((l0 + l1) / 2, -14, 180), (70, 4, 50), "warm"), ((mid, -78, 160), (36, 4, 70), "warm"), (((r0 + r1) / 2, -14, 180), (50, 4, 50), "warm"), ((0, 60, 345), (190, 8, 6), "warm")]
    k.done("Tavern, lit, 480 wide")


def coffee():
    """A new coffee shop in an old house: white tiles, black steel, one large pane."""
    k = Shop("FrontShopCoffee380", 380, 31)
    k.coat("Front", "#26282a")
    k.use("Tile", "long_white_tiles", tile=127, tint=(.86, .86, .84), roughness=.75)
    k.use("Wood", "oak_veneer_01", tile=150, tint=(.80, .70, .58), roughness=.7)
    k.behind("Tile")
    x0, x1, t = k.x0, k.x1, k.things
    for a, b in ((x0, x0 + 21), (x1 - 21, x1)):
        k.pilaster(a, b, 297, "tile", "Tile", base="Front", out=5)
    k.box((x0, -4, 297), (x1, 6, 358), "Front", bevel=.6)
    t.sheet_of(x0 + 16, 304.5, x1 - 16, 352, 6.35, "coffee_sign")
    for a, b in ((302.5, 304.5), (352, 354)):
        t.box((x0 + 14, 6, a), (x1 - 14, 7.4, b), ".dark_steel", skip="-y")
    k.cornice(358, "flat", out=17)
    for x in (-92, 92):
        k.gooseneck(x, 366, 56, high=22)
    w0, w1, d0, d1, sill, head = x0 + 21, 52, 58, x1 - 21, 44, 297
    k.bulkhead(w0, w1, sill, 0, "plain", "Tile", foot="Front", sill="Front")
    yg = k.window(w0, sill, w1, head, -3, 4.4, 8, "Front", rails=[242], posts=[], thin=3.4)
    k.box((w1, -20, 0), (d0, 1, head), "Front", bevel=.5, skip="-z")
    # The door stands nearly flush, with a tiled step.
    a0, a1, ay = k.recess(d0, d1, 24, sill, head, "Front", sides="panel", floor="Tile", rail=242, jamb=4.4)
    k.leaf(a0, a1, 1.5, 241.4, ay, "Front", 8, 20, 9, handle="bar", hinge="left", metal=".brass")
    mid = (a0 + a1) / 2
    for x, z, w, key, a in ((mid - 4, 172, 20, "hours_coffee", 0), (mid + 22, 190, 12, "inspection", 0), (mid + 21, 126, 14, "pull", 0), (mid - 22, 138, 15, "cards", 0)):
        t.paper(x, z, w, key, ay - 1.7, a)
    # The round sign over the door.
    sx = d0 - 3
    t.tube([(sx, 1, 262), (sx, 64, 262)], 1.1, ".black", 8)
    t.tube([(sx, 1, 240), (sx, 34, 261)], .7, ".black", 6)
    for a in range(1):
        n, r, c = 28, 25, (sx, 38, 234)
        u0, v0, u1, v1 = k.page.uv("pigeon_round")
        for way in (-1, 1):
            p = [(c[0] + way * 1.6, c[1] + r * math.cos(i / n * 6.2832), c[2] + r * math.sin(i / n * 6.2832)) for i in range(n)]
            t.face(p, [((u0 + u1) / 2 - way * (u1 - u0) / 2 * math.cos(i / n * 6.2832), (v0 + v1) / 2 + (v1 - v0) / 2 * math.sin(i / n * 6.2832)) for i in range(n)], (way, 0, 0))
        q = t.sheet.uv(".black")
        for i in range(n):
            b0, b1 = i / n * 6.2832, (i + 1) / n * 6.2832
            t.face([(c[0] + s * 1.6, c[1] + r * math.cos(b), c[2] + r * math.sin(b)) for s, b in ((-1, b0), (1, b0), (1, b1), (-1, b1))], [(q[0], q[1])] * 4, (0, math.cos(b0), math.sin(b0)))
    for y in (26, 50):
        t.tube([(sx, y, 262), (sx, y, 255)], .35, ".dark_steel", 5)
    # Inside: tiles, boards with the menu, a counter with the machine and a glass case, a bar with stools at the pane.
    k.interior(x0 + 12, x1 - 12, -194, -12, top=294, wall=".wall_white", ground="Wood", side=".wall_white", ceiling=".ceiling")
    k.quad([(x0 + 12, -193.4, 0), (x1 - 12, -193.4, 0), (x1 - 12, -193.4, 214), (x0 + 12, -193.4, 214)], (0, 1, 0), "Tile")
    for i, key in enumerate(("menu1", "menu2")):
        x = -72 + i * 96
        t.box((x - 45, -193, 216), (x + 45, -189, 284), ".black")
        k.things.sheet_of(x - 43, 218, x + 43, 282, -188.6, key)
    r = random.Random(8)
    for z in (128, 166):
        k.box((-128, -193, z), (74, -170, z + 3.4), "Wood", bevel=.4, grain="x", skip="-y")
        x = -122
        while x < 64:
            kind = r.random()
            if kind < .45:  # bags of beans
                t.box((x, -188, z + 3.4), (x + 12, -181, z + 24), r.choice((".cardboard", ".black", ".wall_green", ".cream", ".cardboard")), yaw=r.uniform(-4, 4), skip="-y-z")
                t.paper(x + 6, z + 14, 7, r.choice(("pigeon_round", "liquor3", "liquor7")), -180.8)
                x += 13.4
            elif kind < .8:  # cups, one in another
                for _ in range(r.randint(1, 3)):
                    t.lathe((x + 4.5, -182, z + 3.4), [(2.9, 0, 0), (4.2, r.uniform(9, 24), 1)], r.choice((".paper", ".plastic_white", ".cardboard")), 9, cap=".wall_grey")
                    x += 9.4
            else:
                shape = shape_of("potted_plant_04", 900, 24)
                piece(t, shape, "ph_plant", (x + 9, -181, z + 3.4), (0, 0, r.uniform(0, 360)))
                x += 20
            x += r.uniform(1, 5)
    k.box((-140, -134, 0), (84, -96, 92), "Wood", bevel=.6, skip="-z")
    k.box((-144, -138, 92), (88, -92, 97), "Front", bevel=.6)
    t.box((-104, -130, 97), (-28, -102, 132), ".steel")  # the machine
    t.box((-108, -132, 132), (-24, -100, 137), ".chrome")
    t.box((-100, -101.8, 108), (-32, -101, 122), ".black")
    for x in (-88, -66, -44):
        t.lathe((x, -99, 110), [(3.6, 0, 0), (3.6, 4, 1)], ".chrome", 10, cap=".chrome")
        t.tube([(x, -98, 111), (x, -86, 108)], 1.3, ".black", 6)
    for i in range(5):
        t.lathe((-98 + i * 15, -114, 137), [(3.2, 0, 0), (4.0, 7, 1)], ".plastic_white", 9, cap=".wall_grey")
    k.box((-6, -128, 97), (62, -98, 100), "Wood", bevel=.3)  # cakes under glass
    crumb = shape_of("croissant", 260, 15)
    for z in (100, 113):
        for i in range(5):
            piece(t, crumb, "ph_croissant", (2 + i * 13.4, -112 + r.uniform(-3, 3), z), (0, 0, r.uniform(-25, 25)))
        if z > 100:
            k.quad([(-5, -127, z - .3), (61, -127, z - .3), (61, -100, z - .3), (-5, -100, z - .3)], (0, 0, 1), "Glass")
    k.quad([(-5, -99, 100), (61, -99, 100), (61, -101, 127), (-5, -101, 127)], (0, 1, 0), "Glass")
    k.box((-6, -128, 127), (62, -100, 128.5), "Front", bevel=.2)
    k.box((w0 + 4, -46, 100), (w1 - 8, -18, 104), "Wood", bevel=.7, grain="x")  # the bar at the pane
    for x in (w0 + 10, w1 - 14):
        t.box((x - 2, -40, 1), (x + 2, -36, 100), ".black")
    stool = shape_of("wooden_stool_01", 380, 62)
    for x in (w0 + 40, w0 + 100, w0 + 160):
        piece(t, stool, "ph_woodstool", (x, -64 + r.uniform(-4, 4), 1), (0, 0, r.uniform(0, 90)))
    for x, y in ((w0 + 46, -30), (w0 + 112, -34)):
        t.lathe((x, y, 104), [(2.8, 0, 0), (4.0, 10, 1)], ".paper", 10, cap=".black")
    t.box((w0 + 60, -42, 104), (w0 + 92, -20, 105.4), ".aluminium")
    t.box((w0 + 60, -21.5, 105), (w0 + 92, -20.3, 125), ".aluminium")
    for x in (-128, -62, 4, 70):
        k.pendant(x, -60 if x in (-62, 70) else -112, 294, 206, "dome", size=16)
    piece(t, shape_of("potted_plant_04", 1100, 34), "ph_plant", (w0 + 16, -30, 104), (0, 0, 40))
    # A folding board on the pavement.
    bx, by = -100, 62
    for way in (-1, 1):
        lean = 13
        c = [(bx + a * 29, by + way * (2 + (92 - z) * math.tan(math.radians(lean))), z) for a, z in ((-1, 4), (1, 4), (1, 92), (-1, 92))]
        q = t.sheet.uv("chalk")
        f = [(bx + a * 25, by + way * (2.6 + (92 - z) * math.tan(math.radians(lean))), z) for a, z in ((-1, 9), (1, 9), (1, 88), (-1, 88))]
        uv = [(q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3])]
        t.face(f, uv if way > 0 else [uv[1], uv[0], uv[3], uv[2]], (0, way, .2))
        edge = t.sheet.uv(".wood")
        for a, b in ((0, 1), (1, 2), (2, 3), (3, 0)):
            t.tube([c[a], c[b]], 1.9, ".wood", 4)
        t.face(c, [(edge[0], edge[1])] * 4, (0, way, .2))
        t.face([(p[0], p[1] - way * .8, p[2]) for p in c], [(edge[0], edge[1])] * 4, (0, -way, -.2))
    k.solid.append(((bx - 31, by - 24, 0), (bx + 31, by + 24, 94), "Wood"))
    # A bench under the pane.
    k.box((-54, 14, 40), (44, 50, 45), "Wood", bevel=.8, grain="x")
    for x in (-44, 34):
        t.box((x - 2.5, 18, 0), (x + 2.5, 46, 40), ".black", skip="-z")
    k.solid.append(((-54, 14, 0), (44, 50, 45), "Wood"))
    k.lights += [(((w0 + w1) / 2, -14, 170), (100, 4, 100), "warm"), ((mid, -28, 130), (36, 4, 90), "warm"), ((0, 58, 345), (140, 8, 6), "warm")]
    k.done("Coffee shop, lit, 380 wide")


def slats(k, x0, x1, z0, z1, y, key, slot="Shutter", seed=0, shift=0.0):
    """A roller shutter: rounded slats with a groove between them, dented here and there."""
    r, n, rows = random.Random(seed), int(round((z1 - z0) / signs.SLAT)), []
    many = max(6, int((x1 - x0) / 22))
    dents = [(r.uniform(x0, x1), r.uniform(z0, z0 + (z1 - z0) * .7), r.uniform(16, 50), r.uniform(-1.6, .5)) for _ in range(5)]
    step = (z1 - z0) / n
    for i in range(n):
        for f, out in ((0.0, -.35), (.07, .55), (.30, 1.25), (.62, 1.25), (.90, .55), (.985, -.35)):
            z, row = z0 + (i + f) * step, []
            for j in range(many + 1):
                x = x0 + (x1 - x0) * j / many
                bend = sum(d * math.exp(-((x - a) ** 2 + (z - b) ** 2) / (2 * w * w)) for a, b, w, d in dents)
                row.append((x, y + out + bend, z))
            rows.append(row)
    bm = bmesh.new()
    vs = [[bm.verts.new(p) for p in row] for row in rows]
    layer = bm.loops.layers.uv.new("UVMap")
    for a, b in zip(vs, vs[1:]):
        for j in range(many):
            f = bm.faces.new((a[j], a[j + 1], b[j + 1], b[j]))
            for l in f.loops:
                l[layer].uv = signs.shutter_uv(key, l.vert.co.x - x0 + shift, l.vert.co.z - z0)
    street._facing(bm, (0, 1, 0))
    return street._add_open(k, bm, slot, uv="keep")


def gate(k, x0, x1, z0, z1, y, key, seed=0, shift=0.0, box=36, open_by=0.0, slot="Shutter", rails=".galvanised", lock=True):
    """Shutter with its rails, the box it rolls into and the bar at its foot. `z1` is the lower edge of the box."""
    t = k.things
    low = z0 + open_by
    slats(k, x0 + 3, x1 - 3, low + 5, z1 + 2, y, key, slot, seed, shift)
    for a, b in ((x0, x0 + 5), (x1 - 5, x1)):
        t.box((a, y - 3.4, z0), (b, y + 3.2, z1), rails, skip="-y-z")
    t.box((x0 + 5, y - 2, low), (x1 - 5, y + 2.4, low + 5.4), rails, skip="-y")
    t.box((x0 + 5, y - 1.6, low - 1.6), (x1 - 5, y + 1.6, low), ".rubber", skip="-y")
    if lock:
        for a, way in ((x0 + 6, 1), (x1 - 6, -1)):
            t.box((min(a, a + way * 15), y + 2.4, low + 1.2), (max(a, a + way * 15), y + 3.6, low + 4.4), ".dark_steel")
            t.box((a + way * 4 - 2.4, y + 3.6, low - 2), (a + way * 4 + 2.4, y + 6.4, low + 3.4), ".brass")
            t.tube([(a + way * 4 - 1.6, y + 5, low + 3), (a + way * 4 - 1.6, y + 5, low + 6), (a + way * 4 + 1.6, y + 5, low + 6), (a + way * 4 + 1.6, y + 5, low + 3)], .45, ".chrome", 5)
    k.gate_box(x0 - 1, x1 + 1, z1, z1 + box, y - 6, y + 21)


def shutter_slot(k):
    k.own("Shutter", {"color": signs.OUT / "shutters_color.jpg", "orm": signs.OUT / "shutters_orm.jpg"})


def shut480(name="FrontShopShut480", key="graffiti", paint="#3c3431", seed=41):
    """A shop for electrical goods, closed: the whole front behind one shutter."""
    k = Shop(name, 480, seed)
    k.coat("Front", paint)
    k.use("Stone", "granite_tile_03", tile=170, tint=(.75, .72, .70))
    shutter_slot(k)
    k.behind()
    x0, x1, t = k.x0, k.x1, k.things
    for a, b in ((x0, x0 + 22), (x1 - 22, x1)):
        k.pilaster(a, b, 356, "iron", "Front", base="Stone")
    k.cornice(356, "round")
    gate(k, x0 + 22, x1 - 22, 3, 256, -5, key, seed, box=40)
    k.quad([(x0, -20, .4), (x1, -20, .4), (x1, 1, .4), (x0, 1, .4)], (0, 0, 1), "Stone")
    k.box((x0 + 22, -2, 296), (x1 - 22, 3, 356), "Front", bevel=.3)
    k.box((x0 + 23, 2, 299), (x1 - 23, 5.2, 354), "Front", bevel=.8)
    t.sheet_of(x0 + 25, 301, x1 - 25, 352, 5.4, "wexler_sign")
    r = random.Random(seed)
    for x, z, w, what, a in ((x0 + 12, 142, 11, "locksmith", 6), (x0 + 13, 131, 10, "locksmith", -9), (x1 - 12, 150, 9, "tag1", 14), (x1 - 11, 120, 11, "tag2", -6), (x0 + 11, 176, 12, "alarm", 0)):
        t.paper(x, z, w, what, 7.6 if z < 134 or z > 160 else 7.2, a)
    k.conduit([(x1 - 27, 8, 262), (x1 - 27, 8, 318)])
    k.done(f"Closed shop with a roller shutter ({key}), 480 wide")


def shut380(name="FrontShopShut380", key="grey", paint="#41505a", seed=43, sign="travel_sign"):
    """A small office, closed: one shutter before the window, one before the door."""
    k = Shop(name, 380, seed)
    k.coat("Front", paint)
    k.brick("Stone", "brick_wall_10", tint=(.8, .74, .7))
    shutter_slot(k)
    k.behind()
    x0, x1, t = k.x0, k.x1, k.things
    for a, b in ((x0, x0 + 20.32), (x1 - 20.32, x1)):
        k.pilaster(a, b, 294, "tile", "Stone", base="Front", out=5)
    k.cornice(356, "steel", out=17)
    a, b, c, d = x0 + 20.32, 66, 74, x1 - 20.32
    k.box((a, -22, 0), (b, 0, 46), "Stone", bevel=.4, skip="-z")
    k.box((a, -22, 46), (b, 4, 51), "Front", bevel=.8)
    k.box((b, -24, 0), (c, 3, 296), "Front", bevel=.6, skip="-z")
    gate(k, a, b, 51, 258, -6, key, seed, box=36)
    gate(k, c, d, 2, 258, -6, key, seed + 1, shift=250, box=36)
    k.quad([(c, -20, .5), (d, -20, .5), (d, 1, .5), (c, 1, .5)], (0, 0, 1), "Front")
    k.box((x0, -2, 294), (x1, 4, 356), "Front", bevel=.4)
    k.box((x0 + 14, 3, 299), (x1 - 14, 8, 354), "Front", bevel=.8)
    t.sheet_of(x0 + 16, 301, x1 - 16, 352, 8.3, sign)
    t.box((b + .4, 3, 150), (c - .4, 5, 164), ".plastic_grey")
    for x, z, w, what, tilt in ((x0 + 10, 138, 11, "locksmith", -5), (x0 + 9, 128, 10, "locksmith", 8), (x1 - 10, 146, 9, "tag1", -10), (x1 - 10, 172, 11, "alarm", 0)):
        t.paper(x, z, w, what, 5.3, tilt)
    k.conduit([(x0 + 26, 1.4, 290), (x0 + 26, 1.4, 268), (x0 + 26, 1.4, 262)])
    # A lamp with a sensor over the door.
    k.done(f"Closed office with roller shutters ({key}), 380 wide")


# ---------------------------------------------------------------- house doors, 140 wide


def buzzer(k, x, z, y, key="names8", w=15.0, metal=".aluminium"):
    """Bells with names, a speaker above them."""
    t = k.things
    _, _, pw, ph = k.page.layout()[key]
    h = w * ph / pw
    t.box((x - w / 2 - 1.6, y, z - h / 2 - 2), (x + w / 2 + 1.6, y + 1.4, z + h / 2 + 10), metal)
    t.sheet_of(x - w / 2, z - h / 2, x + w / 2, z + h / 2, y + 1.6, key)
    n = {"names8": 8, "names12": 12}[key]
    for i in range(n):
        zz = z + h / 2 - h * (i + .5) / n
        t.box((x - w / 2 + .7, y + 1.5, zz - .5), (x - w / 2 + 1.7, y + 2.2, zz + .5), ".black")
    for i in range(5):
        t.box((x - 4, y + 1.4, z + h / 2 + 2 + i * 1.3), (x + 4, y + 1.6, z + h / 2 + 2.5 + i * 1.3), ".black", skip="-y")


def lantern(k, x, y, z, high=30, key=".black", out=16):
    """A small lamp of iron and glass on a bracket."""
    t, w = k.things, high * .26
    t.box((x - 5, y, z + high * .55), (x + 5, y + 1.5, z + high * .95), key)
    t.tube([(x, y + 1, z + high * .8), (x, y + out * .6, z + high * 1.12), (x, y + out, z + high * 1.08), (x, y + out, z + high)], .8, key, 6)
    cy = y + out
    t.lathe((x, cy, z + high * .78), [(w * 1.25, 0, 0), (w * .8, high * .14, .5), (w * .2, high * .2, .8), (0, high * .24, 1)], key, 6)
    t.lathe((x, cy, z), [(0, -2.5, 0), (w * .5, 0, .3), (w * .85, 2, 1)], key, 6)
    k.shine.lathe((x, cy, z + 2), [(w * .72, 0, 0), (w * 1.02, high * .72, 1)], ".glow_warm", 6)
    k.shine.lathe((x, cy, z + high * .4), [(0, -4, 0), (2.6, -2, .3), (2.6, 2, .7), (0, 4, 1)], ".warm", 8)
    for i in range(6):
        a = math.radians(60 * i)
        t.tube([(x + w * .78 * math.cos(a), cy + w * .78 * math.sin(a), z + 1.5), (x + w * 1.1 * math.cos(a), cy + w * 1.1 * math.sin(a), z + high * .8)], .5, key, 4)


def step(k, x0, x1, y1, z0, z1, slot, y0=-34, nose=2.2):
    """A stone step with a rounded edge that stands over a little."""
    k.box((x0 + 1, y0, z0), (x1 - 1, y1 - nose, z1 - 4), slot, bevel=.4, skip="-z")
    k.box((x0, y0, z1 - 4.5), (x1, y1, z1), slot, bevel=1.1, segments=2)


def door_a():
    """The door of a brownstone: varnished wood with a pane, stone posts and a hood on brackets, two steps."""
    k = Shop("FrontDoorA140", 140, 51)
    k.coat("Front", "#7a5342")  # brownstone is painted plaster on most houses
    k.use("Wood", "dark_wood", tile=150, tint=(.70, .56, .48), roughness=.5)
    t = k.things
    k.box((-70, -30, 296), (70, 0, GROUND), "Front", bevel=0, skip="+x-x")
    for s in (-1, 1):
        a, b = sorted((s * 70, s * 47))
        k.pilaster(a, b, 296, "iron", "Front", out=8, low=44)
        k.run([(-2, 296), (8, 296), (10, 300), (13, 312), (20, 322), (27, 326), (27, 330), (-2, 330)], a + 3, b - 3, "Front", bevel=.7)  # bracket
    k.box((-47, -30, 290), (47, 3, 296.5), "Front", bevel=.4)
    k.box((-70, -4, 296), (70, 4, 330), "Front", bevel=.4)
    k.run([(-2, 329), (28, 329), (28, 332), (30, 333), (33, 338), (33, 341), (31, 342), (-2, 350)], -70, 70, "Front", bevel=.5)
    k.box((-70, -3, 348), (70, 2.6, 378), "Front", bevel=.4)
    k.panel(-60, 353, 60, 373, 2.6, "Front", depth=1.8, edge=3.5)
    k.cornice(378, "flat", out=17)
    step(k, -64, 64, 62, 0, 15, "Front")
    step(k, -52, 52, 30, 14.5, 30, "Front")
    k.solid += [((-64, 0, 0), (64, 62, 15), "Concrete"), ((-52, 0, 0), (52, 30, 30), "Concrete")]
    z, y = 30, -22
    k.box((-47, y - 8, z - 1), (47, y + 9, z + 2.5), "Front", bevel=.5)
    for s in (-1, 1):  # frame and its sides
        a, b = sorted((s * 47.5, s * 41))
        k.box((a, y - 7, z), (b, y + 4, 291), "Wood", bevel=.7)
        a, b = sorted((s * 41, s * 38.5))
        k.box((a, y - 7, z), (b, y + 1.5, 291), "Wood", bevel=.4)
    k.box((-41, y - 7, 243), (41, y + 4.5, 250), "Wood", bevel=.6, grain="x")
    k.box((-41, y - 7, 285), (41, y + 4, 291), "Wood", bevel=.6, grain="x")
    k.pane(-38.7, 249, 38.7, 286, y - 3, "Room", (-60, 120, 60, 290))
    t.paper(0, 267.5, 44, "nr214", y - 2.5)
    k.leaf(-38, 38, z + 2.5, 243, y - 1, "Wood", 12, 74, 13, metal=".brass", handle="knob", hinge="left", mail=False, closer=False, plate=True, glass=None)
    k.pane(-26, z + 76.5, 26, 230, y - 3.2, "Room", (-60, 20, 60, 290))
    k.panel(-24, z + 34, 24, z + 72, y - .9, "Wood", depth=1.7, edge=3.4)
    t.box((-11, y - 1, z + 25), (11, y - .2, z + 30), ".brass")
    t.box((-9.5, y - .2, z + 26), (9.5, y + .5, z + 29.4), ".brass")
    buzzer(k, 58.5, 148, 8.2, "names8", 11)
    t.paper(18, 122, 13, "nofliers", y - 2.6, 1)
    k.shine.lathe((0, 8, 321), [(0, -7.5, 0), (5, -6, .2), (7.4, -1, .6), (7.4, 1, 1)], ".warm", 14)  # a round lamp under the hood
    t.lathe((0, 8, 322), [(8.4, 0, 0), (8.4, 3, .5), (3, 7, 1)], ".brass", 14)
    k.lights += [((0, 10, 312), (10, 10, 6), "warm")]
    k.done("House door with steps and a hood, 140 wide")


def door_b():
    """The street door of a walk-up: steel with a strip of wired glass, painted brick around it."""
    k = Shop("FrontDoorB140", 140, 52)
    k.brick("Brick", "painted_brick", tint=(.62, .56, .52))
    k.coat("Front", "#4b2a22")
    t = k.things
    fronts.Kit.wall(k, -70, 0, 70, 330, [(-46, 8, 46, 262)], "Brick", depth=22)
    for s in (-1, 1):
        k.box((min(s * 70, s * 64), -34, 0), (max(s * 70, s * 64), -.2, GROUND), "Brick", bevel=0, skip="-z+y")
    k.box((-70, -30, 262), (70, -.3, GROUND), "Brick", bevel=0, skip="+x-x")
    k.box((-70, -30, 328), (70, 3, GROUND - 40), "Front", bevel=.4)
    k.cornice(GROUND - 42, "steel", out=17)
    k.box((-54, -2, 262), (54, 9, 274), "Front", bevel=.8)  # lintel, then a small roof of sheet metal
    k.run([(0, 286), (52, 279), (52, 281), (0, 290)], -58, 58, "Front", bevel=.2)
    k.box((-58, 50.5, 275), (58, 53, 282), "Front", bevel=.3)
    for s in (-1, 1):
        t.tube([(s * 50, 0, 268), (s * 50, 46, 279)], 1.0, ".dark_steel", 6)
    step(k, -52, 52, 26, 0, 8.5, "Front")
    k.solid.append(((-52, 0, 0), (52, 26, 8.5), "Concrete"))
    y = -16
    k.quad([(-46, -22, 8), (46, -22, 8), (46, 0, 8), (-46, 0, 8)], (0, 0, 1), "Front")
    for s in (-1, 1):
        a, b = sorted((s * 46.2, s * 40))
        k.box((a, y - 6, 8), (b, y + 2.5, 262), "Front", bevel=.5)
    k.box((-41, y - 6, 218), (41, y + 2.4, 224), "Front", bevel=.5)
    k.box((-41, y - 6, 256), (41, y + 2.4, 262), "Front", bevel=.5)
    k.shine.sheet_of(-40, 224, 40, 256, y - 2, "wired")
    t.paper(0, 240, 30, "nr58", y - 1.5)
    # The door: a flat steel sheet with a strip of glass, scratched and with stickers.
    k.box((-39.6, y - 5, 9), (39.6, y - .4, 217.6), "Front", bevel=.5)
    for a, b, c, d in ((8, 11, 112, 204), (27, 30, 112, 204)):
        k.box((a, y - .6, c), (b, y + .8, d), "Front", bevel=.3)
    for c, d in ((112, 115), (201, 204)):
        k.box((10.8, y - .6, c), (27.2, y + .8, d), "Front", bevel=.3)
    k.shine.sheet_of(10.8, 114.8, 27.2, 201.2, y - .1, "wired")
    t.box((-38, y - .4, 11), (38, y - .1, 38), ".steel")
    t.box((-35, y - .4, 96), (-25, y + .5, 128), ".steel")
    t.tube([(-30, y, 103), (-30, y + 5, 103), (-30, y + 5, 121), (-30, y, 121)], .9, ".steel", 8)
    t.lathe((-30, y + .6, 134), [(2.2, 0, 0), (2.2, .1, 1)], ".brass", 10)
    t.box((-37.8, y - .4, 126), (-34, y + 1.4, 142), ".galvanised")
    for z in (30, 112, 194):
        t.tube([(39.6, y + .3, z - 5), (39.6, y + .3, z + 5)], .9, ".dark_steel", 6)
    t.box((8, y - .4, 208.5), (32, y + 4.4, 214.5), ".dark_steel")
    for x, z, w, key, a in ((-12, 160, 19, "nofliers", 0), (-14, 142, 14, "tag2", -7), (-20, 178, 12, "tag1", 12), (-4, 86, 13, "locksmith", 3), (2, 74, 12, "locksmith", -12), (20, 96, 12, "alarm", 0)):
        t.paper(x, z, w, key, y - .1, a)
    buzzer(k, 58, 152, .4, "names12", 10)
    k.conduit([(58, 1.5, 174), (58, 1.5, 326)], .9)
    for i in range(3):  # letter boxes
        k.box((-67.5, -.5, 100 + i * 17), (-50, 7, 116 + i * 17), "Front", bevel=.5)
        t.box((-64, 7, 111 + i * 17), (-53.5, 7.4, 112.6 + i * 17), ".black", skip="-y")
        t.box((-60.5, 7, 103.5 + i * 17), (-57, 7.25, 106 + i * 17), ".brass", skip="-y")
    # A lamp in a cage.
    lx, lz = 0, 300
    t.box((lx - 7, 0, lz - 7), (lx + 7, 4, lz + 7), ".galvanised")
    k.shine.lathe((lx, 13, lz - 9), [(0, -4, 0), (4.6, -2, .2), (5.4, 4, .6), (5.4, 11, 1)], ".warm", 12)
    t.tube([(lx, 3, lz + 4), (lx, 13, lz + 7), (lx, 13, lz + 3)], 1.4, ".galvanised", 8)
    t.lathe((lx, 13, lz + 1), [(7, 0, 0), (7, 2.4, .5), (2, 5, 1)], ".galvanised", 12)
    for i in range(8):
        a = math.radians(45 * i)
        t.tube([(lx + 6.6 * math.cos(a), 13 + 6.6 * math.sin(a), lz + 1), (lx + 6.6 * math.cos(a), 13 + 6.6 * math.sin(a), lz - 9), (lx + 3 * math.cos(a), 13 + 3 * math.sin(a), lz - 15)], .3, ".galvanised", 4)
    k.lights += [((0, 13, 294), (8, 8, 8), "warm")]
    k.done("Steel door of a walk-up, 140 wide")


def scroll(cx, cz, size, turns=1.35, way=1, start=0.0, n=16):
    """Points of an iron scroll that rolls into (cx, cz)."""
    return [(cx + way * math.cos(start + turns * 6.283 * i / n) * size * (1 - i / n * .86), cz + math.sin(start + turns * 6.283 * i / n) * size * (1 - i / n * .86)) for i in range(n + 1)]


def door_c():
    """The entrance of an apartment house: two leaves of glass behind black iron, pale stone, lamps, a lit hall."""
    k = Shop("FrontDoorC140", 140, 53)
    k.use("Stone", "marble_01", tile=190, tint=(.80, .76, .70), roughness=.8)
    k.coat("Front", "#1c1d1e")
    k.use("Floor", "checkered_pavement_tiles", tile=120, roughness=.7)
    t = k.things
    k.box((-70, -30, 300), (70, 0, GROUND), "Stone", bevel=0, skip="+x-x")
    for s in (-1, 1):
        a, b = sorted((s * 70, s * 52))
        k.box((a, -34, 0), (b, 6, 300), "Stone", bevel=.8, skip="-z")
        k.box((a, -4, 0), (b, 9, 26), "Stone", bevel=1.0, skip="-z")
        a, b = sorted((s * 52, s * 47))
        k.box((a, -26, 0), (b, 2, 296), "Stone", bevel=.8, skip="-z")
    k.box((-52, -26, 289), (52, 2, 296), "Stone", bevel=.8)
    k.box((-70, -4, 296), (70, 6, 340), "Stone", bevel=.6)
    k.letters("THE CORLISS", "limelight", 13, (0, 6, 311), 1.6, ".bronze", spacing=1.08)
    k.run([(-2, 340), (8, 340), (9, 343), (14, 349), (16, 350), (16, 354), (-2, 357)], -70, 70, "Stone", bevel=.4)
    k.box((-70, -4, 355), (70, 3, 372), "Stone", bevel=.3)
    k.cornice(370, "classic", "Stone", out=18)
    step(k, -58, 58, 34, 0, 14, "Stone")
    k.solid.append(((-58, 0, 0), (58, 34, 14), "Concrete"))
    y, z = -18, 14
    k.box((-47, -30, 0), (47, 2, z), "Stone", bevel=.4, skip="-z")
    # Iron frame, transom with the number, two leaves with scrolls before the glass.
    for s in (-1, 1):
        a, b = sorted((s * 47.2, s * 43))
        k.box((a, y - 6, z), (b, y + 2, 290), "Front", bevel=.4)
    for c, d in ((230, 236), (285, 290)):
        k.box((-43.5, y - 6, c), (43.5, y + 2, d), "Front", bevel=.4)
    k.pane(-43, 236, 43, 285, y - 3, "Glass")
    t.paper(0, 260, 38, "nr307", y - 2.4)
    for s in (-1, 1):
        for p in (.32, .85):
            pts = scroll(s * 43 * p, 260, 11 if p < .5 else 6, way=s, start=1.2)
            t.tube([(x, y - .6, zz) for x, zz in pts], .55, ".black", 5) if p > .5 else None
        a, b = sorted((s * 42.6, s * .4))
        for c, d in ((a, a + 5), (b - 5, b)):
            k.box((c, y - 5, z + 1), (d, y, 229.6), "Front", bevel=.4)
        for c, d in ((z + 1, z + 30), (224, 229.6), (118, 123)):
            k.box((a + 4.8, y - 4.9, c), (b - 4.8, y - .1, d), "Front", bevel=.4)
        k.panel(a + 7, z + 5, b - 7, z + 26, y - .1, "Front", depth=1.2, edge=2.2)
        k.pane(a + 4.5, z + 29, b - 4.5, 225, y - 3, "Glass")
        m = (a + b) / 2
        for x in (m - 10.5, m - 3.5, m + 3.5, m + 10.5):
            t.tube([(x, y - 1, z + 30), (x, y - 1, 224)], .55, ".black", 5)
        for zz, q in ((70, 1), (92, -1), (150, 1), (176, -1), (202, 1)):
            for w in (-1, 1):
                t.tube([(xx, y - .5, zc) for xx, zc in scroll(m + w * 7, zz, 6.4, way=w, start=q * 1.4, n=12)], .5, ".black", 4)
        for zz in (z + 30.6, 110, 131, 218):
            for x in (m - 7, m, m + 7):
                t.lathe((x, y - .5, zz), [(0, -1.6, 0), (1.5, 0, .5), (0, 1.6, 1)], ".brass", 6)
        hx = s * 4.4
        t.tube([(hx, y, 104), (hx, y + 6, 106), (hx, y + 6, 136), (hx, y, 138)], 1.1, ".brass", 8)
        t.box((min(hx - 2.2, hx + 2.2), y, 98), (max(hx - 2.2, hx + 2.2), y + .5, 144), ".brass")
        lantern(k, s * 61, 6, 206, 30, ".bronze", 12)
    buzzer(k, 61, 146, 6.2, "names12", 11, ".brass")
    # The hall: chequered floor, warm walls, a stair and letter boxes, a lamp under the ceiling.
    k.interior(-62, 62, -194, -25, floor=z + .4, top=292, wall=".wall_warm", side=".cream")
    for i in range(7):
        t.box((-8, -194, z + 1 + i * 17), (60, -120 - i * 11, z + 18 + i * 17), ".cream" if i % 1 else ".wall_grey", side=".cream", top=".wall_grey", skip="-y-z+x")
    for i in range(7):
        t.tube([(-6, -124 - i * 11, z + 18 + i * 17), (-6, -124 - i * 11, z + 100 + i * 17)], .8, ".black", 5)
    t.tube([(-6, -118, z + 92), (-6, -194, z + 208)], 2.2, ".wood_dark", 8)
    for i in range(4):
        for j in range(3):
            t.box((-61.4, -150 + i * 16, 118 + j * 15), (-58, -135.4 + i * 16, 132 + j * 15), ".brass", skip="-x")
    t.box((-50, -110, z + .5), (30, -40, z + 1.6), ".wall_red")
    k.pendant(-20, -90, 292, 236, "globe", key=".brass", size=22)
    k.lights += [((0, -26, 150), (40, 4, 100), "warm"), ((-61, 18, 222), (5, 5, 10), "warm"), ((61, 18, 222), (5, 5, 10), "warm")]
    k.done("Entrance of an apartment house, iron and glass, 140 wide")


# ---------------------------------------------------------------- the second row: pharmacy, laundry, hardware, pizza, nails, bank


@contextlib.contextmanager
def placed(t, at, turn=0.0):
    """What is built inside stands around its own zero point `at`, turned by degrees around z or by a matrix."""
    was, t.frame = t.frame, (at, turn)
    try:
        yield t
    finally:
        t.frame = was


def tip(degrees):
    """Tips something that lies flat towards the street: with 90 its top looks at the viewer."""
    return mathutils.Matrix.Rotation(-math.radians(degrees), 3, "X")


def disc(t, r, key, h=0.0, sides=20, sweep=(0, 360), fill=.98):
    """A round picture that looks up; seen from the street its upper edge is the far one. `sweep` leaves a piece out."""
    u0, v0, u1, v1 = t.sheet.uv(key)
    whole = sweep[1] - sweep[0] >= 360
    n = sides if whole else max(3, round(sides * (sweep[1] - sweep[0]) / 360) + 1)
    turns = [math.radians(sweep[0] + (sweep[1] - sweep[0]) * i / (n if whole else n - 1)) for i in range(n)]
    ring = ([] if whole else [(0.0, 0.0)]) + [(math.cos(a), math.sin(a)) for a in turns]
    t.face([(r * c, r * s, h) for c, s in ring], [((u0 + u1) / 2 + c * fill * (u1 - u0) / 2, (v0 + v1) / 2 - s * fill * (v1 - v0) / 2) for c, s in ring], (0, 0, 1))


def wheel(t, at, profile, key, sides=16, cap=None, **more):
    """A round thing whose axis points to the street: `profile` is (radius, how far it stands out, v)."""
    with placed(t, at, tip(90)):
        t.lathe((0, 0, 0), profile, key, sides, cap=cap, **more)


def flat(t, points, y0, y1, key, back=False):
    """A flat piece cut along an outline of (x, z), from y0 to its front at y1."""
    q = t.sheet.uv(key)
    m = ((q[0] + q[2]) / 2, (q[1] + q[3]) / 2)
    n, cx, cz = len(points), sum(p[0] for p in points) / len(points), sum(p[1] for p in points) / len(points)
    turn = sum(points[i][0] * points[(i + 1) % n][1] - points[(i + 1) % n][0] * points[i][1] for i in range(n))
    points = points if turn > 0 else points[::-1]
    at = len(t.points)
    t.points += [t._put((x, y1, z)) for x, z in points]
    t.faces.append(tuple(range(at, at + n))[::-1])  # y runs towards the viewer, so what turns left there turns right here
    t.uvs.append([m] * n)
    t.soft.append(False)
    if back:
        at = len(t.points)
        t.points += [t._put((x, y0, z)) for x, z in points]
        t.faces.append(tuple(range(at, at + n)))
        t.uvs.append([m] * n)
        t.soft.append(False)
    for i in range(n):
        (xa, za), (xb, zb) = points[i], points[(i + 1) % n]
        t.face([(xa, y0, za), (xb, y0, zb), (xb, y1, zb), (xa, y1, za)], [m] * 4, (zb - za, 0, xa - xb))


def strips(k, x0, x1, ys, z, n=3, key=".cold"):
    """Lamps under the ceiling in long lines from side to side."""
    t, w = k.things, (x1 - x0) / n
    for y in ys:
        for i in range(n):
            a, b = x0 + w * i + 4, x0 + w * (i + 1) - 4
            t.box((a, y - 9, z), (b, y + 9, z + 5), ".plastic_white", skip="+z")
            for d in (-4.5, 4.5):
                k.shine.tube([(a + 3, y + d, z - 1.4), (b - 3, y + d, z - 1.4)], 1.5, key, 6)


def gondola(k, x, y0, y1, high, shelves, kinds, seed=0, half=20, key=".plastic_white", ends=("pill", "bag", "suds")):
    """A free shelf that runs into the shop from y1 back to y0: goods on both long sides and at the end that looks to the street."""
    t = k.things
    t.box((x - 1.2, y0, .8), (x + 1.2, y1, high), key, skip="-z")
    t.box((x - half, y0, .8), (x + half, y1, 11), key, skip="-z")
    t.box((x - half - .6, y0, high), (x + half + .6, y1 + 1.6, high + 2.4), key)
    t.box((x - half, y1 - .1, .8), (x + half, y1 + 1.5, high), key, skip="-z")
    with placed(t, (x, 0, 0), -90):
        k.rack(-y1 + .4, -y0 - .4, 13, high, half - 1, half - 2.4, shelves, kinds, key, seed, sides=False, back=None)
    with placed(t, (x, 0, 0), 90):
        k.rack(y0 + .4, y1 - .4, 13, high, half - 1, half - 2.4, shelves, kinds, key, seed + 1, sides=False, back=None)
    k.rack(x - half + 1.5, x + half - 1.5, 13, high - 6, y1 + 16, 14, shelves, ends, key, seed + 2, sides=False, back=None)


def plus(t, x, y, z, size, key="cross", arm=.36, way=0):
    """The cross of a picture without its corners, middle at (x, y, z). It looks to the street, or with `way` +1 or -1 along x."""
    u0, v0, u1, v1 = t.sheet.uv(key)
    a, b = size / 2, size / 2 * arm
    for p0, q0, p1, q1 in ((-b, -a, b, a), (-a, -b, -b, b), (b, -b, a, b)):
        corners = ((p0, q0), (p1, q0), (p1, q1), (p0, q1))
        uv = [((u0 + u1) / 2 + p / size * (u1 - u0), (v0 + v1) / 2 + q / size * (v1 - v0)) for p, q in corners]
        # Who looks at it from the right has the wall at the right hand, from the left the street.
        t.face([(x, y - way * p, z + q) if way else (x + p, y, z + q) for p, q in corners], uv, (way, 0 if way else 1, 0))


def blade_cross(k, x, y0, y1, z0, thick=15, arm=.36, on=(0, 0)):
    """The green cross of a pharmacy on two steel arms over the pavement: lit on both faces, with a line of light along its edges.
    `on`: where the wall is behind the lower and the upper arm."""
    t, s = k.things, y1 - y0
    cy, cz, a, b = (y0 + y1) / 2, z0 + s / 2, s / 2, s / 2 * arm
    ring = [(-b, -a), (b, -a), (b, -b), (a, -b), (a, b), (b, b), (b, a), (-b, a), (-b, b), (-a, b), (-a, -b), (-b, -b)]
    m = [t.sheet.uv(".black")[:2]] * 4
    for (p, q), (p1, q1) in zip(ring, ring[1:] + ring[:1]):
        t.face([(x - thick / 2, cy + p, cz + q), (x + thick / 2, cy + p, cz + q), (x + thick / 2, cy + p1, cz + q1), (x - thick / 2, cy + p1, cz + q1)], m, (0, q1 - q, p - p1))
    for way in (-1, 1):
        plus(k.shine, x + way * thick / 2, cy, cz, s, arm=arm, way=way)
        k.shine.tube([(x + way * (thick / 2 - 1.8), cy + p * 1.014, cz + q * 1.014) for p, q in ring + ring[:1]], .9, ".neon_green", 5, ends=False)
    for z, y in ((cz - b * .55, on[0]), (cz + b * .55, on[1])):
        t.tube([(x, y, z), (x, y0 + 1, z)], 2.2, ".galvanised", 8)
        t.box((x - 6, y - 1, z - 6), (x + 6, y + 1.6, z + 6), ".galvanised", skip="-y")


def machine(k, x0, x1, z0, z1, y, r, drum, low=0.0, front=".steel_light", ring=".chrome", panel=True):
    """The front of a washer or a dryer with its round door; `y` is its plane, `low` moves the door down from the middle."""
    t = k.things
    t.box((x0 + .6, y - 30, z0 + .6), (x1 - .6, y, z1 - .6), front, skip="-y-z")
    cx, cz = (x0 + x1) / 2, (z0 + z1) / 2 - low
    wheel(t, (cx, y, cz), [(r + 4.2, 0, 0), (r + 4.2, 2.6, .3), (r + 1.6, 4.6, .6), (r - .6, 3.4, 1)], ring, 18)
    with placed(k.shine, (cx, y + 3.2, cz), tip(90)):
        disc(k.shine, r - .2, f"drum{drum}", 0, 18)
    t.box((cx + r + .6, y + 4, cz - 5), (cx + r + 4.6, y + 7.4, cz + 5), ".black", skip="-y")
    if panel:
        k.shine.sheet_of(x0 + 5, z1 - 14.6, x1 - 5, z1 - 3.4, y + .35, "washer_panel")


def shell_chair(t, x, y, yaw, key, legs=True):
    """A chair of bent plastic, its front looks along +y before it is turned."""
    side = [(-21, 82), (-20, 72), (-17, 58), (-13, 47.5), (-4, 43.5), (9, 44), (19, 43), (22.5, 39.5)]
    rows = []
    for i, (yy, z) in enumerate(side):
        wide = (17, 21, 22, 21.5, 22, 22.5, 22, 21)[i]
        rows.append([(wide * u, yy + (5.0 * u * u if i < 4 else 0), z + (4.2 * u * u if i > 3 else 0) - (3.0 * u * u if i == 0 else 0)) for u in (-1, -.55, 0, .55, 1)])
    with placed(t, (x, y, 0), yaw):
        t.cloth(rows, key, .9)
        if legs:
            for sx in (-1, 1):
                t.tube([(sx * 15, 14, 43), (sx * 19, 19, .8)], 1.1, ".chrome", 5)
                t.tube([(sx * 15, -8, 43), (sx * 19, -17, .8)], 1.1, ".chrome", 5)
                t.tube([(sx * 15, 14, 42), (sx * 15, -8, 42)], 1.0, ".chrome", 5)


def folded(t, x, y, z, n, r, w=26, d=21, colours=(".cloth_blue", ".cloth_white", ".cloth_red", ".cloth_sand", ".pink", ".cloth_white")):
    """A pile of folded washing."""
    for _ in range(n):
        h, a, b = r.uniform(2.6, 4.4), w * r.uniform(.86, 1.0), d * r.uniform(.88, 1.0)
        t.box((x - a / 2, y - b / 2, z), (x + a / 2, y + b / 2, z + h - .15), r.choice(colours), yaw=r.uniform(-4, 4), skip="-z")
        z += h
    return z


def bucket(t, x, y, z, r, h, key, handle=True, turn=0, sides=12):
    """A pail: open above, with a rim and a wire handle that hangs down."""
    t.lathe((x, y, z), [(0, 0, 0), (r * .74, 0, 0), (r * .98, h - 1.4, .9), (r * 1.06, h - 1.2, .95), (r * 1.06, h, 1), (r * .97, h, .9), (r * .74, 1.0, .1), (0, 1.0, 0)], key, sides)
    if handle:
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        t.tube([(x + r * 1.07 * math.cos(a) * c + s * 2.0 * math.sin(a), y + r * 1.07 * math.cos(a) * s + c * (r * .35 * math.sin(a) + 1), z + h - 2.2 - r * .55 * math.sin(a)) for a in (i / 8 * math.pi for i in range(9))], .35, ".galvanised", 4)


def paint_can(t, x, y, z, n, r=8.2, h=18.6):
    t.lathe((x, y, z), [(r, 0, 0), (r, h - .8, 1)], f"paint{n}", 10, 200, -10)
    t.lathe((x, y, z + h - 1.2), [(r * 1.03, 0, 0), (r * 1.03, 1.2, 1), (r * .86, 1.2, 1), (r * .84, .5, 0), (0, .5, 0)], ".zinc", 12)


def hand_lines(n=96):
    """The outline of a hand that reaches up, 1 high, open at the wrist: a list of (x, z), and the places of its nails."""
    from PIL import Image, ImageDraw
    from skimage import measure
    S = 800
    im = Image.new("L", (S, S))
    d = ImageDraw.Draw(im)

    def limb(a, b, wa, wb):
        for i in range(41):
            u = i / 40
            x, y, w = a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u, wa + (wb - wa) * u
            d.ellipse([x - w, y - w, x + w, y + w], fill=255)
    fingers = [((318, 470), (232, 205), 43, 32), ((385, 440), (362, 128), 44, 33), ((455, 445), (492, 150), 43, 32), ((515, 480), (606, 252), 38, 28), ((330, 600), (142, 420), 48, 36)]
    for a, b, wa, wb in fingers:
        limb(a, b, wa, wb)
    limb((372, 500), (470, 510), 92, 88)
    limb((385, 600), (455, 600), 98, 96)
    d.polygon([(300, 620), (540, 620), (512, 800), (332, 800)], fill=255)
    line = max(measure.find_contours(numpy.asarray(im, numpy.float32), 128), key=len)
    line = [(x, y) for y, x in line if y < 770]
    cut = max(range(len(line)), key=lambda i: math.dist(line[i], line[(i + 1) % len(line)]))
    line = numpy.array(line[cut + 1:] + line[:cut + 1], numpy.float32)
    for _ in range(12):
        line[1:-1] = (line[:-2] + line[1:-1] * 2 + line[2:]) / 4
    line = line[numpy.linspace(0, len(line) - 1, n).round().astype(int)]
    to = lambda x, y: ((x - 400) / 680, (770 - y) / 680)
    nails = []
    for a, b, wa, wb in fingers:
        lean = math.atan2(b[0] - a[0], a[1] - b[1])
        nails.append((*to(b[0], b[1] - 2), wb / 680 * .52, lean))
    return [to(x, y) for x, y in line], nails


def barrel(k, x0, x1, low, rise, out, key, cloth, valance=17, wall=2.0, inside=".lit_pink", hoops=3):
    """An awning with a round top on hoops of steel. Its face carries the sign; tubes inside make it shine."""
    t = k.things
    arc = fronts.arc_points(x0, x1, low, rise, 18)
    line = [(x0 - .8, low - valance), *arc, (x1 + .8, low - valance)]
    n = 4
    t.cloth([[(x, wall + out * i / n, z) for x, z in line] for i in range(n + 1)], cloth, .5, under=inside)
    u0, v0, u1, v1 = k.page.uv(key)
    ring = [(x0 - .8, low - valance), (x1 + .8, low - valance)] + list(reversed(arc))
    y = wall + out + .7
    k.shine.face([(x, y, z) for x, z in ring], [(u0 + (u1 - u0) * min(max((x - x0) / (x1 - x0), 0), 1), v0 + (v1 - v0) * (z - low + valance) / (rise + valance)) for x, z in ring], (0, 1, 0))
    q = k.page.uv(inside)
    t.face([(x, y - .9, z) for x, z in ring], [q[:2]] * len(ring), (0, -1, 0))
    m = t.sheet.uv(cloth)[:2]
    for i, (a, b) in enumerate(zip(ring, ring[1:] + ring[:1])):  # the hem around the face
        t.face([(a[0], y - .9, a[1]), (b[0], y - .9, b[1]), (b[0], y, b[1]), (a[0], y, a[1])], [m] * 4, ((a[0] + b[0]) / 2 - (x0 + x1) / 2, 0, (a[1] + b[1]) / 2 - low))
    for i in range(hoops):
        yy = wall + 1.5 + (out - 3.4) * i / (hoops - 1)
        t.tube([(x + (1.7 if x < 0 else -1.7) * (1 if j in (0, len(line) - 1) else .8), yy, z - (0 if j in (0, len(line) - 1) else 1.7)) for j, (x, z) in enumerate(line)], .9, ".galvanised", 5)
    for x in (x0 + 1.7, x1 - 1.7):
        t.tube([(x, 0, low - valance + 1), (x, wall + out - 1, low - valance + 1)], 1.0, ".galvanised", 6)
    t.tube([(x0 + 1.7, wall + out - 1.4, low - valance + 1), (x1 - 1.7, wall + out - 1.4, low - valance + 1)], 1.1, ".galvanised", 6)
def pharmacy():
    """A drugstore: white enamel, long cold tubes, aisles full of small boxes, a green cross over the pavement."""
    k = Shop("FrontShopPharmacy600", 600, 61, sheet="b")
    k.plain("Front", "#d9dddd", .38)
    k.plain("Metal", "#a3a7a9", .34, 1.0)
    k.use("Floor", "floor_tiles_06", tile=240, roughness=.6)
    x0, x1, t = k.x0, k.x1, k.things
    k.shell(294)
    for a, b in ((x0, x0 + 20), (x1 - 20, x1)):
        k.pier(a, b, 300, 4, "Front", "Metal", 16, (108, 204))
    # The lit band over the whole width, its letters stand before it.
    k.box((x0 + 1, -2, 299.5), (x1 - 1, 20, 365), "Metal", bevel=1.2)
    k.shine.sheet_of(x0 + 6, 304.4, x1 - 6, 360.2, 20.4, "pharmacy_band")
    k.letters("POMANDER DRUGS", "righteous", 26, (0, 20.4, 326.5), 3.4, ".plastic_red", spacing=1.06)
    for x in (-190, 190):
        t.box((x - 15, 20, 325), (x + 15, 21.6, 355), ".plastic_white", skip="-y")
        plus(k.shine, x, 21.9, 340, 28)
    k.cornice(372, "flat", out=13)
    # One wide window of three panes, a pair of doors that slide.
    w0, w1, d1, sill, head = x0 + 20, 100, x1 - 20, 30, 294
    k.bulkhead(w0, w1, sill, 0, "plain", "Front", foot="Metal", sill="Metal")
    yg = k.window(w0, sill, w1, head, -4, 5, 9, "Metal", posts=[-160, -30])
    k.box((w1, -26, 0), (w1 + 9, 2, head), "Metal", bevel=.5, skip="-z")
    a, b, m = w1 + 9, d1, (w1 + 9 + d1) / 2
    k.box((a, -18, 225), (b, 3, 243), "Metal", bevel=.6)
    t.box((m - 9, 3, 231), (m + 9, 5.4, 237), ".black", skip="-y")
    k.leaf(a, m - .3, 1.6, 224.6, -4, "Metal", 6, 10, 7, handle="push", hinge="left", closer=False, plate=False)
    k.leaf(m + .3, b, 1.6, 224.6, -4, "Metal", 6, 10, 7, handle="push", hinge="right", closer=False, plate=False)
    k.frame(a, 242.6, b, head, -13, -4, 5, "Metal", bevel=.45, bottom=0)
    k.pane(a + 4.4, 242.8, b - 4.4, head - 4.4, -8.5, "Glass")
    k.box((a, -22, 0), (b, 1, 1.5), "Metal", bevel=.2, skip="-z")
    k.box((x0 + 20, -12, head - .3), (d1, 2.5, 300), "Front", bevel=.4)
    g = yg - .5
    for x, z, w, key, tilt in ((w0 + 35, 87, 52, "poster_flu", 0), (w0 + 92, 87, 52, "poster_sale", 0), (w1 - 34, 78, 46, "poster_photo", .6), (w1 - 19, 150, 21, "hours_b", 0), (w1 - 19, 172, 21, "cards", 0)):
        t.paper(x, z, w, key, g, tilt)
    for x in (m - 24, m + 24):
        t.paper(x, 152, 20, "automatic", -6.0, 0)
    t.paper(b - 18, 124, 14, "camera", -6.0, 2)
    # Inside.
    k.interior(x0 + 14, x1 - 14, -196, -14, top=293, wall=".lit_white")
    strips(k, x0 + 18, x1 - 18, (-32, -84, -136), 284)
    for i, x in enumerate((-216, -98, 20)):
        gondola(k, x, -142, -44, 146, 5, ("pill", "pill", "suds", "box", "pill"), 20 + 3 * i)
        t.box((x - 38, -74, 235), (x + 38, -72, 254), ".plastic_white")
        k.shine.sheet_of(x - 37, 236, x + 37, 253.4, -71.8, f"aisle{i}")
        for s in (-30, 30):
            t.tube([(x + s, -73, 254), (x + s, -73, 293)], .3, ".chrome", 4)
    k.rack(x0 + 20, -140, 16, 224, -168, 26, 7, ("pill", "suds", "pill", "box"), seed=31)
    k.rack(112, x1 - 20, 16, 224, -168, 26, 7, ("suds", "pill", "box", "pill"), seed=32)
    # The counter for prescriptions at the back, shelves of small boxes behind it.
    t.box((-134, -172, .8), (106, -148, 98), ".plastic_blue", skip="-z-y")
    t.box((-136, -174, 98), (108, -145, 102), ".plastic_white", skip="-y")
    k.rack(-134, 106, 112, 206, -182, 12, 4, ("pill",), seed=33, sides=False)
    t.box((-106, -166, 207), (78, -161, 230), ".plastic_white", skip="-y")
    k.shine.sheet_of(-104, 208.5, 76, 228.5, -160.8, "rx")
    for x in (-98, 70):
        t.tube([(x, -163, 230), (x, -163, 293)], .5, ".chrome", 5)
    # The till by the door, sweets before it.
    t.box((154, -122, .8), (270, -84, 92), ".plastic_white", skip="-z")
    t.box((152, -124, 92), (272, -82, 95.5), ".plastic_blue")
    k.rack(158, 266, 34, 88, -70, 13, 3, ("bag", "pill", "bag"), seed=34, low=20)
    t.box((222, -112, 95.5), (256, -88, 112), ".black")
    t.box((226, -110, 112), (252, -106, 130), ".plastic_grey", yaw=8)
    with placed(t, (x1 - 16, 0, 0), 90):
        k.rack(-78, -26, 16, 200, 22, 20, 6, ("pill", "suds", "bag"), seed=35)
    blade_cross(k, x1 - 13, 22.6, 128, 246, on=(4, 20.4))
    k.lights += [(((w0 + w1) / 2, -14, 190), (185, 4, 95), "cold"), ((m, -14, 150), (80, 4, 90), "cold"), ((0, 24, 332), (290, 3, 25), "cold"), ((x1 - 13, 71, 299), (10, 56, 56), "green")]
    k.done("Drugstore, lit, 600 wide")


def laundry():
    """A laundromat: glass from side to side under a deep blue box of light, a wall of round doors behind it."""
    k = Shop("FrontShopLaundry480", 480, 62, sheet="b")
    k.coat("Front", "#1d5796")
    k.plain("Metal", "#a9adaf", .32, 1.0)
    k.use("Tile", "long_white_tiles", tile=127, tint=(.42, .66, .80), roughness=.6)
    k.use("Floor", "checkered_pavement_tiles", tile=150, roughness=.6)
    x0, x1, t = k.x0, k.x1, k.things
    k.shell(306)
    for a, b in ((x0, x0 + 13), (x1 - 13, x1)):
        k.pier(a, b, 313, 5, "Tile")
    # The box of light: deep, with bent corners, tubes under it for the pavement.
    k.run([(-2, 312), (39, 312), (45, 318), (45, 385), (39, 391), (-2, 391)], x0, x1, "Front", bevel=.5)
    k.shine.sheet_of(x0 + 9, 323.5, x1 - 9, 379.6, 45.5, "laundry_sign")
    for a, b in ((321, 323.5), (379.6, 382)):
        t.box((x0 + 6.5, 44.6, a), (x1 - 6.5, 46.6, b), ".aluminium", skip="-y")
    for a in (x0 + 6.5, x1 - 9):
        t.box((a, 44.6, 323.5), (a + 2.5, 46.6, 379.6), ".aluminium", skip="-y")
    for i in range(3):
        a, b = x0 + 12 + 153 * i, x0 + 12 + 153 * i + 147
        t.box((a, 14, 309.6), (b, 30, 312.2), ".plastic_white", skip="+z")
        k.shine.tube([(a + 4, 22, 308.4), (b - 4, 22, 308.4)], 1.6, ".cold", 6)
    k.box((x0, -4, 391), (x1, 7, GROUND), "Front", bevel=.6)
    # Glass.
    d0, d1, head = -62, 62, 306
    for a, b in ((x0 + 13, d0), (d1, x1 - 13)):
        k.box((a, -22, 0), (b, 1.5, 13), "Tile", bevel=.5, skip="-z")
    yg = k.window(x0 + 13, 13, d0, head, -4, 5, 9, "Metal", posts=[-146], rails=[233], thin=4.6)
    k.window(d1, 13, x1 - 13, head, -4, 5, 9, "Metal", posts=[146], rails=[233], thin=4.6)
    k.box((d0, -13, 228.5), (d1, -3, 236), "Metal", bevel=.45)
    k.box((d0, -13, head - 4), (d1, -4, head), "Metal", bevel=.45)
    k.pane(d0 - .4, 235.6, d1 + .4, head - 3.6, yg, "Glass")
    k.leaf(d0 + .4, -.3, 1.6, 228.2, -5, "Metal", 7, 14, 8, handle="push", hinge="left")
    k.leaf(.3, d1 - .4, 1.6, 228.2, -5, "Metal", 7, 14, 8, handle="push", hinge="right")
    k.box((d0, -22, 0), (d1, 1, 1.5), "Metal", bevel=.2, skip="-z")
    g = yg - .5
    for x, z, w, key, tilt in ((x0 + 45, 268, 48, "price_wash", 0), (-36, 170, 20, "hours_b", 0), (36, 170, 20, "nosmoke", 0), (x1 - 42, 268, 46, "poster_fold", 0)):
        t.paper(x, z, w, key, g if abs(x) > 62 else -7.6, tilt)
    # Bubbles and words of neon.
    for x, z, r in ((84, 262, 9), (100, 280, 14), (120, 262, 7), (128, 284, 10)):
        k.shine.tube([(x + r * math.cos(a / 14 * 6.2832), g - 1.5, z + r * math.sin(a / 14 * 6.2832)) for a in range(15)], .6, ".neon_blue", 5, ends=False)
    k.neon("OPEN", "righteous", 20, (-138, g - 1.5, 258), ".neon_red", .8)
    # Inside: two rows of washers, dryers over them.
    k.interior(x0 + 12, x1 - 12, -196, -14, top=305, wall=".lit_aqua")
    strips(k, x0 + 16, x1 - 16, (-48, -104), 296)
    y, n, r = -128, 7, random.Random(9)
    w = (k.width - 28) / n
    t.box((x0 + 13, -190, .8), (x1 - 13, y - 1.2, 284), ".black", skip="-y-z-x+x")
    for i in range(n):
        a = x0 + 14 + w * i
        machine(k, a, a + w, 8, 94, y, 19, r.randrange(8), 5, front=".tooth")
        machine(k, a, a + w, 94, 180, y, 19, r.randrange(8), 5, front=".tooth")
        machine(k, a, a + w, 184, 280, y, 25, r.randrange(8), 6, front=".chair_yellow" if i % 2 else ".steel_light", ring=".dark_steel")
    t.box((x0 + 13, y - 20, .8), (x1 - 13, y - 2, 8), ".black", skip="-y-z-x+x")
    t.box((x0 + 13, y - 20, 180), (x1 - 13, y + 3, 184), ".aluminium", skip="-y-x+x")
    t.box((x0 + 13, y - 20, 280), (x1 - 13, y + 5, 305), ".plastic_blue", skip="-y-x+x+z")
    # A table for folding, piles on it, a basket under it.
    fx0, fx1, fy0, fy1 = -196, -82, -88, -40
    t.box((fx0, fy0, 82), (fx1, fy1, 86), ".plastic_white")
    for x in (fx0 + 5, fx1 - 5):
        for yy in (fy0 + 5, fy1 - 5):
            t.tube([(x, yy, .8), (x, yy, 82)], 1.7, ".chrome", 6)
    for x, yy, m in ((fx0 + 20, -62, 7), (fx0 + 50, -66, 4), (fx0 + 78, -60, 9), (fx1 - 16, -70, 3)):
        folded(t, x, yy, 86, m, r)
    t.box((fx1 - 26, -58, 86), (fx1 - 15, -51, 104), "suds3", yaw=12, skip="-z")
    # A cart of wire with a rail.
    cx, cy = -22, -74
    for sx in (-26, 26):
        for sy in (-19, 19):
            t.tube([(cx + sx, cy + sy, 9), (cx + sx, cy + sy, 78)], .9, ".chrome", 5)
            t.lathe((cx + sx, cy + sy, 5), [(0, -4, 0), (3.4, -2.6, .3), (3.4, 2.6, .7), (0, 4, 1)], ".rubber", 8)
        t.tube([(cx + sx, cy, 78), (cx + sx, cy, 178)], 1.0, ".chrome", 5)
    t.tube([(cx - 26, cy, 178), (cx + 26, cy, 178)], 1.0, ".chrome", 5)
    for z in (30, 46, 62, 78):
        t.tube([(cx - 26, cy - 19, z), (cx + 26, cy - 19, z), (cx + 26, cy + 19, z), (cx - 26, cy + 19, z), (cx - 26, cy - 19, z)], .7, ".chrome", 4)
    for i in range(7):
        t.tube([(cx - 22 + 7.3 * i, cy + 19, 30), (cx - 22 + 7.3 * i, cy + 19, 78)], .35, ".chrome", 4)
    t.box((cx - 25, cy - 18, 29), (cx + 25, cy + 18, 31), ".chrome")
    folded(t, cx - 8, cy, 31, 9, r, 34, 30)
    folded(t, cx + 10, cy + 2, 31, 7, r, 26, 28)
    for x, hem, key in ((-20, 104, ".cloth_white"), (-12, 116, ".cloth_blue"), (-5, 110, ".cloth_sand"), (3, 98, ".cloth_red"), (10, 112, ".cloth_white"), (18, 107, ".cloth_blue")):
        a = math.radians(58 + r.uniform(-14, 10))  # shirts on hangers, side by side on the rail
        t.cloth([[(cx + x + s * w * math.cos(a), cy + s * w * math.sin(a), z) for s in (-1, 1)] for z, w in ((171, 3.5), (168, 9), (162, 17.5), (146, 16), (hem, 17))], key, 2.4)
        t.tube([(cx + x, cy, 170), (cx + x, cy, 179)], .4, ".chrome", 4)
    # Chairs along the right wall, one pulled out; a machine that sells soap.
    for i, key in enumerate((".chair_orange", ".chair_teal")):
        shell_chair(t, x1 - 40, -98 + 47 * i, 90, key)
    shell_chair(t, 116, -66, 158, ".chair_yellow")
    t.box((x0 + 12, -126, 60), (x0 + 30, -96, 150), ".chair_yellow", skip="-x")
    with placed(t, (x0 + 30.4, 0, 0), -90):
        k.shine.sheet_of(96.5, 61, 125.5, 149, 0, "vend_soap")
    k.lights += [((0, -14, 165), (215, 4, 130), "cold"), ((0, 40, 345), (230, 6, 30), "cold")]
    k.done("Laundromat, lit, 480 wide")


def plank(t, a, b, w, d, key):
    """A square bar from a to b, `w` wide along x and `d` thick."""
    a, b, x = V(a), V(b), V((1, 0, 0))
    long = (b - a).normalized()
    side = long.cross(x).normalized() * (d / 2)
    q = t.sheet.uv(key)
    uv = [(q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3])]
    x = x * (w / 2)
    ring = [(-x - side), (x - side), (x + side), (-x + side)]
    for i in range(4):
        j = (i + 1) % 4
        t.face([tuple(a + ring[i]), tuple(a + ring[j]), tuple(b + ring[j]), tuple(b + ring[i])], uv, ring[i] + ring[j])
    t.face([tuple(a + r) for r in ring], uv, -long)
    t.face([tuple(b + r) for r in ring], uv, long)


def stepladder(t, x, y, z, high, key, yaw=0, wide=44, steps=6, step=None):
    """A ladder that stands on its own: two rails with steps in front, two rails behind."""
    with placed(t, (x, y, z), yaw):
        run, w1, w2 = high * .20, wide / 2, wide * .32
        for s in (-1, 1):
            plank(t, (s * w1, run, 0), (s * w2, 0, high), 2.4, 7, key)
            plank(t, (s * w1, -run * 1.15, 0), (s * w2, -5, high - 6), 2.2, 4, key)
        for i in range(1, steps):
            u = i / steps
            half = w1 + (w2 - w1) * u - .8
            t.box((-half, run * (1 - u) - 6, high * u - 1.2), (half, run * (1 - u) + 5, high * u + 1.2), step or key)
        t.box((-w2 - 2.5, -11, high - 1), (w2 + 2.5, 5, high + 2.2), step or key)
        t.box((-w1 * .86, -run * .82 - 1.2, high * .24), (w1 * .86, -run * .82 + 1.2, high * .24 + 4), key)


def ladder(t, a, b, wide, rungs, key):
    """A straight ladder from a up to b."""
    a, b = V(a), V(b)
    for s in (-1, 1):
        e = V((s * wide / 2, 0, 0))
        plank(t, a + e, b + e, 2.8, 6, key)
    for i in range(rungs):
        p = a.lerp(b, (i + .6) / rungs)
        t.tube([tuple(p + V((-wide / 2, 0, 0))), tuple(p + V((wide / 2, 0, 0)))], 1.3, key, 5, ends=False)


def coil(t, at, r, thick, key, turns=3, turn=None, seed=0):
    """A coil of hose or rope that lies flat, or hangs with `turn`."""
    rr = random.Random(seed)
    with placed(t, at, turn or 0.0):
        n = 14
        t.tube([((r + thick * .7 * math.sin(i * 1.9)) * math.cos(i / n * 6.2832), (r + thick * .7 * math.cos(i * 2.3)) * math.sin(i / n * 6.2832), thick * (.9 + 1.7 * i / n) + rr.uniform(-.2, .2)) for i in range(n * turns + 1)], thick, key, 5)


def tool(t, kind, x, y, z, lean=0.0, key=None):
    """Something that hangs on a board, flat against the plane y; (x, z) is where its hook is."""
    with placed(t, (x, y, z), mathutils.Matrix.Rotation(math.radians(lean), 3, "Y")):
        f = lambda points, colour, out=2.2: flat(t, points, .2, out, colour)
        if kind == "hammer":
            f([(-1.2, -29), (1.5, -29), (1.1, 0), (-1.1, 0)], key or ".wood_light")
            f([(-6, -.8), (-2, -.4), (2, 0), (5.6, -.8), (7.8, -3.2), (6.6, .8), (2, 3.6), (-2, 3.2), (-6, 3.6)], ".dark_steel", 3.0)
        elif kind == "saw":
            f([(0, -1), (47, 3), (47, 7.5), (0, 13)], ".steel_light", .9)
            f([(-11, -3), (-6, -4), (2, -1.5), (2, 13.5), (-5, 15), (-9, 12)], key or ".wood", 2.6)
        elif kind == "wrench":
            f([(-1.1, -22), (1.1, -22), (1.5, -1), (4.2, 3), (4.2, 8.5), (2, 8.5), (1.4, 4), (-1.4, 4), (-2, 8.5), (-4.2, 8.5), (-4.2, 3), (-1.5, -1)], ".chrome", 1.4)
        elif kind == "pipe wrench":
            f([(-1.7, -30), (1.7, -30), (1.9, -2), (-1.9, -2)], ".red_enamel", 2.6)
            f([(-1.9, -2), (1.9, -2), (6.5, 2), (6.5, 4), (1, 4), (1, 6), (6.5, 7), (6, 10), (-1.9, 9)], ".dark_steel", 3.0)
        elif kind == "pliers":
            f([(-4.6, -15), (-2.6, -15), (1.0, 0), (-1.2, 0)], key or ".plastic_red", 1.7)
            f([(4.6, -15), (2.6, -15), (-1.0, 0), (1.2, 0)], key or ".plastic_red", 2.1)
            f([(-2, -.5), (2, -.5), (.9, 7), (-.9, 7)], ".steel", 2.3)
        elif kind == "driver":
            f([(-1.6, 0), (1.6, 0), (1.3, -10), (-1.3, -10)], key or ".plastic_yellow", 3.0)
            f([(-.45, -10), (.45, -10), (.45, -24), (-.45, -24)], ".chrome", 1.8)
        elif kind == "level":
            f([(-32, -3), (32, -3), (32, 3), (-32, 3)], key or ".chair_yellow", 2.2)
            f([(-5, -1), (5, -1), (5, 1.8), (-5, 1.8)], ".led_green", 2.6)
        elif kind == "square":
            f([(0, 0), (32, 0), (32, 4), (4, 4), (4, 42), (0, 42)], ".steel_light", .7)
        elif kind == "axe":
            f([(-1.6, -52), (1.8, -52), (1.2, 2), (-1.4, 2)], key or ".wood_light")
            f([(-3, -6), (-13, -10), (-14, 4), (-3, 0), (3, 0), (3, -6)], ".red_enamel", 3.0)
        elif kind == "roller":
            f([(-1.4, -20), (1.4, -20), (1.2, -6), (-1.2, -6)], ".plastic_blue")
            f([(-.4, -6), (.4, -6), (.4, 0), (10, 0), (10, 4), (9.2, 4), (9.2, .8), (-.4, .8)], ".chrome", 1.4)
            f([(-11, 3), (10, 3), (10, 8), (-11, 8)], ".tooth", 4.8)
        elif kind == "tape":
            t.frame = ((x, y, z), tip(90))
            t.lathe((0, 0, 0), [(6, .2, 0), (6, 3.4, 1), (3.4, 3.4, 1), (3.4, .4, 0)], key or ".plastic_grey", 12)


def broom(t, a, b, kind="broom", key=".wood_light"):
    """Something with a long handle: `a` is its lower end, `b` the upper one."""
    a, b = V(a), V(b)
    t.tube([tuple(a), tuple(b)], 1.25, key, 6)
    if kind == "broom":  # it stands on its handle, bristles up
        t.box((b.x - 15, b.y - 2.6, b.z - 2), (b.x + 15, b.y + 2.6, b.z + 2.6), ".plastic_red")
        flat(t, [(b.x - 15, b.z + 2.4), (b.x + 15, b.z + 2.4), (b.x + 18, b.z + 15), (b.x - 18, b.z + 15)], b.y - 3, b.y + 3, ".straw", back=True)
    elif kind == "mop":
        t.lathe((b.x, b.y, b.z - 3), [(2, 0, 0), (7.5, 5, .2), (9, 14, .5), (5.5, 22, .9), (0, 24, 1)], ".tooth", 9)
    elif kind == "rake":
        t.box((b.x - 17, b.y - 1, b.z - 1), (b.x + 17, b.y + 1, b.z + 1.6), ".dark_steel")
        for i in range(8):
            t.box((b.x - 16.6 + 4.6 * i, b.y - .6, b.z + 1.4), (b.x - 15.6 + 4.6 * i, b.y + .6, b.z + 8), ".dark_steel", skip="-z")
    else:  # a shovel
        z = b.z - 4
        flat(t, [(b.x - 11, z + 4), (b.x - 3, z), (b.x + 3, z), (b.x + 11, z + 4), (b.x + 11.5, z + 22), (b.x + 6, z + 31), (b.x, z + 34), (b.x - 6, z + 31), (b.x - 11.5, z + 22)], b.y + .6, b.y + 1.8, ".steel" if kind == "shovel" else kind, back=True)


def splay(k, a, b, sill, head, top, slot="Front", wide=5.0):
    """The slanting side of a deep shop door from its front corner `a` to the post of the door at `b`, both (x, y): a low wall,
    a pane in its frame, a board above."""
    long, turn = math.dist(a, b), math.atan2(b[1] - a[1], b[0] - a[0])
    s = 1 if a[0] < b[0] else -1  # on which side the recess lies
    about = ("z", math.degrees(turn), (a[0], a[1], 0))

    def bar(u0, u1, z0, z1, d0, d1, bevel=.45, **more):
        y = sorted((a[1] - s * d0, a[1] - s * d1))
        k.box((a[0] + u0, y[0], z0), (a[0] + u1, y[1], z1), slot, bevel=bevel, turn=about, **more)
    bar(0, long, 0, sill - 3, 2, 9, skip="-z")
    bar(0, long, 0, 12, 0, 9, skip="-z")
    bar(7, long - 7, 18, sill - 9, .6, 3, 1.1)
    bar(0, long, sill - 3.2, sill, -1.6, 10, .8)
    for u in (0, long - wide):
        bar(u, u + wide, sill - .2, head, 0, 7)
    for z in (sill - .2, head - wide):
        bar(wide - .2, long - wide + .2, z, z + wide, .2, 6.8, grain="y")
    bar(0, long, head, top, 0, 8)
    bar(8, long - 8, head + 8, top - 8, -1.2, 1, .9)
    c, w = math.cos(turn), math.sin(turn)
    at = lambda u, z: (a[0] + u * c + s * 3.5 * w, a[1] + u * w - s * 3.5 * c, z)
    k.quad([at(wide - .5, sill + wide - .6), at(long - wide + .5, sill + wide - .6), at(long - wide + .5, head - wide + .5), at(wide - .5, head - wide + .5)], (-s * w, s * c, 0), "Glass")


def hardware():
    """A hardware store of 1920: dark red wood, windows that run in to a door deep between them, every inch of them full of things."""
    k = Shop("FrontShopHardware480", 480, 63, sheet="b")
    k.coat("Front", "#5c1713")
    k.use("Wood", "weathered_brown_planks", tile=170, tint=(.80, .66, .52), roughness=.9)
    k.use("Floor", "marble_mosaic_tiles", tile=130, tint=(.70, .66, .60), roughness=.8)
    x0, x1, t = k.x0, k.x1, k.things
    k.shell(298)
    top, sill, head = 298, 56, 236
    for a, b in ((x0, x0 + 20), (x1 - 20, x1)):
        k.pilaster(a, b, 358, "iron", "Front", low=40)
    # The board with the name, and a row of bare bulbs over it.
    k.box((x0 + 20, -2, 296), (x1 - 20, 3, 360), "Front", bevel=.3)
    k.run([(2, 297), (6, 297), (7.4, 299), (7.4, 301), (4.6, 303), (2, 303)], x0 + 20, x1 - 20, "Front", bevel=.3)
    t.box((x0 + 22, 3, 303.4), (x1 - 22, 4.6, 356.6), ".wood_dark", skip="-y")
    t.sheet_of(x0 + 23.5, 304.6, x1 - 23.5, 355.6, 4.9, "hardware_sign")
    k.cornice(360, "classic")
    for i in range(9):
        x = -196 + 49 * i
        t.tube([(x, 2, 362), (x, 13, 364), (x, 17, 361)], .8, ".brass", 5)
        t.lathe((x, 17, 356.5), [(1.9, 0, 0), (2.3, 4.6, 1), (0, 5.4, 1)], ".brass", 8)
        k.shine.lathe((x, 17, 350.6), [(0, -2.8, 0), (2.7, -1.6, .2), (3.4, .8, .5), (2.2, 4, .8), (1.7, 6.2, 1)], ".warm", 8)
    # Two windows, their inner sides run back to the door.
    A, B = 80, 47
    ya, yb = -5, -106
    for s in (-1, 1):
        a, b = sorted((s * (240 - 20), s * A))
        k.bulkhead(a, b, sill, 0, "panel", "Front", fields=2)
        k.window(a, sill, b, head, -4, 5, 8, "Front")
        k.frame(a, head - .2, b, top, -12, -4, 4.6, "Front", bevel=.45)
        k.shine.sheet_of(a + 4, head + 4, b - 4, top - 4, -8, "prism")
        k.lathe((s * A, -4.5, 0), [(0, 0), (5.6, 0), (5.6, 14), (4.4, 17), (3.6, 22), (3.3, 150), (3.0, 280), (4.4, 283), (4.4, 286), (6.0, 292), (6.0, 298), (0, 298)], "Front", sides=14)
        splay(k, (s * A, ya), (s * B, yb), sill, head, top)
    k.quad([(-A, 1, .9), (A, 1, .9), (B, yb - 6, .9), (-B, yb - 6, .9)], (0, 0, 1), "Floor")
    k.quad([(-A - 12, -28, top - .4), (A + 12, -28, top - .4), (B + 12, yb - 8, top - .4), (-B - 12, yb - 8, top - .4)], (0, 0, -1), "Front")
    k.box((-A, -3, 0), (A, 1.6, 1.2), "Front", bevel=.3, skip="-z")
    # The door.
    for s in (-1, 1):
        a, b = sorted((s * (B + 5), s * (B - 3)))
        k.box((a, yb - 9, 0), (b, yb + 1.5, top), "Front", bevel=.5, skip="-z")
    k.box((-B, yb - 9, 228), (B, yb + 1, 235), "Front", bevel=.5)
    k.box((-B, yb - 9, 291), (B, yb + 1, top), "Front", bevel=.4)
    k.pane(-B + 2.5, 234.5, B - 2.5, 291.5, yb - 4, "Glass")
    k.leaf(-B + 3.4, B - 3.4, 1.6, 227.6, yb - 1, "Front", 12, 76, 12, metal=".brass", handle="knob", hinge="right", closer=True)
    k.panel(-28, 22, 28, 70, yb - 1.1, "Front", depth=1.6, edge=3)
    for x, z, w, key, a in ((-16, 176, 26, "open_card", 0), (18, 172, 20, "hours_b", 0), (18, 104, 15, "alarm", 2), (-18, 98, 18, "cards", -2)):
        t.paper(x, z, w, key, yb - 2.7, a)
    k.pendant(0, -54, top, 262, "globe", key=".brass", size=17)
    # Inside, seen through the door.
    k.interior(-150, 150, -196, yb - 6, top=297, wall=".lit_warm", ground="Wood", ceiling=".wall_warm")
    k.rack(-112, 112, 14, 236, -170, 24, 7, ("paint", "screw", "box", "screw"), key=".wood", seed=41)
    k.pendant(0, -144, 297, 236, "dome", key=".galvanised", size=16)
    # The windows: floor, ceiling, outer wall and a board with holes behind.
    r, back = random.Random(11), -92
    for s in (-1, 1):
        e, m, n = s * (240 - 20.4), s * (A + 1.5), s * (B + 7)
        shape = [(e, -10), (m, -10), (n, back - 2), (e, back - 2)]
        k.quad([(x, y, sill + .2) for x, y in shape], (0, 0, 1), "Wood")
        k.quad([(x, y, head - .2) for x, y in shape], (0, 0, -1), "Wood")
        q = t.sheet.uv(".wood")
        t.face([(e, -10, sill), (e, back, sill), (e, back, head), (e, -10, head)], [q[:2]] * 4, (-s, 0, 0))
        a, b = sorted((e, n))
        for i in range(2):
            for j in range(2):
                t.sheet_of(a + (b - a) * i / 2, sill + 90 * j, a + (b - a) * (i + 1) / 2, sill + 90 * (j + 1), back, "pegboard")
        a, b = sorted((s * 90, s * 214))  # lamps behind the upper edge of the frame, for the things on the board
        t.box((a, -30, head - 7), (b, -15, head - .4), ".wood_dark", skip="+z")
        k.shine.face([(a + 1, -29, head - 7.3), (b - 1, -29, head - 7.3), (b - 1, -16, head - 7.3), (a + 1, -16, head - 7.3)], [k.page.uv(".lamp")[:2]] * 4, (0, 0, -1))
        for i in range(3):  # bare bulbs on their cords
            x, z = s * (106 + 40 * i), 211 - 6 * (i % 2)
            t.tube([(x, -44, head), (x, -44, z + 5)], .3, ".black", 4)
            t.lathe((x, -44, z + 2), [(1.7, 0, 0), (1.9, 5, 1), (0, 6, 1)], ".brass", 7)
            k.shine.lathe((x, -44, z - 4), [(0, -3.4, 0), (3.0, -2, .2), (3.9, .8, .5), (2.4, 4.4, .8), (1.6, 6.6, 1)], ".warm", 8)
    y = back + .2
    for kind, x, z, lean, key in (("saw", -205, 206, 0, None), ("saw", -205, 184, 0, ".plastic_red"), ("hammer", -140, 222, 0, None), ("hammer", -124, 222, 0, ".plastic_blue"), ("axe", -106, 224, 0, None), ("pipe wrench", -88, 218, 0, None),
                                  ("pliers", -72, 220, 0, None), ("driver", -148, 180, 0, None), ("driver", -141, 180, 0, ".plastic_red"), ("driver", -134, 180, 0, ".plastic_green"), ("driver", -127, 180, 0, None), ("wrench", -116, 162, 0, None), ("wrench", -104, 162, 0, None),
                                  ("pliers", -88, 176, 0, ".plastic_blue"), ("pliers", -72, 178, 0, ".chair_yellow"), ("level", -176, 160, 0, None), ("tape", -94, 142, 0, None), ("tape", -78, 142, 0, ".rubber"),
                                  ("square", 92, 172, 0, None), ("roller", 142, 224, 0, None), ("roller", 170, 224, 0, None), ("level", 100, 160, 90, ".red_enamel"), ("hammer", 72, 222, 0, None), ("wrench", 128, 176, 0, None), ("wrench", 140, 176, 0, None), ("wrench", 152, 176, 0, None),
                                  ("pipe wrench", 72, 180, 0, None), ("tape", 128, 146, 0, None), ("tape", 144, 146, 0, ".cream"), ("tape", 160, 146, 0, ".rubber")):
        tool(t, kind, x, y, z, lean, key)
    # Left window: a ladder, a pyramid of paint, pails, boxes of nails along the pane.
    stepladder(t, -186, -54, sill + .3, 142, ".wood_light", 14, 42, 6)
    paint_can(t, -186, -60, sill + 145, 2)
    for level, count in enumerate((4, 3, 2, 1)):
        for i in range(count):
            paint_can(t, -114 + (i - (count - 1) / 2) * 17.4, -46 + r.uniform(-.6, .6), sill + .3 + level * 18.7, (level * 3 + i) % 8)
    z = sill + .3
    for i, key in enumerate((".zinc", ".zinc", ".zinc")):
        bucket(t, -154, -26, z, 13.5, 24, key, handle=i == 2)
        z += 8.5
    k.goods(-216, -172, sill + .3, 24, -16, 14, "screw", r, 1)
    k.goods(-134, -88, sill + .3, 13, -15, 14, "screw", r, 1)
    # Right window: long handles in a bin, a tool chest, pails of plastic, hose and rope.
    t.lathe((196, -52, sill + .3), [(0, 0, 0), (17, 0, 0), (19, 46, 1), (20, 46, 1), (20, 48, 1), (18, 48, 1), (16.5, 30, 0), (0, 30, 0)], ".zinc", 14)
    for (ax, ay), (bx, by, bz), kind, key in (((190, -50), (176, -44, 200), "broom", ".wood_light"), ((200, -56), (207, -74, 186), "shovel", ".wood"), ((194, -46), (192, -30, 176), "mop", ".chair_yellow"), ((202, -48), (208, -34, 190), "rake", ".wood_light"), ((188, -58), (160, -70, 190), ".chair_teal", ".wood")):
        broom(t, (ax, ay, sill + 6), (bx, by, bz), kind, key)
    z = sill + .3
    for w, h, key in ((52, 24, ".red_enamel"), (46, 20, ".plastic_blue"), (40, 17, ".red_enamel")):
        t.box((116 - w / 2, -58, z), (116 + w / 2, -34, z + h - .4), key)
        t.box((116 - w / 2 - .4, -58.4, z + h * .58), (116 + w / 2 + .4, -33.6, z + h * .58 + 1.2), ".black")
        t.box((113, -34, z + h * .42), (119, -32.6, z + h * .66), ".chrome", skip="-y")
        z += h
    t.tube([(106, -46, z), (106, -46, z + 5), (126, -46, z + 5), (126, -46, z)], .9, ".chrome", 5)
    z = sill + .3
    for i, key in enumerate((".chair_orange", ".plastic_blue", ".plastic_green", ".chair_orange")):
        bucket(t, 158, -28, z, 13, 25, key, handle=i == 3, turn=20)
        z += 8
    coil(t, (108, -24, sill + .4), 10, 1.2, ".rope", 4, seed=2)
    coil(t, (190, back + 1, 192), 17, 1.6, ".hose", 4, tip(90), seed=3)
    coil(t, (96, back + 1, 132), 12, 1.0, ".chair_orange", 4, tip(90), seed=4)
    t.box((130, -20.6, 118), (174, -19.6, 148), ".wood_dark")
    t.sheet_of(130.6, 118.6, 173.4, 147.4, -19.4, "key_board")
    for x in (136, 168):
        t.tube([(x, -20, 148), (x, -20, head)], .25, ".black", 4)
    k.goods(82, 100, sill + .3, 12, -14, 10, "screw", r, 1)
    # Out on the pavement: a bin with shovels and brooms, pails.
    t.lathe((-196, 34, 0), [(0, .3, 0), (22, .3, 0), (22, 4, .1), (25, 62, .9), (26.4, 62, 1), (26.4, 65, 1), (24, 65, 1), (22, 40, .4), (0, 40, .4)], ".zinc", 18)
    for z in (18, 34, 50):
        t.lathe((-196, 34, z), [(23 + z * .035, 0, 0), (24 + z * .035, 1, .5), (23 + z * .035, 2, 1)], ".galvanised", 18)
    for (ax, ay), (bx, by, bz), kind, key in (((-200, 34), (-214, 22, 148), "broom", ".wood_light"), ((-190, 38), (-176, 40, 142), "shovel", ".wood"), ((-194, 28), (-190, 14, 156), ".red_enamel", ".wood_light"), ((-204, 42), (-212, 52, 128), "rake", ".wood_light")):
        broom(t, (ax, ay, 20), (bx, by, bz), kind, key)
    z = .3
    for i, key in enumerate((".zinc", ".zinc", ".zinc", ".zinc")):
        bucket(t, -140, 26, z, 17, 30, key, handle=i == 3, turn=10)
        z += 10
    ladder(t, (208, 40, .6), (208, 13, 196), 40, 7, ".wood_light")
    ladder(t, (196, 50, .6), (199, 20, 176), 38, 6, ".galvanised")
    k.solid += [((-222, 6, 0), (-168, 62, 66), "Metal"), ((-159, 7, 0), (-121, 45, 60), "Metal"), ((174, 8, 0), (231, 54, 190), "Wood")]
    k.lights += [((-150, -14, 165), (66, 4, 85), "warm"), ((150, -14, 165), (66, 4, 85), "warm"), ((0, -54, 250), (20, 20, 10), "warm"), ((0, 17, 352), (200, 4, 4), "warm")]
    k.done("Hardware store, lit, 480 wide")


def pie(t, x, y, z, r, n, lean=22, turn=0, sweep=(0, 360), stand=None):
    """A pizza on its tray, tipped towards the street, with a stand down to the height `stand`."""
    m = tip(lean) @ mathutils.Matrix.Rotation(math.radians(turn), 3, "Z")
    with placed(t, (x, y, z), m):
        t.lathe((0, 0, 0), [(0, 0, 0), (r + 1.4, 0, 0), (r + 2.4, 1.0, 1), (0, .7, 1)], ".aluminium", 20)
        n0 = max(6, round(20 * (sweep[1] - sweep[0]) / 360))
        whole = sweep[1] - sweep[0] >= 360
        t.lathe((0, 0, .8), [(r, 0, 0), (r + .3, 1.2, .5), (r - .8, 2.3, 1), (r * .90, 1.3, 0)], ".crust", n0, sweep[1] - sweep[0], sweep[0])
        disc(t, r * .93, f"pie{n}", 2.0, n0, sweep, .90)
        if not whole:
            for a in sweep:
                c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
                t.face([(0, 0, .7), (c * r, s * r, .7), (c * r, s * r, 2.4), (0, 0, 2.0)], [t.sheet.uv(".crust")[:2]] * 4, (s, -c, 0) if a == sweep[0] else (-s, c, 0))
    if stand is not None:
        t.tube([(x, y, stand), (x, y, z - .5)], 1.0, ".chrome", 6)
        t.lathe((x, y, stand), [(8, 0, 0), (7, 1.0, 1), (0, 1.4, 1)], ".chrome", 10)


def pizzeria():
    """A slice joint: the counter stands right behind the window, pies under lamps, one pane pushed up to sell over the ledge."""
    k = Shop("FrontShopPizza380", 380, 64, sheet="b")
    k.plain("Steel", "#c2c6c8", .40, .6)
    k.use("Tile", "long_white_tiles", tile=127, tint=(.92, .90, .84), roughness=.6)
    k.use("Floor", "floor_tiles_06", tile=200, tint=(.72, .36, .26), roughness=.7)
    x0, x1, t = k.x0, k.x1, k.things
    k.shell(294, "Tile")
    for a, b in ((x0, x0 + 14), (x1 - 14, x1)):
        k.pier(a, b, 344, 4, "Tile", "Steel", 12)
    # The sign over the awning.
    k.box((x0, -2, 342), (x1, 15, 399), "Steel", bevel=1.4)
    k.shine.sheet_of(x0 + 6, 347.6, x1 - 6, 392.6, 15.4, "pizza_sign")
    k.box((x0, -4, 399), (x1, 18, GROUND), "Steel", bevel=.8)
    awning(k, x0 + 6, x1 - 6, 338, 263, 94, "pizza_awning", valance=20, bays=4, seed=5, scallop=3.2)
    # The door at the left.
    a, b, head = x0 + 14, -84, 294
    for p in (a, b - 5):
        k.box((p, -16, 0), (p + 5, 1, head), "Steel", bevel=.45, skip="-z")
    k.box((a + 4.8, -15, 226), (b - 4.8, .6, 232), "Steel", bevel=.45)
    k.box((a + 4.8, -15, head - 5), (b - 4.8, .6, head), "Steel", bevel=.45)
    k.pane(a + 4.6, 231.6, b - 4.6, head - 4.6, -8, "Glass")
    k.leaf(a + 5.4, b - 5.4, 1.6, 225.6, -5, "Steel", 7, 24, 8, handle="push", hinge="left")
    k.box((a, -22, 0), (b, 1, 1.5), "Steel", bevel=.2, skip="-z")
    m = (a + b) / 2
    for x, z, w, key, tilt in ((m - 14, 170, 20, "hours_late", 0), (m + 15, 172, 24, "open_card", 0), (m + 16, 136, 20, "cards", -2), (m - 15, 130, 13, "inspection", 0), (m + 15, 118, 14, "pull", 0)):
        t.paper(x, z, w, key, -7.6, tilt)
    # Under the window: steel, and a ledge to eat from.
    c, w0, w1, sill = b, b + 27, x1 - 14, 94
    k.box((c, -24, 0), (w0, 4, head), "Tile", bevel=.6, skip="-z")
    k.box((w0, -22, 0), (w1, 0, sill - 3), "Steel", bevel=.3, skip="-z")
    k.box((w0, -20, 0), (w1, 1.6, 12), "Steel", bevel=.6, skip="-z")
    n = 3
    for i in range(n):
        k.panel(w0 + 3 + (w1 - w0 - 3) * i / n, 16, w0 + (w1 - w0 - 3) * (i + 1) / n, sill - 12, 0, "Steel", depth=1.4, edge=2.6)
    k.box((w0 - 4, -14, sill - 3.4), (w1 + 2, 26, sill), "Steel", bevel=1.2, segments=2)
    for x in (w0 + 20, (w0 + w1) / 2, w1 - 20):
        k.run([(0, sill - 24), (2, sill - 24), (22, sill - 5), (22, sill - 3), (0, sill - 3)], x - 1.2, x + 1.2, "Steel", bevel=.3)
    # The window: three fields, the middle one pushed up.
    p, q = w0 + 77, w0 + 155
    k.frame(w0, sill, w1, head, -11, -3, 5, "Steel", bevel=.45, bottom=2)
    for x in (p, q):
        k.box((x - 2.4, -10.6, sill + 1.8), (x + 2.4, -3.2, head - 4.8), "Steel", bevel=.45)
    k.box((w0 + 4.8, -10.6, 236), (w1 - 4.8, -3.3, 241), "Steel", bevel=.45, grain="x")
    for d, e in ((w0 + 4.5, p - 2), (p + 2, q - 2), (q + 2, w1 - 4.5)):
        k.pane(d, 240.6, e, head - 4.6, -7, "Glass")
    for d, e in ((w0 + 4.5, p - 2), (q + 2, w1 - 4.5)):
        k.pane(d, sill + 1.6, e, 236.4, -7, "Glass")
    k.frame(p + 2.6, 164, q - 2.6, 235.6, -12.4, -8.6, 3.4, "Steel", bevel=.35)
    k.pane(p + 5.6, 167, q - 5.6, 232.4, -10.5, "Glass")
    # Behind it: the counter, two rows of pies, a guard of glass, lamps that keep them warm.
    k.interior(x0 + 12, x1 - 12, -196, -13, top=293, wall=".lit_white", ceiling=".ceiling")
    k.quad([(x0 + 12, -195.2, 0), (x1 - 12, -195.2, 0), (x1 - 12, -195.2, 206), (x0 + 12, -195.2, 206)], (0, 1, 0), "Tile")
    k.box((w0 - 6, -88, 0), (x1 - 12, -14, 89), "Steel", bevel=.4, skip="-z")
    k.box((w0 - 8, -90, 89), (x1 - 12, -13, 93), "Steel", bevel=.7)
    r, cuts = random.Random(4), {1: (-50, 235), 3: (20, 330), 6: (-90, 180)}
    for i in range(4):
        pie(t, w0 + 30 + 53.5 * i, -38, 103, 22, (i * 3) % 4, 24, r.uniform(0, 90) if i not in cuts else 0, cuts.get(i, (0, 360)), 93)
    for i in range(4):
        pie(t, w0 + 30 + 53.5 * i + (12 if i < 3 else 6), -70, 141, 20, (i * 3 + 2) % 4, 26, r.uniform(0, 90) if i + 4 not in cuts else 0, cuts.get(i + 4, (0, 360)), 93)
    g0, g1 = w0 + 3, x1 - 15
    k.quad([(g0, -15.5, 95), (g1, -15.5, 95), (g1, -22, 126), (g0, -22, 126)], (0, 1, .2), "Glass")
    t.tube([(g0, -22, 126.6), (g1, -22, 126.6)], .8, ".chrome", 6)
    for i in range(4):
        x = g0 + 1 + (g1 - g0 - 2) * i / 3
        t.tube([(x, -16, 93), (x, -22.6, 126.6)], .8, ".chrome", 6)
    for i in range(4):
        k.pendant(w0 + 34 + 53 * i, -52, 293, 184, "dome", key=".red_enamel", size=12)
    t.lathe((q + 14, -27, 93), [(4, 0, 0), (4.6, 12, 1)], ".tooth", 9, cap=".black")
    # The oven: two decks of steel, the upper one stands open and glows.
    o0, o1, oy = 18, x1 - 16, -128
    k.box((o0, -193, 14), (o1, oy, 178), "Steel", bevel=1.0, skip="-y-z")
    for x in (o0 + 8, o1 - 8):
        t.box((x - 3, oy - 8, .8), (x + 3, oy - 2, 14), ".black", skip="+z-z")
    for z0, open_ in ((34, False), (104, True)):
        t.box((o0 + 8, oy - .6, z0), (o1 - 34, oy + 1.2, z0 + 48), ".black", skip="-y")
        if open_:
            k.shine.sheet_of(o0 + 14, z0 + 8, o1 - 40, z0 + 40, oy + 1.5, ".ember")
            t.box((o0 + 10, oy + 1.2, z0 + 1), (o1 - 36, oy + 30, z0 + 3.4), ".dark_steel", skip="-y")
            t.tube([(o0 + 16, oy + 31.6, z0 + 2), (o1 - 42, oy + 31.6, z0 + 2)], 1.1, ".chrome", 6)
            with placed(t, ((o0 + o1) / 2 - 16, oy + 13, z0 + 3.6), 0):
                disc(t, 14, "pie0", 1.6, 16)
                t.lathe((0, 0, 0), [(15.4, 0, 0), (15.6, 1.4, .6), (13.4, 1.6, 1)], ".crust", 16)
        else:
            t.box((o0 + 12, oy + 1.2, z0 + 5), (o1 - 38, oy + 3, z0 + 44), ".steel", skip="-y")
            k.shine.sheet_of(o0 + 44, z0 + 16, o1 - 70, z0 + 30, oy + 3.2, ".ember")
            t.tube([(o0 + 18, oy + 3, z0 + 38), (o0 + 18, oy + 7, z0 + 38), (o1 - 44, oy + 7, z0 + 38), (o1 - 44, oy + 3, z0 + 38)], 1.1, ".chrome", 6)
        for j in range(3):
            wheel(t, (o1 - 18, oy + .2, z0 + 8 + 15 * j), [(3.4, 0, 0), (3.0, 2.6, 1)], ".black", 10, cap=".chrome")
    for i in range(6):  # boxes for whole pies
        t.box((o0 + 16 + r.uniform(-1, 1), -176, 178 + 4.6 * i), (o0 + 60 + r.uniform(-1, 1), oy - 6, 178 + 4.6 * (i + 1) - .4), "pie_box", top=".tooth", skip="-y-z")
    # Boards that shine, a bench with dough beside the oven.
    for i, key in enumerate(("menu_pizza1", "menu_pizza2")):
        a_, b_ = -72 + 88 * i, 12 + 88 * i
        t.box((a_, -190, 209), (b_, -184, 268), ".black", skip="-y")
        k.shine.sheet_of(a_ + 1.6, 210.6, b_ - 1.6, 266.4, -183.7, key)
    k.box((w0 - 4, -193, 0), (o0 - 6, -132, 86), "Steel", bevel=.6, skip="-y-z")
    t.box((w0 - 6, -194, 86), (o0 - 5, -129, 90), ".tooth", skip="-y")
    for i in range(3):
        t.lathe((w0 + 8 + 17 * i, -142, 90), [(6.5, 0, 0), (7, 2.4, .4), (4.6, 5.4, .8), (0, 6.4, 1)], ".tooth", 10)
    t.box((w0 - 4, -192, 140), (o0 - 8, -170, 142.4), ".steel", skip="-y")
    k.goods(w0 - 2, o0 - 10, 142.4, 24, -172, 14, "box", r, 1)
    # Cold drinks behind the door.
    k.fridge(x0 + 15, b - 1, -146, 196, 46, 1, seed=6, key=".red_enamel")
    # Neon: the word from top to bottom on the post by the door, a slice in the window.
    nx = (c + w0) / 2
    t.box((nx - 10.5, 4, 112), (nx + 10.5, 7, 236), ".black", skip="-y")
    for i, letter in enumerate("PIZZA"):
        wide = strokes(letter, "righteous")[1] * 17
        k.neon(letter, "righteous", 17, (nx - wide / 2, 9.4, 212 - 22.6 * i), ".neon_red", .8)
    k.shine.tube([(nx - 9.4, 8.4, 113.6), (nx + 9.4, 8.4, 113.6), (nx + 9.4, 8.4, 234.4), (nx - 9.4, 8.4, 234.4), (nx - 9.4, 8.4, 113.6)], .5, ".neon_green", 5)
    g = -10.6
    sx, sz = q + 36, 224  # a slice, point down
    k.shine.tube([(sx - 24, g - 1, sz), (sx, g - 1, sz - 52), (sx + 24, g - 1, sz)], .75, ".neon_yellow", 6)
    k.shine.tube([(sx - 26 + 52 * i / 8, g - 1, sz + 2.6 + 5 * math.sin(math.pi * i / 8)) for i in range(9)], 1.0, ".amber", 6)
    for x, z in ((-9, -10), (7, -14), (-1, -27)):
        k.shine.tube([(sx + x + 3.6 * math.cos(i / 8 * 6.2832), g - 1, sz + z + 3.6 * math.sin(i / 8 * 6.2832)) for i in range(9)], .55, ".neon_red", 5, ends=False)
    # What somebody left on the ledge.
    pie_at = (w0 + 118, 12)
    t.lathe((*pie_at, sill), [(9, 0, 0), (11, 1.1, 1), (0, .7, 1)], ".paper", 14)
    with placed(t, (pie_at[0] - 6, pie_at[1] - 6, sill), 30):
        disc(t, 15, "pie0", 1.3, 20, (0, 48), .92)
    t.lathe((w0 + 142, 8, sill), [(3.0, 0, 0), (4.0, 11, 1)], ".red_enamel", 10, cap=".tooth")
    t.tube([(w0 + 142, 8, sill + 10), (w0 + 144, 8, sill + 18)], .35, ".tooth", 4)
    k.solid.append(((w0 - 4, 0, sill - 6), (w1 + 2, 26, sill), "Metal"))
    k.lights += [(((w0 + w1) / 2, -14, 170), (115, 4, 70), "warm"), ((m, -14, 140), (40, 4, 80), "warm"), ((0, 18, 370), (185, 3, 22), "warm")]
    k.done("Pizzeria, lit, 380 wide")


def flacon(t, x, y, z, n, r=1.5, h=4.2):
    """A tiny bottle of nail polish."""
    t.box((x - r, y - 2 * r, z), (x + r, y, z + h), f".nail{n}", skip="-z-y")
    t.box((x - r * .55, y - r * 1.55, z + h), (x + r * .55, y - r * .45, z + h * 1.95), ".black_gloss" if n % 3 else ".tooth", skip="-z-y")


def round_mirror(k, x, y, z, r):
    """A mirror with a ring of light behind its edge."""
    t = k.things
    wheel(k.shine, (x, y, z), [(r + 3.4, 0, 0), (r + 3.4, 1.4, .5), (r + .6, 1.8, 1)], ".white", 26)
    wheel(t, (x, y, z), [(r + .8, 1.0, 0), (r + .8, 3.0, .5), (r - 1.2, 3.0, 1)], ".brass", 26)
    with placed(t, (x, y + 2.6, z), tip(90)):
        disc(t, r - 1, ".chrome", 0, 26)


def nails():
    """A nail salon: a round awning that glows like a lampshade, pale pink walls, small desks, a hand of neon in the window."""
    k = Shop("FrontShopNails380", 380, 65, sheet="b")
    k.plain("Front", "#dcb8b4", .55)
    k.plain("Metal", "#b48d58", .32, .9)
    k.use("Floor", "oak_veneer_01", tile=150, tint=(.96, .84, .74), roughness=.6)
    x0, x1, t = k.x0, k.x1, k.things
    k.shell(292)
    for s in (-1, 1):  # half round pillars
        a, b = sorted((s * 190, s * 164))
        k.pier(a, b, 360, 1, "Front", "Front", 24, back=-34)
        k.lathe((s * 177, 1, 0), [(0, 24), (12.4, 24), (12.4, 28), (10.6, 31), (10.2, 34), (9.4, 330), (10.4, 333), (10.4, 337), (12.4, 344), (12.4, 350), (0, 350)], "Front", sides=22)
    k.run([(-2, 350), (12, 350), (14, 353), (14, 358), (9, 362), (9, 392), (12, 394), (15, 399), (15, GROUND), (-2, GROUND)], x0, x1, "Front", bevel=.5)
    barrel(k, x0 + 8, x1 - 8, 268, 74, 98, "nails_sign", ".rose", valance=19)
    # One wide pane, the door at the right.
    w0, w1, d0, d1, sill, head = x0 + 26, 52, 60, x1 - 26, 46, 292
    k.bulkhead(w0, w1, sill, 0, "panel", "Front", fields=3, sill="Metal")
    yg = k.window(w0, sill, w1, head, -4, 4.4, 8, "Metal", posts=[-56], thin=3)
    k.box((w1, -24, 0), (d0, 2, head), "Front", bevel=.8, skip="-z")
    k.frame(d0, 0, d1, head, -16, -3, 4.4, "Metal", bevel=.45, bottom=0)
    k.box((d0 + 4, -15, 228), (d1 - 4, -4, 233), "Metal", bevel=.45)
    k.pane(d0 + 4, 232.6, d1 - 4, head - 4, -9, "Glass")
    k.leaf(d0 + 4.8, d1 - 4.8, 1.6, 227.6, -6, "Metal", 7, 16, 8, handle="bar", hinge="left", plate=False)
    k.box((d0, -22, 0), (d1, 1.4, 1.5), "Metal", bevel=.2, skip="-z")
    m, g = (d0 + d1) / 2, yg - .5
    for x, z, w, key, a in ((m - 19, 142, 18, "hours_b", 0), (m + 17, 144, 22, "open_card", 0), (m + 17, 58, 16, "cards", 0)):
        t.paper(x, z, w, key, -8.6, a)
    t.paper(w0 + 27, 86, 42, "price_nails", g, 0)
    # The hand.
    line, tips = hand_lines(84)
    hx, hz, high = -2, 124, 88
    k.shine.tube([(hx + x * high, g - 2, hz + z * high) for x, z in line], .8, ".neon_pink", 6)
    for x, z, r, lean in tips:
        c, s, q = math.cos(lean), math.sin(lean), r * high
        k.shine.tube([(hx + x * high + q * (.8 * math.cos(a) * c + 1.3 * math.sin(a) * s), g - 2, hz + z * high + q * (1.3 * math.sin(a) * c - .8 * math.cos(a) * s)) for a in (i / 8 * 6.2832 for i in range(9))], .6, ".neon_red", 5, ends=False)
    for x, z in ((line[8][0], line[8][1]), (line[42][0], line[42][1]), (line[-9][0], line[-9][1])):
        t.tube([(hx + x * high, g - 2, hz + z * high), (hx + x * high, g - .2, hz + z * high)], .3, ".glass_clear", 4)
    # Inside.
    top, back = 291, -196
    k.interior(x0 + 13, x1 - 13, back, -13, top=top, wall=".lit_pink", ceiling=".lit_white")
    r = random.Random(21)
    # A rack of tiny bottles on the wall.
    a, b, z0, z1 = -172, -72, 126, 240
    t.box((a - 2, back + .6, z0 - 4), (b + 2, back + 12, z0 - 1.4), ".tooth", skip="-y")
    t.box((a - 2, back + .6, z1), (b + 2, back + 12, z1 + 2.6), ".tooth", skip="-y")
    for x in (a - 2, b):
        t.box((x, back + .6, z0 - 1.4), (x + 2, back + 12, z1), ".tooth", skip="-y-z+z")
    rows = 8
    for i in range(rows):
        z = z0 + (z1 - z0) * i / rows
        if i:
            t.box((a, back + .6, z - 1), (b, back + 11, z), ".tooth", skip="-y-x+x")
        x, n = a + 2.2, r.randrange(12)
        while x < b - 2:
            if r.random() < .93:
                flacon(t, x, back + 9, z, n)
            if r.random() < .4:
                n = r.randrange(12)
            x += 3.75
    for x in (100, 152):
        round_mirror(k, x, back + .4, 178, 21)
    with placed(t, (x0 + 13, 0, 0), -90):  # and two along the left wall
        for x in (52, 112):
            t.box((x - 19, .2, 112), (x + 19, 2.4, 214), ".brass", skip="-y")
            t.box((x - 17.4, 2.4, 113.6), (x + 17.4, 2.8, 212.4), ".chrome", skip="-y")
    # Three desks: a lamp on a bent arm, a towel, bottles, the box with violet light.
    for i, x in enumerate((-116, -12, 98)):
        y0, y1 = -142, -102
        t.box((x - 37, y0, 73), (x + 37, y1, 77), ".tooth")
        for s in (-1, 1):
            t.box((x + s * 27 - 8, y0 + 3, .8), (x + s * 27 + 8, y1 - 3, 73), ".pink", skip="-z+z")
            for z in (28, 50):
                t.box((x + s * 27 - 7, y1 - 3, z), (x + s * 27 + 7, y1 - 2.4, z + .8), ".rose", skip="-y")
        t.box((x - 12, y0 + 10, 77), (x + 12, y1 - 4, 80.5), ".cloth_white", skip="-z")
        t.tube([(x - 30, y0 + 8, 77), (x - 30, y0 + 9, 104), (x - 22, y0 + 16, 118), (x - 8, y0 + 22, 114)], .9, ".chrome", 6)
        t.lathe((x - 30, y0 + 8, 77), [(5.5, 0, 0), (5, 1.6, .6), (0, 2.2, 1)], ".tooth", 10)
        t.lathe((x - 7, y0 + 22, 106), [(8.5, 0, 0), (7.5, 4, .5), (3, 7.6, .9), (0, 8, 1)], ".rose", 12)
        k.shine.lathe((x - 7, y0 + 22, 105.4), [(0, -1.4, 0), (5, -.8, .4), (7.4, 1.2, 1)], ".white", 12)
        t.box((x + 17, y0 + 6, 77), (x + 33, y0 + 24, 87), ".tooth", skip="-z")
        k.shine.sheet_of(x + 18.6, 78.6, x + 31.4, 84.6, y0 + 24.3, ".violet")
        for j in range(4):
            flacon(t, x + 15 + 4.6 * j, y1 - 6, 77, r.randrange(12), 1.7, 4.8)
        k.pendant(x, -122, top, 210, "globe", key=".brass", light=".white", size=19)
        # The chairs: the client's has its back to the street, the other stands at the wall.
        for y, turn, key in ((-76, 180, ".rose"), (-168, 0, ".tooth")):
            with placed(t, (x + r.uniform(-4, 4), y, 0), turn + r.uniform(-14, 14)):
                t.lathe((0, 0, .8), [(0, 1.2, 0), (17, 0, .1), (17, 1.6, .2), (2.4, 4, .4), (2.2, 40, .8), (12, 42, 1)], ".chrome", 12)
                t.lathe((0, 0, 42), [(16, 0, 0), (18.5, 2, .3), (18.5, 6, .7), (16, 8, 1), (0, 8.4, 1)], key, 14)
                t.cloth([[(17.5 * math.sin(w), -16.5 * math.cos(w) - 1, z) for w in (-1.1, -.55, 0, .55, 1.1)] for z in (76, 68, 56, 48)], key, 2.2)
    # In the window: a plant, a chart of colours, a row of bottles.
    piece(t, shape_of("potted_plant_04", 900, 38), "ph_plant", (w1 - 18, -34, sill + .2), (0, 0, 40))
    t.box((w0 + 2, -52, sill - 3), (w1 - 2, -14, sill), ".tooth", skip="-x+x")
    t.box((w0 + 2, -52, .8), (w1 - 2, -50, sill - 3), ".pink", skip="+z-z-x+x")
    t.sheet_of(-26, sill + 1, 12, sill + 31, -30, "lacquer")
    t.box((-27, -31.4, sill), (13, -30.2, sill + 32), ".tooth", skip="-z")
    for j in range(9):
        flacon(t, -48 + 2.6 * j if j < 8 else -26, -24 + (j % 2) * 2, sill, (j * 5) % 12, 2.0, 6.0)
    k.lights += [(((w0 + w1) / 2, -14, 170), (105, 4, 110), "warm"), ((m, -14, 140), (40, 4, 85), "warm"), ((0, 103, 298), (175, 3, 36), "pink")]
    k.done("Nail salon, lit, 380 wide")


def cash_point(k, x, y, w=62):
    """A cash machine in the wall: `y` is the plane of the wall, x its middle."""
    t = k.things
    t.box((x - w / 2 - 5, y - 1, 8), (x + w / 2 + 5, y + 3, 196), ".steel_light", skip="-y")
    k.shine.sheet_of(x - w / 2 - 2, 171, x + w / 2 + 2, 189, y + 3.3, "cash_top")
    # Its body stands out, the screen leans back, the keys lie on a slope below.
    a, b = x - w / 2, x + w / 2
    t.box((a, y + 3, 30), (b, y + 24, 88), ".steel_light", skip="-y")
    t.box((a + 6, y + 24, 38), (b - 6, y + 24.8, 80), ".steel", skip="-y")
    t.box((x - 3, y + 24.8, 57), (x + 3, y + 26, 63), ".black", skip="-y")
    t.box((a, y + 3, 14), (b, y + 14, 30), ".black", skip="-y+z")
    u = k.page.uv("cash_face")
    p = [(a, y + 24, 88), (b, y + 24, 88), (b, y + 11, 121), (a, y + 11, 121)]
    k.shine.face(p, [(u[0], u[1]), (u[2], u[1]), (u[2], u[3]), (u[0], u[3])], (0, 1, .3))
    q = t.sheet.uv(".dark_steel")[:2]
    for s, xx in ((-1, a), (1, b)):
        t.face([(xx, y + 3, 88), (xx, y + 24, 88), (xx, y + 11, 121), (xx, y + 9, 162), (xx, y + 3, 162)], [q] * 5, (s, 0, 0))
    t.face([(a, y + 11, 121), (b, y + 11, 121), (b, y + 9, 162), (a, y + 9, 162)], [q] * 4, (0, 1, .1))
    t.box((a, y + 3, 162), (b, y + 16, 165), ".steel", skip="-y")
    k.shine.face([(a + 9, y + 11.2, 125), (b - 9, y + 11.2, 125), (b - 9, y + 9.4, 158.5), (a + 9, y + 9.4, 158.5)], [(c[0], c[1]) for c in (lambda r: ((r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])))(k.page.uv("cash_screen"))], (0, 1, .1))
    for xx in (a - 2.6, b + .6):  # plates against curious eyes
        t.box((xx, y + 3, 96), (xx + 2, y + 34, 168), ".steel_light", skip="-y")
    k.shine.sheet_of(a - .5, 166.6, b + .5, 168.6, y + 3.4, ".teal_glow")


def bank():
    """A bank's corner: pale stone, glass from the floor to the ceiling set back under a flat roof of metal with lamps in it, white letters
    that stand on its edge, three cash machines."""
    k = Shop("FrontShopBank600", 600, 66, sheet="b")
    k.plain("Stone", "#cbc7bd", .68)
    k.plain("Metal", "#8e9497", .36, .9)
    k.use("Floor", "granite_tile_03", tile=240, tint=(1.0, .98, .95), roughness=.5)
    x0, x1, t = k.x0, k.x1, k.things
    # Stone in large slabs with open joints.
    k.box((x0, -30, 300), (x1, -1.5, GROUND), "Stone", bevel=0, skip="+x-x")
    wide = 44
    for a, b in ((x0, x0 + wide), (x1 - wide, x1)):
        cuts = [0, 66, 132, 198, 264, 330]
        for c, d in zip(cuts, cuts[1:]):
            k.box((a, -46, c), (b, 6, d), "Stone", bevel=1.0, skip="-z" if c == 0 else "")
    n = 4
    for i in range(n):
        a, b = x0 + 600 * i / n, x0 + 600 * (i + 1) / n
        k.box((a, -4, 330), (b, 6, 398), "Stone", bevel=1.0, skip="-y")
    k.run([(-4, 398), (10, 398), (10, 402), (8, GROUND), (-4, GROUND)], x0, x1, "Stone", bevel=.5)
    # The roof over the pavement: a thin slab on rods, five lamps under it.
    gx, yf, y1, z0, z1 = x1 - wide, -40, 120, 298, 313
    k.box((-gx + .5, yf - 4, z0), (gx - .5, y1 - 3, z1 - 3), "Metal", bevel=.6)
    k.box((-gx - 14, 6.2, z1 - 4), (gx + 14, y1, z1), "Metal", bevel=.8)
    k.box((-gx - 14, y1 - 4, z0 - 3), (gx + 14, y1, z1 - 3.6), "Metal", bevel=.8)
    k.box((-gx, -6, z1 - 3.4), (gx, 6, 331), "Metal", bevel=.3)
    for s in (-1, 1):
        t.tube([(s * 190, 6, 384), (s * 190, 92, z1)], 1.6, ".steel", 8)
        t.lathe((s * 190, 92, z1), [(5, 0, 0), (4, 1.6, 1), (0, 2, 1)], ".steel", 10)
        wheel(t, (s * 190, 6, 384), [(6, 0, 0), (5.4, 2, 1)], ".steel", 12, cap=".steel")
    for i in range(5):
        x = -200 + 100 * i
        t.lathe((x, 62, z0 - 1.4), [(8.6, 0, 0), (11, 0, .3), (11, 1.5, 1)], ".steel_light", 16)
        k.shine.face([(x + 8.7 * math.cos(a), 62 + 8.7 * math.sin(a), z0 - 1.0) for a in (j / 14 * 6.2832 for j in range(14))], [k.page.uv(".white")[:2]] * 14, (0, 0, -1))
    # White letters on its front edge, the bridge in a square of light.
    w = k.letters("CASTERLINE BANK", "oswald-600", 27, (22, y1 - 12, z1 + 1.6), 5, ".white", lit=True, spacing=1.08)
    t.box((22 - w / 2 - 2, y1 - 13, z1 - .2), (22 + w / 2 + 2, y1 - 6, z1 + 1.8), ".steel", skip="-z")
    bx = 22 - w / 2 - 36
    t.box((bx - 16, y1 - 14, z1), (bx + 16, y1 - 7, z1 + 32), ".teal", skip="-z")
    k.shine.sheet_of(bx - 15, z1 + 1, bx + 15, z1 + 31, y1 - 6.7, "mark")
    # Glass from floor to ceiling, a double door off the middle.
    d0, d1, head = 36, 196, 300
    for a, b in ((-gx, d0), (d1, gx)):
        k.box((a, yf - 12, 0), (b, yf + 1, 5), "Metal", bevel=.5, skip="-z")
    posts = [-gx + 3, -156, -60, d0, d1, gx - 3]
    for x in posts:
        k.box((x - 3, yf - 11, 0), (x + 3, yf, z0 + 1), "Metal", bevel=.5, skip="-z+z")
    k.box((-gx, yf - 10, 291), (gx, yf - .5, z0 + 1), "Metal", bevel=.4, skip="+z")
    k.box((d0, yf - 11.5, 236), (d1, yf + 1.5, 246), "Metal", bevel=.5)
    yg = yf - 6
    for a, b in ((-gx + 5.5, -158.5), (-153.5, -62.5), (-57.5, d0 - 2.5), (d1 + 2.5, gx - 5.5)):
        k.pane(a, 4.6, b, 291.4, yg, "Glass")
        n = int((b - a) // 9)
        for z in (104, 152):  # what keeps people from walking into the glass
            for i in range(n):
                x = a + (b - a) * (i + .5) / n
                t.sheet_of(x - 1.5, z - 1.5, x + 1.5, z + 1.5, yg + .25, ".teal_glow")
    k.pane(d0 + 2.5, 245.6, d1 - 2.5, 291.4, yg, "Glass")
    m = (d0 + d1) / 2
    k.leaf(d0 + 3.3, m - .3, 1.6, 235.6, yf - 3, "Metal", 6, 9, 7, handle="none", hinge="left", closer=False, plate=False)
    k.leaf(m + .3, d1 - 3.3, 1.6, 235.6, yf - 3, "Metal", 6, 9, 7, handle="none", hinge="right", closer=False, plate=False)
    for x in (m - 7, m + 7):
        for z in (70, 178):
            t.tube([(x, yf - 3, z), (x, yf + 4, z)], .9, ".chrome", 6)
        t.tube([(x, yf + 4, 58), (x, yf + 4, 190)], 1.5, ".chrome", 8)
    t.box((d1 - 1.5, yf, 104), (d1 + 2.5, yf + 2.4, 122), ".black", skip="-y")
    k.shine.sheet_of(d1 - .6, 116, d1 + 1.6, 118.4, yf + 2.6, ".led_green")
    k.quad([(-gx, yf - 12, .8), (gx, yf - 12, .8), (gx, 6, .6), (-gx, 6, .6)], (0, 0, 1), "Floor")
    for x, z, key in ((gx - 30, 128, "hours_b"), (gx - 30, 78, "camera")):
        t.paper(x, z, 18, key, yg - .4, 0)
    # The lobby.
    back = -196
    k.interior(-gx - 26, gx + 26, back, yf - 11, top=z0, wall=".lit_white", ground="Floor", ceiling=".ceiling")
    # The wall with the machines stands before the back wall, a band of light over it.
    wx0, wx1, wy = -gx - 25, 14, -168
    k.box((wx0, back + 1, .8), (wx1, wy, 236), "Metal", bevel=.8, skip="-y-z-x")
    k.box((wx0, back + 1, 236), (wx1 + 6, wy + 14, 270), "Metal", bevel=.8, skip="-y-x")
    k.shine.sheet_of(wx0 + 34, 239.5, wx1 + 1, 239.5 + (wx1 - 33 - wx0) * 170 / 2300, wy + 14.4, "bank_wall")
    k.shine.tube([(wx0, wy + 6, 234.6), (wx1, wy + 6, 234.6)], 1.4, ".white", 6)
    for x in (-214, -122, -30):
        cash_point(k, x, wy)
    # Behind the door: the counter with pens and slips, two lit posters, a clock.
    cx0, cx1 = 70, 214
    k.box((cx0, back + 1, .8), (cx1, -168, 100), "Stone", bevel=.8, skip="-y-z")
    k.box((cx0 - 4, back + 1, 100), (cx1 + 4, -160, 104.5), "Metal", bevel=.8, skip="-y")
    for i in range(3):
        x = cx0 + 24 + 48 * i
        t.box((x - 9, -186, 104.5), (x + 3, -176, 116), ".glass_clear", skip="-z")
        t.sheet_of(x - 8.4, 105, x + 2.4, 119, -175.6, "slips")
        t.lathe((x + 14, -172, 104.5), [(3.6, 0, 0), (3.2, 1.6, .6), (0, 2.2, 1)], ".black", 10)
        t.tube([(x + 14, -172, 106), (x + 16, -171, 120)], .55, ".teal", 5)
        t.tube([(x + 14, -172, 106.4)] + [(x + 14 + 5 * math.sin(j * .7), -168 + 2 * math.cos(j * .7), 105.2) for j in range(1, 5)] + [(x + 16, -171, 119)], .22, ".chrome", 4)
    for x, key in ((102, "poster_bank"), (182, "poster_loan")):
        t.box((x - 31, back, 132), (x + 31, back + 4, 218), ".steel_light", skip="-y")
        k.shine.sheet_of(x - 29, 134, x + 29, 216, back + 4.3, key)
    wheel(t, (142, back, 246), [(15, 0, 0), (15, 3, .7), (13.4, 3.4, 1)], ".steel", 20)
    with placed(t, (142, back + 3, 246), tip(90)):
        disc(t, 13.8, "clock", 0, 20, fill=.94)
    # Ropes before the machines, a plant, a bin, squares of light in the ceiling.
    poles = [(-168, -104), (-84, -104), (-2, -104), (-2, -148)]
    for x, y in poles:
        t.lathe((x, y, .8), [(14, 0, 0), (14, 1.4, .2), (3, 3, .3), (2.2, 5, .4), (2.2, 88, .8), (3.4, 89, .9), (3.4, 93, 1), (0, 94, 1)], ".chrome", 12)
    for (xa, ya), (xb, yb) in zip(poles, poles[1:]):
        t.cloth([[(xa + (xb - xa) * i / 6, ya + (yb - ya) * i / 6, z - 9 * math.sin(math.pi * i / 6)) for i in range(7)] for z in (88, 83)], ".teal", .5)
    piece(t, shape_of("potted_plant_04", 1100, 96), "ph_plant", (gx - 20, -92, .8), (0, 0, 70))
    t.lathe((-66 + 96, -150, .8), [(0, 0, 0), (13, 0, 0), (13, 58, 1), (11, 58, 1), (11, 40, 0), (0, 40, 0)], ".steel_light", 14)
    for i in range(6):
        x = -gx - 4 + (2 * gx + 8) * (i + .5) / 6
        for y in (-84, -140):
            t.box((x - 25, y - 21, z0 - 2.2), (x + 25, y + 21, z0 - .2), ".aluminium", skip="+z")
            k.shine.face([(x - 23, y - 19, z0 - 2.5), (x + 23, y - 19, z0 - 2.5), (x + 23, y + 19, z0 - 2.5), (x - 23, y + 19, z0 - 2.5)], [k.page.uv(".panel")[:2]] * 4, (0, 0, -1))
    k.lights += [((-60, yf, 165), (190, 4, 125), "cold"), ((m, yf, 140), (80, 4, 95), "cold"), ((0, 62, 296), (200, 8, 2), "warm")]
    k.done("Bank with cash machines, lit, 600 wide")


SHOPS = {"Deli": deli, "Bar": bar, "Coffee": coffee, "Shut480": shut480, "Shut480B": lambda: shut480("FrontShopShut480B", "blue", "#5a5a52", 45),
         "Shut380": shut380, "Shut380B": lambda: shut380("FrontShopShut380B", "red", "#2e3a30", 47), "DoorA": door_a, "DoorB": door_b, "DoorC": door_c,
         "Pharmacy": pharmacy, "Laundry": laundry, "Hardware": hardware, "Pizza": pizzeria, "Nails": nails, "Bank": bank}


def main():
    names = sys.argv[1:] or list(SHOPS)
    for name in names:
        SHOPS[name]()
    folder = signs.CACHE / "fronts_shops"  # what the code that places lamps and solid boxes has to know
    folder.mkdir(parents=True, exist_ok=True)
    for key in set(LIGHTS) | set(SOLID):
        (folder / f"{key}.json").write_text(json.dumps({"lights": LIGHTS.get(key, []), "solid": SOLID.get(key, [])}, indent=1))

if __name__ == "__main__":
    main()
