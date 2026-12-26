"""Builds the props: models we shape ourselves (props_shapes.py) and models by others brought to our size and budget.

    python Tools/assets/build_props.py              everything that is missing
    python Tools/assets/build_props.py Sofa Door    these again

Needs Python 3.11 with `pip install bpy pillow numpy` (Blender 4.2 or later as a module). Sources come from the addresses
in props_sources.json, each checked against its SHA-256, and are kept in Assets/Downloaded/PropSources, which git ignores.
Results go to Assets/Built/Props and to Assets/manifest/props.json. The box that a model fills is its
box_cm there. For a new one, add an entry with only "id" and "box_cm" and run this: many more shapes than the game uses
are ready below. Then name it in Source/Peak/Core/PropRig.h.
"""
import concurrent.futures
import hashlib
import json
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILT = ROOT / "Assets" / "Built"
CACHE = ROOT / "Assets" / "Downloaded" / "PropSources"
MANIFEST = ROOT / "Assets" / "manifest" / "props.json"
sys.path.insert(0, str(HERE))


def boxes():
    return {e["id"].partition("/")[2]: e["box_cm"] for e in json.loads(MANIFEST.read_text(encoding="utf-8"))}


BOXES = boxes()
SOURCES = json.loads((HERE / "props_sources.json").read_text(encoding="utf-8"))


def source(name):
    """Downloads a source where needed and returns its folder."""
    import fetch

    folder = CACHE / name
    for f in SOURCES[name]["files"]:
        path = folder / f["path"]
        if path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest() == f["sha256"]:
            continue
        problem = fetch.fetch({**f, "path": f"PropSources/{name}/{f['path']}"})
        if problem:
            raise SystemExit(problem)
    return folder


# ---------------------------------------------------------------- models made by others

# The steel and chrome of the sedan, without pictures: each material is a draw call.
BRIGHT = dict.fromkeys(("MetalStainlessSteelBrushedElongated005_2K", "MetalStainlessSteelBrushedElongated005_2K.001", "Metal_-_Chrome_-_Rough"), (0.45, 0.46, 0.47, 1.0))


