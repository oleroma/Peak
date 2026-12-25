"""Builds the outside of Alder, the L-shaped tower at the court: bronze bars before dark glass, as offices were built in 1967. Runs in
Blender's Python.

    python Tools/assets/street/build_alder.py [name ...]

A tile is 400 wide, half a bay, and one storey high. Its origin lies on the floor at the lower left corner as seen from outside, on the outer
plane of the wall: x along the wall, y out, z up. It covers z -25, the lower edge of the slab, to 335, the upper edge of the window. The
window is open from 90 to 335 across the whole tile. Panes are the game's and lie at y -2. SkinAlder.h says which piece goes where.

A tile ends in the middle of a bar, so two of them make a whole one, and one beside a hole still has its frame.
"""
import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as street  # first: it brings Blender
from street_lib import Kit, bmesh, lib, mathutils

PACKAGE = "alder"
V = mathutils.Vector
MAKERS = {}
WIDE, LOW, SILL, HEAD, STOREY = 400.0, -25.0, 90.0, 335.0, 360.0
PANE = -1.9            # nothing of ours goes further back
BAR, DEEP = 2.5, 15.0  # a bar: half its width, and how far it stands out
MODULE = WIDE / 3
PARAPET = 105.0        # of a roof


def maker(f):
    MAKERS[f.__name__] = f
    return f


def look(kit, *slots):
    known = {"Bronze": lambda: kit.plain("Bronze", "#51443a", 0.36, 0.95),
             "Panel": lambda: kit.plain("Panel", "#42372e", 0.42, 0.9),
             "Dark": lambda: kit.plain("Dark", "#15120f", 0.8, 0.0),
             "Wool": lambda: kit.plain("Wool", "#857b62", 0.95, 0.0)}
    for s in slots or ("Bronze", "Panel", "Dark", "Wool"):
        known[s]()
    return kit


# ---------------------------------------------------------------- shapes

def soft(outline, r=0.18, sharp=()):
    """The outline with its outward corners cut off by r, all but those with the numbers in `sharp`. It must run against the clock."""
    out, n = [], len(outline)
    for i, p in enumerate(outline):
        p, a, b = V(p), V(outline[i - 1]), V(outline[(i + 1) % n])
        into, on = (p - a).normalized(), (b - p).normalized()
        if i in sharp or into.x * on.y - into.y * on.x < 0.3:
            out.append(p)
        else:
            out += [p - into * r, p + on * r]
    return out


def prism(kit, outline, stations, place, slot, bend=None):
    """A closed bar: `place(t, a, b)` is where the point (a, b) of the outline lies at each station t, `bend` moves the finished points."""
    bm = bmesh.new()
    rows = [[bm.verts.new(bend(V(place(t, a, b))) if bend else V(place(t, a, b))) for a, b in outline] for t in stations]
    n = len(outline)
    for low, high in zip(rows, rows[1:]):
        for i in range(n):
            bm.faces.new((low[i], low[(i + 1) % n], high[(i + 1) % n], high[i]))
    bm.faces.new(rows[0])
    bm.faces.new(rows[-1])
    return kit.add(bm, slot)


def steps(lo, hi, bend, far=14.0):
    n = max(1, round((hi - lo) / far)) if bend else 1
    return [lo + (hi - lo) * i / n for i in range(n + 1)]


def bar(kit, x, half=0, lo=LOW + 0.3, hi=HEAD - 0.3, bend=None):
    """An upright I-beam with its middle at x. `half` 1 is only the half to the right of x, -1 the one to the left."""
    right = [(BAR, PANE), (BAR, 0.8), (0.7, 0.8), (0.7, DEEP - 1.6), (BAR, DEEP - 1.6), (BAR, DEEP)]
    if half:
        out = soft([(0, PANE), *right, (0, DEEP)], sharp=(0, 7))
    else:
        out = soft([*right, *[(-a, b) for a, b in reversed(right)]])
    return prism(kit, [(-a, b) for a, b in out] if half < 0 else out, steps(lo, hi, bend), lambda z, a, b: (x + a, b, z), "Bronze", bend)


