"""Draws what Core/RubblePiles.h puts down, in plain colours: the shape is what counts here.

    python Tools/assets/street/rubble_preview.py out.jpg "Pile(foot, 800, 260, 1, out);" --eye 500 900 165 --at 0 0 100

The line of C++ is compiled with the header, so the picture shows what the game gets. `foot` is the world: cm, x east, y south
(towards the viewer), z up. Several lines may be given. Without --eye the camera stands at eye height before the whole; with several
--eye and --at there is a picture from each place (out-1.jpg, out-2.jpg).

    python Tools/assets/street/rubble_preview.py out.jpg "Skirt(...);" --city city.json --rooms rooms.json --eye -1900 1600 165 --at -600 -800 600

draws it among the streets and towers of Tools/massing (plain boxes). With --lumps what broke off the towers there is filled with rubble too.

    python Tools/assets/street/rubble_preview.py out.jpg --corner --rooms rooms.json --eye -1900 2600 151 --at -900 -400 300

draws the streets of StreetPlan::TheCorner() as the game lays them out, with all their models.
"""
import argparse
import hashlib
import math
import os
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "massing")]
import street_lib as s  # noqa: E402  first: it brings Blender
import bpy  # noqa: E402
import numpy as np  # noqa: E402
import mathutils  # noqa: E402
import json  # noqa: E402
import clay  # noqa: E402  Tools/massing: draws a city of plain boxes

DUMP = """#include "RubblePiles.h"
#include "StreetPlan.h"
#include <cstdio>
using namespace PeakCore;
int main()
{
	PlacedList out;
	[[maybe_unused]] const Frame foot;
	%s
	for (const Placed& each : out)
	{
		std::printf("%%s", each.Model);
		for (const Vec3& v : {each.At.Origin, each.At.X, each.At.Y, each.At.Z, each.Scale, each.Tint})
			std::printf(" %%.5f %%.5f %%.5f", v.x, v.y, v.z);
		std::printf("\\n");
	}
}
"""
CORNER = """#include "CityLayout.h"
#include <cstdio>
using namespace PeakCore;
int main()
{
	const CityLayout city(StreetPlan::TheCorner());
	const auto print = [](const char* name, std::initializer_list<Vec3> all) { std::printf("%s", name); for (const Vec3& v : all) { std::printf(" %.4f %.4f %.4f", v.x, v.y, v.z); } std::printf("\\n"); };
	for (const Block& b : city.Blocks)
	{
		if (b.Prop < 0)
		{
			print(b.Material == Surface::Asphalt ? "=road" : b.Material == Surface::White ? "=paint" : b.Material == Surface::WarmLight || b.Material == Surface::Light ? "=light" : b.Material == Surface::DarkConcrete ? "=house" : "=pavement", {b.Box.Origin, b.Half, b.Box.X, b.Box.Z});
		}
	}
	for (const Placed& p : city.Outdoor)
	{
		print(p.Model, {p.At.Origin, p.At.X, p.At.Y, p.At.Z, p.Scale, p.Tint});
	}
}
"""
PLAIN = {"Face": (.40, .40, .385), "Break": (.47, .455, .43), "Heap": (.40, .39, .375), "Bar": (.17, .075, .045), "Wall": (.52, .50, .44), "Tiles": (.44, .46, .45),
         "Deck": (.45, .47, .49), "Tin": (.45, .47, .49), "Carpet": (.10, .12, .16), "Cloth": (.32, .18, .11), "Wool": (.5, .38, .18)}


def ran(source):
    """What a program with the headers of Core prints. It is kept until it or a header changes."""
    core, seen = s.ROOT / "Source/Peak/Core", hashlib.sha256(source.encode())
    for header in sorted(core.glob("*.h")):
        seen.update(header.read_bytes())
    program = s.CACHE / "programs" / seen.hexdigest()[:20]
    if not program.exists():
        program.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["g++", "-std=c++20", "-O2", "-Wall", "-Wextra", "-Wshadow", "-Wconversion", "-Werror", f"-I{core}", "-x", "c++", "-", "-o", f"{program}.new"], input=source, text=True, check=True)
        pathlib.Path(f"{program}.new").replace(program)
    return subprocess.run([str(program)], check=True, capture_output=True, text=True).stdout


def placements(text):
    for line in text.splitlines():
        name, *n = line.split()
        n = list(map(float, n))
        yield name, [n[i:i + 3] for i in range(0, len(n), 3)]


