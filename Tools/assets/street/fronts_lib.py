"""Parts that house fronts are put together from: brickwork that fits its bays, mouldings, arches, sash windows, balusters.

Everything is in the coordinates of street_lib: centimetres, x to the right as seen from the street, y towards the street,
z up, wall plane at y = 0. Sizes are whole bricks and rows, so that the brickwork runs on from bay to bay and floor to floor.
"""
import math
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import street_lib as street

import bmesh
import bpy
import mathutils

lib = street.lib
V = mathutils.Vector
BRICK = 20.32  # an American brick with its joint: 8 inches
ROW = BRICK / 3  # three rows are as high as one brick is long
GROUND = 60 * ROW  # height of every ground floor: 406.4

# Brick pictures of Poly Haven: rows and bricks that one repeat holds, counted in the pictures.
BRICKS = {"red_brick": (20, 7), "medieval_red_brick": (30, 8.5), "brick_wall_09": (30, 10), "brick_wall_10": (22, 8), "brick_wall_11": (48, 15),
          "brick_wall_12": (22, 7), "brick_wall_13": (26, 10), "church_bricks_02": (62, 17), "church_bricks_03": (36, 10), "brick_wall_006": (39, 13),
          "red_bricks_04": (42, 13), "whitewashed_brick": (28, 9), "yellow_brick": (26, 9), "painted_worn_brick": (20, 7), "brick_wall_07": (20, 7),
          "exterior_wall_cladding_02": (28, 9), "painted_brick": (22, 7), "brick_wall_02": (20, 7), "dark_brick_wall": (12, 4)}