def pan(kit, x0, x1, z0, z1, seed, front=4.6, back=0.6, slot="Panel", wobble=0.22, nx=12, nz=9, bend=None):
    """A sheet folded back at its rim. No sheet of metal is quite flat, one sees it in what it mirrors. `z1` may be a function of x."""
    r = random.Random(seed)
    waves = [(r.uniform(0.5, 2.4), r.uniform(0.5, 2.2), r.uniform(0, math.tau), r.uniform(0, math.tau), r.uniform(0.3, 1.0)) for _ in range(5)]
    lean, nod, rim = r.uniform(-0.14, 0.14), r.uniform(-0.1, 0.1), 0.4
    high = z1 if callable(z1) else lambda x: z1
    tall = high((x0 + x1) / 2) - z0
    us = [0.0, *[rim / (x1 - x0) + (1 - 2 * rim / (x1 - x0)) * i / (nx - 2) for i in range(nx - 1)], 1.0]
    vs = [0.0, *[rim / tall + (1 - 2 * rim / tall) * i / (nz - 2) for i in range(nz - 1)], 1.0]

    def out(u, v):
        held = min(min(u, 1 - u) * 5, min(v, 1 - v) * 4, 1.0)
        held = held * held * (3 - 2 * held)
        s = sum(a * math.sin(math.pi * fu * u * 2 + pu) * math.sin(math.pi * fv * v * 2 + pv) for fu, fv, pu, pv, a in waves)
        edge = rim if u in (0.0, 1.0) or v in (0.0, 1.0) else 0.0
        return front + lean * (u * 2 - 1) + nod * (v * 2 - 1) + wobble * s * held - edge

    def at(x, y, z):
        return bm.verts.new(bend(V((x, y, z))) if bend else (x, y, z))

    bm = bmesh.new()
    flat = [[(x0 + (x1 - x0) * u, out(u, v), z0 + (high(x0 + (x1 - x0) * u) - z0) * v) for u in us] for v in vs]
    grid = [[at(*q) for q in row] for row in flat]
    deep = [[at(x, back, z) for x, _, z in row] for row in flat]
    ring = lambda g: [*g[0], *[row[-1] for row in g[1:]], *g[-1][-2::-1], *[row[0] for row in g[-2:0:-1]]]
    for layer in (grid, deep):
        for a, b in zip(layer, layer[1:]):
            for i in range(len(us) - 1):
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    rim_, behind = ring(grid), ring(deep)
    for i in range(len(rim_)):
        j = (i + 1) % len(rim_)
        bm.faces.new((rim_[i], rim_[j], behind[j], behind[i]))
    if not bend:  # nobody sees the back of a flat one
        inner = [f for f in bm.faces if all(v in {w for row in deep for w in row} for v in f.verts)]
        bmesh.ops.dissolve_faces(bm, faces=inner)
    return kit.add(bm, slot)


SILL_RAIL = [(PANE, SILL + 0.05), (0.6, SILL + 0.05), (0.6, 84), (5.2, 84), (5.2, 88.4), (7.4, 88.4), (7.4, 87.2), (8.4, 87.2), (8.4, 91.4), (0.4, 92.9), (PANE, 92.6)]


def head_rail(z):
    """The rail over a window whose upper edge is at z."""
    return [(PANE, z - 1), (4.8, z - 1), (5.6, z - 0.2), (5.6, z + 6), (0.6, z + 6), (0.6, z - 0.05), (PANE, z - 0.05)]


def rail(kit, outline, x0, x1, bend=None):
    return prism(kit, soft(outline, 0.14), steps(x0, x1, bend), lambda x, y, z: (x, y, z), "Bronze", bend)


POST = [(-PANE, PANE), (5.0, PANE), (5.0, 14.7), (4.7, 15.0), (-4.0, 15.0), (-4.3, 14.0), (-5.7, 14.0), (-6.0, 15.0), (-14.4, 15.0), (-14.7, 14.7)]


