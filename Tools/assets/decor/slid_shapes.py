"""What the floors of the leaning tower collect: everything loose slid downhill until a wall stopped it. For the set `slid`.

Each of these lies along a wall at y = 0, 150 cm of x, deepest at the wall and thinner the further one comes from it, so that several
of them side by side make one long drift. Centimetres, z up. All of it is ours, and no name on it is a real one.
"""
import math
import random

import kitchen_shapes as K
import small_shapes as S
import work_shapes as W
from kitchen_shapes import Look, Shape, marks, turned

LONG = 150.0


def _places(r, count, near=2.0, far=46.0, steep=1.8):
    """Where things came to rest: many at the wall, few further out."""
    for n in range(count):
        x = -LONG / 2 + LONG * (n + r.uniform(0.15, 0.85)) / count
        yield x, near + (far - near) * r.random() ** steep


def books_drift(tex):
    """Two shelves of books: a bank at the wall, single ones before it."""
    s = S.Kit(1401)
    b, r = S.Books(s, 1401), random.Random(1401)
    size = lambda: (r.uniform(1.6, 3.8), r.choice((19, 21, 23, 26)) + r.random(), r.uniform(12.5, 18))
    x = -72.0
    while x < 66:  # those that came first lie at the wall, the next lean on them
        w, h, d = size()
        with s.at(x + h / 2, 1.0 + d / 2, w / 2, yaw=r.uniform(-7, 7)):
            S._lying(b, 0, 0, -w / 2, 0, w, h, d, art=r.random() < 0.5)
        w2, h2, d2 = size()
        if r.random() < 0.8:
            with s.at(x + h / 2 + r.uniform(-5, 5), 3.0 + d2 / 2, w + 0.2, yaw=r.uniform(-24, 24)):
                S._lying(b, 0, 0, 0, 0, w2, h2, d2, art=r.random() < 0.6)
        w3, h3, d3 = size()
        if r.random() < 0.7:  # leans with one edge on the bank
            tip = math.degrees(math.asin(min(0.7, (w + w2) / d3)))
            with s.at(x + h / 2 + r.uniform(-4, 4), d + 1.0 + d3 / 2 * math.cos(math.radians(tip)), (w + w2) / 2 * 0.9 + 0.4, yaw=r.uniform(-9, 9), pitch=-tip):
                S._lying(b, 0, 0, 0, 0, w3, h3, d3, art=r.random() < 0.6)
        x += h + r.uniform(0.5, 4)
    for x, y in ((-60, 50), (-22, 44), (18, 54), (47, 42)):
        w, h, d = size()
        with s.at(x, y, 0, yaw=r.uniform(0, 360)):
            S._lying(b, 0, 0, 0, 0, w, h, d, art=True)
    return b.done(1024)


def crockery_drift(tex):
    """What stood on tables and in cupboards: plates, bowls, mugs, most of them in pieces."""
    s, r = Shape(1402), random.Random(1402)
    whole = [("plate", 0.7), ("mug", 0.4), ("bowl", 0.5)]
    tints = ((0.72, 0.71, 0.68), (0.70, 0.69, 0.64), (0.10, 0.20, 0.27), (0.45, 0.20, 0.10), (0.52, 0.55, 0.50))
    for n, (x, y) in enumerate(_places(r, 13, 9, 40)):
        what, first = r.choice(whole)[0], marks(s)
        if what == "plate":
            K.plate(s, 0, 0, 0, r.choice((13.5, 10.5)), "china", 16)
            turned(s, first, x, y, r.uniform(0.1, 0.6), 0, 0)
        elif what == "mug":
            K.mug(s, 0, 0, 0, tint=r.choice(tints), sides=11)
            turned(s, first, x, y, 4.3, r.choice((80, -95, 100, -70)), 90)
        else:
            K.bowl(s, 0, 0, 0, tint=r.choice(tints), sides=13)
            turned(s, first, x, y, 0.1, 0, 0)
    for x, y in _places(r, 74, 1.2, 58, 1.5):  # pieces of plates: curved, with a thick rim
        a, wide, r0, r1 = r.uniform(0, 6.28), r.uniform(0.35, 1.3), r.uniform(1.5, 7), r.uniform(9, 13.5)
        c = (x - (r0 + r1) / 2 * math.cos(a), y - (r0 + r1) / 2 * math.sin(a))
        ring = [(c[0] + r1 * math.cos(a + wide * (k / 4 - 0.5)), c[1] + r1 * math.sin(a + wide * (k / 4 - 0.5))) for k in range(5)]
        ring += [(c[0] + r0 * k_ * math.cos(a + wide * t), c[1] + r0 * k_ * math.sin(a + wide * t)) for t, k_ in ((0.5, 1.0), (0.1, r.uniform(0.7, 1.5)), (-0.5, 1.0))]
        if min(q[1] for q in ring) < 0.4:
            continue
        s.profile(ring, 0.05, r.uniform(0.5, 0.9), "china", "z", 0.1, 1, tint=(1, 1, 1) if r.random() < 0.65 else tuple(t * 1.3 for t in r.choice(tints)))
    for x, y in _places(r, 5, 3, 50, 1.2):
        r.choice((K.fork, K.knife, K.spoon))(s, x, y, 0.4, r.uniform(-60, 60) + 90)
    return s, K.things(), (1024, 512)