class Kit(street.Kit):
    """street_lib's Kit with brick pictures of the right size, slots that take a colour per place, and more shapes."""

    def brick(self, slot, picture, rows=None, across=None, **factors):
        """A brick picture, stretched so that its rows are ROW high and its bricks BRICK long."""
        known = BRICKS.get(picture, (30, 10))
        rows, across = rows or known[0], across or known[1]
        self.use(slot, picture, tile=rows * ROW, **factors)
        self.slots[slot]["aspect"] = rows * ROW / (across * BRICK)
        return self

    def paint(self, slot, colour="#c9c6be", rough=0.45, picture=None, tile=120, **factors):
        """Painted wood or metal whose colour the game may change from place to place."""
        if picture:
            self.use(slot, picture, tile=tile, roughness=rough, tint=[round(c, 4) for c in lib.rgb(colour)], tinted=True, **factors)
        else:
            self.plain(slot, colour, rough)
            self.slots[slot]["factors"].update(tinted=True, **factors)
        return self

    def add(self, bm, material, stand=False, **more):
        """`stand` turns the picture by a quarter for this part: bricks on end, planks upright."""
        slot = self.slots.get(material)
        if stand and slot:
            slot["turn"] = not slot["turn"]
        try:
            o = super().add(bm, material, **more)
        finally:
            if stand and slot:
                slot["turn"] = not slot["turn"]
        k = slot.get("aspect", 1) if slot else 1
        if k != 1 and more.get("uv") != "keep" and not more.get("fit"):
            layer = o.data.uv_layers[0].data
            for l in layer:
                l.uv = (l.uv[0] * k, l.uv[1])
        return o

    # ------------------------------------------------------------ straight things

    def run(self, outline, x0, x1, material, bevel=0, **more):
        """A moulding from x0 to x1. `outline` is closed: points (y, z), y towards the street."""
        return self.profile(outline, x0, x1, material, axis="x", bevel=bevel, grain=more.pop("grain", "x"), **more)

    def panel(self, x0, z0, x1, z1, y, material, depth=1.5, edge=3.0, **more):
        """A raised field with sloping edges, on the plane y."""
        bm = bmesh.new()
        outer = [bm.verts.new(p) for p in ((x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1))]
        inner = [bm.verts.new(p) for p in ((x0 + edge, y + depth, z0 + edge), (x1 - edge, y + depth, z0 + edge), (x1 - edge, y + depth, z1 - edge), (x0 + edge, y + depth, z1 - edge))]
        for i in range(4):
            bm.faces.new((outer[i], outer[(i + 1) % 4], inner[(i + 1) % 4], inner[i]))
        bm.faces.new(inner)
        return self.sheet(bm, (0, 1, 0), material, smooth=False, **more)

    def sheet(self, bm, way, material, **more):
        """An open sheet whose faces look towards `way` (a direction, or a function of the middle of a face)."""
        bm.normal_update()
        for f in bm.faces:
            w = way(f.calc_center_median()) if callable(way) else way
            if f.normal.dot(V(w)) < 0:
                f.normal_flip()
        return street._add_open(self, bm, material, **more)

    def quad(self, points, way, material, **more):
        bm = bmesh.new()
        bm.faces.new([bm.verts.new(p) for p in points])
        return self.sheet(bm, way, material, **more)

    def pane(self, x0, z0, x1, z1, y, slot="Room", whole=None):
        """Glass from (x0, z0) to (x1, z1). `whole` is the window it belongs to, whose room it shows a part of."""
        X0, Z0, X1, Z1 = whole or (x0, z0, x1, z1)
        return self.quad([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], (0, 1, 0), slot, fit=(0, X0, X1, 2, Z0, Z1))

    def frame(self, x0, z0, x1, z1, y0, y1, wide, material, bevel=0.4, bottom=None, top=None, **more):
        """Four bars around an opening, `wide` cm broad, from y0 at the back to y1 in front."""
        b, t = wide if bottom is None else bottom, wide if top is None else top
        self.box((x0, y0, z0), (x0 + wide, y1, z1), material, bevel=bevel, **more)
        self.box((x1 - wide, y0, z0), (x1, y1, z1), material, bevel=bevel, **more)
        if b:
            self.box((x0 + wide - 0.2, y0 + 0.1, z0), (x1 - wide + 0.2, y1 - 0.1, z0 + b), material, bevel=bevel, grain="x", **more)
        if t:
            self.box((x0 + wide - 0.2, y0 + 0.1, z1 - t), (x1 - wide + 0.2, y1 - 0.1, z1), material, bevel=bevel, grain="x", **more)

    # ------------------------------------------------------------ walls with openings

    def wall(self, x0, z0, x1, z1, holes, material, depth=14, reveal=None, y=0, **more):
        """A wall with holes. A hole is (x0, z0, x1, z1) or (x0, z0, x1, z1, rise): `rise` is how high the arch stands over z1."""
        plain = [h[:4] for h in holes if len(h) == 4]
        arched = [h for h in holes if len(h) == 5]
        blocks = plain + [(h[0], h[1], h[2], h[3] + h[4]) for h in arched]
        xs = sorted({x0, x1, *[b[0] for b in blocks], *[b[2] for b in blocks]})
        zs = sorted({z0, z1, *[b[1] for b in blocks], *[b[3] for b in blocks]})
        bm, seen = bmesh.new(), {}

        def at(x, z):
            if (x, z) not in seen:
                seen[(x, z)] = bm.verts.new((x, y, z))
            return seen[(x, z)]

        for a, b in zip(xs, xs[1:]):
            for c, d in zip(zs, zs[1:]):
                mx, mz = (a + b) / 2, (c + d) / 2
                if not any(h[0] < mx < h[2] and h[1] < mz < h[3] for h in blocks):
                    bm.faces.new((at(a, c), at(b, c), at(b, d), at(a, d)))
        for h in arched:  # the two corners over the arch
            curve = arc_points(h[0], h[2], h[3], h[4])
            half = len(curve) // 2
            for part, corner in ((curve[:half + 1], (h[0], h[3] + h[4])), (curve[half:], (h[2], h[3] + h[4]))):
                c = bm.verts.new((corner[0], y, corner[1]))
                vs = [bm.verts.new((px, y, pz)) for px, pz in part]
                for a, b in zip(vs, vs[1:]):
                    if (a.co - c.co).cross(b.co - c.co).length > 1e-6:
                        bm.faces.new((c, a, b))
        self.sheet(bm, (0, 1, 0), material, smooth=False, **more)
        for h in holes:
            ring = [(h[0], h[1]), (h[2], h[1])] + (list(reversed(arc_points(h[0], h[2], h[3], h[4]))) if len(h) == 5 else [(h[2], h[3]), (h[0], h[3])])
            self.reveal(ring, y, depth, reveal or material, **more)

    def reveal(self, ring, y, depth, material, **more):
        """The inner side of an opening: `ring` is its outline as (x, z)."""
        bm = bmesh.new()
        front, back = [bm.verts.new((x, y, z)) for x, z in ring], [bm.verts.new((x, y - depth, z)) for x, z in ring]
        middle = V((sum(x for x, _ in ring) / len(ring), y - depth / 2, sum(z for _, z in ring) / len(ring)))
        for i in range(len(ring)):
            j = (i + 1) % len(ring)
            if (front[i].co - front[j].co).length > 1e-4:
                bm.faces.new((front[i], front[j], back[j], back[i]))
        self.sheet(bm, lambda c: middle - c, material, smooth=len(ring) > 8, **more)

    # ------------------------------------------------------------ arches and brick details

    def arch(self, x0, x1, z, rise, high, y0, y1, material, stones=None, key=0, key_up=0, joint=0.5, bevel=0.35, **more):
        """Wedges of an arch over an opening from x0 to x1 that springs at z and stands `rise` high: `high` cm thick. `key`: how
        far the middle stone sticks out. rise 0 gives a flat arch with leaning joints."""
        width = x1 - x0
        n = stones or max(3, int(round(width / 7.5)) | 1)
        if rise > 0.5:
            radius = (width * width / 4 + rise * rise) / (2 * rise)
            cx, cz = (x0 + x1) / 2, z + rise - radius
            span = math.asin(min(1.0, width / 2 / radius))
            if rise > width / 2 - 0.01:
                span = math.pi / 2
        for i in range(n):
            a, b = -1 + 2 * i / n, -1 + 2 * (i + 1) / n
            mid = i == n // 2
            out = y1 + (key if mid else 0)
            up = high + (key_up if mid else 0)
            if rise > 0.5:
                g = joint / 2 / radius
                angles = (a * span + g, b * span - g)
                p = [(cx + math.sin(t) * r, cz + math.cos(t) * r) for r, t in ((radius, angles[0]), (radius + up, angles[0]), (radius + up, angles[1]), (radius, angles[1]))]
            else:
                lean = 0.32 * high / max(width, 1) * 2
                bottom = [(x0 + x1) / 2 + s * width / 2 for s in (a, b)]
                top = [(x0 + x1) / 2 + s * width / 2 * (1 + lean) for s in (a, b)]
                p = [(bottom[0] + joint / 2, z), (top[0] + joint / 2, z + up), (top[1] - joint / 2, z + up), (bottom[1] - joint / 2, z)]
            bm = bmesh.new()
            rows = [[bm.verts.new((x, h, zz)) for x, zz in p] for h in (y0, out)]
            for k in range(4):
                bm.faces.new((rows[0][k], rows[0][(k + 1) % 4], rows[1][(k + 1) % 4], rows[1][k]))
            bm.faces.new(rows[0]); bm.faces.new(rows[1])
            self._bevel(bm, bevel, 1)
            self.add(bm, material, shift="random", smooth=False, **more)

    def course(self, x0, x1, z, material, out=2.5, high=ROW, y=0, back=2, **more):
        """A row of bricks that stands out of the wall."""
        return self.box((x0, y - back, z), (x1, y + out, z + high), material, bevel=0.3, **more)

    def teeth(self, x0, x1, z0, z1, y0, y1, material, wide=10.0, gap=10.0, bevel=0.3, **more):
        """Dentils or bricks on end with gaps, spread evenly so that they go on in the next bay."""
        n = max(1, round((x1 - x0) / (wide + gap)))
        step = (x1 - x0) / n
        w = step * wide / (wide + gap)
        for i in range(n):
            c = x0 + (i + 0.5) * step
            self.box((c - w / 2, y0, z0), (c + w / 2, y1, z1), material, bevel=bevel, **more)

    # ------------------------------------------------------------ windows

    def sash(self, x0, z0, x1, z1, y, paint="Frame", grid=(1, 1), upper_grid=None, open_by=0.0, rise=0.0, glass="Room", casing=5.0, meet=None, whole=None):
        """A window with two sashes that slide past each other, as in nearly every old house of New York. The opening is given,
        y is the front of the casing. `open_by` lifts the lower sash, `rise` is the arch over the opening."""
        whole = whole or (x0, z0, x1, z1 + rise)
        # Casing (brick mould), a little into the opening.
        if rise:
            self.arched_casing(x0, z0, x1, z1, rise, y - 9, y, casing, paint)
        else:
            self.frame(x0, z0, x1, z1, y - 9, y, casing, paint, bevel=0.6, bottom=0)
        self.box((x0, y - 9, z0), (x1, y + 1.5, z0 + 3.5), paint, bevel=0.5, turn=("x", 4, (0, y, z0)), grain="x")
        a, b, bottom, top = x0 + casing, x1 - casing, z0 + 3.5, z1 - (0 if rise else casing)
        middle = meet if meet is not None else (bottom + top + rise * 0.6) / 2
        stile, rail = 4.6, 5.2
        # Upper sash in front, lower one behind it.
        for low, high, back, front, lift, grille in ((middle - rail / 2, top, y - 5.4, y - 2.0, 0.0, upper_grid or grid), (bottom, middle + rail / 2, y - 9.2, y - 5.8, open_by, grid)):
            low, high, arch = low + lift, high + lift, rise if low >= middle - rail else 0
            foot = rail if low > bottom + 20 + lift else rail + 3.0
            if arch:
                self.arched_casing(a, low, b, high, arch * (b - a) / (x1 - x0), back, front, stile, paint)
                self.box((a, back, low), (b, front, low + foot), paint, bevel=0.4, grain="x")
            else:
                self.frame(a, low, b, high, back, front, stile, paint, bottom=foot, top=rail)
            y_glass = (back + front) / 2
            gx0, gx1, gz0, gz1 = a + stile - 0.6, b - stile + 0.6, low + foot - 0.6, high - (0 if arch else rail - 0.6)
            if arch:
                curve = arc_points(gx0, gx1, gz1, arch * (gx1 - gx0) / (x1 - x0))
                bm = bmesh.new()
                bm.faces.new([bm.verts.new((px, y_glass, pz)) for px, pz in [(gx0, gz0), (gx1, gz0)] + list(reversed(curve))])
                self.sheet(bm, (0, 1, 0), glass, fit=(0, whole[0], whole[2], 2, whole[1], whole[3]))
            else:
                self.pane(gx0, gz0, gx1, gz1, y_glass, glass, whole)
            ceiling = gz1 + (arch if arch else 0)
            for i in range(1, grille[0]):
                x = gx0 + (gx1 - gx0) * i / grille[0]
                self.box((x - 1.1, back + 0.5, gz0), (x + 1.1, front - 0.3, ceiling), paint, bevel=0.35)
            for i in range(1, grille[1]):
                z = gz0 + (gz1 - gz0) * i / grille[1]
                self.box((gx0, back + 0.5, z - 1.1), (gx1, front - 0.3, z + 1.1), paint, bevel=0.35, grain="x")
        if open_by:  # what one sees through the gap: the dark room
            self.pane(a, bottom, b, bottom + open_by + 2, y - 13, glass, whole)
        return whole

    def arched_casing(self, x0, z0, x1, z1, rise, y0, y1, wide, material, steps=14):
        """Two posts and the bent piece over them."""
        self.box((x0, y0, z0), (x0 + wide, y1, z1), material, bevel=0.4)
        self.box((x1 - wide, y0, z0), (x1, y1, z1), material, bevel=0.4)
        outer = arc_points(x0, x1, z1, rise, steps)
        inner = arc_points(x0 + wide, x1 - wide, z1, max(rise - wide, 0.4), steps)
        bm = bmesh.new()
        rows = [[bm.verts.new((x, y, z)) for x, z in ring] for ring, y in ((outer, y1), (inner, y1), (inner, y0), (outer, y0))]
        for i in range(steps):
            for k in range(4):
                a, b = rows[k], rows[(k + 1) % 4]
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        bm.faces.new([r[0] for r in rows]); bm.faces.new([r[-1] for r in rows])
        self.add(bm, material, grain="x")

    def baluster(self, x, y, z0, z1, radius, material, sides=12):
        h = z1 - z0
        r = radius
        self.lathe((x, y, z0), [(0, 0), (r, 0), (r, h * .07), (r * .55, h * .12), (r * .62, h * .2), (r * .95, h * .36), (r * .8, h * .5), (r * .5, h * .72), (r * .45, h * .82),
                                (r * .8, h * .88), (r * .8, h * .92), (r, h * .94), (r, h), (0, h)], material, sides=sides)


def arc_points(x0, x1, z, rise, steps=14):
    """Points from (x0, z) over the top to (x1, z)."""
    width = x1 - x0
    if rise < 0.01:
        return [(x0, z), (x1, z)]
    radius = (width * width / 4 + rise * rise) / (2 * rise)
    cx, cz = (x0 + x1) / 2, z + rise - radius
    span = math.asin(min(1.0, width / 2 / radius)) if rise <= width / 2 else math.pi - math.asin(min(1.0, width / 2 / radius))
    return [(cx + math.sin(t) * radius, cz + math.cos(t) * radius) for t in (span * (-1 + 2 * i / steps) for i in range(steps + 1))]
