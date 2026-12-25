"""Models that rooms and streets are furnished with, each by its name and without a line of C++ of its own.

    python Tools/assets/decor/decor.py pin home polyhaven/sofa_03 [--texture 2k]     note where a model comes from
    python Tools/assets/decor/decor.py build home [Sofa Lamp]                        make what is missing, or these again
    python Tools/assets/decor/decor.py sheet home picture.jpg [Sofa Lamp] [--solid]  look at them
    python Tools/assets/decor/decor.py table                                         write Source/Peak/Core/DecorModels.h

`home` is a set: Tools/assets/decor/home.json lists its sources and models, home_shapes.py beside it holds the shapes we made
ourselves, and the results go to Assets/Built/Interior/<Name> and Assets/manifest/interior_home.json. README.md beside this file
explains the fields. Needs Python 3.11 with `pip install bpy pillow numpy`. Only the scans that begin with gso/ need Node as well.
"""
import argparse
import concurrent.futures
import csv
import gzip
import hashlib
import importlib
import json
import math
import os
import pathlib
import re
import subprocess
import sys
import urllib.parse
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
BUILT = ROOT / "Assets" / "Built"
DOWNLOADED = ROOT / "Assets" / "Downloaded"
MANIFESTS = ROOT / "Assets" / "manifest"
TABLE = ROOT / "Source" / "Peak" / "Core" / "DecorModels.h"
sys.path[:0] = [str(HERE), str(HERE.parent)]
sys.dont_write_bytecode = True
AGENT = "peak-asset-fetch/1.0"  # Poly Haven asks programs to name themselves
SURFACES = ("Concrete", "DarkConcrete", "Drywall", "Glass", "Steel", "Asphalt", "Wood", "Rubble", "Fabric", "White")
ANCHORS = ("middle", "back", "wall", "ceiling", "keep")
RULES = ("keep", "flat", "drop", "Glass")
FIELDS = {"from", "file", "shape", "yaw", "tilt", "size", "scale", "anchor", "tris", "texture", "pick", "drop", "materials", "solid", "sight", "shadow", "title", "pictures", "note", "smooth", "light"}


# ---------------------------------------------------------------- sources


def answer(url):
    request = urllib.request.Request(url, headers={"User-Agent": AGENT})
    with urllib.request.urlopen(request, timeout=180) as reply:
        return reply.read()


def set_file(name):
    return HERE / f"{name}.json"


def load_set(name):
    path = set_file(name)
    return json.loads(path.read_text(encoding="utf-8")) if path.is_file() else {"sources": {}, "models": {}}


