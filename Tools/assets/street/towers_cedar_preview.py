"""Draws Cedar with its outside on, as Core/SkinCedar.h places it. The pictures come from Blender, not from the game.

    python Tools/assets/street/towers_cedar_preview.py out.jpg --wall 3 3 --eye 500 900 165 --at 500 0 500
    python Tools/assets/street/towers_cedar_preview.py out.jpg --rooms corner_wreck.json [--corner] --eye -1900 2600 151 --at -900 -400 900

--wall draws so many tiles beside each other and storeys above each other. --rooms draws the fallen tower room by room, as
Tools/collapse writes it, and with --corner all streets around it. Walls, floors and panes, which the game has as boxes, are drawn
plain; some rooms have light. Coordinates are those of the game: cm, x east, y south (towards the viewer of --wall), z up.
"""
import argparse
import collections
import hashlib
import json
import math
import os
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE)]
import rubble_preview as rubble  # noqa: E402  first: it brings Blender
import street_lib as s  # noqa: E402
import bpy  # noqa: E402
import numpy as np  # noqa: E402
import clay  # noqa: E402

SKINS = """#include "TowerSkin.h"
#include <cstdio>
using namespace PeakCore;
int main()
{
	std::vector<WallTile> walls;
	std::vector<DeckTile> decks;
	PlacedList out;
	double n[12];
	int state, left, right, storey, last, shaken;
	double seed;
	while (std::scanf("%lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %d %d %d %d %d %d %lf", n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6, n + 7, n + 8, n + 9, n + 10, n + 11, &state, &left, &right, &storey, &last, &shaken, &seed) == 19)
	{
		if (state >= 100) // a floor from above or below: left, right, storey and last are its open sides
		{
			DeckTile d;
			d.At = {{n[0], n[1], n[2]}, {n[3], n[4], n[5]}, {n[6], n[7], n[8]}, {n[9], n[10], n[11]}};
			d.Look = TowerLook::Cedar;
			d.Edge = {left != 0, right != 0, storey != 0, last != 0};
			d.Shaken = true;
			d.Seed = seed;
			if (state == 100) { decks.push_back(d); } else { TornBelow(d, out); }
			continue;
		}
		WallTile t;
		t.At = {{n[0], n[1], n[2]}, {n[3], n[4], n[5]}, {n[6], n[7], n[8]}, {n[9], n[10], n[11]}};
		t.Look = TowerLook::Cedar;
		t.Is = static_cast<WallTile::State>(state);
		t.Left = static_cast<WallTile::End>(left);
		t.Right = static_cast<WallTile::End>(right);
		t.Storey = storey;
		t.Last = last != 0;
		t.Shaken = shaken != 0;
		t.Seed = seed;
		walls.push_back(t);
	}
	DressTowers(walls, decks, out);
	for (const Placed& p : out)
	{
		std::printf("%s", p.Model);
		for (const Vec3& v : {p.At.Origin, p.At.X, p.At.Y, p.At.Z, p.Scale, p.Tint}) { std::printf(" %.5f %.5f %.5f", v.x, v.y, v.z); }
		std::printf("\\n");
	}
}
"""
WHOLE, OPEN, STUMP, TORN, BLIND, DOOR = range(6)
ABOVE, BELOW = 100, 101  # floors that lost the storey over or under them
DAMAGE = [(.42, .32, .24), (.10, .28, .42), (.02, .12, .48), (0, .03, .34), (0, 0, .14)]  # torn, stump, open: by storeys to the next break
GOES_ON, CORNER = 0, 1
PIERS = ((0, 20), (185, 215), (380, 400))


def dressed(tiles):
    """What the skin puts on these tiles: (frame of twelve numbers, state, left, right, storey, last, shaken, seed)."""
    text = "\n".join(" ".join(f"{v:.6f}" for v in np.ravel(t[0])) + " " + " ".join(str(int(v)) for v in t[1:7]) + f" {t[7]:.6f}" for t in tiles)
    core, seen = s.ROOT / "Source/Peak/Core", hashlib.sha256(SKINS.encode())
    for header in ("TowerSkin.h", "TowerWalls.h", "SkinAlder.h", "SkinBirch.h", "SkinCedar.h", "TowerTorn.h", "RubblePiles.h", "Frame.h", "Placed.h"):
        seen.update((core / header).read_bytes())
    program = s.CACHE / "programs" / seen.hexdigest()[:20]
    if not program.exists():
        program.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["g++", "-std=c++20", "-O1", "-Wall", "-Wextra", "-Wshadow", "-Wconversion", "-Werror", f"-I{core}", "-x", "c++", "-", "-o", str(program)], input=SKINS, text=True, check=True)
    return list(rubble.placements(subprocess.run([str(program)], input=text, check=True, capture_output=True, text=True).stdout))


def luck(*what):
    return int(hashlib.sha256(repr(what).encode()).hexdigest()[:8], 16) / 0xffffffff


