"""What lies on a floor or hangs on a wall that bent and tore: boards that sprang up in a ridge, boards that break off over a gap, carpet tiles
that came loose, wallpaper in tongues. For the set `bent`. The concrete below it is TowerTorn.h's.

Centimetres, z up. The line of the crack is the x axis; what lies over a gap reaches out to +y. What hangs has the wall at y = 0 and faces +y.
The boards carry the picture of the finish FloorOak, the tongues that of WallpaperLeaves, so that they belong to the rooms.
"""
import math
import random
from pathlib import Path

from kitchen_shapes import Look, Shape, marks, of, turned

DONE = Path(__file__).resolve().parents[3] / "Assets" / "Built" / "Finishes"
WIDE = 19.0  # of a board
CORE = Look("#a58a63", 0.92, vary=0.12, grit=0.3)
FOAM = Look("#8f9a9c", 0.95, vary=0.1, dirt=0.6)


def _oak(tex):
    return Look("#ffffff", 0.45, picture=of(tex["floor"], "diff"), picture_cm=207, normals=of(tex["floor"], "nor_gl"), arm=of(tex["floor"], "arm"), dirt=0.35, vary=0.06, scratch=0.5)


def _jagged(r, wide, long, rough):
    """A board's outline from y = 0 to about y = long, where it broke along its grain: points (x, y), the broken end last."""
    w, tips = wide / 2, []
    slant, mid = r.uniform(-1.4, 1.4) * rough, r.uniform(-1, 1) * w * 0.5
    x, n = w, 0
    while x > -w + 0.6:  # it follows the grain: long slivers beside short steps, no two alike
        base = long + slant * x / w - rough * 0.5 * (1 - abs(x - mid) / wide)
        tips.append((x, max(3.0, base + r.uniform(-0.35, 0.35) * rough)))
        if n and r.random() < 0.45:
            thin = r.uniform(0.4, 1.3)
            tips.append((max(-w + 0.3, x - thin), max(3.0, base + rough * r.uniform(0.5, 1.7))))
            x -= thin
        x -= r.uniform(1.0, 5.0)
        n += 1
    tips.append((-w, max(3.0, long - slant)))
    return [(-w, 0.0), (w, 0.0), *tips]


def _board(s, r, outline, place, thick=1.0, look="oak"):
    """The outline laid through `place`, which takes (x, y, z) to where it comes to rest; its core shows under the printed face."""
    s.loft([[place(x, y, z) for x, y in outline] for z in (thick - 0.12, thick)], look, fine=1.0)
    inner = [(x * 0.985, y) for x, y in outline]
    s.loft([[place(x, y, z) for x, y in inner] for z in (0.0, thick - 0.12)], "core")


def _hinge(x0, y0, z0, turn, tip, roll=0.0):
    """Puts a board's root at (x0, y0, z0), turned about z, risen by `tip` and rolled about its length, in degrees."""
    a, b, c = (math.radians(k) for k in (turn, tip, roll))

    def place(x, y, z):
        x, z = x * math.cos(c) + z * math.sin(c), z * math.cos(c) - x * math.sin(c)
        y, z = y * math.cos(b) - z * math.sin(b), y * math.sin(b) + z * math.cos(b)
        return (x0 + x * math.cos(a) - y * math.sin(a), y0 + x * math.sin(a) + y * math.cos(a), z0 + z)
    return place


def _slivers(s, r, count, half, at, long=(4, 17)):
    for _ in range(count):
        a, size, w = r.uniform(0, 6.28), r.uniform(*long), r.uniform(0.2, 0.8)
        x, y = r.uniform(-half, half), r.gauss(*at)
        d, e = (math.cos(a) * size / 2, math.sin(a) * size / 2), (-math.sin(a) * w / 2, math.cos(a) * w / 2)
        z = r.uniform(0.1, 0.6)
        ring = [(x - d[0] - e[0], y - d[1] - e[1]), (x + d[0] * 0.6 - e[0], y + d[1] * 0.6 - e[1]), (x + d[0], y + d[1]), (x + d[0] * 0.5 + e[0], y + d[1] * 0.5 + e[1]), (x - d[0] + e[0], y - d[1] + e[1])]
        s.loft([[(p, q, h) for p, q in ring] for h in (z, z + r.uniform(0.2, 0.7))], r.choice(("core", "core", "oak")))