def corner_post(kit, right, lo=LOW + 0.3, hi=HEAD - 0.3, bend=None):
    """The half of a square corner post that belongs to this wall, cut along the diagonal. With `right` at the right end of the tile."""
    return prism(kit, [(WIDE - x, y) if right else (x, y) for x, y in POST], steps(lo, hi, bend), lambda z, x, y: (x, y, z), "Bronze", bend)


def ends(i, left, right):
    """Where the sheet and the rails of the window i begin and end."""
    a, b = i == 0 and left == "corner", i == 2 and right == "corner"
    x0, x1 = MODULE * i, MODULE * (i + 1)
    return x0 + (5.0 if a else 0.7), x1 - (5.0 if b else 0.7), x0 + (6.2 if a else 3.7), x1 - (6.2 if b else 3.7)


def upright(kit, i, left, right, lo=LOW + 0.3, hi=HEAD - 0.3, bend=None):
    """What stands at the left end of window i, or with 3 at the right end of the tile."""
    end = {0: left, 3: right}.get(i, "")
    if end == "corner":
        return corner_post(kit, i == 3, lo, hi, bend)
    if end == "nook":  # the other wall's bars stand here, so there is only the frame
        x = 0.0 if i == 0 else WIDE - BAR
        return prism(kit, soft([(x, PANE), (x + BAR, PANE), (x + BAR, 0.9), (x, 0.9)]), steps(lo, hi, bend), lambda z, a, b: (a, b, z), "Bronze", bend)
    return bar(kit, MODULE * i, {0: 1, 3: -1}.get(i, 0), lo, hi, bend)


# ---------------------------------------------------------------- the wall

def wall(name, seed, left="", right="", title="Bronze and glass wall"):
    """A plain tile. `left` and `right` are "", "corner" or "nook"."""
    kit = look(Kit(name, seed))
    kit.box((0, 0.05, LOW + 0.05), (WIDE, 0.6, SILL), "Dark", bevel=0)
    for i in range(4):
        upright(kit, i, left, right)
    for i in range(3):
        x0, x1, a, b = ends(i, left, right)
        rail(kit, SILL_RAIL, x0, x1)
        rail(kit, head_rail(LOW), x0, x1)
        pan(kit, a, b, -18, 83, seed * 10 + i)
    return kit.finish(PACKAGE, title=title)


@maker
def AlderWallA():
    return wall("AlderWallA", 11)


@maker
def AlderWallB():
    return wall("AlderWallB", 12)


@maker
def AlderWallC():
    return wall("AlderWallC", 13)


@maker
def AlderWallCornerLeft():
    return wall("AlderWallCornerLeft", 14, left="corner")


@maker
def AlderWallCornerRight():
    return wall("AlderWallCornerRight", 15, right="corner")


@maker
def AlderWallNookLeft():
    return wall("AlderWallNookLeft", 16, left="nook")


@maker
def AlderWallNookRight():
    return wall("AlderWallNookRight", 17, right="nook")


# ---------------------------------------------------------------- what the fall did to it

def kink(at, reach, x=0.0, y=0.0, turn=0.0, axis=0.0):
    """A bar that something hit at the height `at`: pushed aside there by x and y and turned, still held `reach` above and below."""
    def move(p):
        t = max(1 - abs(p.z - at) / reach, 0.0)
        t = t * t * (3 - 2 * t) * 0.5 + t * 0.5
        a = math.radians(turn) * t
        dx, dy = p.x - axis, p.y - 6
        return V((axis + dx * math.cos(a) - dy * math.sin(a) + x * t, 6 + dx * math.sin(a) + dy * math.cos(a) + y * t, p.z))
    return move


def curl(axis, base, long, angle, way=(0.0, 1.0)):
    """Everything above `base` rolls over towards `way`, by `angle` degrees after `long` cm. `axis` is a point of the line that keeps its length."""
    d = V((way[0], way[1], 0)).normalized()

    def move(p):
        s = p.z - base
        if s <= 0:
            return p
        full = math.radians(angle)
        a = full * min(s / long, 1.0)
        q = (p - V((axis[0], axis[1], p.z))).dot(d)
        side, up = long / full * (1 - math.cos(a)), long / full * math.sin(a)
        if s > long:
            side, up = side + (s - long) * math.sin(a), up + (s - long) * math.cos(a)
        flat = p - d * q
        return V((flat.x, flat.y, base + up - q * math.sin(a))) + d * (side + q * math.cos(a))
    return move


