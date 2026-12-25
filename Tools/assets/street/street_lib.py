"""Shared tools of everything that stands outdoors: house fronts, tower skins, vehicles, rubble, street furniture.

Models are described in the coordinates of CityLayout.h: centimetres, x to the right as seen from the street, y towards the
street, z up. Large things (walls, kerbs, slabs) carry pictures that repeat, by the name of a surface from Poly Haven (CC0),
so many models share a few pictures and nothing but the mesh is stored in the repository. Small things may be baked with
props_lib.bake instead. Runs in Blender's Python (bpy 4.2 or later).

    kit = Kit("TenementBay", seed=3)
    kit.use("Brick", "red_brick_03", tile=203)              # one slot of the model: which picture, how many cm it covers
    kit.use("Lintel", "large_sandstone_blocks_01", tile=300, tint=(0.8, 0.75, 0.7))
    kit.plain("Frame", "#2b2f2c", rough=0.45)               # no picture, one colour
    kit.box((-100, 0, 0), (100, 12, 40), "Brick", bevel=0.4)
    kit.finish("fronts", title="Tenement bay", lods=[1.0, 0.4, 0.12])
"""
import fcntl
import hashlib
import json
import math
import os
import pathlib
import sys
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent)]
sys.dont_write_bytecode = True

import bpy  # first: it brings the others
import bmesh
import mathutils
import numpy
from PIL import Image

import props_lib as lib

ROOT = HERE.parents[2]
BUILT = ROOT / "Assets" / "Built"
DOWNLOADED = ROOT / "Assets" / "Downloaded"
MANIFESTS = ROOT / "Assets" / "manifest"
# One place for downloads, whatever working copy asks: PEAK_CACHE is shared between them.
CACHE = pathlib.Path(os.environ.get("PEAK_CACHE", ROOT / "Saved" / "StreetCache"))
SLOTS_OF_OURS = {"Glass", "Paint", "Room"}  # the game puts its own materials here: panes, car paint, a window with a room behind it


# ---------------------------------------------------------------- pictures

def _get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "asset-fetch/1.0"}), timeout=180) as answer:
        return answer.read()


def _kept(url, path):
    if not path.is_file():
        path.parent.mkdir(parents=True, exist_ok=True)
        data = _get(url)
        part = path.with_name(f"{path.name}.{os.getpid()}")
        part.write_bytes(data)
        part.replace(path)
    return path