def floor_buckled(tex):
    """240 of boards that were pushed together until they stood up in a ridge; it is highest off the middle and dies out to both sides."""
    s, r = Shape(1801), random.Random(1801)
    n = 13
    for i in range(n):
        x = (i - (n - 1) / 2) * (WIDE - 0.2)
        rise = 14.5 * math.exp(-((x - 22) / 62) ** 2) * r.uniform(0.8, 1.1) + 0.6
        for side in (-1, 1):
            root = r.uniform(38, 62)
            length = math.hypot(root, rise)
            how = r.random()
            if how < 0.14:  # gone: the foam shows
                continue
            tip = math.degrees(math.asin(rise / length))
            broke = how < 0.75
            over = r.uniform(-9, 3) if broke else (1.6 if side > 0 else -0.6)
            place = _hinge(x, side * root * -1, 0.25, 0 if side > 0 else 180, tip + (r.uniform(0, 5) if broke else 0), r.uniform(-1.6, 1.6))
            _board(s, r, _jagged(r, WIDE - 0.3, length + over, 5.5 if broke else 0.2), place)
    wavy = lambda sign: [(-122 + 244 * k / 24, sign * (47 + 7 * math.sin(k * 1.7) + r.uniform(-3, 3))) for k in range(25)]
    s.loft([[(x, y, z) for x, y in wavy(-1) + wavy(1)[::-1]] for z in (0.02, 0.16)], "foam")
    _slivers(s, r, 46, 112, (0, 26))
    return s, {"oak": _oak(tex), "core": CORE, "foam": FOAM}, (2048, 1024)


def _over(number, dive):
    """240 of boards that break off over a gap at y = 0 and beyond it."""
    s, r = Shape(number), random.Random(number)
    n = 13
    for i in range(n):
        x = (i - (n - 1) / 2) * (WIDE - 0.2)
        out = r.choice((r.uniform(4, 18), r.uniform(14, 34), r.uniform(28, 52)))
        root = -r.uniform(16, 34)
        sag = -r.uniform(0, 5) - (r.uniform(6, dive) if out > 26 and r.random() < 0.6 else 0)
        place = _hinge(x, root, 0.1, r.uniform(-1.4, 1.4), 0, 0)
        _board(s, r, [(-WIDE / 2 + 0.15, 0), (WIDE / 2 - 0.15, 0), (WIDE / 2 - 0.15, -root - 1), (-WIDE / 2 + 0.15, -root - 1)], place)
        place = _hinge(x, -1, 0.1, r.uniform(-2.5, 2.5), sag, r.uniform(-3, 3))
        _board(s, r, _jagged(r, WIDE - 0.4, out, 6.5), place)
    _slivers(s, r, 20, 112, (-16, 9))
    return s


def floor_splintered(tex):
    return _over(1802, 18), {"oak": _oak(tex), "core": CORE}, (2048, 1024)


def floor_splintered_b(tex):
    return _over(1803, 34), {"oak": _oak(tex), "core": CORE}, (2048, 1024)