# file: which file of the source. yaw: degrees that turn its front to where Props.h wants it. tris: the budget.
# rules: material name pattern -> what becomes of it: "keep" (its own textures), "flat" (one colour of the palette),
# "drop", or a part: "Glass", "Glow", "Tail". budget: share of triangles by material pattern, before the common reduction.
# size: largest side of the textures. glow: faces above this height (cm, after fitting) are the lampshade.
MODELS = {
    "Sofa": dict(source="sofa", file="model.glb", tris=6000, size=1024, title="Sofa"),
    "SofaLeather": dict(source="sofa_leather", file="model.glb", tris=6000, size=1024),
    "Armchair": dict(source="armchair", file="model.glb", tris=5000, size=1024),
    "Bed": dict(source="bed", file="model.glb", tris=4000, size=1024, extra="bedding"),
    "Nightstand": dict(source="nightstand", file="model.glb", tris=1500, size=512),
    "TableLamp": dict(source="table_lamp", file="model.glb", tris=1500, size=512, glow=24),
    "FloorLamp": dict(source="floor_lamp", file="model.glb", tris=2200, size=512, glow=132, cut=lambda c: 100 < c[2] < 130 and c[0] ** 2 + c[1] ** 2 > 5),
    "WallLamp": dict(source="wall_lamp", file="model.glb", tris=1500, size=512, glow="bright"),
    "CoffeeTable": dict(source="coffee_table", file="model.glb", tris=2500, size=1024),
    "DiningTable": dict(source="dining_table", file="model.glb", tris=3500, size=1024),
    "Chair": dict(source="chair", file="model.glb", yaw=90, tris=4000, size=1024),
    "OfficeDesk": dict(source="desk", file="model.glb", tris=3500, size=1024),
    "OfficeChair": dict(source="office_chair", file="model.glb", yaw=180, tris=6000, size=1024),
    "FoldingTable": dict(source="folding_table", file="model.glb", tris=3000, size=1024),
    "TvBench": dict(source="cabinet", file="modern_wooden_cabinet_1k.gltf", tris=5000, size=1024),
    "Picture": dict(source="picture", file="hanging_picture_frame_02_1k.gltf", tris=900, size=1024, rules={"glass": "drop"}),
    "CardboardBox": dict(source="cardboard", file="cardboard_box_01_1k.gltf", tris=1500, size=1024),
    "Crate": dict(source="crate", file="plastic_crate_02_1k.gltf", tris=2500, size=1024),
    "WineBottle": dict(source="wine", file="wine_bottles_01_1k.gltf", tris=1200, size=512, pick="bordeaux", rules={"wine_red|wine_clear": "drop", "glass": "flat"}, recolour={"wine_bottles_01_glass_orange": (0.008, 0.016, 0.007, 1.0)}, sheen=0.08),
    "CafeTable": dict(source="cafe", file="outdoor_table_chair_set_01_1k.gltf", tris=2300, size=512, pick="table$"),
    "CafeChair": dict(source="cafe", file="outdoor_table_chair_set_01_1k.gltf", yaw=-90, tris=3700, size=512, pick="chair_01$"),
    "Extinguisher": dict(source="extinguisher", file="korean_fire_extinguisher_01_1k.gltf", tris=2500, size=512, rules={"glass": "drop"}, body=lambda a, b: a[0] > -10 and b[0] < 10, stand=lambda a, b: b[2] < 20),
    "ServerRack": dict(source="rack", file="rack.glb", tris=8000, size=1024),
    "PoolTable": dict(source="pool", file="scene.gltf", tris=6000, size=1024, body=lambda a, b: True, stand=lambda a, b: a[2] > 118),  # its cue hangs in the air
    "Suitcase": dict(source="suitcase", file="scene.gltf", tris=4000, size=512, drop=r"^Sweep_2|^Cube_Mat", recolour={"Mat.1": (0.018, 0.026, 0.045, 1.0)},
                     finish=dict(tint=[1.6, 1.6, 1.6], roughness=5.0, tinted=True)),  # the plastic of the source is dark and as smooth as a mirror: in a dim room it is black,
    "Locker": dict(source="locker", file="sf_locker.gltf", tris=3500, size=1024),
    "CarSedan": dict(source="sedan", file="generic_sedan_car.glb", yaw=90, tris=20000, size=512, car=True),
    "CarSedanOpen": dict(source="sedan", file="generic_sedan_car.glb", yaw=90, tris=11000, size=512, car=True, recolour=BRIGHT, metal=1.0, sheen=0.3),
    "CarDoor": dict(source="sedan", file="generic_sedan_car.glb", yaw=90, tris=2000, size=512, car=True, recolour=BRIGHT, metal=1.0, sheen=0.3, share="CarSedanOpen"),
    "CarHatchback": dict(source="cars", file="scene.gltf", yaw=55, tris=9000, size=1024, car=True, pick=r"^Hatchback", silver=True),
    "CarBurnt": dict(source="cars", file="scene.gltf", yaw=55, tris=6000, size=1024, car=True, pick=r"^Hatchback", burnt=True),
    "CarSuv": dict(source="cars", file="scene.gltf", yaw=162, tris=9000, size=1024, car=True, pick=r"^SUV", recolour={"Wheel_6": (0.012, 0.012, 0.0125, 1.0)}, sheen=0.85),
    "Bus": dict(source="bus", file="scene.gltf", yaw=90, tris=9000, size=1024, car=True, drop="Shadow", about="BusWheel", recolour={"Roaz5236_IntDoors": (0.02, 0.02, 0.022, 1.0)}),
    "Van": dict(source="van", file="scene.gltf", yaw=90, tris=16000, size=1024, car=True),
}

SEDAN = {
    r"Car_Paint": "Paint", r"Glass_ext|Glass_-_Clear$": "Glass", r"Glass_-_Red|MetalStainless|Chrome": "flat", r"Clear_-_Bumps": "Glow",
    r"engine|suspension|car-bottom": "flat", r"": "auto",
}


