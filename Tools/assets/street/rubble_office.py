"""What was above the ceilings and on the desks of an office and now lies in the rubble: a crushed air duct, a cable tray, a piece of
hung ceiling and sheets of paper. build_rubble.py builds them together with the rest.
"""
import numpy as np

import street_lib as s
import rubble_concrete as rc


def on_the_ground(kit):
    """Moves everything down until its lowest point is at z = 0."""
    parts = kit.parts[""]
    low = min(min(p.co.z for p in o.data.vertices) for o in parts)
    for o in parts:
        o.data.transform(s.mathutils.Matrix.Translation((0, 0, -low)))


def duct(name, seed, sheet, member, long=250.0, wide=62.0, high=40.0):
    """A rectangular air duct of sheet steel, pressed flat towards one end, with the angle frames that joined it to the next one."""
    r, k = np.random.default_rng(seed), s.Kit(name, seed)
    k.plain("Duct", "#8f9496", .42, .8)
    k.plain("Frame", "#6b6f71", .55, .7)
    around = []
    for (y0, z0), (y1, z1), n in (((-1, -1), (1, -1), 14), ((1, -1), (1, 1), 9), ((1, 1), (-1, 1), 14), ((-1, 1), (-1, -1), 9)):
        a = np.linspace(0, 1, n, endpoint=False)
        around.append(np.stack([y0 + (y1 - y0) * a, z0 + (z1 - z0) * a], -1))
    ring = np.concatenate(around + [[[-1.0, -1.0]]])

    def shape(t, y, z):
        """t: 0 to 1 along it, y and z: -1 to 1 across. Where it is flat its sides have folded outwards."""
        flat = np.clip(.12 + .72 * np.exp(-((t - .78) / .24) ** 2) + .1 * np.sin(t * 9), 0, .86)
        fold = flat * (1 - np.abs(z)) * np.sign(y) * (np.abs(y) > .98) * 11
        p = np.stack([(t - .5) * long, y * wide / 2 * (1 + .1 * flat) + fold + 16 * (t - .5) ** 2 * 4, z * high / 2 * (1 - flat)], -1)
        dents = rc.noise(np.stack([p[..., 0], p[..., 1], z * 20], -1), 46, seed, 3)
        p[..., 2] += dents * 4.5 * (1 - np.abs(y) ** 6) + (1 - flat) * high / 2 * -1 + t * 7
        return p

    t, w = np.meshgrid(np.linspace(0, 1, 46), np.arange(len(ring)), indexing="ij")
    sheet(k, shape(t, ring[w][..., 0], ring[w][..., 1]), .5, "Duct")
    for at in (.012, .5, .988):
        out = ring * [1.05, 1.08]
        member(k, shape(np.full(len(ring), at), out[:, 0], out[:, 1]), [1, 0, 0], [(-1.4, -1.6), (1.4, -1.6), (1.4, 1.6), (-1.4, 1.6)], "Frame")
    on_the_ground(k)
    return k.finish("rubble", sharp=40)


def tray(name, seed, member, long=300.0, wide=46.0):
    """A cable tray that came down: two rails with rungs, bent where it hit something, and its cables spilling out at the ends."""
    r, k = np.random.default_rng(seed), s.Kit(name, seed)
    k.plain("Tray", "#8a8e90", .45, .75)
    k.plain("Cable", "#141416", .6)
    k.plain("CableGrey", "#6f7174", .6)
    kink = .62

    def shape(p):
        x, y, z = np.moveaxis(np.asarray(p, float), -1, 0)
        t = x / long + .5
        up = 24 * np.clip(1 - np.abs(t - kink) / .42, 0, 1) ** 1.5
        turn = np.radians(26) * (t - .4)
        return np.stack([x, y * np.cos(turn) - z * np.sin(turn) + 12 * np.clip(t - kink, 0, 1) ** 1.3 * 4, z * np.cos(turn) + y * np.sin(turn) + up + 3], -1)

    x = np.linspace(-long / 2, long / 2, 44)
    for side in (-1, 1):
        member(k, shape(np.stack([x, np.full_like(x, side * wide / 2), 0 * x], -1)), [0, 0, 1], [(-.7, -1), (.7, -1), (.7, 7), (-.7, 7)], "Tray")
    for at in np.arange(-long / 2 + 14, long / 2 - 8, 28):
        y = np.linspace(-wide / 2, wide / 2, 5)
        member(k, shape(np.stack([np.full_like(y, at), y, 0 * y], -1)), [0, 0, 1], [(-1.6, -.6), (1.6, -.6), (1.6, .6), (-1.6, .6)], "Tray")
    for slot, count in (("Cable", 9), ("CableGrey", 6)):
        runs = []
        for _ in range(count):
            y0, y1 = r.uniform(-wide / 2 + 4, wide / 2 - 4, 2)
            t = np.linspace(-1, 1, 15)
            line = shape(np.stack([t * long * .5, y0 + (y1 - y0) * (t + 1) / 2 + r.normal(0, 1.5, 15), np.full(15, r.uniform(1, 4.5))], -1))
            for end in (0, -1):  # and on over the end, down to the ground and along it
                way = np.array([-1.0 if end == 0 else 1.0, r.normal(0, .5), -.25])
                run = rc.bend(line[end], way, r.uniform(25, 95), r, .5, .7, 8)[1:]
                run[:, 2] = np.maximum(run[:, 2], 1.0)
                line = np.concatenate([run[::-1], line]) if end == 0 else np.concatenate([line, run])
            runs.append(line)
        rc.bars(k, runs, [r.uniform(.6, 1.4) for _ in runs], slot, sides=7, every=5)
    on_the_ground(k)
    return k.finish("rubble", sharp=40)


