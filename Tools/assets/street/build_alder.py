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
             "Dark": lambda: kit.plain("Dark", "#15120f", 0.8, 0.0)}
    for s in slots or ("Bronze", "Panel", "Dark"):
        known[s]()
    return kit


# ---------------------------------------------------------------- shapes

def bar(kit, x, half=0, lo=LOW + 0.3, hi=HEAD - 0.3, slot="Bronze"):
    """An upright I-beam with its middle at x. `half` 1 is only the half to the right of x, -1 the one to the left."""
    out = [(-BAR, PANE), (BAR, PANE), (BAR, 0.8), (0.7, 0.8), (0.7, DEEP - 1.6), (BAR, DEEP - 1.6), (BAR, DEEP), (-BAR, DEEP), (-BAR, DEEP - 1.6), (-0.7, DEEP - 1.6), (-0.7, 0.8), (-BAR, 0.8)]
    bm = bmesh.new()
    rows = [[bm.verts.new((x + a, b, z)) for a, b in out] for z in (lo, hi)]
    n = len(out)
    for i in range(n):
        bm.faces.new((rows[0][i], rows[0][(i + 1) % n], rows[1][(i + 1) % n], rows[1][i]))
    for row in rows:
        bm.faces.new(row)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    sharp = [e for e in bm.edges if e.calc_face_angle(0) > 0.6 and e.is_convex]
    bmesh.ops.bevel(bm, geom=sharp, offset=0.18, segments=1, profile=0.5, affect="EDGES", clamp_overlap=True)
    if half:
        cut = bmesh.ops.bisect_plane(bm, geom=[*bm.verts, *bm.edges, *bm.faces], dist=1e-4, plane_co=(x, 0, 0), plane_no=(1, 0, 0), clear_inner=half > 0, clear_outer=half < 0)
        bmesh.ops.edgeloop_fill(bm, edges=[e for e in cut["geom_cut"] if isinstance(e, bmesh.types.BMEdge)])
    return kit.add(bm, slot)


def pan(kit, x0, x1, z0, z1, seed, front=4.6, back=0.6, slot="Panel", wobble=0.22, nx=12, nz=9):
    """A sheet folded back at its rim. No sheet of metal is quite flat, one sees it in what it mirrors."""
    r = random.Random(seed)
    waves = [(r.uniform(0.5, 2.4), r.uniform(0.5, 2.2), r.uniform(0, math.tau), r.uniform(0, math.tau), r.uniform(0.3, 1.0)) for _ in range(5)]
    lean, nod, rim = r.uniform(-0.14, 0.14), r.uniform(-0.1, 0.1), 0.4
    us = [0.0, *[rim / (x1 - x0) + (1 - 2 * rim / (x1 - x0)) * i / (nx - 2) for i in range(nx - 1)], 1.0]
    vs = [0.0, *[rim / (z1 - z0) + (1 - 2 * rim / (z1 - z0)) * i / (nz - 2) for i in range(nz - 1)], 1.0]

    def out(u, v):
        held = min(min(u, 1 - u) * 5, min(v, 1 - v) * 4, 1.0)
        held = held * held * (3 - 2 * held)
        s = sum(a * math.sin(math.pi * fu * u * 2 + pu) * math.sin(math.pi * fv * v * 2 + pv) for fu, fv, pu, pv, a in waves)
        edge = rim if u in (0.0, 1.0) or v in (0.0, 1.0) else 0.0
        return front + lean * (u * 2 - 1) + nod * (v * 2 - 1) + wobble * s * held - edge

    bm = bmesh.new()
    grid = [[bm.verts.new((x0 + (x1 - x0) * u, out(u, v), z0 + (z1 - z0) * v)) for u in us] for v in vs]
    for a, b in zip(grid, grid[1:]):
        for i in range(len(us) - 1):
            bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    ring = [*grid[0], *[row[-1] for row in grid[1:]], *grid[-1][-2::-1], *[row[0] for row in grid[-2:0:-1]]]
    behind = [bm.verts.new((v.co.x, back, v.co.z)) for v in ring]
    for i in range(len(ring)):
        j = (i + 1) % len(ring)
        bm.faces.new((ring[i], ring[j], behind[j], behind[i]))
    bm.faces.new(behind)
    return kit.add(bm, slot)