def gltf_materials(path):
    """Factors and pictures of the materials, read from the file itself."""
    import io
    import struct

    from PIL import Image

    data, binary = path.read_bytes(), b""
    if data[:4] == b"glTF":
        n = struct.unpack("<I", data[12:16])[0]
        text = data[20 : 20 + n]
        binary = data[20 + n + 8 :]
    else:
        text = data
    g = json.loads(text)
    from urllib.parse import unquote

    def picture(info):
        if not info:
            return None
        image = g["images"][g["textures"][info["index"]]["source"]]
        if "uri" in image:
            f = path.parent / unquote(image["uri"])
            return Image.open(f) if f.is_file() else None
        v = g["bufferViews"][image["bufferView"]]
        return Image.open(io.BytesIO(binary[v.get("byteOffset", 0) :][: v["byteLength"]]))

    found = {}
    for i, m in enumerate(g.get("materials", [])):
        p = m.get("pbrMetallicRoughness", {})
        found[m.get("name", f"Material_{i}")] = dict(
            color=picture(p.get("baseColorTexture")), orm=picture(p.get("metallicRoughnessTexture")), normal=picture(m.get("normalTexture")), occlusion=picture(m.get("occlusionTexture")),
            base=p.get("baseColorFactor", [1, 1, 1, 1]), rough=p.get("roughnessFactor", 1.0), metal=p.get("metallicFactor", 1.0), alpha=m.get("alphaMode", "OPAQUE"))
    return found


def cells(folder, colours):
    """A palette: one cell of 16 pixels for each plain colour. Returns the pictures and where the cells are."""
    from PIL import Image

    side = 128
    a, b, n = Image.new("RGB", (side, side), "#808080"), Image.new("RGB", (side, side), (255, 128, 0)), Image.new("RGB", (side, side), (128, 128, 255))
    where = {}
    for i, (name, (base, rough, metal)) in enumerate(colours.items()):
        x, y = i % 8 * 16, i // 8 * 16
        srgb = tuple(round(255 * (c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055)) for c in base[:3])
        a.paste(srgb, (x, y, x + 16, y + 16))
        b.paste((255, round(rough * 255), round(metal * 255)), (x, y, x + 16, y + 16))
        where[name] = ((x + 8) / side, 1 - (y + 8) / side)
    folder.mkdir(parents=True, exist_ok=True)
    files = {}
    for kind, i in (("color", a), ("orm", b), ("normal", n)):
        files[kind] = folder / f"Palette_{kind}.png"
        i.save(files[kind], optimize=True)
    return files, where