def material(slot, look):
    """One even colour for each slot, whatever pictures it has. The tint of a place is the colour of its object."""
    key = f"plain {slot}" if slot in PLAIN else f"plain {slot} {look.get('tint')}"
    if key in bpy.data.materials:
        return bpy.data.materials[key]
    m = bpy.data.materials.new(key)
    m.use_nodes = True
    t, b = m.node_tree, m.node_tree.nodes["Principled BSDF"]
    colour = PLAIN.get(slot) or look.get("tint", (.03, .04, .04) if slot == "Glass" else (.4, .4, .4))
    info, mix = t.nodes.new("ShaderNodeObjectInfo"), t.nodes.new("ShaderNodeMix")
    mix.data_type, mix.blend_type, mix.inputs[0].default_value = "RGBA", "MULTIPLY", 1.0
    mix.inputs[6].default_value = (*colour, 1)
    t.links.new(info.outputs["Color"], mix.inputs[7])
    t.links.new(mix.outputs[2], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = .08 if slot == "Glass" else max(look.get("roughness", .85), .4)
    b.inputs["Metallic"].default_value = look.get("metallic", 0.0) if slot not in PLAIN else 0.0
    return m


def model(name, entry, pictures=False):
    """The meshes of a model in plain colours, or with its pictures. They are kept without those, because reading them takes longest."""
    file = (s.DOWNLOADED if entry.get("downloaded") else s.BUILT) / entry["main"]
    kept = s.CACHE / "plain" / f"{name.replace('/', '_')}-{int(file.stat().st_mtime * 10)}.blend"
    look = lambda slot: s._look(entry, slot) if pictures else material(slot, entry.get("materials", {}).get(slot, {}))
    if not kept.exists():
        old = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=str(file))
        parts = [o for o in bpy.data.objects if o not in old and o.type == "MESH"]
        for o in parts:
            o.data.transform(o.matrix_world)
            for number, slot in enumerate(o.material_slots):
                o.data["slot%d" % number] = re.sub(r"\.\d{3}$", "", slot.material.name)
                slot.material = None
        kept.parent.mkdir(parents=True, exist_ok=True)
        bpy.data.libraries.write(str(kept), {o.data for o in parts})
        for o in set(bpy.data.objects) - old:
            bpy.data.objects.remove(o)
    with bpy.data.libraries.load(str(kept)) as (there, here):
        here.meshes = there.meshes
    for data in here.meshes:
        for number in range(len(data.materials)):
            data.materials[number] = look(data["slot%d" % number])
    return here.meshes


def put(everything, entries, missing=None, pictures=False):
    """Places the models: one mesh each, however often it is used."""
    kept, lo, hi = {}, np.full(3, 1e9), np.full(3, -1e9)
    for name, (p, X, Y, Z, scale, tint) in everything:
        if name not in entries:
            if missing is not None:
                missing.add(name)
            continue
        if name not in kept:
            kept[name] = [(data, np.array([v.co for v in data.vertices])[::7]) for data in model(name, entries[name], pictures)]
        flip, m = (lambda v: (v[0], -v[1], v[2])), mathutils.Matrix.Identity(4)
        for column, axis, k in ((0, X, scale[0]), (1, [-c for c in Y], scale[1]), (2, Z, scale[2])):
            for row, v in enumerate(flip(axis)):
                m[row][column] = v * k
        for row, v in enumerate(flip(p)):
            m[row][3] = v / 100
        turn = np.array(m)
        for data, some in kept[name]:
            new = bpy.data.objects.new(name, data)
            new.matrix_world = m
            new.color = (*tint, 1)
            bpy.context.scene.collection.objects.link(new)
            points = some @ turn[:3, :3].T + turn[:3, 3]
            lo, hi = np.minimum(lo, points.min(0)), np.maximum(hi, points.max(0))
    return mathutils.Vector(lo), mathutils.Vector(hi)


def around(city, rooms):
    """Streets, houses and towers as plain boxes. Gives back the pieces that broke off the towers, for Fill."""
    broken = []
    for kind, rows in (city["boxes"] if city else {}).items():
        if kind != "rubble":
            points, faces = clay.boxes(rows)
            clay.mesh(kind, points, faces, clay.COLOURS[kind])
    if city and city["fronts"]:
        clay.mesh("windows", *clay.windows(city["fronts"]), clay.COLOURS["window"])
    for kind, rows in (rooms["boxes"] if rooms else {}).items():
        whole = [row for row in rows if row[3] > 300 and row[4] > 300]
        broken += [row for row in rows if row not in whole]
        clay.mesh(kind, *clay.boxes(whole), clay.COLOURS["tower" if kind == "standing" else "fallen"])
        clay.mesh(f"{kind} windows", *clay.bands(whole), clay.COLOURS["window"])
    return broken


