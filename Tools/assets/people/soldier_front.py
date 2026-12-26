"""Writes Core/SoldierFront.h: where a stock can touch the soldier, as points on his vest, shoulders, upper arms and head, and the
stocks of the guns as half widths. StockRest.h keeps the two apart.

    python Tools/assets/people/soldier_front.py

Run it again when build_soldier.py has changed his shape or a gun with a stock has changed.
"""
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import weapon
from human import BONES
from pictures import ROOT, Model

GUNS = ["M4A1", "AKM", "MP5A3", "M870"]
NECK = -9.0  # cm along the gun: behind this is the stock, before it the hands

HEADER = """// Where a stock can touch the soldier: points on his vest, shoulders, upper arms and head at rest, and the stocks as half widths, a
// centimetre each way. Made by Tools/assets/people/soldier_front.py from the models themselves. StockRest.h uses it.
#pragma once

#include <cstdint>
#include <vector>

#include "Weapons.h"

namespace PeakCore
{
namespace SoldierFront
{
/** A point of the skin in the game's frame at rest, millimetres, on up to three of the PersonBones, shares of a hundred. */
struct Dot
{
	int16_t X, Y, Z;
	uint8_t Bone[3], Share[3];
};

/** Half widths in millimetres from the butt forwards, each row from below upwards. */
struct Stock
{
	double ButtX, LowZ;
	int Rows, Across;
	const uint8_t* Half;
};

inline const std::vector<Dot>& Body()
{
	static const std::vector<Dot> Dots = {
%s,
	};
	return Dots;
}

inline const std::vector<Dot>& Head()
{
	static const std::vector<Dot> Dots = {
%s,
	};
	return Dots;
}

/** Of a gun with a stock. */
inline Stock StockOf(WeaponId id)
{
%s	switch (id)
	{
	case WeaponId::AKM: return {%s, AKM};
	case WeaponId::MP5A3: return {%s, MP5A3};
	case WeaponId::M870: return {%s, M870};
	default: return {%s, M4A1};
	}
}
}
}
"""


def spread(corners, others, per_cm2, seed):
    """Points all over the triangles. corners is triangles x 3 x 3; others go along, such as the weights."""
    area = np.linalg.norm(np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]), axis=1) / 2
    which = np.repeat(np.arange(len(corners)), np.maximum((area * per_cm2).astype(int), 1))
    share = np.random.default_rng(seed).dirichlet((1, 1, 1), len(which))
    return [np.einsum("ij,ijk->ik", share, a[which]) for a in (corners, *others)]


def outermost(points, chosen, across, towards, keep):
    """Of the chosen points in each square centimetre across, those within keep of the outermost one."""
    i = np.flatnonzero(chosen)
    far = points[i] @ np.asarray(towards, float)
    cell = np.floor(points[i][:, across])
    _, cell = np.unique(cell, axis=0, return_inverse=True)
    top = np.full(cell.max() + 1, -np.inf)
    np.maximum.at(top, cell.ravel(), far)
    return i[far > top[cell.ravel()] - keep]


def thin(points, i, size):
    """One point in each cube of that size."""
    return i[np.unique(np.floor(points[i] / size), axis=0, return_index=True)[1]]


def soldier():
    points, weights = [], []
    for p, _, _, w, t in Model("SoldierOlive").sections.values():
        a, b = spread(p[t], [w[t]], 12, 3)
        points.append(a)
        weights.append(b)
    points, weights = np.concatenate(points), np.concatenate(weights)
    main = np.array(BONES)[weights.argmax(1)]
    x, y, z = points.T
    trunk = np.isin(main, ["Hips", "Torso", "Belly", "Spine1", "Spine2", "Spine3", "Neck", "LeftClavicle", "RightClavicle"]) & (z > 108) & (z < 156)
    head = main == "Head"
    arm = np.array(["UpperArm" in b for b in main])
    # Closer together where the butt lies.
    body = [thin(points, outermost(points, trunk & (z < 130), [1, 2], [1, 0, 0], 1), 1.6), thin(points, outermost(points, trunk & (z >= 130), [1, 2], [1, 0, 0], 1), 1.25),
            thin(points, outermost(points, trunk & (z > 132), [0, 1], [0, 0, 1], .8), 1.8), thin(points, np.flatnonzero(arm & (z > 118)), 2.2)]
    cheeks = [thin(points, outermost(points, head & (z < 172), [1, 2], [1, 0, 0], 1), 1.8), thin(points, outermost(points, head, [0, 1], [0, 0, -1], 1), 1.8),
              thin(points, np.flatnonzero(head & (z < 163) & (x > -4)), 1.3)]
    body, cheeks = np.unique(np.concatenate(body)), np.unique(np.concatenate(cheeks))
    return points, weights, body[(x[body] > -9) | arm[body]], cheeks[(x[cheeks] > -9) & (z[cheeks] < 172)]


def rows(points, weights, chosen):
    out = []
    for i in chosen:
        bones = np.argsort(-weights[i])[:3]
        share = np.round(weights[i][bones] / weights[i][bones].sum() * 100).astype(int)
        share[0] = 100 - share[1] - share[2]
        x, y, z = np.round(points[i] * 10).astype(int)
        out.append("{%d, %d, %d, {%d, %d, %d}, {%d, %d, %d}}" % (x, -y, z, *bones, *share))
    return ",\n".join("\t\t" + ", ".join(out[a:a + 4]) for a in range(0, len(out), 4))


def stock(name):
    """Butt, lowest row and the half widths. Holes, as in a skeleton stock, are closed."""
    corners = np.concatenate([p.reshape(-1, 3, 3) for p, _, _ in weapon.load(name, ROOT / "Assets")[0]])
    p, = spread(corners, [], 60, 1)
    p = p[p[:, 0] < NECK]
    butt, low = p[:, 0].min(), np.floor(p[:, 2].min())
    half = np.zeros((int(NECK - butt) + 1, int(p[:, 2].max() - low) + 1))
    np.maximum.at(half, (np.floor(p[:, 0] - butt).astype(int), np.floor(p[:, 2] - low).astype(int)), np.abs(p[:, 1]))
    for row in half:
        k = np.flatnonzero(row)
        if len(k):
            row[k[0]:k[-1] + 1] = np.interp(np.arange(k[0], k[-1] + 1), k, row[k])
    half = np.round(half * 10).astype(int)
    return f"{butt:.1f}, {low:.0f}, {half.shape[0]}, {half.shape[1]}", "".join("\t\t" + ", ".join(map(str, r)) + ",\n" for r in half)


def main():
    points, weights, body, cheeks = soldier()
    stocks = {g: stock(g) for g in GUNS}
    arrays = "".join(f"\tstatic constexpr uint8_t {g}[] = {{\n{stocks[g][1]}\t}};\n" for g in GUNS)
    text = HEADER % (rows(points, weights, body), rows(points, weights, cheeks), arrays, *(stocks[g][0] for g in ("AKM", "MP5A3", "M870", "M4A1")))
    (ROOT / "Source" / "Peak" / "Core" / "SoldierFront.h").write_text(text, encoding="utf-8", newline="\n")
    print(len(body), "points on his body,", len(cheeks), "on his head;", {g: stocks[g][0] for g in GUNS})


if __name__ == "__main__":
    main()