def convert(name, how):
    """Returns the objects to export, their materials and the nodes that are parts."""
    import bpy
    import numpy
    from PIL import Image, ImageChops

    import props_lib as lib

    folder = source(how["source"])
    path = folder / how["file"]
    lib.reset()
    objects = lib.load(path)
    if how.get("pick"):
        wanted = [o for o in objects if re.search(how["pick"], o.name)]
        if name == "WineBottle":
            wanted = wanted[:1] or objects[:1]
        if not wanted:
            raise SystemExit(f"{name}: nothing matches among {[o.name for o in objects]}")
        if how.get("car"):  # its wheels are objects of their own: whatever stands where the body is
            (x0, y0, _), (x1, y1, _) = lib.bounds(wanted)
            middle = lambda o: sum(lib.bounds([o])) / 2
            wanted += [o for o in objects if o not in wanted and x0 < middle(o)[0] < x1 and y0 < middle(o)[1] < y1]
        for o in objects:
            if o not in wanted:
                bpy.data.objects.remove(o)
        objects = wanted
    if how.get("drop"):
        for o in [o for o in objects if re.search(how["drop"], o.name)]:
            objects.remove(o)
            bpy.data.objects.remove(o)
    looks = gltf_materials(path)
    for key, colour in how.get("recolour", {}).items():
        looks[key].update(base=colour, rough=how.get("sheen", 0.4), metal=how.get("metal", 0.0))
    lo, hi = BOXES[name]
    lib.turn(objects, how.get("yaw", 0))
    if how.get("about"):  # parts that the rig of the source would have turned
        lib.turn([o for o in objects if re.search(how["about"], o.name)], 180)
    if name in ("CarSedan", "CarSedanOpen", "CarDoor"):
        # The left front door: its skin, its window and the card inside. Left is -y in the layout.
        door = [o for o in objects if o.name in ("Object_35", "Object_37", "Object_39", "Object_41", "Object_43", "Object_45") and sum(lib.bounds([o])[k][1] for k in (0, 1)) < 0]
        assert len(door) == 3, [o.name for o in door]
        full = BOXES["CarSedanOpen"]
        fit_car(lib, objects, *full)
        print(f"  {name}: the closed door fills", [[round(float(v), 1) for v in c] for c in lib.bounds(door)])
        if name == "CarSedanOpen":
            for o in door:
                objects.remove(o)
                bpy.data.objects.remove(o)
        if name == "CarDoor":
            for o in list(objects):
                a, b = lib.bounds([o])
                near = a[0] > -75 and b[0] < 62 and b[1] < -55 and a[2] > 20 and o not in door
                if o not in door and not (near and b[0] - a[0] < 40):
                    objects.remove(o)
                    bpy.data.objects.remove(o)
            lib.turn(objects, 180)
            lib.fit(objects, lo, hi, among=door)
    elif how.get("car"):
        fit_car(lib, objects, lo, hi)
    elif how.get("body"):  # what the box is measured by; hoses may hang out of it, and it needs no stand
        lib.select(objects)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.separate(type="LOOSE")
        bpy.ops.object.mode_set(mode="OBJECT")
        objects = [o for o in bpy.context.selected_objects if o.type == "MESH" and o.data.polygons]
        for o in [o for o in objects if how["stand"](*lib.bounds([o]))]:
            objects.remove(o)
            bpy.data.objects.remove(o)
        lib.fit(objects, lo, hi, among=[o for o in objects if how["body"](*lib.bounds([o]))])
    else:
        stretch = lib.fit(objects, lo, hi)
        if max(stretch) / min(stretch) > 1.2:
            print(f"  {name}: stretched by {[round(k, 2) for k in stretch]}")

    rules = SEDAN if how["source"] == "sedan" else {**how.get("rules", {}), "": "auto"}
    colours, slots, nodes = {}, {}, {}
    plain = lambda n: re.sub(r"\.\d{3}$", "", n) if re.sub(r"\.\d{3}$", "", n) in looks and n not in looks else n
    owner = {}

    def rule_for(key):
        rule, look = next(v for k, v in rules.items() if re.search(k, key)), looks[key]
        return ("keep" if look["color"] else ("Glass" if look["base"][-1] < 0.95 and how.get("car") else "flat")) if rule == "auto" else rule

    # The palette holds every plain material of the file, so that models cut from one file share the pictures.
    for key, look in looks.items():
        rule = rule_for(key)
        if rule == "Paint":
            colours["Paint"] = ((1, 1, 1), 0.28, 0.0)
        elif rule not in ("keep", "drop"):
            colours[key] = (look["base"], max(0.08, look["rough"]), look["metal"])
    for o in list(objects):
        for m in o.data.materials:
            key = plain(m.name) if plain(m.name) in looks else next(iter(looks))
            owner[m.name] = (key, looks[key], rule_for(key))
    shared = BUILT / "Props" / how.get("share", name)
    materials = {}
    # Split by what becomes of each material, so that every slot of the result is one kind of thing.
    pieces = []
    for o in objects:
        lib.select([o])
        if len(o.data.materials) > 1:
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.separate(type="MATERIAL")
            bpy.ops.object.mode_set(mode="OBJECT")
        pieces += [p for p in bpy.context.selected_objects if p.type == "MESH"]
    groups = {}
    for o in pieces:
        if not o.data.materials or not o.data.polygons:
            continue
        used = o.data.materials[o.data.polygons[0].material_index].name
        key, look, rule = owner[used]
        if rule == "drop":
            continue
        slot = re.sub(r"\W+", "_", key) if rule == "keep" else ("Paint" if rule == "Paint" else ("Palette" if rule == "flat" else rule))
        if rule != "keep":
            o["cell"] = key if rule != "Paint" else "Paint"
        else:
            slots[slot] = look
        node = "Glass" if rule == "Glass" and name != "CarDoor" else rule if rule == "Glow" and not how.get("car") else ""  # windows of cars break
        groups.setdefault((node, slot), []).append(o)
    if any("cell" in o.keys() for g in groups.values() for o in g):
        files, where = cells(shared, colours)
    total = sum(lib.triangles(o) for g in groups.values() for o in g)
    out = {}
    for (node, slot), group in groups.items():
        for o in group:
            if "cell" in o.keys():
                if not o.data.uv_layers:
                    o.data.uv_layers.new(name="UVMap")
                uv = numpy.tile(numpy.array(where[o["cell"]], numpy.float32), len(o.data.loops))
                o.data.uv_layers[0].uv.foreach_set("vector", uv)
            while len(o.data.uv_layers) > 1:
                o.data.uv_layers.remove(o.data.uv_layers[1])
            o.data.uv_layers[0].name = "UVMap"
            lib.one_material(o, slot)
        o = lib.join(group, node or slot)
        m = bpy.data.materials.get(slot) or bpy.data.materials.new(slot)
        o.data.materials.clear()
        o.data.materials.append(m)
        before = lib.triangles(o)
        weight = 1.0
        if how["source"] == "sedan":
            weight = {"Paint": 1.4, "Glass": 1.2, "tire_low": 9, "Rubber": 9}.get(slot, 0.55)
        lib.slim(o, max(60, before / total * how["tris"] * weight if total > how["tris"] else before))
        out.setdefault(node, []).append(o)
        if slot == "Glow" and name == "CarSedanOpen":  # the lenses once more, a little in front, for a car whose lights are on
            lit = o.copy()
            lit.data = o.data.copy()
            bpy.context.scene.collection.objects.link(lit)
            for v in lit.data.vertices:
                v.co.x += 0.004
            out.setdefault("Lamps", []).append(lit)
    objects = [lib.join(g, node or name) for node, g in out.items()]
    if how.get("cut"):
        for o in split(lib, objects[0], how["cut"], "cut", name):
            objects[0].data.update()
            bpy.data.objects.remove(o)
    if how.get("glow") == "bright":  # the shade is what is white in the picture
        picture = next(iter(slots.values()))["color"].convert("L")

        def white(f):
            uv = objects[0].data.uv_layers[0].uv
            u, v = (sum(uv[i].vector[k] for i in f.loop_indices) / len(f.loop_indices) for k in (0, 1))
            return picture.getpixel((int(u % 1 * (picture.width - 1)), int((1 - v % 1) * (picture.height - 1)))) > 130

        objects += split(lib, objects[0], None, "Glow", name, white)
    elif how.get("glow"):
        objects += split(lib, objects[0], lambda c, h=how["glow"]: c[2] > h, "Glow", name)

    for slot, look in slots.items():
        base = "" if len(slots) == 1 else slot + "_"
        stem = f"{base}"
        colour = look["color"]
        colour = colour.convert("RGBA" if look["alpha"] != "OPAQUE" and colour.mode in ("RGBA", "LA", "P") else "RGB")
        tint = [min(1.0, c) for c in look["base"][:3]]
        if min(tint) < 0.98:
            k = [round(255 * c ** (1 / 2.2)) for c in tint]
            colour = Image.merge(colour.mode, [ImageChops.multiply(b, Image.new("L", b.size, k[i])) if i < 3 else b for i, b in enumerate(colour.split())])
        if how.get("silver"):  # its yellow is too loud for a street at night
            h, sat, v = colour.convert("HSV").split()
            loud = ImageChops.multiply(h.point(lambda x: 255 if 25 < x < 55 else 0), sat.point(lambda x: 255 if x > 60 else 0))
            colour = Image.composite(Image.merge("HSV", (h.point(lambda x: 150), sat.point(lambda x: 14), v.point(lambda x: round(x * 0.62)))).convert("RGB"), colour.convert("RGB"), loud)
        if how.get("burnt"):
            colour = charred(colour)
        entry = {"color": lib.save(colour, shared, f"{stem}color", 86, how["size"])}
        if look["alpha"] != "OPAQUE" and colour.mode == "RGBA":
            entry["mask"] = lib.save(colour.split()[3].convert("RGB"), shared, f"{stem}mask", 80, how["size"])
            entry["color"].unlink()
            entry["color"] = lib.save(spread(colour, how["size"]), shared, f"{stem}color", 86, how["size"])
        orm = look["orm"]
        size = min(how["size"], max(colour.size))
        if orm is None:
            flat = (255, round(255 * look["rough"]), round(255 * look["metal"]))
            orm = Image.new("RGB", (32, 32), flat)
        else:
            orm = orm.convert("RGB").resize((min(size, orm.width), min(size, orm.height)), Image.LANCZOS)
            r, g, b = orm.split()
            if look["rough"] < 0.99:
                g = g.point(lambda v: round(v * look["rough"]))
            if look["metal"] < 0.99:
                b = b.point(lambda v: round(v * look["metal"]))
            ao = look["occlusion"]
            r = ao.convert("RGB").split()[0].resize(orm.size, Image.LANCZOS) if ao else Image.new("L", orm.size, 255)
            orm = Image.merge("RGB", (r, g, b))
        entry["orm"] = lib.save(orm, shared, f"{stem}orm", 82, how["size"])
        normal = look["normal"]
        entry["normal"] = lib.save(normal.convert("RGB") if normal else Image.new("RGB", (32, 32), (128, 128, 255)), shared, f"{stem}normal", 86, how["size"])
        materials[slot] = entry
    if {s for _, s in groups} - set(slots):
        for slot in {s for _, s in groups} - set(slots):
            materials[slot] = files
    for entry in materials.values():
        entry.update(how.get("finish", {}))
    if how.get("extra"):
        import props_shapes

        shape, own, size = getattr(props_shapes, how["extra"])({})
        extra = lib.join(shape.parts[""], how["extra"])
        materials[how["extra"]] = lib.bake(extra, own, size, shared, how["extra"])
        extra.data.uv_layers[0].name = "UVMap"
        for o in objects:
            o.data.uv_layers[0].name = "UVMap"
        objects[0] = lib.join([objects[0], extra], name)
    return objects, materials


