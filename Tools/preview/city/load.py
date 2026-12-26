"""Counts what the graphics card draws of the models in one view when Nanite is off, by kind of model.

    python3 Tools/preview/city/load.py s13_quiet_crossing_3
    python3 Tools/preview/city/load.py s16_street_2 --kinds 40 --level 0

PeakOutdoor.cpp cuts the city into cells. The processor leaves out a cell that lies outside the picture or behind walls, and
the card leaves out every place outside the picture and picks its level of detail. That is "million". "seen" is what would
be left if hidden places were skipped one by one. --tree counts as if the models stood in hierarchical instances: groups of
about 8192 corners, drawn as a whole or not at all, hidden ones too. The standard numbers are those of the level Low.
Shadows, boxes, people and lamps are not counted. Needs numpy and g++.
"""
import argparse
import hashlib
import json
import os
import pathlib
import subprocess
import sys
import tempfile

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(ROOT / "Tools" / "assets")]

import fetch  # noqa: E402
import glb  # noqa: E402

CACHE = pathlib.Path(os.environ.get("PEAK_PREVIEW_CACHE", pathlib.Path(tempfile.gettempdir()) / "peak_preview"))
CORNERS_PER_GROUP = 8192  # foliage.MinVertsToSplitNode
HEAVY_CELL, LIGHT_CELL, HEAVY_TRIANGLES = 1000.0, 3500.0, 2000  # the same as in PeakOutdoor.cpp


def scene_of(spot):
    core = ROOT / "Source" / "Peak" / "Core"
    seen = hashlib.sha256((HERE / "load.cpp").read_bytes())
    for header in sorted(core.rglob("*.h")):
        seen.update(header.read_bytes())
    CACHE.mkdir(parents=True, exist_ok=True)
    tool, file = (CACHE / f"load_{seen.hexdigest()[:16]}{end}" for end in ("", f"_{spot}.bin"))
    if not tool.exists():
        subprocess.run(["g++", "-std=c++20", "-O3", f"-I{core}", str(HERE / "load.cpp"), "-o", str(tool)], check=True)
    if not file.exists():
        subprocess.run([str(tool), str(file), spot], check=True)
    data, at = file.read_bytes(), 0

    def take(kind, count):
        nonlocal at
        values = np.frombuffer(data, kind, count, at)
        at += count * 4
        return values

    eye, ahead, right, above = take("<f4", 12).reshape(4, 3).astype(float)
    half = float(take("<f4", 1)[0])
    wide, tall = (int(v) for v in take("<i4", 2))
    depth = take("<f4", wide * tall).reshape(tall, wide)
    names = []
    for _ in range(int(take("<i4", 1)[0])):
        size = int(take("<i4", 1)[0])
        names.append(data[at:at + size].decode())
        at += size
    count, outdoors = (int(v) for v in take("<i4", 2))
    places = take("<f4", count * 13).reshape(count, 13).astype(float)
    return {"eye": eye, "axes": np.stack([right, above, ahead]), "half": half, "depth": depth, "names": names,
            "kind": places[:, 0].astype(int), "at": places[:, 1:4], "turn": places[:, 4:].reshape(-1, 3, 3), "outdoors": outdoors}