def glass():
    """A pane from the seventies: bronze, one sees through it and the sky in it, more so at a flat angle."""
    m = bpy.data.materials.new("pane")
    m.use_nodes = True
    t = m.node_tree
    t.nodes.clear()
    out, mix, through, gloss, look, ramp = (t.nodes.new("ShaderNode" + n) for n in ("OutputMaterial", "MixShader", "BsdfTransparent", "BsdfGlossy", "LayerWeight", "MapRange"))
    through.inputs[0].default_value, gloss.inputs["Roughness"].default_value = (.42, .38, .33, 1), .015
    look.inputs[0].default_value = .28
    ramp.inputs[3].default_value, ramp.inputs[4].default_value = .10, .95
    t.links.new(look.outputs["Fresnel"], ramp.inputs[0])
    t.links.new(ramp.outputs[0], mix.inputs[0])
    t.links.new(through.outputs[0], mix.inputs[1])
    t.links.new(gloss.outputs[0], mix.inputs[2])
    t.links.new(mix.outputs[0], out.inputs[0])
    return m


def boxed(name, rows, colour, rough=.85, look=None):
    """Many boxes as one mesh. A row: frame (4 x 3), low, high in it."""
    if not rows:
        return
    corner = np.array([[x, y, z] for z in (0, 1) for y in (0, 1) for x in (0, 1)], float)
    sides = np.array([[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]])
    points, faces = [], []
    for f, low, high in rows:
        f, low, high = (np.asarray(v, float) for v in (f, low, high))
        faces += (sides + len(points) * 8).tolist()
        points.append(f[0] + (low + corner * (high - low)) @ f[1:])
    points = np.concatenate(points) * [.01, -.01, .01]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(), [], faces)
    if not look:
        look = bpy.data.materials.new(name)
        look.use_nodes = True
        b = look.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value, b.inputs["Roughness"].default_value = (*colour, 1), rough
    mesh.materials.append(look)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new(name, mesh))


def walls(tiles):
    """What the game builds behind the skin: parapets, piers, lintels and panes."""
    solid, panes = [], []
    for f, state, *_ in tiles:
        if state in (TORN, ABOVE, BELOW):
            continue
        solid.append((f, (0, -25, 0), (400, 0, 90)))
        if state != STUMP:
            solid += [(f, (a, -25, 90), (b, 0, 305)) for a, b in PIERS] + [(f, (0, -25, 305), (400, 0, 335))]
        if state == WHOLE:
            panes += [(f, (a, -8, 90), (b, -6, 305)) for a, b in ((20, 185), (215, 380))]
    boxed("walls", solid, (.42, .41, .39))
    boxed("panes", panes, None, look=glass())


def cedar(rows):
    """The tiles of the fallen tower, and its floors: every side of a room that was an outer wall before it fell."""
    whole, tiles, floors, cores = [np.array(r, float) for r in rows if r[3] > 300 and r[4] > 300], [], [], []
    parts = collections.defaultdict(list)
    for r in whole:
        parts[0 if r[11] > .995 else 1 if r[11] < .95 else 2].append(r)
    for part, rooms in parts.items():
        if part == 0:
            for r in rooms:
                floors.append((np.array([r[:3], r[6:9], np.cross(r[9:12], r[6:9]), r[9:12]]), (-400, -400, -205), (400, 400, -180)))
            continue
        X, Z = (np.mean([r[a:a + 3] for r in rooms], 0) for a in (6, 9))
        Z /= np.linalg.norm(Z)
        Y = np.cross(Z, X / np.linalg.norm(X))
        X = np.cross(Y, Z)
        local = np.array([[r[:3] @ X, r[:3] @ Y, r[:3] @ Z] for r in rooms]) / [800, 800, 360]
        spot = local - np.median(local - np.round(local - np.median(local, 0)), 0)
        cell = np.round(spot).astype(int)
        cell -= np.array([np.sort(np.unique(cell[:, a], return_counts=True)[0][np.unique(cell[:, a], return_counts=True)[1] > 6])[1 if a < 2 else 0] for a in range(3)])
        there_is = {tuple(c) for c in cell.tolist()}
        for r, (i, j, storey) in zip(rooms, cell):
            f = np.array([r[:3], r[6:9], np.cross(r[9:12], r[6:9]), r[9:12]])
            open_ = [(i + a, j + b, storey) not in there_is for a, b in ((1, 0), (0, 1), (-1, 0), (0, -1))]
            top = part == 2 and storey == max(c[2] for c in there_is)
            for gone_, state, up in (((i, j, storey - 1) not in there_is, BELOW, -180), ((i, j, storey + 1) not in there_is and not top, ABOVE, 180)):
                if gone_:
                    tiles.append((np.array([f[0] + f[3] * up, *f[1:]]), state, *open_, True, luck(part, i, j, storey, state)))
            highest = max(c[2] for c in there_is)
            away = storey if part == 2 else min(storey, highest - storey) if part == 1 else 0
            if (i, j, storey - 1) not in there_is or ((i, j, storey + 1) not in there_is and not top):
                away = 0
            floors.append((f, (-400, -400, -205), (400, 400, -180)))
            if i == j == 0:
                cores.append((f, (-395, -395, -180), (395, 395, 180)))
            for out, there, along in (((1, 0), i == 1, j), ((-1, 0), i == -1, j), ((0, 1), j == 1, i), ((0, -1), j == -1, i)):
                if not there:
                    continue
                y = f[1] * out[0] + f[2] * out[1]
                x = np.cross(y, f[3])
                for n in range(2):
                    origin = f[0] + y * 400 + x * (n * 400 - 400) - f[3] * 180
                    along_right = along * (1 if out in ((0, 1), (-1, 0)) else -1)
                    # Everything beside a break is broken, and that fades with the distance.
                    torn, stump, gone_ = DAMAGE[min(away, len(DAMAGE) - 1)]
                    roll = luck(part, i, j, storey, out, n, 1)
                    state = TORN if roll < torn else STUMP if roll < torn + stump else OPEN if roll < torn + stump + gone_ else WHOLE
                    tiles.append((np.array([origin, x, y, f[3]]), state, CORNER if along_right == -1 and n == 0 else GOES_ON, CORNER if along_right == 1 and n == 1 else GOES_ON,
                                  part * 14 - 12 + storey, False, False, luck(part, i, j, storey, out, n)))
    boxed("floors", floors, (.40, .39, .37))
    boxed("cores", cores, (.33, .32, .31))
    return tiles