def office_drift(tex):
    """What stood on desks: folders, paper, a keyboard, mugs, pens, a tray."""
    s, r = Shape(1403), random.Random(1403)
    colours = ("#23405e", "#7c1d1a", "#1f1f21", "#3d5a3a", "#8a8d90")
    looks = {}
    for k, c in enumerate(colours):
        looks[f"folder{k}"] = Look(c, 0.55, vary=0.05, scratch=0.2, wear=0.15, wear_colour="#a09a90")
    looks.update(paper=Look("#cfccc2", 0.9, vary=0.05), rings=W.STEEL, black=Look("#17181a", 0.5), keys=Look("#26282b", 0.55), glaze=Look("#ffffff", 0.25, vary=0.04, dirt=0.25), pen=Look("#ffffff", 0.3))
    label = Look("#d8d5ca", 0.7)
    looks["label"] = label

    def folder(x, y, z, yaw, k, tip=0.0):
        """Lies on its side: 32 x 28.5 x 7.6 with its back towards +y."""
        first = marks(s)
        for a, b in ((0, 0.3), (7.3, 7.6)):
            s.box((-16, -14, a), (16, 14, b), f"folder{k}", 0.08)
        s.box((-16, 13.7, 0), (16, 14.2, 7.6), f"folder{k}", 0.1)
        s.box((-15.2, -13, 0.5), (14.6, 11, r.uniform(3.4, 6.6)), "paper", 0.2, turn=("z", r.uniform(-1.5, 1.5), (0, 0, 0)))
        s.box((-9, 14.15, 1.6), (6, 14.3, 6.0), "label", 0)
        s.lathe((11.4, 14.2, 3.8), [(1.5, 0), (1.2, 0.2), (1.2, -0.1), (0, -0.1)], "rings", 12, "y")
        turned(s, first, x, y, z, yaw, tip)

    x = -60.0
    n = 0
    while x < 62:
        folder(x, 15, 0, r.uniform(-6, 6), n % 5)
        if r.random() < 0.65:
            folder(x + r.uniform(-7, 7), 16 + r.uniform(0, 5), 7.7, r.uniform(-28, 28), (n * 3 + 1) % 5)
        x, n = x + r.uniform(33, 40), n + 1
    folder(-34, 45, 0.2, 63, 2)
    folder(41, 47, 0.2, 148, 0)
    first = marks(s)
    s.box((-22, -6.6, 0.2), (22, 6.6, 1.7), "black", 0.5, 2)
    for i in range(16):
        for j in range(5):
            s.box((-21 + i * 2.6, -5.6 + j * 2.25, 1.5), (-18.8 + i * 2.6, -3.7 + j * 2.25, 2.2), "keys", 0.2)
    turned(s, first, 2, 41, 0, -17, 0)
    for x, y in ((-12, 57), (62, 38)):
        first = marks(s)
        K.mug(s, 0, 0, 0, tint=((0.66, 0.65, 0.6), (0.12, 0.2, 0.26))[x > 0], sides=16)
        turned(s, first, x, y, 4.3, r.uniform(60, 120), 90)
    for x, y in _places(r, 16, 34, 66, 1.0):
        a = r.uniform(0, math.pi)
        s.rod((x - 7 * math.cos(a), y - 7 * math.sin(a), 0.45), (x + 7 * math.cos(a), y + 7 * math.sin(a), 0.45), 0.42, "pen", 8, 0.1, tint=r.choice(((0.02, 0.04, 0.2), (0.4, 0.02, 0.02), (0.02, 0.02, 0.02), (0.6, 0.35, 0.03))))
    for k in range(16):  # sheets, most of them half under the rest
        x, y, a = r.uniform(-66, 66), r.uniform(26, 58), r.uniform(-50, 50)
        first = marks(s)
        z = 0.03 + k * 0.035
        curl = r.uniform(0.2, 2.2)
        s.grid([[(-10.5 + 21 * i / 4, -14.8 + 29.6 * j / 5, z + curl * (abs(j / 5 - 0.5) * 2) ** 3 * (i / 4)) for i in range(5)] for j in range(6)], f"sheet{k % 3}", fit=(0, 10.5, -10.5, 1, 14.8, -14.8) if k % 2 else (0, -10.5, 10.5, 1, -14.8, 14.8))
        turned(s, first, x, y, 0, a, 0)
    for k in range(3):
        looks[f"sheet{k}"] = Look("#ffffff", 0.9, picture=W.art(f"slid_sheet{k}", W.page(70 + k, chart=k == 1)))
    return s, looks, (1024, 1024)