def rigid(axis, degrees, pivot, more=None, drop=(0, 0, 0)):
    """Turns a loose piece as a whole."""
    m = lib.around((axis, degrees, pivot))
    if more:
        m = lib.around(more) @ m
    return lambda p: m @ p + V(drop)


def ragged(seed, low, high, step=9.0):
    """A torn edge: a height for every x."""
    r = random.Random(seed)
    knots = [r.uniform(low, high) for _ in range(int(WIDE / step) + 3)]

    def at(x):
        t = min(max(x / step, 0.0), len(knots) - 1.001)
        i = int(t)
        return knots[i] + (knots[i + 1] - knots[i]) * (t - i)
    return at


@maker
def AlderOpenA():
    """The panes are gone. One bar is bent out, one broken, a sheet hangs loose."""
    kit = look(Kit("AlderOpenA", 31))
    kit.box((0, 0.05, LOW + 0.05), (WIDE, 0.6, SILL), "Dark", bevel=0)
    upright(kit, 0, "", "")
    upright(kit, 3, "", "")
    bar(kit, MODULE, bend=kink(205, 118, x=7, y=9, turn=24, axis=MODULE))
    bar(kit, MODULE * 2, hi=158, bend=curl((MODULE * 2, 6), 96, 70, 31, (0.35, 1.0)))
    bar(kit, MODULE * 2, lo=283, bend=lambda q: curl((MODULE * 2, 6), 0, 60, 22, (-0.4, 1.0))(V((q.x, q.y, HEAD - q.z))).reflect(V((0, 0, 1))) + V((0, 0, HEAD)))
    for i in range(3):
        x0, x1, a, b = ends(i, "", "")
        rail(kit, head_rail(LOW), x0, x1)
        rail(kit, SILL_RAIL, x0, x1, (lambda q: V((q.x, q.y + 3.0 * math.sin((q.x - MODULE) / MODULE * math.pi), q.z - 5.5 * math.sin((q.x - MODULE) / MODULE * math.pi) ** 2))) if i == 1 else None)
        pan(kit, a, b, -18, 83 if i != 1 else 78, 310 + i, wobble=(0.7, 0.5, 0.3)[i], bend=rigid("X", 5.5, (0, 2, 76), ("Y", 1.2, (MODULE * 1.5, 0, 78))) if i == 1 else None)
    return kit.finish(PACKAGE, title="Bronze wall without panes, bent")


@maker
def AlderOpenB():
    kit = look(Kit("AlderOpenB", 32))
    kit.box((0, 0.05, LOW + 0.05), (WIDE, 0.6, SILL), "Dark", bevel=0)
    upright(kit, 0, "", "")
    upright(kit, 3, "", "")
    bar(kit, MODULE, hi=121, bend=curl((MODULE, 6), 92, 28, 17, (-0.6, 1.0)))
    bar(kit, MODULE * 2, bend=kink(150, 140, x=-5, y=5, turn=-15, axis=MODULE * 2))
    for i in range(3):
        x0, x1, a, b = ends(i, "", "")
        rail(kit, head_rail(LOW), x0, x1)
        rail(kit, SILL_RAIL, x0, x1)
        pan(kit, a, b, -18, 83, 320 + i, wobble=(1.1, 0.4, 0.3)[i])
    return kit.finish(PACKAGE, title="Bronze wall without panes, bent")