def surface(name, size="2k"):
    """The pictures of a Poly Haven surface: role to an entry for the manifest's files. Kept on disk after the first time."""
    note = CACHE / "surfaces" / f"{name}_{size}.json"
    if note.is_file():
        found = json.loads(note.read_text(encoding="utf-8"))
    else:
        listed = json.loads(_get(f"https://api.polyhaven.com/files/{name}"))
        found = {}
        for role, key in (("color", "Diffuse"), ("normal", "nor_gl"), ("orm", "arm")):
            url = listed[key][size]["jpg"]["url"]
            path = _kept(url, CACHE / "surfaces" / name / url.rsplit("/", 1)[1])
            data = path.read_bytes()
            found[role] = {"path": f"Surfaces/{name}/{path.name}", "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data), "url": url}
        note.write_text(json.dumps(found), encoding="utf-8")
    return found


def on_disk(file):
    """Where a file of a manifest entry lies on this machine, for Blender."""
    if "url" not in file:
        return BUILT / file["path"]
    kept = CACHE / "surfaces" / file["path"].split("/", 1)[1]
    return kept if kept.is_file() else _kept(file["url"], CACHE / "downloads" / file["path"])


# ---------------------------------------------------------------- building

class Kit(lib.Shape):
    """Parts with repeating pictures. All parts of a node become one mesh with a slot for each material."""

    def __init__(self, name, seed=1):
        super().__init__(seed)
        lib.reset(int(os.environ.get("THREADS", "2")))
        self.name, self.slots, self.files = name, {}, {}

    def use(self, slot, picture, tile, size="2k", turn=False, **factors):
        """`tile` is how many cm the picture covers. `factors`: tint, roughness, metallic, occlusion, normal_strength."""
        self.slots[slot] = {"set": surface(picture, size), "name": picture, "tile": tile, "turn": turn, "factors": factors}
        return self

    def own(self, slot, folder_files, tile=0, **factors):
        """Pictures of our own in Assets/Built: {"color": path, "normal": path, "orm": path, "mask": path}."""
        made = {}
        for role, path in folder_files.items():
            data = pathlib.Path(path).read_bytes()
            made[role] = {"path": pathlib.Path(path).resolve().relative_to(BUILT.resolve()).as_posix(), "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
        self.slots[slot] = {"set": made, "name": "", "tile": tile, "turn": False, "factors": factors}
        return self

    def plain(self, slot, colour, rough=0.6, metal=0.0, glow=None):
        """One colour, '#rrggbb', without pictures."""
        factors = {"tint": [round(c, 4) for c in lib.rgb(colour)], "roughness": rough, "metallic": metal}
        if glow:
            factors["glow"] = list(glow)
        self.slots[slot] = {"set": {}, "name": "", "tile": 100, "turn": False, "factors": factors}
        return self

    def add(self, bm, material, tint=(1, 1, 1), grain="z", node="", edges=(), fit=None, smooth=True, turn=None, shift=None, uv=None):
        """Like Shape.add, but the texture coordinates are final: centimetres over the size of the picture. Bricks need no
        `shift`, their rows have to go on from one module to the next; wood, metal and stone blocks may take shift="random"."""
        if material not in self.slots and material not in SLOTS_OF_OURS:
            raise ValueError(f"{self.name}: the slot {material} was not declared with use, own or plain")
        slot = self.slots.get(material, {"tile": 0, "turn": False})
        if turn:
            bmesh.ops.transform(bm, matrix=turn, verts=bm.verts)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        layer = bm.loops.layers.uv.verify() if uv == "keep" else bm.loops.layers.uv.new("UVMap") if not bm.loops.layers.uv else bm.loops.layers.uv.active
        if shift == "random":
            shift = (self.random.random() * 7, self.random.random() * 7)
        shift, tile, along = shift or (0, 0), slot["tile"] or 100, "xyz".index(grain)
        for f in bm.faces:
            f.smooth = smooth
            if uv == "keep":
                continue
            n = [abs(x) for x in f.normal]
            flat = n.index(max(n))
            across = [a for a in range(3) if a != flat]
            v_axis = along if along != flat else across[1]
            u_axis = [a for a in across if a != v_axis][0]
            if slot["turn"]:
                u_axis, v_axis = v_axis, u_axis
            for l in f.loops:
                p = l.vert.co
                if fit:
                    l[layer].uv = ((p[fit[0]] - fit[1]) / (fit[2] - fit[1]), (p[fit[3]] - fit[4]) / (fit[5] - fit[4]))
                else:
                    l[layer].uv = (p[u_axis] / tile + shift[0], p[v_axis] / tile + shift[1])
        for v in bm.verts:
            v.co = lib.place(v.co)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)  # the turned y axis mirrors everything
        mesh = bpy.data.meshes.new("part")
        bm.to_mesh(mesh)
        bm.free()
        if mesh.uv_layers and mesh.uv_layers[0].name != "UVMap":
            mesh.uv_layers[0].name = "UVMap"
        o = bpy.data.objects.new("part", mesh)
        bpy.context.scene.collection.objects.link(o)
        mesh.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
        self.parts.setdefault(node, []).append(o)
        return o

    def take(self, objects, material=None, node=""):
        """Finished Blender objects, in Blender's axes and metres, with their own texture coordinates and materials."""
        for o in objects:
            if material:
                lib.one_material(o, material)
            if o.data.uv_layers and o.data.uv_layers[0].name != "UVMap":
                o.data.uv_layers[0].name = "UVMap"
            self.parts.setdefault(node, []).append(o)

    def finish(self, package, title=None, credit=None, lods=None, max_texture=2048, sharp=40, sources=None, extra=None):
        """Joins, writes Assets/Built/Street/<name>/<name>.glb and the entry in Assets/manifest/street_<package>.json."""
        out = []
        for node, parts in self.parts.items():
            for o in parts:  # joining keeps slots by material, so the same name must be the same material
                for s in o.material_slots:
                    if s.material and "." in s.material.name and s.material.name.split(".")[0] in self.slots:
                        s.material = bpy.data.materials[s.material.name.split(".")[0]]
            o = lib.join(parts, node or self.name)
            tidy(o)
            lib.weigh(o, sharp)
            out.append(o)
        used = {s.material.name for o in out for s in o.material_slots}
        files, materials, made_with = {}, {}, set()
        for slot in sorted(used & set(self.slots)):
            spec = self.slots[slot]
            materials[slot] = {**{role: f["path"] for role, f in spec["set"].items()}, **spec["factors"]}
            files.update({f["path"]: f for f in spec["set"].values()})
            if spec["name"]:
                made_with.add(spec["name"])
        credit = credit or {"title": title or self.name, "author": "Peak", "licence": "CC0-1.0", "source": f"Tools/assets/street/build_{package}.py",
                            "changes": "Made by us" + (f", with the CC0 textures {', '.join(sorted(made_with))} from polyhaven.com." if made_with else ".")}
        return write(self.name, package, out, materials, files, credit, lods, max_texture, sources, extra)


def tidy(o):
    """Puts equal materials into one slot and drops unused ones. A slot is a draw call."""
    names = [s.material.name if s.material else "" for s in o.material_slots]
    first = {}
    for i, n in enumerate(names):
        first.setdefault(n, i)
    index = numpy.empty(len(o.data.polygons), numpy.int32)
    o.data.polygons.foreach_get("material_index", index)
    index = numpy.array([first[n] for n in names] or [0], numpy.int32)[index]
    keep = sorted(set(index.tolist()))
    materials = [o.material_slots[i].material for i in keep] if names else []
    index = numpy.array([keep.index(i) for i in index], numpy.int32) if len(index) else index
    o.data.materials.clear()
    for m in materials:
        o.data.materials.append(m)
    o.data.polygons.foreach_set("material_index", index)


def rough_shares(shares, count, lo, hi):
    """Levels of detail for broken concrete, which there is a lot of. From afar 2000 triangles are enough for a heap and 300 for a lump."""
    most = (2000 if math.dist(lo, hi) > 200 else 300) / count
    return shares if len(shares) < 3 or most >= shares[2] else [1.0, min(shares[1], round(max(4 * most, 0.15), 3)), round(most, 4)]


def write(name, package, objects, materials, files, credit, lods=None, max_texture=2048, sources=None, extra=None):
    """The .glb and the manifest entry of finished objects. The first object is the whole, others are parts under their names."""
    main = lib.export(objects, BUILT / "Street" / name / f"{name}.glb")
    count = sum(lib.triangles(o) for o in objects)
    lo, hi = lib.bounds(objects)
    rel = main.relative_to(BUILT).as_posix()
    data = main.read_bytes()
    entry = {"id": f"Street/{name}", "kind": "static_mesh", **credit,
             "files": [{"path": rel, "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}] + [files[k] for k in sorted(files)], "main": rel}
    if len(objects) > 1:
        entry["parts"] = {o.name: o.name for o in objects[1:]}
    entry["materials"] = materials
    entry["place"] = {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0, 0, 0]}
    entry["lods"] = lods or ([1.0, 0.4, 0.12] if count > 6000 else [1.0, 0.45, 0.15] if count > 1500 else [1.0, 0.4] if count > 400 else [1.0])
    if name.startswith(("Rubble", "Torn")):
        entry["lods"] = rough_shares(entry["lods"], count, lo, hi)
    entry["max_texture"] = max_texture
    entry["triangles"] = count
    entry["box_cm"] = [[round(float(v), 1) for v in lo], [round(float(v), 1) for v in hi]]
    if sources:
        entry["sources"] = sources
    entry.update(extra or {})
    path = MANIFESTS / f"street_{package}.json"
    lock = CACHE / f"street_{package}.lock"
    lock.parent.mkdir(parents=True, exist_ok=True)
    with open(lock, "w") as held:  # several processes may build at once
        fcntl.flock(held, fcntl.LOCK_EX)
        known = {e["id"]: e for e in json.loads(path.read_text(encoding="utf-8"))} if path.is_file() else {}
        known[entry["id"]] = entry
        path.write_text(json.dumps([known[k] for k in sorted(known)], indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"{name}: {count} triangles, {len(data) / 1e6:.2f} MB, slots {sorted({s.material.name for o in objects for s in o.material_slots})}, box {entry['box_cm']}", flush=True)
    return entry


# ---------------------------------------------------------------- shapes that buildings need

def sweep(kit, outline, path, material, closed=False, up=(0, 0, 1), **more):
    """Runs a moulding along a path: `outline` is a list of (out, up) in cm, `path` points in cm; out is to the right of the way."""
    V = mathutils.Vector
    path, up = [V(p) for p in path], V(up)
    n = len(path)
    bm = bmesh.new()
    rows = []
    for i, p in enumerate(path):
        a = (p - path[i - 1]).normalized() if i or closed else None
        b = (path[(i + 1) % n] - p).normalized() if i < n - 1 or closed else None
        a, b = a or b, b or a
        side = (a.cross(up).normalized() + b.cross(up).normalized())
        side = side.normalized() / max(side.normalized().dot(a.cross(up).normalized()), 0.2)  # mitred
        rows.append([bm.verts.new(p + side * out + up * high) for out, high in outline])
    for i in range(n if closed else n - 1):
        a, b = rows[i], rows[(i + 1) % n]
        for k in range(len(outline) - 1):
            bm.faces.new((a[k], b[k], b[k + 1], a[k + 1]))
    if not closed and len(outline) > 2:
        for row in (rows[0], rows[-1]):
            try:
                bm.faces.new(row)
            except ValueError:
                pass
    return kit.add(bm, material, **more)


def wall(kit, lo, hi, holes, material, depth=20, reveal=None, y=0, **more):
    """A flat wall from lo=(x, z) to hi, front at `y`, with rectangular holes [(x0, z0, x1, z1)]. Each hole gets reveals of `depth`
    in the slot `reveal` (default the wall's own). Nothing is made behind it."""
    xs = sorted({lo[0], hi[0], *[h[0] for h in holes], *[h[2] for h in holes]})
    zs = sorted({lo[1], hi[1], *[h[1] for h in holes], *[h[3] for h in holes]})
    bm, points = bmesh.new(), {}
    at = lambda x, z: points.setdefault((x, z), None) or points.__setitem__((x, z), bm.verts.new((x, y, z))) or points[(x, z)]
    for x0, x1 in zip(xs, xs[1:]):
        for z0, z1 in zip(zs, zs[1:]):
            mx, mz = (x0 + x1) / 2, (z0 + z1) / 2
            if not any(h[0] < mx < h[2] and h[1] < mz < h[3] for h in holes):
                bm.faces.new((at(x0, z0), at(x1, z0), at(x1, z1), at(x0, z1)))
    _facing(bm, (0, 1, 0))
    made = [kit.add_facing(bm, material, **more) if hasattr(kit, "add_facing") else _add_open(kit, bm, material, **more)]
    for x0, z0, x1, z1 in holes:
        b = bmesh.new()
        c = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
        front, back = [b.verts.new((x, y, z)) for x, z in c], [b.verts.new((x, y - depth, z)) for x, z in c]
        for i in range(4):
            b.faces.new((front[i], front[(i + 1) % 4], back[(i + 1) % 4], back[i]))
        middle = mathutils.Vector(((x0 + x1) / 2, y - depth / 2, (z0 + z1) / 2))
        b.normal_update()
        for f in b.faces:
            if (middle - f.calc_center_median()).dot(f.normal) < 0:
                f.normal_flip()
        made.append(_add_open(kit, b, reveal or material, **more))
    return made


def _facing(bm, way):
    bm.normal_update()
    for f in bm.faces:
        if f.normal.dot(mathutils.Vector(way)) < 0:
            f.normal_flip()


def _add_open(kit, bm, material, **more):
    """Kit.add for sheets whose faces already look the right way: Blender would guess for open ones."""
    keep = bmesh.ops.recalc_face_normals
    marks = [f.normal.copy() for f in bm.faces]
    o = kit.add(bm, material, **more)
    want = [mathutils.Vector((n.x, -n.y, n.z)) for n in marks]
    o.data.update()
    wrong = [i for i, p in enumerate(o.data.polygons) if p.normal.dot(want[i]) < 0]
    if wrong:
        b = bmesh.new()
        b.from_mesh(o.data)
        b.faces.ensure_lookup_table()
        for i in wrong:
            b.faces[i].normal_flip()
        b.to_mesh(o.data)
        b.free()
    return o


# ---------------------------------------------------------------- seeing it

def show(entry, at=(0, 0, 0), yaw=0.0, scale=(1, 1, 1), tint=None, frame=None):
    """Puts a model from a manifest entry (or its id) into the scene with the materials of the manifest. `at` in cm, `yaw` in
    degrees as in the game (x turns towards y), or `frame` = (origin, X, Y, Z) as CityLayout has it."""
    if isinstance(entry, str):
        entry = next(e for m in sorted(MANIFESTS.glob("*.json")) for e in json.loads(m.read_text(encoding="utf-8")) if e["id"] == entry)
    known = [c for c in bpy.data.collections if c.name == entry["id"]]
    if known:
        holder = known[0]
    else:
        old = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=str(BUILT / entry["main"]))
        new = [o for o in bpy.data.objects if o not in old]
        holder = bpy.data.collections.new(entry["id"])
        for o in new:
            for c in list(o.users_collection):
                c.objects.unlink(o)
            holder.objects.link(o)
            if o.type == "MESH":
                for s in o.material_slots:
                    s.material = _look(entry, s.material.name.split(".")[0])
    o = bpy.data.objects.new(entry["id"], None)
    o.instance_type, o.instance_collection = "COLLECTION", holder
    if frame:
        p, X, Y, Z = frame
        flip = lambda v: (v[0], -v[1], v[2])
        m = mathutils.Matrix.Identity(4)
        for column, axis, k in ((0, X, scale[0]), (1, [-c for c in Y], scale[1]), (2, Z, scale[2])):
            for row, v in enumerate(flip(axis)):
                m[row][column] = v * k
        for row, v in enumerate(flip(p)):
            m[row][3] = v / 100
        o.matrix_world = m
    else:
        o.location = lib.place(at)
        o.rotation_euler = (0, 0, -math.radians(yaw))
        o.scale = scale
    if tint:
        o.color = (*tint, 1)
    bpy.context.scene.collection.objects.link(o)
    return o


def _look(entry, slot):
    key = f"{entry['id']}:{slot}"
    if key in bpy.data.materials:
        return bpy.data.materials[key]
    m = bpy.data.materials.new(key)
    m.use_nodes = True
    t, b = m.node_tree, m.node_tree.nodes["Principled BSDF"]
    link = t.links.new
    if slot not in entry.get("materials", {}):
        colour, rough, metal, through = {"Glass": ((0.02, 0.025, 0.025), 0.03, 0.0, 0.0), "Paint": ((0.25, 0.03, 0.03), 0.25, 0.0, 0.0),
                                         "Room": ((0.015, 0.018, 0.02), 0.04, 0.0, 0.0)}.get(slot, ((0.4, 0.4, 0.4), 0.6, 0.0, 0.0))
        b.inputs["Base Color"].default_value, b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value = (*colour, 1), rough, metal
        if slot == "Paint":
            b.inputs["Coat Weight"].default_value = 1.0
        return m
    look, files = entry["materials"][slot], {f["path"]: f for f in entry["files"]}

    def picture(role):
        n = t.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(str(on_disk(files[look[role]])), check_existing=True)
        n.image.colorspace_settings.name = "sRGB" if role in ("color", "emissive") else "Non-Color"
        return n

    tint = look.get("tint", (1, 1, 1))
    b.inputs["Base Color"].default_value = (*tint, 1)
    b.inputs["Roughness"].default_value = look.get("roughness", 0.7)
    b.inputs["Metallic"].default_value = look.get("metallic", 0.0)
    if "color" in look:
        i, mix = picture("color"), t.nodes.new("ShaderNodeMix")
        mix.data_type, mix.blend_type, mix.inputs[0].default_value = "RGBA", "MULTIPLY", 1.0
        link(i.outputs[0], mix.inputs[6])
        mix.inputs[7].default_value = (*tint, 1)
        link(mix.outputs[2], b.inputs["Base Color"])
        if look.get("mask") == "alpha":
            link(i.outputs[1], b.inputs["Alpha"])
    if "mask" in look and look["mask"] != "alpha":
        link(picture("mask").outputs[0], b.inputs["Alpha"])
    if "orm" in look:
        i, s = picture("orm"), t.nodes.new("ShaderNodeSeparateColor")
        link(i.outputs[0], s.inputs[0])
        for channel, socket, factor in ((1, "Roughness", look.get("roughness", 1.0)), (2, "Metallic", look.get("metallic", 1.0))):
            k = t.nodes.new("ShaderNodeMath")
            k.operation, k.use_clamp, k.inputs[1].default_value = "MULTIPLY", True, factor
            link(s.outputs[channel], k.inputs[0])
            link(k.outputs[0], b.inputs[socket])
    if "normal" in look:
        i, n = picture("normal"), t.nodes.new("ShaderNodeNormalMap")
        n.inputs["Strength"].default_value = look.get("normal_strength", 1.0)
        link(i.outputs[0], n.inputs["Color"])
        link(n.outputs[0], b.inputs["Normal"])
    if "glow" in look:
        b.inputs["Emission Color"].default_value, b.inputs["Emission Strength"].default_value = (*look["glow"], 1), 1.0
    return m


def studio(light="day", threads=None):
    """An empty scene with light: "day" is an overcast sky with a weak sun, "night" a dark blue sky for your own lamps."""
    s = lib.reset(threads or int(os.environ.get("THREADS", "2")))
    w = bpy.data.worlds.new("World")
    s.world, w.use_nodes = w, True
    back = w.node_tree.nodes["Background"]
    back.inputs[0].default_value, back.inputs[1].default_value = ((0.60, 0.66, 0.74, 1), 0.9) if light == "day" else ((0.10, 0.14, 0.22, 1), 0.10)
    if light == "day":
        sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
        sun.data.energy, sun.data.angle, sun.rotation_euler = 3.0, 0.03, (math.radians(48), 0, math.radians(-40))
        s.collection.objects.link(sun)
    s.view_settings.view_transform = "AgX"
    s.cycles.use_adaptive_sampling, s.cycles.use_denoising, s.cycles.max_bounces = True, True, 6
    return s


def lamp(at, power, colour=(1.0, 0.72, 0.42), radius=8, look=None, angle=None):
    """A lamp at `at` in cm; with `look` (a point) and `angle` a spotlight. `power` in watts of Blender, some 100 for a street lamp."""
    data = bpy.data.lights.new("Lamp", "SPOT" if angle else "POINT")
    data.energy, data.color, data.shadow_soft_size = power, colour, radius / 100
    o = bpy.data.objects.new("Lamp", data)
    o.location = lib.place(at)
    if angle:
        data.spot_size, data.spot_blend = math.radians(angle), 0.6
        o.rotation_euler = (lib.place(look) - o.location).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)
    return o


def ground(material="asphalt_02", tile=300, z=0, reach=6000, rough=1.0):
    entry = {"id": f"ground {material}", "materials": {"G": {"roughness": rough}}, "files": []}
    s = surface(material)
    entry["files"], entry["materials"]["G"] = list(s.values()), {**{r: f["path"] for r, f in s.items()}, "roughness": rough}
    mesh = bpy.data.meshes.new("Ground")
    e, k = reach / 100, reach / tile
    mesh.from_pydata([(-e, -e, z / 100), (e, -e, z / 100), (e, e, z / 100), (-e, e, z / 100)], [], [(0, 1, 2, 3)])
    uv = mesh.uv_layers.new(name="UVMap")
    for i, c in enumerate(((-k, -k), (k, -k), (k, k), (-k, k))):
        uv.data[i].uv = c
    mesh.materials.append(_look(entry, "G"))
    o = bpy.data.objects.new("Ground", mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def shoot(path, eye, look, fov=70, size=(1280, 720), samples=48, exposure=0.0):
    """Takes a picture: `eye` and `look` in cm, `fov` across in degrees. The game shows 90 across; the player's eye is 165 high."""
    s = bpy.context.scene
    cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    s.collection.objects.link(cam)
    s.camera = cam
    cam.data.angle, cam.data.clip_end = math.radians(fov), 2000
    cam.location = lib.place(eye)
    cam.rotation_euler = (lib.place(look) - cam.location).to_track_quat("-Z", "Y").to_euler()
    s.render.resolution_x, s.render.resolution_y = size
    s.cycles.samples, s.view_settings.exposure = samples, exposure
    s.render.filepath, s.render.image_settings.file_format = str(pathlib.Path(path).resolve()), "JPEG" if str(path).endswith("jpg") else "PNG"
    s.render.image_settings.quality = 92
    bpy.ops.render.render(write_still=True)
    return path


def beside(photo, picture, out, height=720):
    """A real photo and our picture side by side, the way they are judged."""
    pair = [Image.open(p).convert("RGB") for p in (photo, picture)]
    pair = [p.resize((round(p.width * height / p.height), height), Image.LANCZOS) for p in pair]
    sheet = Image.new("RGB", (sum(p.width for p in pair) + 12, height), "white")
    sheet.paste(pair[0], (0, 0))
    sheet.paste(pair[1], (pair[0].width + 12, 0))
    sheet.save(out, quality=90)
    return out