def papers_drift(tex):
    """Paper alone: it lay on every desk, and the draught took it the rest of the way."""
    s, r = Shape(1404), random.Random(1404)
    looks = {}
    for k in range(6):
        looks[f"sheet{k}"] = Look("#ffffff", 0.9, picture=W.art(f"slid_page{k}", W.page(90 + k, chart=k % 3 == 1, tone=("#deddd7", "#d8d4c6", "#dfe0dc")[k % 3])))
    spots = sorted(((x, y) for x, y in _places(r, 44, 12, 70, 1.5)), key=lambda p: -p[1])
    for k, (x, y) in enumerate(spots):
        first = marks(s)
        up = max(0.0, 26 - y) if r.random() < 0.6 else 0.0  # those at the wall stand up against it
        curl, z = r.uniform(0.3, 3.2), 0.04 + k * 0.05
        rows = []
        for j in range(8):
            t = j / 7
            rise = curl * (abs(t - 0.5) * 2) ** 3 + up * max(0.0, (0.5 - t) * 2) ** 1.7
            rows.append([(-10.5 + 21 * i / 4, -14.8 + 29.6 * t + (up * 0.35 * max(0.0, 0.5 - t)), z + rise + 0.5 * math.sin(i * 1.4 + k) * t) for i in range(5)])
        s.grid(rows, f"sheet{k % 6}", fit=(0, -10.5, 10.5, 1, -14.8, 14.8))
        turned(s, first, x, y + 3, 0, r.uniform(-24, 24) if up else r.uniform(-70, 70), 0)
    return s, looks, (1024, 512)


def pans_drift(tex):
    """What a kitchen lets go of: pots, pans, lids, tins and jars."""
    s, r = Shape(1405), random.Random(1405)
    first = marks(s)
    K.pot(s, 0, 0, 0, 12, 14, lid=False)
    turned(s, first, -56, 14.5, 12.2, 82, 90)
    first = marks(s)
    K.pan(s, 0, 0, 0, 13.5)
    turned(s, first, -20, 17, 0.1, 40, 0)
    first = marks(s)
    K.pan(s, 0, 0, 0, 10.5)
    turned(s, first, 24, 14, 1.0, 118, 0)
    first = marks(s)
    K.pot(s, 0, 0, 0, 9, 10, lid=False)
    turned(s, first, 58, 13, 9.3, -100, 90)
    first = marks(s)
    K.pot(s, 0, 0, 0, 10.5, 12)
    turned(s, first, 45, 38, 0, 20, 0)
    for n, (x, y) in enumerate(((-37, 6), (-31, 33), (4, 6), (8, 36), (39, 6), (-62, 38), (22, 45), (68, 30))):
        first = marks(s)
        K.tin(s, 0, 0, 0, cell=n % 6, sides=14)
        turned(s, first, x, y, 3.9, r.choice((90, -90, 70, -112)), 90)
    for n, (x, y) in enumerate(((-8, 33), (-48, 40), (60, 44))):
        first = marks(s)
        K.jar(s, 0, 0, 0, sides=14)
        turned(s, first, x, y, 4.5, r.uniform(50, 130), 90)
    for x, y in _places(r, 10, 24, 58, 1.0):
        r.choice((K.fork, K.knife, K.spoon))(s, x, y, 0.35, r.uniform(0, 180))
    return s, {**K.home_looks(tex), **K.things()}, (1024, 512)