def person(at, colour=(.10, .14, .20)):
    """Somebody 178 cm tall, for the size of things: a plain figure of round parts."""
    m = bpy.data.materials.new("person")
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*colour, 1)
    parts = [((0, 0, 167), (9, 10, 12)), ((0, 0, 126), (19, 11, 27)), ((0, 0, 99), (16, 11, 15)), ((-10, 0, 52), (8, 8, 50)), ((10, 0, 52), (8, 8, 50)), ((-24, 2, 114), (5.5, 6, 33)), ((24, 2, 114), (5.5, 6, 33)), ((-11, 6, 5), (6, 13, 5)), ((11, 6, 5), (6, 13, 5))]
    for c, r in parts:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, location=s.lib.place([a + b for a, b in zip(at, c)]))
        o = bpy.context.object
        o.scale = [q / 100 for q in r]
        o.data.materials.append(m)
        o.data.polygons.foreach_set("use_smooth", [True] * len(o.data.polygons))


def plain_ground(colour=(.13, .13, .135), z=0.0, reach=400):
    mesh = bpy.data.meshes.new("Ground")
    mesh.from_pydata([(-reach, -reach, z), (reach, -reach, z), (reach, reach, z), (-reach, reach, z)], [], [(0, 1, 2, 3)])
    m = bpy.data.materials.new("Ground")
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*colour, 1)
    m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .9
    mesh.materials.append(m)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("Ground", mesh))


def scene(flat=True):
    s.studio("day", int(os.environ.get("THREADS", "2")))
    sun = bpy.data.objects["Sun"]
    sun.data.energy, sun.rotation_euler = 4.0, (math.radians(52), 0, math.radians(48))
    bpy.context.scene.render.use_persistent_data = True
    if flat:
        plain_ground()
    return {e["id"]: e for m in sorted(s.MANIFESTS.glob("*.json")) for e in json.loads(m.read_text(encoding="utf-8")) if "main" in e}


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("out", type=pathlib.Path)
    a.add_argument("code", nargs="*")
    a.add_argument("--eye", type=float, nargs=3, action="append", default=[])
    a.add_argument("--at", type=float, nargs=3, action="append", default=[])
    a.add_argument("--fov", type=float, default=70)
    a.add_argument("--size", type=int, nargs=2, default=(960, 540))
    a.add_argument("--samples", type=int, default=20)
    a.add_argument("--person", type=float, nargs="+", action="append", default=[], help="somebody stands here: x y, or x y z")
    a.add_argument("--pictures", action="store_true", help="with the pictures of the models instead of plain colours")
    a.add_argument("--corner", action="store_true", help="the streets of StreetPlan::TheCorner() with all their models")
    a.add_argument("--reach", type=float, default=9000, help="how far from the first --at the corner is drawn, cm")
    a.add_argument("--city", type=pathlib.Path, help="streets and houses as Tools/massing/around.py writes them")
    a.add_argument("--rooms", type=pathlib.Path, help="towers room by room, as Tools/collapse writes them")
    a.add_argument("--lumps", action="store_true", help="also what broke off those towers, as filled boxes")
    o = a.parse_args()
    entries, missing = scene(flat=not o.city and not o.corner), set()
    broken = around(*(json.loads(f.read_text()) if f else None for f in (o.city, o.rooms)))
    fill = ["Fill({{%.1f,%.1f,%.1f},{%.4f,%.4f,%.4f},{%.4f,%.4f,%.4f},{%.4f,%.4f,%.4f}},{%.1f,%.1f,%.1f},%du,out);" % (
        *b[:3], *b[6:9], *np.cross(b[9:12], b[6:9]), *b[9:12], *b[3:6], number + 1) for number, b in enumerate(broken if o.lumps else [])]
    everything = list(placements(ran(DUMP % "\n\t".join(o.code + fill))))
    if o.corner:
        near = [(name, v) for name, v in placements(ran(CORNER)) if math.dist(v[0][:2], o.at[0][:2]) < o.reach + (max(v[1][:2]) if name[0] == "=" else 0)]
        for kind in {name for name, _ in near if name[0] == "="}:
            clay.mesh(kind[1:], *clay.boxes([[c for part in v for c in part] for name, v in near if name == kind]), clay.COLOURS[kind[1:]])
        everything += [each for each in near if each[0][0] != "="]
    print(len(everything), "models", flush=True)
    lo, hi = put(everything, entries, missing, o.pictures)
    if missing:
        print("no such model:", *sorted(missing))
    middle, wide = (lo + hi) / 2 * 100, (hi - lo).length * 100
    at = o.at or [(middle.x, -middle.y, max(middle.z * .9, 40))]
    eyes = o.eye or [(at[0][0] + wide * .25, at[0][1] + wide * .62, 165)]
    for spot in o.person:
        person((*spot, 0)[:3])
    for number, eye in enumerate(eyes):
        s.shoot(o.out if len(eyes) == 1 else o.out.with_stem(f"{o.out.stem}-{number + 1}"), eye, at[min(number, len(at) - 1)], o.fov, tuple(o.size), o.samples)
    print(f"box {[round(v * 100) for v in (lo.x, -hi.y, lo.z)]} to {[round(v * 100) for v in (hi.x, -lo.y, hi.z)]}")


if __name__ == "__main__":
    main()