@maker
def AlderLoose():
    """Still whole, but shaken: one sheet has fallen off, one hangs askew."""
    kit = look(Kit("AlderLoose", 33))
    kit.box((0, 0.05, LOW + 0.05), (WIDE, 0.6, SILL), "Dark", bevel=0)
    for i in range(4):
        upright(kit, i, "", "")
    for i in range(3):
        x0, x1, a, b = ends(i, "", "")
        rail(kit, head_rail(LOW), x0, x1)
        rail(kit, SILL_RAIL, x0, x1)
        if i == 0:  # the clips that held it, and the wool behind
            kit.box((a + 6, 0.55, -14), (b - 6, 2.4, 78), "Wool", bevel=0.8)
            for x in (a + 14, (a + b) / 2, b - 14):
                for z in (-9, 73):
                    kit.box((x - 3, 0.5, z - 2), (x + 3, 3.4, z + 2), "Bronze", bevel=0.2)
        else:
            pan(kit, a, b, -18, 83, 330 + i, wobble=0.3 if i == 1 else 0.6, bend=rigid("Y", 2.6, (a, 0, 82), ("X", 4.0, (0, 2, 82))) if i == 2 else None)
    return kit.finish(PACKAGE, title="Bronze wall with a sheet missing")


def stump(name, seed, left="", right=""):
    """Bars sheared off, sheets torn and rolled over. What is left ends between 25 and 80 over the floor."""
    kit, r = look(Kit(name, seed)), random.Random(seed)
    edge = ragged(seed, 26, 62)
    pan(kit, 0.05, WIDE - 0.05, LOW + 0.05, lambda x: edge(x) + 4, seed, front=0.6, back=0.05, slot="Dark", wobble=0, nx=46, nz=3)
    for i in range(4):
        x = MODULE * i
        if {0: left, 3: right}.get(i, ""):
            upright(kit, i, left, right, hi=r.uniform(95, 140), bend=curl((x, 5), 50, 70, r.uniform(5, 11), (0.4 if i == 0 else -0.4, 1)))
        elif i == 1 + seed % 2:  # one was dragged along
            bar(kit, x, hi=178, bend=curl((x, 6), 34, 92, r.uniform(84, 104), (r.uniform(-0.5, 0.5), 1)))
        else:
            bar(kit, x, {0: 1, 3: -1}.get(i, 0), hi=r.uniform(48, 84), bend=curl((x, 6), 30, 40, r.uniform(8, 30), (0.0 if i in (0, 3) else r.uniform(-0.6, 0.6), 1)))
    for i in range(3):
        x0, x1, a, b = ends(i, left, right)
        rail(kit, head_rail(LOW), x0, x1)
        torn = ragged(seed * 7 + i, 30, 80, step=13)
        low = r.uniform(4, 22)
        pan(kit, a, b, -18, torn, seed * 10 + i, wobble=0.9, nx=20, nz=14, bend=curl((0, 3), low, r.uniform(40, 62), r.uniform(38, 96)))
    # A length of the sill came down and hangs in the torn sheets.
    x0, x1, *_ = ends(1, left, right)
    rail(kit, SILL_RAIL, x0 + 6, x1 - 20, rigid("Y", r.uniform(9, 17), (x0 + 30, 0, 88), ("X", 14, (0, 6, 60)), (0, 7, -34)))
    return kit.finish(PACKAGE, title="Torn bronze wall")


@maker
def AlderStumpA():
    return stump("AlderStumpA", 41)


@maker
def AlderStumpB():
    return stump("AlderStumpB", 42)


@maker
def AlderStumpCornerLeft():
    return stump("AlderStumpCornerLeft", 43, left="corner")


@maker
def AlderStumpCornerRight():
    return stump("AlderStumpCornerRight", 44, right="corner")