def flat(across, up, state):
    """A piece of straight wall that begins 25 above the ground."""
    tiles = []
    for storey in range(up):
        for n in range(across):
            f = np.array([[n * 400, 0, 25 + storey * 360], [1, 0, 0], [0, 1, 0], [0, 0, 1]], float)
            tiles.append((f, state, GOES_ON, CORNER if n == across - 1 else GOES_ON, storey + 3, storey == up - 1, False, luck(n, storey)))
    g = np.array([[0, 0, 25], [1, 0, 0], [0, 1, 0], [0, 0, 1]], float)
    boxed("floors", [(g, (-20, -900, storey * 360 - 25), (across * 400, 0, storey * 360)) for storey in range(up + 1)], (.40, .39, .37))
    boxed("room", [(g, (-20, -905, 0), (across * 400, -900, up * 360)), (g, (-25, -900, 0), (-20, 0, up * 360)), (g, (across * 400 - 25, -900, 0), (across * 400, -.5, up * 360))], (.45, .43, .40))
    return tiles


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("out", type=pathlib.Path)
    a.add_argument("--wall", type=int, nargs=2)
    a.add_argument("--state", type=int, default=WHOLE)
    a.add_argument("--rooms", type=pathlib.Path)
    a.add_argument("--corner", action="store_true")
    a.add_argument("--reach", type=float, default=6500)
    a.add_argument("--eye", type=float, nargs=3, action="append", default=[])
    a.add_argument("--at", type=float, nargs=3, action="append", default=[])
    a.add_argument("--fov", type=float, default=70)
    a.add_argument("--size", type=int, nargs=2, default=(960, 540))
    a.add_argument("--samples", type=int, default=16)
    a.add_argument("--plain", action="store_true", help="without the pictures of the models")
    a.add_argument("--sun", type=float, nargs=2, default=(48, 52), help="where the sun stands: turned from the south towards the east, and from straight above, degrees")
    o = a.parse_args()
    entries = rubble.scene(flat=not o.corner)
    bpy.data.objects["Sun"].rotation_euler = (math.radians(o.sun[1]), 0, math.radians(o.sun[0]))
    tiles = flat(*o.wall, o.state) if o.wall else []
    if o.rooms:
        rooms = json.loads(o.rooms.read_text())["boxes"]
        tiles += cedar(rooms["wreck"])
        clay.mesh("standing", *clay.boxes(rooms["standing"]), clay.COLOURS["tower"])
        clay.mesh("standing windows", *clay.bands(rooms["standing"]), clay.COLOURS["window"])
    walls(tiles)
    everything = dressed(tiles)
    if o.corner:
        near = [(name, v) for name, v in rubble.placements(rubble.ran(rubble.CORNER)) if math.dist(v[0][:2], o.at[0][:2]) < o.reach + (max(v[1][:2]) if name[0] == "=" else 0)]
        for kind in {name for name, _ in near if name[0] == "="}:
            clay.mesh(kind[1:], *clay.boxes([[c for part in v for c in part] for name, v in near if name == kind]), clay.COLOURS[kind[1:]])
        everything += [each for each in near if each[0][0] != "="]
    missing = set()
    rubble.put(everything, entries, missing, not o.plain)
    print(len(tiles), "tiles,", len(everything), "models; no such model:", *sorted(m for m in missing if ":" not in m), flush=True)
    for number, eye in enumerate(o.eye):
        s.shoot(o.out if len(o.eye) == 1 else o.out.with_stem(f"{o.out.stem}-{number + 1}"), eye, o.at[min(number, len(o.at) - 1)], o.fov, tuple(o.size), o.samples)


if __name__ == "__main__":
    main()