def charred(colour):
    """What fire leaves of a painted car: soot, bare steel that starts to rust, and grey ash."""
    import numpy as np
    from PIL import Image

    r = np.random.default_rng(4)
    w, h = colour.size
    noise = lambda n: np.asarray(Image.fromarray(r.integers(0, 256, (n, n), np.uint8)).resize((w, h), Image.BICUBIC), np.float32) / 255
    cloud = noise(7) * .4 + noise(30) * .2 + noise(120) * .2 + noise(500) * .2
    grain = noise(400)[..., None]
    old = np.asarray(colour.convert("L"), np.float32)[..., None] / 255
    step = lambda v, a, b: np.clip((v - a) / (b - a), 0, 1)[..., None]
    out = np.full((h, w, 3), (.075, .07, .067), np.float32)
    out += step(cloud, .48, .66) * (np.float32([.21, .135, .095]) - out)  # rust
    out += step(noise(9) * .5 + noise(60) * .2 + noise(400) * .3, .56, .78) * (np.float32([.27, .26, .25]) - out)  # ash
    out *= (.55 + .6 * old) * (.75 + .5 * grain)
    return Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8))


def spread(colour, size):
    """Lets the colour of leaves run out under the transparent part, so that no pale rim shows."""
    from PIL import Image, ImageFilter

    if max(colour.size) > size:
        colour = colour.resize((size, size), Image.LANCZOS)
    solid = colour.convert("RGB")
    alpha = colour.split()[3].point(lambda v: 255 if v > 100 else 0)
    for radius in (24, 8, 3):
        soft = Image.composite(solid, Image.new("RGB", solid.size), alpha).filter(ImageFilter.GaussianBlur(radius))
        weight = alpha.filter(ImageFilter.GaussianBlur(radius))
        import numpy

        a = numpy.asarray(soft, numpy.float32) / numpy.maximum(numpy.asarray(weight, numpy.float32)[..., None] / 255, 1e-3)
        solid = Image.composite(solid, Image.fromarray(a.clip(0, 255).astype(numpy.uint8)), alpha)
    return solid