def carpet_tiles_loose(tex):
    """Ten carpet tiles that a bending floor threw off: some lean on each other, some curl, one shows its black back. About 230 x 110."""
    s, r = Shape(1804), random.Random(1804)
    for i in range(10):
        x, y = -92 + (i % 5) * 46 + r.uniform(-9, 9), (-26 if i < 5 else 26) + r.uniform(-10, 10)
        turn, curl, tip = r.uniform(-24, 24), r.choice((0.5, 2.0, 4.5, 8.0)), r.choice((0, 0, 4, 9))
        over = i == 7
        first, base = marks(s), 0.15 + 0.75 * (i % 3)
        k = 8
        for low, high, look in (((0.0, 0.3, "back"), (0.3, 0.85, "pile")) if not over else ((0.0, 0.5, "pile"), (0.5, 0.85, "back"))):
            ring = [(-25 + 50 * j / k) for j in range(k + 1)]
            lift = lambda q: curl * max(0.0, (q + 5) / 30) ** 2
            rows = [[(-24.9, q, lift(q) + low), (24.9, q, lift(q) + low), (24.9, q, lift(q) + high), (-24.9, q, lift(q) + high)] for q in ring]
            s.loft(rows, look)
        turned(s, first, x, y, base, turn, tip)
    pile = Look("#ffffff", 0.95, picture=DONE / "CarpetOfficeTiles_color.jpg", picture_cm=150, dirt=0.4, grit=0.1)
    return s, {"pile": pile, "back": Look("#1b1c1d", 0.85, grit=0.3, dirt=0.4)}, (1024, 512)


def _tongues(number, tongues, look):
    """Strips of wallpaper that came off and hang over: (middle x, width, height of the root, length, how far it curls out)."""
    s, r = Shape(number), random.Random(number)
    for x, wide, top, long, out in tongues:
        k, w, rows = 12, [r.uniform(0.75, 1.0) for _ in range(13)], []
        lean = r.uniform(-0.12, 0.12)
        for j in range(k + 1):
            t = j / k
            # it bends over the root, hangs down and rolls a little at its end
            y = 0.25 + out * (1 - math.exp(-3.2 * t)) + 2.2 * math.sin(t * 5.0) * t
            z = top + 3.0 * math.sin(min(1, t * 6) * math.pi) * (t < 0.17) - long * t ** 1.15
            half = wide / 2 * w[j] * (1 - 0.55 * t ** 3)
            mid = x + lean * long * t
            bow = r.uniform(0.4, 1.6) * (0.3 + t)
            a, b, c = (mid - half, y - bow, z), (mid, y + bow, z), (mid + half, y - bow, z)
            rows.append([a, b, c, (c[0], c[1] + 0.12, c[2]), (b[0], b[1] + 0.12, b[2]), (a[0], a[1] + 0.12, a[2])])
        s.loft(rows, "rear")
        front = [[(p[0], p[1] - 0.05, p[2]) for p in row[:3]] + [(p[0], p[1] - 0.02, p[2]) for p in reversed(row[:3])] for row in rows]
        s.loft(front, look)
        # the bare place that it left, with a torn rim
        rim, n = [], 34
        for j in range(n):
            a = 2 * math.pi * j / n
            q = 1 + r.uniform(-0.10, 0.10)
            px, pz = math.copysign(abs(math.cos(a)) ** 0.5, math.cos(a)), math.copysign(abs(math.sin(a)) ** 0.5, math.sin(a))
            rim.append((x + px * wide * 0.53 * q, top - long * 0.42 + pz * long * 0.46 * q))
        s.loft([[(p, y, q) for p, q in rim] for y in (0.02, 0.12)], "bare")
    return s


def wallpaper_tongues(tex):
    """About 170 wide and 130 high, the origin at the wall in the middle."""
    s = _tongues(1805, ((-52, 46, 52, 92, 9), (8, 34, 60, 58, 6), (56, 52, 38, 104, 13)), "paper")
    paper = Look("#ffffff", 0.8, picture=DONE / "WallpaperLeaves_color.jpg", picture_cm=106, dirt=0.3)
    return s, {"paper": paper, "rear": Look("#b9b09b", 0.9, vary=0.1, dirt=0.4), "bare": Look("#8d857a", 0.95, vary=0.18, grit=0.35, dirt=0.6)}, (1024, 1024)