def rails(kit, x0, x1, sill=True, head=True):
    """The ledge under a window and the rail over the one below, from bar to bar."""
    if sill:
        kit.profile([(PANE, SILL + 0.05), (PANE, 92.6), (0.4, 92.9), (8.4, 91.4), (8.4, 87.2), (7.4, 87.2), (7.4, 88.4), (5.2, 88.4), (5.2, 84), (0.6, 84), (0.6, SILL + 0.05)], x0, x1, "Bronze", axis="x", bevel=0.14)
    if head:
        kit.profile([(PANE, LOW - 1), (PANE, LOW - 0.05), (0.6, LOW - 0.05), (0.6, -19), (5.6, -19), (5.6, LOW - 0.2), (4.8, LOW - 1)], x0, x1, "Bronze", axis="x", bevel=0.14)


def corner_post(kit, right, lo=LOW + 0.3, hi=HEAD - 0.3):
    """The half of a square corner post that belongs to this wall, cut along the diagonal. With `right` at the right end of the tile."""
    side = [(-14.7, 14.7), (-14.4, 15.0), (-6.0, 15.0), (-5.7, 14.0), (-4.3, 14.0), (-4.0, 15.0), (4.7, 15.0), (5.0, 14.7), (5.0, PANE), (-PANE, PANE)]
    kit.profile([(WIDE - x, y) if right else (x, y) for x, y in side], lo, hi, "Bronze", axis="z", bevel=0)


# ---------------------------------------------------------------- the wall

def wall(name, seed, left="", right="", title="Bronze and glass wall"):
    """A plain tile. `left` and `right` are "", "corner" or "nook"."""
    kit = look(Kit(name, seed))
    kit.box((0, 0.05, LOW + 0.05), (WIDE, 0.6, SILL), "Dark", bevel=0)
    for i in range(4):
        end = {0: left, 3: right}.get(i, "")
        half = {0: 1, 3: -1}.get(i, 0)
        if end == "corner":
            corner_post(kit, right=i == 3)
        elif end == "nook":  # the other wall's bars stand here, so there is only the frame
            x = 0.0 if i == 0 else WIDE - BAR
            kit.box((x, PANE, LOW + 0.3), (x + BAR, 0.9, HEAD - 0.3), "Bronze", bevel=0.15)
        else:
            bar(kit, MODULE * i, half)
    for i in range(3):
        x0, x1 = MODULE * i, MODULE * (i + 1)
        first, last = (5.0 if i == 0 and left == "corner" else 0.7), (5.0 if i == 2 and right == "corner" else 0.7)
        rails(kit, x0 + first, x1 - last)
        gap0, gap1 = (6.2 if first > 1 else 3.7), (6.2 if last > 1 else 3.7)
        pan(kit, x0 + gap0, x1 - gap1, -18, 83, seed * 10 + i)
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


# ---------------------------------------------------------------- where it ends at the top

def top(name, seed, left="", right=""):
    """The parapet of a roof or a terrace, over the last storey: z 335 to 469. Origin like the tile below it."""
    kit = look(Kit(name, seed))
    lo, hi = HEAD, STOREY + PARAPET
    kit.box((0, 0.05, lo + 0.05), (WIDE, 0.6, hi), "Dark", bevel=0)
    for i in range(4):
        end = {0: left, 3: right}.get(i, "")
        if end == "corner":
            corner_post(kit, right=i == 3, lo=lo + 0.3, hi=hi)
        elif end != "nook":
            bar(kit, MODULE * i, {0: 1, 3: -1}.get(i, 0), lo=lo + 0.3, hi=hi)
    for i in range(3):
        x0, x1 = MODULE * i, MODULE * (i + 1)
        first, last = (5.0 if i == 0 and left == "corner" else 0.7), (5.0 if i == 2 and right == "corner" else 0.7)
        kit.profile([(PANE, lo - 1), (PANE, lo - 0.05), (0.6, lo - 0.05), (0.6, lo + 6), (5.6, lo + 6), (5.6, lo - 0.2), (4.8, lo - 1)], x0 + first, x1 - last, "Bronze", axis="x", bevel=0.14)
        gap0, gap1 = (6.2 if first > 1 else 3.7), (6.2 if last > 1 else 3.7)
        pan(kit, x0 + gap0, x1 - gap1, lo + 7, hi - 1, seed * 10 + i)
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
