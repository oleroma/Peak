"""Builds the ground floors of the street's houses: shops with what is behind their panes and before their doors, house doors,
and the small things that hang and stand there. Runs in Blender's Python, after fronts_signs.py has drawn the sheets:

    /opt/bl/bin/python -I fronts_signs.py a shutter paint
    /opt/bl/bin/python -I build_fronts_shops.py Deli Bar Coffee      # or without names: all

Centimetres, x to the right as seen from the street, y towards the street, z up; the wall plane is y = 0. A ground floor is
406.4 high (`fronts_lib.GROUND`) and fills its whole rectangle.
"""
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
        self.frame = None  # (origin, degrees around z): what follows is built around its own zero point

    def _put(self, p):
        if not self.frame:
            return p
        (ox, oy, oz), yaw = self.frame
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
    """Parts of old shop fronts. Slots: Front (paint in the shop's colour), Sheet (everything drawn), Lit (the same, shining)."""

    def __init__(self, name, width, seed=1, sheet="a", glow=4.0):
        super().__init__(name, seed)
        self.width, self.x0, self.x1 = width, -width / 2, width / 2
        self.page = signs.sheet(sheet)
        f = self.page.files()
        self.own("Sheet", {"color": f["color"], "orm": f["orm"]})
        self.own("Lit", {"color": f["color"], "emissive": f["color"]}, roughness=.35, metallic=0.0, glow=[round(glow * c, 3) for c in (1, 1, 1)])
        self.things, self.shine = Batch(self.page), Batch(self.page)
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
        self._emit(self.shine, "Lit")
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
            t.box((x0 + stile * .25, y, z0 + 2), (x1 - stile * .25, y + .25, z0 + kick - 4), metal)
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
        t.lathe((x, 0, z), [(0, 0, 0)], key, 3) if False else None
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
                n = r.choice(choice["box"]) if choice and "box" in choice else r.randrange(signs.BOXES)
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
                n, rad, h = r.randrange(signs.CANS), r.choice((3.7, 4.0, 4.6)), r.choice((10.5, 11.5, 8.0))
                for _ in range(r.randint(2, 5)):
                    if x + rad * 2 > x1:
                        x = x1
                        break
                    for level in range(1 + (room > 2.2 * h) * (r.random() < .8)):
                        if r.random() < full:
                            t.lathe((x + rad, y - rad - r.uniform(0, 1.2), z + level * (h + .1)), [(rad, 0, 0), (rad, h, 1)], f"can{n}", 7, 180, 0, cap=".aluminium")
                    x += rad * 2 + .3
            elif kind == "bag":
                n, w = r.randrange(signs.BAGS), r.uniform(15, 20)
                h = min(w * 1.36, room)
                for _ in range(r.randint(1, 3)):
                    if x + w > x1:
                        x = x1
                        break
                    if r.random() < full:
                        self.bag(x, y - r.uniform(0, 2), z, w, h, n, r)
                    x += w * .97
            elif kind in ("drink", "bottle"):
                n = r.randrange(signs.DRINKS) if kind == "drink" else r.randrange(16)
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
            t.box((a, y - deep, 14), (a + 3, y - 4, z1), key, skip="-y")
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
    shape = shape_of(source, 110, size)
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
    k = Shop("FrontShopDeli600", 600, 11, glow=4.5)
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
    k.quad([(l1, -deep, 1.0), (r0, -deep, 1.0), (r0, 0.5, .6), (l1, 0.5, .6)], (0, 0, 1), "Floor")
    for x, way in ((l1, 1), (r0, -1)):
        k.box((x - (6 if way > 0 else 0), -deep, 0), (x + (0 if way > 0 else 6), -10, sill), "Stone", bevel=.4, skip="-z")
        k.side_window(x, -deep, sill, -9, head, way, 4.2, rails=[236])
        k.box((x - (6 if way > 0 else 0), -12, sill), (x + (0 if way > 0 else 6), -5, head), "Front", bevel=.5)
    k.box((l1, -deep - 6, head - 2), (r0, -4, head + 4), "Front", bevel=.4)
    k.box((l1 + 4, -deep - 6, 236), (r0 - 4, -deep, 243), "Front", bevel=.4)
    k.box((l1, -deep - 6, 0), (l1 + 4.5, -deep, head), "Front", bevel=.4)
    k.box((r0 - 4.5, -deep - 6, 0), (r0, -deep, head), "Front", bevel=.4)
    k.pane(l1 + 4, 243, r0 - 4, head, -deep - 3, "Glass")
    k.leaf(l1 + 5, r0 - 5, 1.5, 235, -deep - .5, "Front", 9, 22, 9, handle="bar", hinge="right")
    yd = -deep - 2.2
    mid = (l1 + r0) / 2
    for x, z, w, key, a in ((mid + 14, 168, 21, "hours_deli", 0), (mid - 18, 172, 24, "cards", 2), (mid + 17, 138, 17, "pull", 0), (mid - 21, 150, 14, "nosmoke", -3), (mid - 20, 128, 16, "camera", 1), (mid + 15, 119, 12, "fdny", 4), (mid - 14, 200, 34, "open_card", -1), (mid - 24, 47, 12, "locksmith", 5)):
        t.paper(x, z, w, key, yd + .3, a)
    k.box((l1 - 4, -8, 292), (r0 + 4, 3, 306), "Front", bevel=.4)
    # What is taped to the panes, from inside, so behind the glass and close to it.
    g = yg - .5
    for x, z, w, key, a in ((l0 + 34, 210, 44, "poster_beer", .6), (l0 + 82, 212, 42, "poster_lotto", -.8), (l1 - 58, 214, 58, "poster_hero", .5), (l1 - 18, 150, 26, "poster_phone", 1.2), (r0 + 30, 206, 46, "poster_coffee", -.7), (r0 + 82, 210, 46, "poster_atm", 0), (r1 - 30, 204, 40, "poster_beer", 1), (r1 - 74, 214, 34, "inspection", 0)):
        t.paper(x, z, w, key, g, a)
    k.neon("OPEN", "righteous", 17, (r1 - 66, g - 1.5, 176), ".neon_red", .7)
    ring = [(r1 - 42 + 33 * math.cos(a / 20 * 6.2832), g - 1.5, 184.5 + 15 * math.sin(a / 20 * 6.2832)) for a in range(21)]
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
    k.rack(l0 + 6, l1 - 8, 48, 150, -18, 24, 4, ("box", "bag", "can", "box"), seed=9, back=None, low=40)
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


SHOPS = {"Deli": deli}


def main():
    names = sys.argv[1:] or list(SHOPS)
    for name in names:
        SHOPS[name]()
    if LIGHTS or SOLID:
        note = signs.CACHE / "fronts_shops_notes.json"
        known = json.loads(note.read_text()) if note.is_file() else {}
        for key in set(LIGHTS) | set(SOLID):
            known[key] = {"lights": LIGHTS.get(key, []), "solid": SOLID.get(key, [])}
        note.write_text(json.dumps(known, indent=1, sort_keys=True))


if __name__ == "__main__":
    main()
