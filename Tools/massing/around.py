"""The streets and houses around towers that are still being shaped, as plain boxes.

    python3 -I Tools/massing/around.py plan.json city.json

plan.json, in centimetres, x east and y south:

    {"towers":  [{"name": "A", "base": [[x, y], ...], "height": 9700, "falls": false}, ...],
     "streets": [{"from": [x, y], "to": [x, y], "width": 2200, "pavement": 380, "both_ways": false, "traffic": 1.0}, ...],
     "ground":  [[x, y], ...],          what is built at all, convex. Left out: 160 m to each side of the towers
     "squares": [[x, y], ...],          nobody built on the blocks with these spots
     "fallen":  [[[x, y], ...], ...],   where a tower came down: no cars, lamps or trees
     "way_out": [[x, y], [x, y]]}       the road where the way ends, and the way to go

A width is from house front to house front, and a street that ends in the middle of another one leads into it.
{"layout": "corner", "towers": [...]} takes the streets of StreetPlan::TheCorner(), which the game uses, instead.

city.json: {"boxes": {kind: [[x, y, z, half_x, half_y, half_z, X.x, X.y, X.z, Z.x, Z.y, Z.z], ...]},
            "fronts": [[x, y, z, along.x, along.y, width, height, seed], ...]}
with the kinds house, pavement, kerb, road, paint, car, pane, light, lamp and rubble. x, y, z is the middle of a box. X and Z are its own axes, Y = Z x X.
"""
import hashlib
import json
import os
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
CORE = ROOT / "Source" / "Peak" / "Core"
CACHE = pathlib.Path(os.environ.get("PEAK_PREVIEW_CACHE", pathlib.Path(tempfile.gettempdir()) / "peak_preview"))


def tool():
    """The compiled around.cpp, built again when it or a header of Core has changed."""
    CACHE.mkdir(parents=True, exist_ok=True)
    source = ROOT / "Tools" / "massing" / "around.cpp"
    seen = hashlib.sha256()
    for path in (source, *sorted(CORE.glob("*.h"))):
        seen.update(path.name.encode())
        seen.update(path.read_bytes())
    program = CACHE / f"around_{seen.hexdigest()[:16]}"
    if not program.exists():
        partial = program.with_name(f"{program.name}_{os.getpid()}")
        subprocess.run(["g++", "-std=c++20", "-O2", f"-I{CORE}", str(source), "-o", str(partial)], check=True)
        partial.replace(program)
    return program


def flat(points):
    return " ".join(f"{x:.2f} {y:.2f}" for x, y in points)


def lines(plan):
    if "layout" in plan:
        north = plan["towers"][2]["base"] if len(plan.get("towers", [])) > 2 else []
        yield f"layout {plan['layout']} {flat(north)}"
        return
    corners = [corner for tower in plan["towers"] for corner in tower["base"]]
    low = [min(corner[axis] for corner in corners) - 16000 for axis in (0, 1)]
    high = [max(corner[axis] for corner in corners) + 16000 for axis in (0, 1)]
    around = [[low[0], low[1]], [low[0], high[1]], [high[0], high[1]], [high[0], low[1]]]
    yield f"ground {flat(plan.get('ground') or around)}"
    yield f"play {flat(plan.get('play') or around)}"
    for street in plan["streets"]:
        half = street["width"] / 2
        yield (f"street {flat([street['from'], street['to']])} {half} {street.get('pavement', min(half * 0.4, 480))} "
               f"{0 if street.get('both_ways') else 1} {street.get('traffic', 1.0)} {street.get('lamps', 550)}")
    for tower in plan["towers"]:
        yield f"tower {flat(tower['base'])}"
    for area in plan.get("fallen", []):
        yield f"fallen {flat(area)}"
    for spot in plan.get("squares", []):
        yield f"square {flat([spot])}"
    way = plan.get("way_out") or [[1e7, 1e7], [1e7 + 1, 1e7]]
    yield f"last {flat(way)}"


def build(plan):
    done = subprocess.run([str(tool())], input="\n".join(lines(plan)), capture_output=True, text=True, check=True)
    boxes, fronts = {}, []
    for line in done.stdout.splitlines():
        what, *numbers = line.split()
        if what == "front":
            fronts.append([float(number) for number in numbers[:-1]] + [int(numbers[-1])])
        elif what != "#":
            boxes.setdefault(what, []).append([float(number) for number in numbers])
    return {"boxes": boxes, "fronts": fronts, "towers": plan["towers"]}, done.stderr.strip()


def main():
    plan = json.loads(pathlib.Path(sys.argv[1]).read_text())
    city, summary = build(plan)
    pathlib.Path(sys.argv[2]).write_text(json.dumps(city, separators=(",", ":")))
    print(summary, {kind: len(rows) for kind, rows in city["boxes"].items()})


if __name__ == "__main__":
    main()