def fit_car(lib, objects, lo, hi):
    """Mirrors stick out of the box, so the width is the width of the body below them."""
    import numpy

    a, b = lib.bounds(objects)
    points = []
    for o in objects:
        p = numpy.empty(len(o.data.vertices) * 3, numpy.float32)
        o.data.vertices.foreach_get("co", p)
        points.append(p.reshape(-1, 3) * (100, -100, 100))
    p = numpy.concatenate(points)
    body = p[p[:, 2] < a[2] + (b[2] - a[2]) * 0.5]
    a[1], b[1] = body[:, 1].min(), body[:, 1].max()
    import mathutils

    k = [(hi[i] - lo[i]) / (b[i] - a[i]) for i in range(3)]
    print("  car stretched by", [round(float(x), 3) for x in k])
    off = [lo[i] - a[i] * k[i] for i in range(3)]
    m = mathutils.Matrix(((k[0], 0, 0, off[0] / 100), (0, k[1], 0, -off[1] / 100), (0, 0, k[2], off[2] / 100), (0, 0, 0, 1)))
    for o in objects:
        o.data.transform(m)


def split(lib, o, wanted, node, name, by_face=None):
    """Moves the faces whose centre (layout, cm) is wanted to an object of their own. `by_face` gets the face itself."""
    import bpy

    lib.select([o])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.object.mode_set(mode="OBJECT")
    for f in o.data.polygons:
        c = f.center
        f.select = by_face(f) if by_face else bool(wanted((c.x * 100, -c.y * 100, c.z * 100)))
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.separate(type="SELECTED")
    bpy.ops.object.mode_set(mode="OBJECT")
    new = [p for p in bpy.context.selected_objects if p != o]
    for p in new:
        p.name = p.data.name = node
    return new


