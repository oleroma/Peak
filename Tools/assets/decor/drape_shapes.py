"""Curtains in rooms that lean. For the set `drape`.

Centimetres, z up in the ROOM, the wall at y = 0, the rail 297 above the floor along x. What pulls is not -z but the way down in a room that
leans: `along` the rail towards +x, and `out` of the wall or into it. So the rings have slid to +x, the folds lean, and the hem swings free of the
wall, lies on it, or drags over the floor. The game mirrors them for walls where the way down is to the left. Blender's cloth lets them fall.
"""
import bpy
import numpy as np

from home_shapes import BLACK_STEEL, DRAPE, Soft, _quads, curtain_ring, creases, finer, settle, stop_box, waves
import home_shapes

HIGH = 297.0
home_shapes.RAIL = HIGH  # for the rings


def _fallen(seed, along, out, wide=46.0, cloth=132.0, long=290.0, folds=6, lost=(), reach=0.0, frames=70, tris=3600, soft=False):
    """`wide` of rail is what the rings still take, `lost` the rings (0 to `folds`) that gave way, `reach` how far the first one stayed behind.
    `soft`: heavier cloth in a few round folds, without the small crumples."""
    rough = 0.4 if soft else 1.0
    s = Soft(seed, False)
    r = np.random.default_rng(seed)
    cell = 3.6
    nx, ny = folds * 6 + 1, int(long / cell) + 1
    k = np.linspace(0, 1, nx)
    u, v = np.meshgrid(k * cloth, np.linspace(0, long, ny))
    at = np.concatenate([[0], np.cumsum(r.uniform(0.5, 1.5, folds))])
    at = at / at[-1] * wide - wide / 2
    at[0] -= reach
    rings = [n for n in range(folds + 1) if n not in lost]
    x = np.interp(k * folds, np.arange(folds + 1), at)
    full = 0.5 * np.sqrt(max((cloth / folds) ** 2 - (wide / folds) ** 2, 4.0)) * 0.55
    top = home_shapes.RAIL - 4.2
    way = np.array([along, out, -1.0]) / np.linalg.norm([along, out, -1.0])
    wave = np.sin(2 * np.pi * k * folds) * full * (0.8 + 0.2 * np.sin(k * 9 + seed))
    # It starts almost where it will hang, a little ragged, so that no two folds are alike.
    P = np.stack([np.broadcast_to(x, u.shape), home_shapes.OUT + wave + 1.6 * rough * waves(u.shape, 8, seed), top - v], -1)
    P[..., 0] += v * along * 0.95 + 1.5 * rough * waves(u.shape, 12, seed + 1)
    P[..., 1] = np.maximum(P[..., 1] + v * max(out, -0.02) * 0.95, 2.0 + 0.4 * np.sin(k * 50))
    pins = np.zeros(u.shape)
    for n in rings:
        i = n * 6
        pins[0, i] = 1
        P[0, i] = (at[n], home_shapes.OUT, top)
    floor = 0.0
    P[..., 2] = np.maximum(P[..., 2], floor + 1.2 + 0.3 * np.abs(waves(u.shape, 5, seed + 2)))
    scene = bpy.context.scene
    was = tuple(scene.gravity)
    scene.gravity = tuple(9.81 * way * (1, -1, 1))
    P = settle(P, _quads(ny, nx, True), rest=np.stack([u, 0 * u, -v], -1), frames=frames, pins=pins, gap=0.5, apart=0.6, bend=6.0 if soft else 0.9, damp=12, air=5.0, quality=6,
               solids=[stop_box((-400, -30, floor - 40), (400, 0.6, 330), 0), stop_box((-400, -30, floor - 30), (400, 400, floor + 0.2), 0)])
    scene.gravity = was
    s.cloth(finer(P, 1), np.stack([finer(u, 1), finer(v, 1)], -1), "drape", 0.5, tris, detail=1, shift=(0, 0),
            rough=lambda n: (0.04 if soft else 0.12) * creases(n, 46, seed, 0.25, stretch=2.5, turn=1.2) + 0.05 * waves(n, 18, seed + 1, stretch=2))
    for n in rings:
        curtain_ring(s, float(at[n]), home_shapes.OUT, top)
    return s, {"drape": DRAPE, "metal": BLACK_STEEL}, (1024, 1024)


STEEP, GENTLE = 0.30, 0.125


def slid_out_a(tex):
    return _fallen(701, STEEP, STEEP, long=300)


def slid_out_b(tex):
    return _fallen(702, STEEP, STEEP, wide=62, cloth=150, long=330, folds=7, lost=(1, 2), reach=34)


def slid_in_a(tex):
    return _fallen(703, STEEP, -STEEP, long=322, wide=52)


def slid_in_b(tex):
    return _fallen(704, STEEP, -STEEP, wide=74, cloth=150, long=300, folds=7, lost=(0, 1, 3), reach=0)


def lean_out(tex):
    return _fallen(705, GENTLE, GENTLE, wide=74, cloth=150, long=288, folds=5, soft=True)


def lean_out_torn(tex):
    return _fallen(708, GENTLE, GENTLE, wide=96, cloth=160, long=284, folds=6, lost=(0, 1, 2), frames=110, soft=True)


def lean_in(tex):
    return _fallen(706, GENTLE, -GENTLE, wide=80, cloth=150, long=296, folds=5, soft=True)


def lean_in_torn(tex):
    return _fallen(709, GENTLE, -GENTLE, wide=100, cloth=160, long=290, folds=6, lost=(0, 1, 2, 3), frames=110, soft=True)