def shards(name, seed, share):
    """What is left of the panes, where the frame is sure to stand: at the sill, at the head and at both ends. On the sill it stays low, one rests a gun there."""
    kit, r = Kit(name, seed), random.Random(seed)
    kit.plain("Glass", "#2a2620", 0.05)
    y0, y1 = -3.1, -2.1

    def piece(points):
        bm = bmesh.new()
        rows = [[bm.verts.new((x, y, z)) for x, z in points] for y in (y0, y1)]
        for i in range(len(points)):
            j = (i + 1) % len(points)
            bm.faces.new((rows[0][i], rows[0][j], rows[1][j], rows[1][i]))
        bm.faces.new(rows[0])
        bm.faces.new(rows[1])
        kit.add(bm, "Glass")

    for i in range(3):
        x0, x1, z0, z1 = MODULE * i + BAR - 0.4, MODULE * (i + 1) - BAR + 0.4, 92.4, HEAD - 0.6
        # Each side of the frame: where it begins, which way it runs, which way is in, its length, the longest splinter.
        for a, along, into, long, most in (((x0, z0), (1, 0), (0, 1), x1 - x0, 4.0), ((x0, z1), (1, 0), (0, -1), x1 - x0, 34.0), ((x0, z0), (0, 1), (1, 0), z1 - z0, 26.0), ((x1, z0), (0, 1), (-1, 0), z1 - z0, 26.0)):
            if along[1] and a[0] not in (MODULE * 0 + BAR - 0.4, MODULE * 3 - BAR + 0.4):
                continue
            s = r.uniform(0, 30)
            while s < long - 6:
                w = min(r.uniform(5, 34), long - s)
                if r.random() < share:
                    h = most * r.uniform(0.2, 1.0) ** 1.6 + 1.0
                    n = r.choice((1, 1, 2, 3))
                    tips = sorted(r.uniform(0.05, 0.95) for _ in range(n))
                    line = [(0.0, 0.0), *[(t, h * r.uniform(0.35, 1.0)) for t in tips], (1.0, 0.0)]
                    piece([(a[0] + along[0] * (s + t * w) + into[0] * q, a[1] + along[1] * (s + t * w) + into[1] * q) for t, q in line])
                s += w + r.uniform(0, 40) * (1 - share)
    return kit.finish(PACKAGE, title="Broken panes in their frames")


@maker
def AlderShardsA():
    return shards("AlderShardsA", 51, 0.75)


@maker
def AlderShardsB():
    return shards("AlderShardsB", 52, 0.45)


@maker
def AlderShardsC():
    return shards("AlderShardsC", 53, 0.2)


# ---------------------------------------------------------------- where it ends at the top

def top(name, seed, left="", right=""):
    """The parapet of a roof or a terrace, over the last storey: z 335 to 469. Origin like the tile below it."""
    kit = look(Kit(name, seed))
    lo, hi = HEAD, STOREY + PARAPET
    kit.box((0, 0.05, lo + 0.05), (WIDE, 0.6, hi), "Dark", bevel=0)
    for i in range(4):
        upright(kit, i, left, right, lo + 0.3, hi)
    for i in range(3):
        x0, x1, a, b = ends(i, left, right)
        rail(kit, head_rail(lo), x0, x1)
        pan(kit, a, b, lo + 7, hi - 1, seed * 10 + i)
    # The coping lies on the wall and drips in front of the bars. At a corner it is mitred.
    a, b = -17.5 if left == "corner" else 0.0, WIDE + 17.5 if right == "corner" else WIDE
    coping(kit, a, b, left == "corner", right == "corner", hi)
    return kit.finish(PACKAGE, title="Bronze parapet")


def coping(kit, x0, x1, left, right, z, back=-22.0, front=17.5):
    outline = [(back, z - 5), (back, z + 3.4), (back + 0.6, z + 4), (front - 0.6, z + 2.6), (front, z + 2), (front, z - 4), (front - 1.2, z - 4), (front - 1.2, z + 0.05), (back + 1.2, z + 0.05), (back + 1.2, z - 5)]
    bm = bmesh.new()
    rows = []
    for x, mitred, sign in ((x0, left, -1), (x1, right, 1)):
        rows.append([bm.verts.new((x + (sign * (y - front) if mitred else 0.0), y, h)) for y, h in outline])
    n = len(outline)
    for i in range(n):
        bm.faces.new((rows[0][i], rows[0][(i + 1) % n], rows[1][(i + 1) % n], rows[1][i]))
    for row in rows:
        bm.faces.new(row)
    return kit.add(bm, "Bronze")


@maker
def AlderTop():
    return top("AlderTop", 21)


@maker
def AlderTopCornerLeft():
    return top("AlderTopCornerLeft", 22, left="corner")


@maker
def AlderTopCornerRight():
    return top("AlderTopCornerRight", 23, right="corner")


def main():
    for name in sys.argv[1:] or MAKERS:
        lib.reset(2)
        MAKERS[name]()


if __name__ == "__main__":
    main()