def ceiling(name, seed, sheet, member, columns=5, rows=4, cell=60.0):
    """A piece of hung ceiling that fell as a whole and crumpled: its grid, the tiles that stayed in it, one lamp and the wires it hung on."""
    r, k = np.random.default_rng(seed), s.Kit(name, seed)
    k.plain("Grid", "#b9bbb8", .5, .3)
    k.plain("Tile", "#b4b2aa", .95)
    k.plain("Lamp", "#c9cbc9", .35, .2)
    X, Y = columns * cell / 2, rows * cell / 2

    def shape(p):
        x, y, z = np.moveaxis(np.asarray(p, float), -1, 0)
        u, v = x / X, y / Y
        crease = 17 * np.exp(-((u * .9 + v * .4 - .15) / .16) ** 2) + 9 * np.exp(-((u * .3 - v * .9 + .5) / .14) ** 2)
        corner = 24 * np.clip(-u * .8 + v * .7 - .6, 0, 2) ** 1.5
        return np.stack([x * (1 - .03 * np.abs(v)) + y * .06, y - 9 * np.clip(u, 0, 1) ** 2, z + crease + corner + 3.0 * np.sin(u * 4 + v * 3)], -1)

    def tee(a, b, n=22):
        t = np.linspace(0, 1, n)[:, None]
        member(k, shape(np.asarray(a, float) + (np.asarray(b, float) - np.asarray(a, float)) * t), [0, 0, 1], [(-1.2, 0), (1.2, 0), (1.2, .25), (.15, .25), (.15, 3.6), (-.15, 3.6), (-.15, .25), (-1.2, .25)], "Grid")

    for i in range(columns + 1):
        tee((-X + i * cell, -Y - r.uniform(0, 26), 0), (-X + i * cell, Y + r.uniform(0, 26), 0))
    for j in range(rows + 1):
        for i in range(columns):
            if r.random() < .88:
                tee((-X + i * cell, -Y + j * cell, 0), (-X + (i + 1) * cell, -Y + j * cell, 0), 7)
    lamp = (int(r.integers(1, columns - 1)), int(r.integers(1, rows - 1)))
    for i in range(columns):
        for j in range(rows):
            lit = (i, j) == lamp
            if not lit and r.random() > .55:
                continue
            lo, hi = np.array([-X + i * cell + 1, -Y + j * cell + 1]), np.array([-X + (i + 1) * cell - 1, -Y + (j + 1) * cell - 1])
            if not lit and r.random() < .35:  # broken in two
                hi[int(r.integers(2))] -= cell * r.uniform(.25, .6)
            a, b = np.meshgrid(np.linspace(lo[0], hi[0], 7), np.linspace(lo[1], hi[1], 7), indexing="ij")
            tilt = r.normal(0, .05, 2)
            sheet(k, shape(np.stack([a, b, 1.6 + (a - lo[0]) * tilt[0] + (b - lo[1]) * tilt[1]], -1)), 7.0 if lit else 1.6, "Lamp" if lit else "Tile")
    wires = [rc.bend(shape([-X + int(r.integers(0, columns + 1)) * cell, -Y + int(r.integers(0, rows + 1)) * cell, 3.5]), (r.normal(0, .5), r.normal(0, .5), 1), r.uniform(18, 50), r, .8, .9, 8) for _ in range(9)]
    rc.bars(k, wires, .18, "Grid", sides=5, every=4)
    on_the_ground(k)
    return k.finish("rubble", sharp=40)


def papers(name, seed, sheet, count=64, reach=190.0):
    """Sheets of paper that the air let down on the street, each a little curled."""
    r, k = np.random.default_rng(seed), s.Kit(name, seed)
    k.plain("Paper", "#cfcdc4", .9)
    k.plain("PaperOld", "#b3ab92", .9)
    for n in range(count):
        way, far = r.uniform(0, 2 * np.pi), reach * abs(r.normal(0, .5))
        a, b = np.meshgrid(np.linspace(-1, 1, 5), np.linspace(-1, 1, 5), indexing="ij")
        turn, curl = r.uniform(0, 2 * np.pi), r.uniform(0, 5) * (r.random() < .6)
        side = np.cos(turn * 3) * a + np.sin(turn * 3) * b
        z = .3 + .012 * n % .6 + curl * np.clip(side - .2, 0, 2) ** 2
        x, y = a * 10.5, b * 14.8
        sheet(k, np.stack([np.cos(way) * far + x * np.cos(turn) - y * np.sin(turn), np.sin(way) * far + x * np.sin(turn) + y * np.cos(turn), z], -1), .06, "Paper" if r.random() < .8 else "PaperOld")
    return k.finish("rubble", sharp=60)