def save_set(name, data):
    data["sources"] = dict(sorted(data["sources"].items()))
    set_file(name).write_text(json.dumps(data, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


def keep_file(key, path, url):
    """Downloads one file of a source and returns its entry for the manifest."""
    data = answer(url)
    entry = {"path": f"DecorSources/{key}/{path}", "url": url, "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
    target = DOWNLOADED / entry["path"]
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(data)
    return entry


def pin_polyhaven(key, texture):
    name = key.split("/")[1]
    about = json.loads(answer(f"https://api.polyhaven.com/info/{name}"))
    files = json.loads(answer(f"https://api.polyhaven.com/files/{name}"))
    found = {"title": about["name"], "author": ", ".join(about["authors"]) + " (Poly Haven)", "licence": "CC0-1.0", "source": f"https://polyhaven.com/a/{name}"}
    if "gltf" in files and about.get("type", 2) == 2:  # materials offer one too, on a ball
        main = files["gltf"][texture]["gltf"]
        wanted = {pathlib.PurePosixPath(urllib.parse.urlparse(main["url"]).path).name: main["url"], **{path: part["url"] for path, part in main["include"].items()}}
        for path, url in list(wanted.items()):  # one picture for occlusion, roughness and metal is what the game reads
            if "_rough_" in path:
                try:
                    answer(url.replace("_rough_", "_arm_"))
                    wanted[path.replace("_rough_", "_arm_")] = url.replace("_rough_", "_arm_")
                except OSError:
                    pass
        found["main"] = next(iter(wanted))
    else:  # a material
        wanted = {}
        for kind in ("Diffuse", "nor_gl", "arm", "Displacement"):
            if kind in files:
                part = files[kind][texture].get("jpg") or files[kind][texture]["png"]
                wanted[pathlib.PurePosixPath(urllib.parse.urlparse(part["url"]).path).name] = part["url"]
        found["main"] = next(iter(wanted))
    found["files"] = [keep_file(key, path, url) for path, url in wanted.items()]
    return found


def pin_abo(key, texture):
    name = key.split("/")[1]
    base = "https://amazon-berkeley-objects.s3.amazonaws.com"
    cache = DOWNLOADED / "DecorSources" / "abo-3dmodels.csv.gz"
    if not cache.is_file():
        cache.parent.mkdir(parents=True, exist_ok=True)
        cache.write_bytes(answer(f"{base}/3dmodels/metadata/3dmodels.csv.gz"))
    path = next(row["path"] for row in csv.DictReader(gzip.open(cache, "rt")) if row["3dmodel_id"] == name)
    return {"title": name, "author": "Amazon.com (Amazon Berkeley Objects)", "licence": "CC-BY-4.0", "source": f"{base}/index.html#{name}", "main": f"{name}.glb",
            "files": [keep_file(key, f"{name}.glb", f"{base}/3dmodels/original/{path}")]}


def pin_gso(key, texture):
    name = key.split("/")[1]
    base = "https://huggingface.co/datasets/codepawl/scanned-objects-glb"
    commit = json.loads(answer("https://huggingface.co/api/datasets/codepawl/scanned-objects-glb"))["sha"]
    return {"title": name.replace("_", " "), "author": "Google Research (Google Scanned Objects)", "licence": "CC-BY-4.0", "source": f"https://fuel.gazebosim.org/1.0/GoogleResearch/models/{name}", "main": f"{name}.glb",
            "files": [keep_file(key, f"{name}.glb", f"{base}/resolve/{commit}/objects/{name}/{name}.glb")]}


PINS = {"polyhaven": pin_polyhaven, "abo": pin_abo, "gso": pin_gso}


def pin(options):
    """Everything about a source that never changes again: files, sums, who made it, under which licence."""
    data = load_set(options.set)
    for key in options.keys:
        kind = key.split("/")[0]
        if options.url:
            if not (options.title and options.author and options.licence and options.source):
                raise SystemExit("--url needs --title, --author, --licence and --source too")
            files = [keep_file(key, pathlib.PurePosixPath(urllib.parse.unquote(urllib.parse.urlparse(url).path)).name, url) for url in options.url]
            data["sources"][key] = {"title": options.title, "author": options.author, "licence": options.licence, "source": options.source, "main": files[0]["path"].rsplit("/", 1)[1], "files": files}
        elif kind in PINS:
            data["sources"][key] = PINS[kind](key, options.texture)
            if options.title:
                data["sources"][key]["title"] = options.title
        else:
            raise SystemExit(f"{key}: begins with none of {', '.join(PINS)}, so it needs --url")
        size = sum(file["bytes"] for file in data["sources"][key]["files"])
        print(f"{key}: {data['sources'][key]['title']}, {data['sources'][key]['licence']}, {len(data['sources'][key]['files'])} files, {size / 1e6:.1f} MB")
    save_set(options.set, data)


def source(data, key):
    """The folder of a source, with all its files in it."""
    import fetch

    if key not in data["sources"]:
        raise SystemExit(f"{key} is not pinned yet")
    problems = [problem for problem in map(fetch.fetch, data["sources"][key]["files"]) if problem]
    if problems:
        raise SystemExit("\n".join(problems))
    folder = DOWNLOADED / "DecorSources" / key
    main = folder / data["sources"][key]["main"]
    if key.startswith("gso/"):  # packed in a way that Blender does not read
        plain = folder / "unpacked.glb"
        if not plain.is_file():
            subprocess.run(["node", str(HERE / "unpack.mjs"), str(main), str(plain)], check=True)
        main = plain
    return folder, main


def library():
    """props_lib.py, which only loads after Blender's module."""
    import bpy  # noqa: F401
    import props_lib

    return props_lib


# ---------------------------------------------------------------- models made by others


def read_materials(path):
    """What the file says about each material: factors, and pictures as paths or, from inside a .glb, as bytes."""
    import struct

    raw, binary = path.read_bytes(), b""
    if raw[:4] == b"glTF":
        n = struct.unpack("<I", raw[12:16])[0]
        document, binary = json.loads(raw[20 : 20 + n]), raw[20 + n + 8 :]
    else:
        document = json.loads(raw)

    def picture(info):
        if not info:
            return None
        texture = document["textures"][info["index"]]
        index = texture.get("source", texture.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))
        image = document["images"][index]
        if "uri" in image:
            return path.parent / urllib.parse.unquote(image["uri"])
        view = document["bufferViews"][image["bufferView"]]
        return binary[view.get("byteOffset", 0) :][: view["byteLength"]]

    found = {}
    for index, material in enumerate(document.get("materials", [])):
        p = material.get("pbrMetallicRoughness", {})
        more = material.get("extensions", {})
        old = more.get("KHR_materials_pbrSpecularGlossiness", {})  # only its colour is of use
        found[material.get("name", f"Material_{index}")] = {
            "color": picture(p.get("baseColorTexture") or old.get("diffuseTexture")), "orm": picture(p.get("metallicRoughnessTexture")), "normal": picture(material.get("normalTexture")),
            "occlusion": picture(material.get("occlusionTexture")), "base": p.get("baseColorFactor", old.get("diffuseFactor", [1, 1, 1, 1])), "rough": p.get("roughnessFactor", 1.0),
            "metal": p.get("metallicFactor", 0.0 if old else 1.0), "alpha": material.get("alphaMode", "OPAQUE"), "see_through": "KHR_materials_transmission" in more}
    return found


def opened(picture):
    import io

    from PIL import Image

    return Image.open(picture if isinstance(picture, pathlib.Path) else io.BytesIO(picture))


def rule_for(name, look, rules):
    """What becomes of a material: a word of RULES, or a dictionary with `slot` and the numbers that the importer knows."""
    for pattern, rule in rules.items():
        if re.search(pattern, name):
            return rule
    if look["color"]:
        return "keep"
    return "Glass" if look["see_through"] or look["base"][-1] < 0.9 else "flat"


def palette(folder, colours):
    """Plain colours share one small picture, because every material is a draw call."""
    from PIL import Image

    side = 128
    pictures = {"color": Image.new("RGB", (side, side), "#808080"), "orm": Image.new("RGB", (side, side), (255, 128, 0)), "normal": Image.new("RGB", (side, side), (128, 128, 255))}
    where = {}
    for i, (name, (base, rough, metal)) in enumerate(colours.items()):
        x, y = i % 8 * 16, i // 8 * 16
        srgb = tuple(round(255 * (c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055)) for c in base[:3])
        pictures["color"].paste(srgb, (x, y, x + 16, y + 16))
        pictures["orm"].paste((255, round(rough * 255), round(metal * 255)), (x, y, x + 16, y + 16))
        where[name] = ((x + 8) / side, 1 - (y + 8) / side)
    folder.mkdir(parents=True, exist_ok=True)
    files = {}
    for kind, picture in pictures.items():
        files[kind] = folder / f"Palette_{kind}.png"
        picture.save(files[kind])
    return files, where


def pictures_for(lib, key, look, folder, stem, most, pinned):
    """The three pictures of one material. Those of the source that need no change keep their address and are not stored again."""
    from PIL import Image, ImageChops

    def as_it_is(picture):
        if not isinstance(picture, pathlib.Path) or picture.suffix.lower() not in (".jpg", ".jpeg"):
            return None
        path = picture.resolve().relative_to(DOWNLOADED.resolve()).as_posix()
        return pinned[path] if path in pinned and max(opened(picture).size) <= most else None

    entry = {}
    tint = [min(1.0, c) for c in look["base"][:3]]
    solid = look["alpha"] == "OPAQUE" or opened(look["color"]).mode not in ("RGBA", "LA", "P")
    same = as_it_is(look["color"]) if min(tint) > 0.98 and solid else None
    if same:
        entry["color"] = same
    else:
        colour = opened(look["color"]).convert("RGB" if solid else "RGBA")
        if min(tint) < 0.98:
            k = [round(255 * c ** (1 / 2.2)) for c in tint]
            colour = Image.merge(colour.mode, [ImageChops.multiply(b, Image.new("L", b.size, k[i])) if i < 3 else b for i, b in enumerate(colour.split())])
        if not solid:
            entry["mask"] = lib.save(colour.split()[3].convert("RGB"), folder, f"{stem}mask", 82, most)
            # What is cut away keeps the colour beside it, or its rim turns dark in the distance.
            small = colour.resize((max(1, colour.width // 16), max(1, colour.height // 16)), Image.BOX).resize(colour.size, Image.BILINEAR).convert("RGB")
            colour = Image.composite(colour.convert("RGB"), small, colour.split()[3].point(lambda v: 255 if v > 90 else 0))
        entry["color"] = lib.save(colour.convert("RGB"), folder, f"{stem}color", 87, most)
    normal = look["normal"]
    entry["normal"] = as_it_is(normal) if normal else None
    if not entry["normal"]:
        entry["normal"] = lib.save(opened(normal).convert("RGB") if normal else Image.new("RGB", (32, 32), (128, 128, 255)), folder, f"{stem}normal", 88, most)
    orm = look["orm"]
    if isinstance(orm, pathlib.Path) and "_rough_" in orm.name and orm.with_name(orm.name.replace("_rough_", "_arm_")).is_file():
        orm = orm.with_name(orm.name.replace("_rough_", "_arm_"))
    if isinstance(orm, pathlib.Path) and "_arm_" in orm.name and as_it_is(orm):
        entry["orm"] = as_it_is(orm)
        return entry
    if orm is None:
        made = Image.new("RGB", (32, 32), (255, round(255 * look["rough"]), round(255 * look["metal"])))
    else:
        made = opened(orm).convert("RGB")
        made.thumbnail((most, most), Image.LANCZOS)
        r, g, b = made.split()
        g, b = g.point(lambda v: round(v * min(1.0, look["rough"]))), b.point(lambda v: round(v * min(1.0, look["metal"])))
        r = opened(look["occlusion"]).convert("RGB").split()[0].resize(made.size, Image.LANCZOS) if look["occlusion"] else r if isinstance(orm, pathlib.Path) and "_arm_" in orm.name else Image.new("L", made.size, 255)
        made = Image.merge("RGB", (r, g, b))
    entry["orm"] = lib.save(made, folder, f"{stem}orm", 84, most)
    return entry


def stand(lib, objects, how):
    """Turns, scales and moves the model so that its anchor is the origin and its front looks along +y."""
    import mathutils

    for o in objects:
        if how.get("tilt"):  # axis and degrees, for a scan that lies on its side: ["x", 90]
            o.data.transform(mathutils.Matrix.Rotation(math.radians(how["tilt"][1]), 4, how["tilt"][0].upper()))
    lib.turn(objects, -how.get("yaw", 0))
    a, b = lib.bounds(objects)
    if "size" in how:
        size = [float(v) for v in how["size"]]
        lib.fit(objects, [0, 0, 0], size)
        stretch = [size[i] / max(float(b[i] - a[i]), 1e-6) for i in range(3)]
        if max(stretch) / min(stretch) > 1.25:
            print(f"  stretched by {[round(k, 2) for k in stretch]}")
    elif how.get("scale", 1.0) != 1.0:
        lib.fit(objects, [0, 0, 0], [float(b[i] - a[i]) * how["scale"] for i in range(3)])
    anchor = how.get("anchor", "middle")
    if anchor != "keep":
        a, b = lib.bounds(objects)
        middle = [(float(a[i]) + float(b[i])) / 2 for i in range(3)]
        at = [middle[0], float(a[1]) if anchor in ("back", "wall") else middle[1], float(a[2]) if anchor in ("middle", "back") else float(b[2]) if anchor == "ceiling" else middle[2]]
        move = mathutils.Matrix.Translation(lib.place([-v for v in at]))
        for o in objects:
            o.data.transform(move)


def convert(data, name, how):
    """A model by somebody else, with the pieces that share a material joined. Returns the object and its pictures."""
    import bpy
    import numpy

    lib = library()

    folder, main = source(data, how["from"])
    main = folder / how["file"] if how.get("file") else main
    pinned = {file["path"]: file for file in data["sources"][how["from"]]["files"]}
    lib.reset()
    looks = read_materials(main)
    objects = lib.load(main)
    if how.get("pick"):
        wanted = [o for o in objects if re.search(how["pick"], o.name)]
        if not wanted:
            raise SystemExit(f"{name}: {how['pick']} fits none of {sorted(o.name for o in objects)}")
        for o in objects:
            if o not in wanted:
                bpy.data.objects.remove(o)
        objects = wanted
    for o in [o for o in objects if how.get("drop") and re.search(how["drop"], o.name)]:
        objects.remove(o)
        bpy.data.objects.remove(o)
    pieces = []
    for o in objects:
        lib.select([o])
        if len(o.data.materials) > 1:
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.separate(type="MATERIAL")
            bpy.ops.object.mode_set(mode="OBJECT")
        pieces += [p for p in bpy.context.selected_objects if p.type == "MESH" and p.data.polygons]

    rules, groups, colours, slots, numbers = how.get("materials", {}), {}, {}, {}, {}
    bare = lambda word: re.sub(r"\.\d{3}$", "", word)
    for o in pieces:
        used = o.data.materials[min(o.data.polygons[0].material_index, len(o.data.materials) - 1)] if o.data.materials else None
        key = used.name if used and used.name in looks else bare(used.name) if used and bare(used.name) in looks else None
        look = looks[key] if key else {"color": None, "normal": None, "orm": None, "occlusion": None, "base": [0.5, 0.5, 0.5, 1], "rough": 0.6, "metal": 0.0, "alpha": "OPAQUE", "see_through": False}
        rule = rule_for(key or "", look, rules)
        if rule == "drop":
            bpy.data.objects.remove(o)
            continue
        slot = re.sub(r"\W+", "_", key or "Plain").strip("_") or "Plain"
        if isinstance(rule, dict):
            slot = rule.get("slot", slot)
            numbers[slot] = {k: v for k, v in rule.items() if k not in ("slot", "keep")}
            if look["color"] and rule.get("keep", "slot" not in rule):
                slots[slot] = (key, look)
        elif rule == "keep" and look["color"]:
            slots[slot] = (key, look)
        elif rule == "Glass":
            slot = "Glass"
            numbers[slot] = {"tint": [0.5, 0.6, 0.6], "roughness": 0.06, "metallic": 0.0}
        else:
            colours[key or "Plain"] = (look["base"], max(0.08, look["rough"]), look["metal"])
            o["cell"], slot = key or "Plain", "Palette"
        groups.setdefault(slot, []).append(o)
    if not groups:
        raise SystemExit(f"{name}: nothing is left of the model")
    stand(lib, [o for group in groups.values() for o in group], how)

    built = BUILT / "Interior" / name
    if built.is_dir():
        for old in built.iterdir():
            old.unlink()
    materials = {slot: pictures_for(lib, key, look, built, "" if len(slots) == 1 else f"{slot}_", how.get("texture", 1024), pinned) for slot, (key, look) in slots.items()}
    if colours:
        materials["Palette"], where = palette(built, colours)
    for slot, more in numbers.items():
        materials.setdefault(slot, {}).update(more)

    total, budget, joined = sum(lib.triangles(o) for group in groups.values() for o in group), how.get("tris", 6000), []
    for slot, group in groups.items():
        for o in group:
            if not o.data.uv_layers:
                o.data.uv_layers.new(name="UVMap")
            if "cell" in o.keys():
                o.data.uv_layers[0].uv.foreach_set("vector", numpy.tile(numpy.array(where[o["cell"]], numpy.float32), len(o.data.loops)))
            while len(o.data.uv_layers) > 1:
                o.data.uv_layers.remove(o.data.uv_layers[1])
            o.data.uv_layers[0].name = "UVMap"
            lib.one_material(o, slot)
        o = lib.join(group, slot)
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
        before = lib.triangles(o)
        if total > budget:
            lib.slim(o, max(40, before / total * budget))
        elif how.get("smooth", True) and not o.data.has_custom_normals:
            lib.weigh(o)
        joined.append(o)
    return lib.join(joined, name), materials


# ---------------------------------------------------------------- models of our own


def shaped(data, set_name, name, how):
    lib = library()
    lib.reset()
    pictures = {}
    for word, key in how.get("pictures", {}).items():
        folder, main = source(data, key)
        pictures[word] = main
    module = importlib.import_module(f"{set_name}_shapes")
    shape, looks, size = getattr(module, how["shape"])(pictures)
    built = BUILT / "Interior" / name
    if built.is_dir():
        for old in built.iterdir():
            old.unlink()
    if hasattr(shape, "finish"):  # it bakes itself: cloth with its folds, lamps with a picture of their light
        o, materials = shape.finish(name, looks, size, built, how.get("materials", {}))
        stand(lib, [o], {"anchor": "keep", **how})
        return o, materials
    out, materials = [], {}
    for node, parts in shape.parts.items():
        o = lib.join(parts, node or name)
        if node:  # Glass, Glow and the like take numbers from the recipe, and pictures only if the shape brings some: shape.pictures = {"Glow": {"emissive": image}}
            given = getattr(shape, "pictures", {}).get(node, {})
            if given:
                o.data.uv_layers["src"].name = "UVMap"  # where `fit` put them
            else:
                o.data.uv_layers.remove(o.data.uv_layers["src"])
                o.data.uv_layers.new(name="UVMap")
            lib.one_material(o, node)
            lib.weigh(o)
            materials[node] = dict(how.get("materials", {}).get(node, {"tint": [0.5, 0.6, 0.6], "roughness": 0.06, "metallic": 0.0} if node == "Glass" else {}))
            materials[node].update({role: lib.save(image, built, f"{node}_{role}", 88) for role, image in given.items()})
        else:
            materials[name] = lib.bake(o, looks, size, built, name)
            o.data.uv_layers[0].name = "UVMap"
        out.append(o)
    o = lib.join(out, name)
    stand(lib, [o], {"anchor": "keep", **how})
    return o, materials


# ---------------------------------------------------------------- building


def solids(how, low, high):
    """The boxes that stop people and bullets, as [surface, low, high]."""
    given = how.get("solid", [])
    if isinstance(given, str):
        given = [[given, low, high]]
    for surface, a, b in given:
        if surface not in SURFACES:
            raise SystemExit(f"{surface} is none of {', '.join(SURFACES)}")
        if any(x >= y for x, y in zip(a, b)):
            raise SystemExit(f"a box from {a} to {b} is empty or inside out")
        if any(x < l - 3 or y > h + 3 for x, y, l, h in zip(a, b, low, high)):
            print(f"  the box {surface} {a} {b} sticks out of the model, which fills {low} to {high}")
    return [[surface, [round(float(v), 1) for v in a], [round(float(v), 1) for v in b]] for surface, a, b in given]


def lamp(how):
    """The light a model gives while there is power: how strong as a share of a normal table lamp (ShadeCandela in Core/Lamps.h)."""
    given = how["light"]
    if set(given) - {"at", "share", "reach", "color"} or "at" not in given:
        raise SystemExit(f"a light has at, share, reach and color, not {sorted(given)}")
    share = given.get("share", 1.0)
    return {"at": given["at"], "share": share, "reach": given.get("reach", round(min(1400, max(200, 700 * share**0.5)))), "color": given.get("color", [1.0, 0.62, 0.32])}


def sight(size):
    """How far a thing of this size is worth drawing, in centimetres: a mug 12 m, a chair 32 m, a wardrobe 60 m."""
    return int(min(6000, max(1100, 35 * max(size))) / 100) * 100


def build(set_name, name):
    lib = library()
    data = load_set(set_name)
    how = data["models"][name]
    unknown = set(how) - FIELDS
    if unknown or how.get("anchor", "middle") not in ANCHORS:
        raise SystemExit(f"{name}: unknown fields {sorted(unknown)} or anchor {how.get('anchor')}")
    o, materials = convert(data, name, how) if how["from"] != "own" else shaped(data, set_name, name, how)
    a, b = lib.bounds([o])
    low, high = [round(float(v), 1) for v in a], [round(float(v), 1) for v in b]
    count = lib.triangles(o)
    main = lib.export([o], BUILT / "Interior" / name / f"{name}.glb")
    rel = lambda path: path.relative_to(BUILT).as_posix()
    files = {rel(main): main}
    fields = {}
    for slot in (s.material.name for s in o.material_slots):
        fields[slot] = {}
        for word, value in materials.get(slot, {}).items():
            if isinstance(value, pathlib.Path):
                files[rel(value)] = value
                fields[slot][word] = rel(value)
            elif isinstance(value, dict):  # a file that stays where it is
                files[value["path"]] = value
                fields[slot][word] = value["path"]
            else:
                fields[slot][word] = value
    listed = [value if isinstance(value, dict) else {"path": path, "sha256": hashlib.sha256(value.read_bytes()).hexdigest(), "bytes": value.stat().st_size} for path, value in files.items()]
    words = re.sub(r"(?<!^)([A-Z])", lambda m: " " + m[1].lower(), name)
    if how["from"] != "own":
        s = data["sources"][how["from"]]
        credit = {"title": how.get("title", s["title"]), "author": s["author"], "licence": s["licence"], "source": s["source"], "changes": "Fitted to our size and axes, fewer triangles, smaller textures, parts grouped by material."}
    else:
        used = [data["sources"][key]["title"] for key in how.get("pictures", {}).values() if key.startswith("polyhaven/")]
        credit = {"title": how.get("title", words), "author": "Off Kilter", "licence": licence_of(set_name, name), "source": f"Tools/assets/decor/{set_name}_shapes.py", "changes": "Made by us" + (f", with the CC0 works {', '.join(used)} from polyhaven.com." if used else ".")}
        others = [data["sources"][key] for key in how.get("pictures", {}).values() if not key.startswith("polyhaven/")]
        if others:  # put together from works of others: Assets/CREDITS.md names each of them
            credit["sources"] = [{**{word: s[word] for word in ("title", "author", "licence", "source")}, "taken_from": urllib.parse.urlparse(s["files"][0]["url"]).netloc} for s in others]
            credit["changes"] = "Made by us, with works of others in it, cropped and recoloured. They are listed below."
            credit["author"] = ", ".join(dict.fromkeys([s["author"] for s in others] + ["Off Kilter"]))
    size = [y - x for x, y in zip(low, high)]
    for material in fields.values():  # a room may colour what has a picture of its own. Glass, lamps and screens stay as they are
        if "color" in material and "emissive" not in material:
            material["tinted"] = True
    entry = {"id": f"Interior/{name}", "kind": "static_mesh", **credit, "files": listed, "main": rel(main), "materials": fields, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0, 0, 0]},
             "lods": [1.0, 0.4, 0.12] if count > 8000 else [1.0, 0.45, 0.15] if count > 2500 else [1.0, 0.4] if count > 700 else [1.0], "max_texture": how.get("texture", 1024), "triangles": count, "box_cm": [low, high],
             "decor": {"solid": solids(how, low, high), "sight": how.get("sight", sight(size)), "shadow": how.get("shadow", max(size) > 30), **({"light": lamp(how)} if "light" in how else {})}}
    note = DOWNLOADED / "DecorSources" / "entries" / set_name / f"{name}.json"
    note.parent.mkdir(parents=True, exist_ok=True)
    note.write_text(json.dumps(entry, ensure_ascii=False), encoding="utf-8")
    stored = sum(file["bytes"] for file in listed if "url" not in file)
    print(f"{name}: {count} triangles, {len(fields)} materials {sorted(fields)}, {[round(v) for v in size]} cm, from {low} to {high}, {stored // 1024} KB stored")


def licence_of(set_name, name):
    """What we made ourselves is for this game only. A model that was given away before stays that way."""
    path = MANIFESTS / f"interior_{set_name}.json"
    known = json.loads(path.read_text(encoding="utf-8")) if path.is_file() else []
    return next((entry["licence"] for entry in known if entry["id"] == f"Interior/{name}"), "none granted")


def write_manifest(set_name):
    data, path = load_set(set_name), MANIFESTS / f"interior_{set_name}.json"
    known = {entry["id"]: entry for entry in json.loads(path.read_text(encoding="utf-8"))} if path.is_file() else {}
    for name in data["models"]:
        note = DOWNLOADED / "DecorSources" / "entries" / set_name / f"{name}.json"
        if note.is_file():
            known[f"Interior/{name}"] = json.loads(note.read_text(encoding="utf-8"))
            note.unlink()  # from now on the manifest knows better: an old note would undo what was changed there since
    entries = [known[f"Interior/{name}"] for name in sorted(data["models"]) if f"Interior/{name}" in known]
    path.write_text(json.dumps(entries, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    return entries


def build_all(options):
    data = load_set(options.set)
    missing = [name for name in options.names if name not in data["models"]]
    if missing:
        raise SystemExit(f"{set_file(options.set).name} has no {', '.join(missing)}")
    names = options.names or [name for name in data["models"] if not (BUILT / "Interior" / name / f"{name}.glb").is_file()]

    def run(name):  # a process each, because Blender keeps everything it ever loaded
        done = subprocess.run([sys.executable, str(pathlib.Path(__file__).resolve()), "one", options.set, name], capture_output=True, text=True)
        lines = [line for line in done.stdout.splitlines() if line.startswith((f"{name}:", "  "))]
        print("\n".join(lines) if done.returncode == 0 else f"{name} FAILED\n{done.stdout[-600:]}{done.stderr[-1800:]}", flush=True)
        return name if done.returncode else None

    with concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
        failed = [name for name in pool.map(run, names) if name]
    entries = write_manifest(options.set)
    stored = sum(file["bytes"] for entry in entries for file in entry["files"] if "url" not in file)
    fetched = sum({file["path"]: file["bytes"] for entry in entries for file in entry["files"] if "url" in file}.values())
    print(f"{len(names) - len(failed)} built, {len(failed)} failed. The set: {len(entries)} models, {stored / 1e6:.1f} MB in the repository, {fetched / 1e6:.1f} MB to download")
    return 1 if failed else 0


# ---------------------------------------------------------------- the table for the game


def table(options=None):
    """All models with their size, their boxes and how far they are drawn, from every manifest."""
    rows = []
    for path in sorted(MANIFESTS.glob("*.json")):
        for entry in json.loads(path.read_text(encoding="utf-8")):
            if entry.get("kind") == "static_mesh" and "decor" in entry:
                rows.append(entry)
    number = lambda v: f"{v + 0.0:g}"  # never -0
    corner = lambda p: "{" + ", ".join(number(v) for v in p) + "}"
    lines = []
    for entry in sorted(rows, key=lambda entry: entry["id"]):
        decor = entry["decor"]
        boxes = ", ".join(f"{{Surface::{surface}, {corner(low)}, {corner(high)}}}" for surface, low, high in decor.get("solid", []))
        light = decor.get("light")
        shines = f"{{{corner(light['at'])}, {number(light['share'])}, {number(light['reach'])}, {corner(light['color'])}}}" if light else "{}"
        lines.append(f'\t\t{{"{entry["id"]}", {corner(entry["box_cm"][0])}, {corner(entry["box_cm"][1])}, {number(decor.get("sight", 3200))}, {"true" if decor.get("shadow", True) else "false"}, {{{boxes}}}, {shines}}}')
    text = """// Written by Tools/assets/decor/decor.py table from Assets/manifest. Do not edit by hand.
#pragma once

#include "Decor.h"

namespace PeakCore
{
/** Every model that CityLayout::Decor may name, in the order of the names. */
inline const std::vector<DecorModel>& DecorModels()
{
	static const std::vector<DecorModel> Models = {
""" + ",\n".join(lines) + """};
	return Models;
}
}
"""
    TABLE.write_text(text, encoding="utf-8", newline="\n")
    print(f"{len(rows)} models in {TABLE.relative_to(ROOT)}")


# ---------------------------------------------------------------- looking at them


def find_file(entry, path):
    for file in entry["files"]:
        if file["path"] == path:
            return (DOWNLOADED if "url" in file else BUILT) / path
    raise SystemExit(f"{entry['id']}: {path} is not among its files")


def blender_material(entry, slot):
    """What the importer makes of a slot, as nodes: the same pictures and the same factors."""
    import bpy

    field = entry.get("materials", {}).get(slot, {})
    name = f"{entry['id']}:{slot}"
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    bsdf = nodes["Principled BSDF"]
    tint = (*field.get("tint", (1, 1, 1)), 1)
    if slot == "Glass":
        bsdf.inputs["Base Color"].default_value = (0.8, 0.85, 0.85, 1)
        bsdf.inputs["Roughness"].default_value = 0.03
        bsdf.inputs["Transmission Weight"].default_value = 1.0
        return material

    def picture(word, colour):
        node = nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(find_file(entry, field[word])), check_existing=True)
        node.image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
        return node

    if "color" in field:
        mix = nodes.new("ShaderNodeMix")
        mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
        mix.inputs[0].default_value = 1.0
        mix.inputs[7].default_value = tint
        links.new(picture("color", True).outputs[0], mix.inputs[6])
        links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    else:
        bsdf.inputs["Base Color"].default_value = tint
    if "orm" in field:
        split = nodes.new("ShaderNodeSeparateColor")
        links.new(picture("orm", False).outputs[0], split.inputs[0])
        for output, word, factor in ((1, "Roughness", field.get("roughness", 1.0)), (2, "Metallic", field.get("metallic", 1.0))):
            times = nodes.new("ShaderNodeMath")
            times.operation, times.use_clamp = "MULTIPLY", True
            times.inputs[1].default_value = factor
            links.new(split.outputs[output], times.inputs[0])
            links.new(times.outputs[0], bsdf.inputs[word])
    else:
        bsdf.inputs["Roughness"].default_value = field.get("roughness", 0.7)
        bsdf.inputs["Metallic"].default_value = field.get("metallic", 0.0)
    if "normal" in field:
        bump = nodes.new("ShaderNodeNormalMap")
        bump.inputs["Strength"].default_value = field.get("normal_strength", 1.0)
        links.new(picture("normal", False).outputs[0], bump.inputs["Color"])
        links.new(bump.outputs[0], bsdf.inputs["Normal"])
    if "mask" in field:
        cut = nodes.new("ShaderNodeMath")
        cut.operation = "GREATER_THAN"
        cut.inputs[1].default_value = 0.333
        links.new(picture("mask", False).outputs[0], cut.inputs[0])
        links.new(cut.outputs[0], bsdf.inputs["Alpha"])
    if "glow" in field:
        glow = field["glow"]
        most = max(max(glow), 1e-6)
        bsdf.inputs["Emission Color"].default_value = (*(v / most for v in glow), 1)
        bsdf.inputs["Emission Strength"].default_value = most
        if "emissive" in field:
            shine = nodes.new("ShaderNodeMix")
            shine.data_type, shine.blend_type = "RGBA", "MULTIPLY"
            shine.inputs[0].default_value = 1.0
            shine.inputs[7].default_value = (*(v / most for v in glow), 1)
            links.new(picture("emissive", True).outputs[0], shine.inputs[6])
            links.new(shine.outputs[2], bsdf.inputs["Emission Color"])
    return material


def show(entry):
    """Loads a model of a manifest into the open scene the way the game will show it. Returns its objects."""
    import bpy

    old = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(find_file(entry, entry["main"])))
    objects = [o for o in bpy.data.objects if o not in old]
    for o in objects:
        for slot in getattr(o, "material_slots", []):
            slot.material = blender_material(entry, re.sub(r"\.\d{3}$", "", slot.material.name) if slot.material else "Plain")
    return [o for o in objects if o.type == "MESH"]


def shoot(options):
    """One picture of one model: in a plain studio, with a green arrow along +y, where its front must look."""
    import bpy
    import mathutils

    lib = library()

    entry = next(entry for entry in json.loads((MANIFESTS / f"interior_{options.set}.json").read_text(encoding="utf-8")) if entry["id"] == f"Interior/{options.name}")
    scene = lib.reset(threads=max(1, (os.cpu_count() or 2) // 2))
    show(entry)
    low, high = entry["box_cm"]
    size = [b - a for a, b in zip(low, high)]
    most = max(size)

    def box(a, b, colour, wire=False):
        corners = [lib.place([(a, b)[i >> k & 1][k] for k in range(3)]) for i in range(8)]
        mesh = bpy.data.meshes.new("box")
        mesh.from_pydata(corners, [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
        o = bpy.data.objects.new("box", mesh)
        scene.collection.objects.link(o)
        material = bpy.data.materials.new("box")
        material.use_nodes = True
        node = material.node_tree.nodes["Principled BSDF"]
        node.inputs["Base Color"].default_value = (*colour, 1)
        node.inputs["Roughness"].default_value = 0.8
        if wire:
            node.inputs["Emission Color"].default_value = (*colour, 1)
            node.inputs["Emission Strength"].default_value = 1.5
            o.modifiers.new("wire", "WIREFRAME").thickness = most * 0.00008
        mesh.materials.append(material)

    floor = low[2] - 0.05
    box([-most * 6, -most * 6, floor - 1], [most * 6, most * 6, floor], (0.32, 0.32, 0.33))
    reach = max(high[1], 0) + most * 0.28
    box([-most * 0.012, max(high[1], 0) + most * 0.05, floor], [most * 0.012, reach, floor + most * 0.006], (0.05, 0.6, 0.08))
    box([-most * 0.035, reach, floor], [most * 0.035, reach + most * 0.05, floor + most * 0.006], (0.05, 0.6, 0.08))
    if options.solid:
        for _, a, b in entry["decor"]["solid"]:
            box(a, b, (1.0, 0.15, 0.05), True)
    world = bpy.data.worlds.new("Studio")
    world.use_nodes = True
    nodes, links = world.node_tree.nodes, world.node_tree.links
    sky = nodes.new("ShaderNodeTexGradient")
    where = nodes.new("ShaderNodeTexCoord")
    turn = nodes.new("ShaderNodeMapping")
    turn.inputs["Rotation"].default_value = (0, math.radians(90), 0)
    links.new(where.outputs["Generated"], turn.inputs[0])
    links.new(turn.outputs[0], sky.inputs[0])
    links.new(sky.outputs[0], nodes["Background"].inputs[0])
    nodes["Background"].inputs[1].default_value = 0.55
    scene.world = world
    centre = lib.place([(a + b) / 2 for a, b in zip(low, high)])
    for spot, watts, colour in (((1.4, 1.5, 1.6), 9, (1, 0.93, 0.85)), ((-1.8, 0.6, 0.9), 3.5, (0.8, 0.9, 1)), ((0.2, -1.6, 1.8), 6, (1, 1, 1))):
        lamp = bpy.data.lights.new("lamp", "AREA")
        k = most / 100
        lamp.energy, lamp.size, lamp.color = watts * 12 * k * k, 0.9 * k, colour
        o = bpy.data.objects.new("lamp", lamp)
        o.location = centre + mathutils.Vector((spot[0] * k * 1.3, -spot[1] * k * 1.3, spot[2] * k * 1.3))
        o.rotation_euler = (centre - o.location).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(o)
    eye = bpy.data.cameras.new("eye")
    eye.lens = 60
    o = bpy.data.objects.new("eye", eye)
    way = mathutils.Vector((0.62, -1.0, 0.55)).normalized()
    o.location = centre + way * (sum((s / 100) ** 2 for s in size) ** 0.5 * 2.05 + 0.02)
    o.rotation_euler = (centre - o.location).to_track_quat("-Z", "Y").to_euler()
    eye.clip_start = 0.005
    scene.collection.objects.link(o)
    scene.camera = o
    scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.max_bounces = 16, True, 4
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = 0.4
    scene.render.resolution_x, scene.render.resolution_y = 480, 440
    scene.render.image_settings.file_format = "JPEG"
    scene.render.filepath = options.picture
    bpy.ops.render.render(write_still=True)


def sheet(options):
    from PIL import Image, ImageDraw, ImageFont

    entries = {entry["id"].split("/")[1]: entry for entry in json.loads((MANIFESTS / f"interior_{options.set}.json").read_text(encoding="utf-8"))}
    names = options.names or list(entries)
    folder = DOWNLOADED / "DecorSources" / "looks"
    folder.mkdir(parents=True, exist_ok=True)

    def run(name):
        path = folder / f"{name}.jpg"
        done = subprocess.run([sys.executable, str(pathlib.Path(__file__).resolve()), "shoot", options.set, name, str(path)] + (["--solid"] if options.solid else []), capture_output=True, text=True)
        if done.returncode:
            print(f"{name} FAILED\n{done.stderr[-900:]}", flush=True)
            return None
        return path

    with concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
        pictures = list(pool.map(run, names))
    across = min(options.across, len(names))
    down = math.ceil(len(names) / across)
    whole = Image.new("RGB", (across * 480, down * 480), (24, 24, 26))
    pen, letters = ImageDraw.Draw(whole), ImageFont.load_default(17)
    for i, (name, path) in enumerate(zip(names, pictures)):
        x, y = i % across * 480, i // across * 480
        if path:
            whole.paste(Image.open(path), (x, y))
        entry = entries[name]
        size = " x ".join(f"{b - a:.0f}" for a, b in zip(*entry["box_cm"]))
        pen.text((x + 8, y + 445), f"{name}  {size} cm  {entry['triangles']} tris", (235, 235, 230), letters)
    whole.save(options.picture, quality=88)
    print(f"{len(names)} models in {options.picture}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    one = commands.add_parser("pin")
    one.add_argument("set")
    one.add_argument("keys", nargs="+", help="polyhaven/<id>, abo/<id>, gso/<name>, or any name together with --url")
    one.add_argument("--texture", default="1k")
    for word in ("title", "author", "licence", "source"):
        one.add_argument(f"--{word}")
    one.add_argument("--url", action="append", help="the main file first")
    one.set_defaults(run=pin)
    one = commands.add_parser("build")
    one.add_argument("set")
    one.add_argument("names", nargs="*")
    one.add_argument("--jobs", type=int, default=1)
    one.set_defaults(run=build_all)
    one = commands.add_parser("one")
    one.add_argument("set")
    one.add_argument("name")
    one.set_defaults(run=lambda options: build(options.set, options.name))
    one = commands.add_parser("sheet")
    one.add_argument("set")
    one.add_argument("picture")
    one.add_argument("names", nargs="*")
    one.add_argument("--solid", action="store_true")
    one.add_argument("--across", type=int, default=4)
    one.add_argument("--jobs", type=int, default=1)
    one.set_defaults(run=sheet)
    one = commands.add_parser("shoot")
    one.add_argument("set")
    one.add_argument("name")
    one.add_argument("picture")
    one.add_argument("--solid", action="store_true")
    one.set_defaults(run=shoot)
    one = commands.add_parser("table")
    one.set_defaults(run=table)
    options = parser.parse_args()
    if hasattr(os, "nice"):
        os.nice(5)  # whoever builds furniture also wants to go on working
    return options.run(options)


if __name__ == "__main__":
    sys.exit(main())