# ---------------------------------------------------------------- our own


WOODS = {"oak": "oak_veneer_01", "white_oak": "white_oak_veneer", "walnut": "walnut_veneer"}
MADE_WITH = {"Door": ["walnut"], "Bookcase": ["oak"], "BarCounter": ["walnut"], "RestaurantTable": ["oak"], "KitchenHob": ["white_oak"], "KitchenSink": ["white_oak"], "KitchenDrawers": ["white_oak", "oak"], "KitchenWall": ["white_oak"]}


def model(name):
    import bpy

    import props_lib as lib
    import props_shapes

    lib.reset()
    pictures = CACHE / f"Drawn-{name}"
    tex = props_shapes.draw_pictures(pictures)
    for key, folder in WOODS.items():
        tex[key] = next(source(folder).rglob("*diff*"))
    shape, looks, size = props_shapes.SHAPES[name](tex)
    out, materials = [], {}
    for node, parts in shape.parts.items():
        o = lib.join(parts, node or name)
        if node:
            o.data.uv_layers.remove(o.data.uv_layers["src"])
            lib.one_material(o, node)
            o.data.uv_layers.new(name="UVMap")
            lib.weigh(o)
        else:
            materials[name] = lib.bake(o, looks, size, BUILT / "Props" / name, name, dirt_reach=6 if name in ("PlaceSetting", "DeskComputer", "Candle") else 14, halve=name == "DoorJamb")
        out.append(o)
    return out, materials


# ---------------------------------------------------------------- manifest


# What may stick out of the box, in centimetres: mirrors, taps, handles, feet. Nobody hides behind these. The jamb reaches up into the head.
STICKS_OUT = {"KitchenSink": 34, "KitchenDrawers": 29, "KitchenWall": 3, "KitchenHob": 3, "DeskScreen": 14.5, "CarDoor": 18, "Fridge": 3, "SteelCupboard": 3, "Door": 1.5, "DoorJamb": 2, "CarSedan": 12, "CarSedanOpen": 12, "CarHatchback": 14, "CarSuv": 14, "CarBurnt": 14, "Van": 26, "Bus": 34, "StreetLamp": 4, "Plant": 3, "Extinguisher": 5}

# What the colour of a picture is multiplied with, linear. These two show oak as orange as a toy.
TINTS = {"Chair": [0.61, 0.83, 1.12], "Bookcase": [0.95, 1.1, 1.3]}