def models():
    """What peak_assets.py makes of every model: corners, triangles, materials, box and levels of detail."""
    file, kept = CACHE / "load_models.json", {}
    if file.exists():
        kept = json.loads(file.read_text(encoding="utf-8"))
    found = {}
    for entry in fetch.entries():
        if "main" not in entry or not entry["main"].endswith((".glb", ".gltf")):
            continue
        main = next(fetch.place_of(line) for line in entry["files"] if line["path"] == entry["main"])
        if not main.exists():
            continue
        mark = hashlib.sha256((json.dumps([entry.get("parts"), entry.get("place")]) + f"{main} {main.stat().st_mtime_ns} {main.stat().st_size}").encode()).hexdigest()
        if mark not in kept:
            pieces = glb.split(glb.Model(main), entry.get("parts"), entry.get("place"))
            kept[mark] = {part: {"triangles": piece.triangles, "corners": sum(len(out[0]) // 3 for out in piece.by_material.values()),
                                 "materials": len(piece.by_material), "box": piece.bounds_cm()} for part, piece in pieces.items()}
        for part, numbers in kept[mark].items():
            found[f"{entry['id']}:{part}" if part else entry["id"]] = dict(numbers, entry=entry)
    file.write_text(json.dumps(kept), encoding="utf-8")
    return found


def groups_of(points, size):
    """Halves the longest side until no group has more than size places, much as Unreal builds its tree."""
    done, open_ = [], [np.arange(len(points))]
    while open_:
        group = open_.pop()
        if len(group) <= size:
            done.append(group)
            continue
        spread = np.ptp(points[group], axis=0)
        order = group[np.argsort(points[group][:, int(spread.argmax())], kind="stable")]
        open_ += [order[:len(order) // 2], order[len(order) // 2:]]
    return done


def cells_of(points, size):
    """The places of one kind that stand in the same cube of the city."""
    _, which = np.unique(np.floor(points / size).astype(int), axis=0, return_inverse=True)
    which = which.ravel()
    return [np.flatnonzero(which == n) for n in range(which.max() + 1)]


def is_seen(scene, corners):
    """Whether the box of these corners reaches into the picture, and whether any of it lies before the walls."""
    local = (corners - scene["eye"]) @ scene["axes"].T
    tall, wide = scene["depth"].shape
    low = scene["half"] * tall / wide
    z = local[:, 2]
    if (z < 5).all():
        return False, False
    for side, reach in ((0, scene["half"]), (1, low)):
        if (local[:, side] > z * reach).all() or (local[:, side] < -z * reach).all():
            return False, False
    if (z < 20).any():
        return True, True
    x = (local[:, 0] / z / scene["half"] * 0.5 + 0.5) * wide
    y = (0.5 - local[:, 1] / z / low * 0.5) * tall
    part = scene["depth"][max(int(y.min()), 0):min(int(y.max()) + 1, tall), max(int(x.min()), 0):min(int(x.max()) + 1, wide)]
    return True, bool(part.size and part.max() > z.min() - 30.0)


def count(scene, known, options):
    rows = []
    for index, name in enumerate(scene["names"]):
        model = known.get(name)
        if not model:
            continue
        which = np.flatnonzero(scene["kind"] == index)
        low, high = (np.array(corner) for corner in model["box"])
        middle, radius = (low + high) / 2, float(np.linalg.norm(high - low) / 2)
        box = np.array([[(low, high)[a][0], (low, high)[b][1], (low, high)[c][2]] for a in (0, 1) for b in (0, 1) for c in (0, 1)])
        outdoors = which[0] < scene["outdoors"]
        sight = max(radius * options.sight, options.nearest) * options.view_distance
        entry = model["entry"]
        shares = entry.get("lods", [1.0]) if model["triangles"] > 300 else [1.0]
        sizes = entry.get("lod_sizes", (1.0, 0.25, 0.08, 0.03))[:len(shares)]
        # From which distance on each level is drawn
        tall, wide = scene["depth"].shape
        starts = [0.0] + [wide / tall / scene["half"] * radius / size / options.lod_scale for size in sizes[1:]]
        centres = scene["at"][which] + np.einsum("nij,i->nj", scene["turn"][which], middle)
        row = {"name": name, "radius": radius, "places": len(which), "full": model["triangles"], "levels": len(shares), "materials": model["materials"], "outdoors": outdoors,
               "triangles": 0, "seen": 0, "draws": 0, "seen_draws": 0, "shown": 0, "far": 0.0, "near": 0}
        for group in (groups_of(centres, min(max(CORNERS_PER_GROUP // max(model["corners"], 1), 1), 1024)) if options.tree else cells_of(centres, options.cell or (LIGHT_CELL if model["triangles"] < HEAVY_TRIANGLES else HEAVY_CELL))):
            places = which[group]
            corners = np.concatenate([box @ scene["turn"][p] + scene["at"][p] for p in places])
            low_, high_ = corners.min(0), corners.max(0)
            hull = np.array([[(low_, high_)[a][0], (low_, high_)[b][1], (low_, high_)[c][2]] for a in (0, 1) for b in (0, 1) for c in (0, 1)])
            nearest = float(np.linalg.norm(np.maximum(np.maximum(low_ - scene["eye"], scene["eye"] - high_), 0)))
            if nearest > sight:
                continue
            inside, seen = is_seen(scene, hull)
            if not inside:
                continue
            if options.tree:
                farthest = float(np.linalg.norm(np.maximum(np.abs(low_ - scene["eye"]), np.abs(high_ - scene["eye"]))))
                first = max(max(k for k, start in enumerate(starts) if start <= nearest), min(options.level, len(shares) - 1))
                last = max(first, max(k for k, start in enumerate(starts) if start <= farthest))
                triangles, draws, shown = sum(int(model["triangles"] * share) for share in shares[first:last + 1]) * len(places), model["materials"] * (last - first + 1), len(places)
                bare = triangles if seen else 0
            else:  # the card looks at every place by itself
                triangles, bare, shown = 0, 0, 0
                for n, p in enumerate(places):
                    away = float(np.linalg.norm(centres[group[n]] - scene["eye"]))
                    if away > sight:
                        continue
                    own = is_seen(scene, corners[n * 8:n * 8 + 8])
                    if not own[0]:
                        continue
                    level = max(max(k for k, start in enumerate(starts) if start <= away), min(options.level, len(shares) - 1))
                    shown += 1
                    triangles += int(model["triangles"] * shares[level]) if seen else 0
                    bare += int(model["triangles"] * shares[level]) if own[1] else 0
                draws = model["materials"] * len(shares) if seen else 0
            row["triangles"] += triangles
            row["draws"] += draws
            row["shown"] += shown
            row["seen"] += bare
            row["seen_draws"] += draws if seen else 0
        if row["triangles"]:
            rows.append(row)
    return rows


def main():
    say = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    say.add_argument("spot")
    say.add_argument("--kinds", type=int, default=30, help="how many lines")
    say.add_argument("--by", default="triangles", choices=("triangles", "seen", "draws"), help="what the lines are sorted by")
    say.add_argument("--lod-scale", type=float, default=2.0, help="r.StaticMeshLODDistanceScale")
    say.add_argument("--view-distance", type=float, default=0.8, help="r.ViewDistanceScale")
    say.add_argument("--level", type=int, default=0, help="the finest level of detail that is drawn")
    say.add_argument("--sight", type=float, default=480.0, help="SightPerRadius in PeakOutdoor.cpp")
    say.add_argument("--nearest", type=float, default=1500.0, help="NearestSight in PeakOutdoor.cpp")
    say.add_argument("--tree", action="store_true", help="as hierarchical instances, with whole groups at a time")
    say.add_argument("--cell", type=float, default=0.0, help="the sides of a cell, cm. Without it as in the game: small for models with many triangles, large for the others")
    options = say.parse_args()
    rows = count(scene_of(options.spot), models(), options)
    print(f"{options.spot}: in the picture {sum(r['triangles'] for r in rows) / 1e6:.2f} million triangles in {sum(r['draws'] for r in rows)} draws, "
          f"not hidden {sum(r['seen'] for r in rows) / 1e6:.2f} million in {sum(r['seen_draws'] for r in rows)}")
    for word, inside in (("outdoors", True), ("in rooms", False)):
        part = [r for r in rows if r["outdoors"] == inside]
        print(f"  {word}: {sum(r['triangles'] for r in part) / 1e6:.2f} million, {len(part)} kinds, not hidden {sum(r['seen'] for r in part) / 1e6:.2f} million")
    print(f"{'model':42}{'radius':>7}{'places':>7}{'shown':>7}{'full':>8}{'levels':>7}{'draws':>6}{'million':>9}{'seen':>7}")
    for r in sorted(rows, key=lambda r: -r[options.by])[:options.kinds]:
        print(f"{r['name']:42}{r['radius']:7.0f}{r['places']:7}{r['shown']:7}{r['full']:8}{r['levels']:7}{r['draws']:6}{r['triangles'] / 1e6:9.3f}{r['seen'] / 1e6:7.3f}")


if __name__ == "__main__":
    main()