def build(name):
    import bpy

    import props_lib as lib

    objects, materials = convert(name, MODELS[name]) if name in MODELS else model(name)
    lo, hi = BOXES[name]
    a, b = lib.bounds(objects)
    over = max(max(lo[i] - a[i], b[i] - hi[i]) for i in range(3))
    under = max(max(a[i] - lo[i], hi[i] - b[i]) for i in range(3))
    allowed = STICKS_OUT.get(name, 1.5)
    note = "" if over <= allowed and under <= (5 if name == "Plant" else 3) else "   <-- DOES NOT FIT"
    main = lib.export(objects, BUILT / "Props" / name / f"{name}.glb")
    count = sum(lib.triangles(o) for o in objects)
    print(f"{name}: {count} triangles, {[round(float(x), 1) for x in a]} to {[round(float(x), 1) for x in b]}, box {lo} to {hi}{note}")
    rel = lambda p: p.relative_to(BUILT).as_posix()
    listed = [main] + sorted({p for m in materials.values() for p in m.values()})
    files = [{"path": rel(p), "sha256": hashlib.sha256(p.read_bytes()).hexdigest(), "bytes": p.stat().st_size} for p in listed]
    if name in MODELS:
        s = SOURCES[MODELS[name]["source"]]
        credit = {"title": s["title"], "author": s["author"], "licence": s["licence"], "source": s["source"], "changes": "Fitted to our size, fewer triangles, smaller textures, parts grouped by material."}
    else:
        used = [WOODS[w] for w in MADE_WITH.get(name, [])]
        credit = {"title": re.sub(r"(?<!^)([A-Z])", lambda m: " " + m[1].lower(), name), "author": "Off Kilter", "licence": "CC0-1.0", "source": "Tools/assets/props_shapes.py",
                  "changes": "Made by us" + (f", with the CC0 textures {', '.join(used)} from polyhaven.com." if used else ".")}
    entry = {"id": f"Props/{name}", "kind": "static_mesh", **credit, "files": files, "main": rel(main)}
    parts = {o.name: o.name for o in objects if o.name != name}
    if parts:
        entry["parts"] = parts
    slots = {s.material.name for o in objects for s in o.material_slots}
    entry["materials"] = {k: {n: rel(p) for n, p in m.items()} | ({"tint": TINTS[name]} if name in TINTS else {}) for k, m in sorted(materials.items()) if k in slots}
    entry["place"] = {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0, 0, 0]}
    entry["lods"] = [1.0, 0.4, 0.12] if count > 12000 else [1.0, 0.45, 0.15] if count > 2500 else [1.0, 0.4] if count > 700 else [1.0]
    entry["max_texture"] = 2048 if name not in MODELS else MODELS[name]["size"]
    entry["triangles"] = count
    entry["box_cm"] = [lo, hi]
    note = CACHE / "entries" / f"{name}.json"
    note.parent.mkdir(parents=True, exist_ok=True)
    note.write_text(json.dumps(entry, ensure_ascii=False), encoding="utf-8")


def write_manifest():
    known = {e["id"]: e for e in json.loads(MANIFEST.read_text(encoding="utf-8"))}
    for note in (CACHE / "entries").glob("*.json"):
        e = json.loads(note.read_text(encoding="utf-8"))
        known[e["id"]] = e
    order = {f"Props/{n}": i for i, n in enumerate(BOXES)}
    MANIFEST.parent.mkdir(parents=True, exist_ok=True)
    entries = sorted((e for e in known.values() if e["files"] and (e["id"] in order or e["id"].startswith("Props/Picture"))), key=lambda e: order.get(e["id"], len(order)))  # pictures: build_pictures.py
    MANIFEST.write_text(json.dumps(entries, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    listed = {f["path"] for e in entries for f in e["files"]}
    for path in (BUILT / "Props").rglob("*"):  # what an earlier version of a model left behind
        if path.is_file() and path.relative_to(BUILT).as_posix() not in listed:
            path.unlink()


if __name__ == "__main__":
    if sys.argv[1:2] == ["--one"]:
        build(sys.argv[2])
        sys.exit()
    names = sys.argv[1:] or [n for n in BOXES if not (BUILT / "Props" / n / f"{n}.glb").exists()]
    failed = []

    def run(name):  # one process each: Blender keeps everything it ever loaded
        r = subprocess.run([sys.executable, str(pathlib.Path(__file__).resolve()), "--one", name], capture_output=True, text=True)
        lines = [l for l in r.stdout.splitlines() if l.startswith((name, "  "))]
        print("\n".join(lines) if r.returncode == 0 else f"{name} FAILED\n{r.stdout[-1500:]}{r.stderr[-2500:]}", flush=True)
        return name if r.returncode else None

    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        failed = [n for n in pool.map(run, names) if n]
    write_manifest()
    size = sum(p.stat().st_size for p in (BUILT / "Props").rglob("*") if p.is_file())
    print(f"{len(names) - len(failed)} built, {len(failed)} failed, {size / 1e6:.1f} MB in Assets/Built/Props")
