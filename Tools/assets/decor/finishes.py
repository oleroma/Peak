"""What walls, floors and ceilings are covered with: chooses, draws and lists the surfaces of finishes.json.

    python Tools/assets/decor/finishes.py pin polyhaven/oak_veneer_01 ambientcg/marble/Marble012 [--texture 2k]   note where a material comes from
    python Tools/assets/decor/finishes.py build [PaintWhite FloorOak]                                             draw what is missing, or these again
    python Tools/assets/decor/finishes.py sheet picture.jpg [PaintWhite FloorOak PaintSage+FloorOak+CeilingWhite]  look at them in a room
    python Tools/assets/decor/finishes.py list                                                                    name, size, brightness

finishes.json has three parts. `sources`: photographed materials, written by `pin`. `pictures`: what finishes_draw.py draws, each by one
of its functions (`draw`), `size` in pixels, `cm` for one repeat, `photos` for the materials it cuts pieces from, `with` for its numbers.
`surfaces`: the names that rooms use. Each takes the three pictures of one drawn set or, unchanged, of a source, and says in `look` what
Content/Python/peak_surface.py makes of them. `on` is where it belongs: wall, floor or ceiling. `note` is for whoever lays it.

Many surfaces share one set of pictures and differ in `Tint`: what counts is the average of the picture times the tint. Drawn pictures go to
Assets/Built/Finishes, unchanged ones keep their address, and Assets/manifest/finishes.json lists both. Needs numpy, Pillow and, for `sheet`, bpy.
"""
import argparse
import hashlib
import json
import math
import pathlib
import re
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
sys.dont_write_bytecode = True
import decor  # noqa: E402

ROOT, BUILT, DOWNLOADED = decor.ROOT, decor.BUILT, decor.DOWNLOADED
CHOICE = HERE / "finishes.json"
MANIFEST = decor.MANIFESTS / "finishes.json"
ROLES = ("color", "normal", "orm")
FIELDS = {"pictures", "cm", "on", "look", "note", "title"}
MIRRORS = "zuujis-cc0/ambientcg-materials-"  # the unchanged files of ambientCG, one by one and pinned to a commit


def load():
    return json.loads(CHOICE.read_text(encoding="utf-8")) if CHOICE.is_file() else {"sources": {}, "pictures": {}, "surfaces": {}}


def save(data):
    """One line for each thing, so that a change to one of them is one changed line."""
    line = lambda value: json.dumps(value, ensure_ascii=False)  # noqa: E731
    parts = []
    for part in ("sources", "pictures", "surfaces"):
        items = sorted(data[part].items()) if part == "sources" else data[part].items()
        parts.append(f" {line(part)}: {{\n" + ",\n".join(f"  {line(name)}: {line(value)}" for name, value in items) + "\n }")
    CHOICE.write_text("{\n" + ",\n".join(parts) + "\n}\n", encoding="utf-8")


# ---------------------------------------------------------------- sources


def pin_ambientcg(key, texture):
    """The files of one material of ambientCG. `key` names the mirror too: ambientcg/marble/Marble012."""
    _, mirror, name = key.split("/")
    repository = MIRRORS + mirror
    commit = subprocess.run(["git", "ls-remote", f"https://github.com/{repository}", "HEAD"], capture_output=True, text=True, check=True).stdout.split()[0]
    base = f"https://raw.githubusercontent.com/{repository}/{commit}"
    if "CC0 1.0 Universal" not in decor.answer(f"{base}/LICENSE").decode("utf-8"):
        raise SystemExit(f"{repository} is not CC0")
    files = []
    for row in decor.answer(f"{base}/MANIFEST.tsv").decode("utf-8").splitlines()[1:]:
        path, size, digest = row.split("\t")[:3]
        if re.match(rf"{name}/.*_{texture.upper()}-JPG_(Color|NormalGL|Roughness|Metalness|AmbientOcclusion|Displacement)\.jpg$", path):
            entry = decor.keep_file(f"ambientcg/{name}", path.rsplit("/", 1)[1], f"{base}/{path}")
            if (entry["sha256"], entry["bytes"]) != (digest, int(size)):
                raise SystemExit(f"{path} is not the file that the mirror lists")
            files.append(entry)
    if not files:
        raise SystemExit(f"{repository} has no {name} in {texture}")
    return {"title": name, "author": "ambientCG (Lennart Demes)", "licence": "CC0-1.0", "source": f"https://ambientcg.com/view?id={name}", "files": files}


def pin_polyhaven(key, texture):
    """Colour, normal, packed shine and height of a material of Poly Haven, and nothing else of it."""
    name = key.split("/")[1]
    about, files = (json.loads(decor.answer(f"https://api.polyhaven.com/{word}/{name}")) for word in ("info", "files"))
    addresses = [files[kind][texture]["jpg"]["url"] for kind in ("Diffuse", "nor_gl", "arm", "Displacement") if "jpg" in files.get(kind, {}).get(texture, {})]
    return {"title": about["name"], "author": ", ".join(about["authors"]) + " (Poly Haven)", "licence": "CC0-1.0", "source": f"https://polyhaven.com/a/{name}",
            "files": [decor.keep_file(key, address.rsplit("/", 1)[1], address) for address in addresses]}


def pin(options):
    data = load()
    for key in options.keys:
        kind, *_, name = key.split("/")
        found = {"ambientcg": pin_ambientcg, "polyhaven": pin_polyhaven}[kind](key, options.texture)
        data["sources"][f"{kind}/{name}"] = found
        print(f"{kind}/{name}: {found['title']}, {len(found['files'])} files, {sum(file['bytes'] for file in found['files']) / 1e6:.1f} MB")
    save(data)


ROLE_NAMES = {"color": r"_diff_|_Color\.|_col_", "normal": r"_nor_gl_|_NormalGL\.", "orm": r"_arm_", "height": r"_disp_|_Displacement\.",
              "rough": r"_Roughness\.|_rough_", "metal": r"_Metalness\.", "occlusion": r"_AmbientOcclusion\.|_ao_"}


def files_of(source):
    """{role: entry} of the files of a source."""
    return {role: file for role, pattern in ROLE_NAMES.items() for file in source["files"] if re.search(pattern, file["path"])}


def photo(data, key):
    """The pictures of a source, ready to be cut up."""
    import fetch
    from finishes_draw import Photo

    if key not in data["sources"]:
        raise SystemExit(f"{key} is not pinned yet")
    files = files_of(data["sources"][key])
    problems = [problem for problem in map(fetch.fetch, files.values()) if problem]
    if problems:
        raise SystemExit("\n".join(problems))
    return Photo({role: DOWNLOADED / file["path"] for role, file in files.items()})


# ---------------------------------------------------------------- building


def built(name, role):
    return BUILT / "Finishes" / f"{name}_{role}.jpg"


def draw(data, name):
    import finishes_draw
    from PIL import ImageFile

    ImageFile.MAXBLOCK = 1 << 24  # or Pillow gives up on pictures full of grain
    how = data["pictures"][name]
    photos = {word: (photo(data, key), cm) for word, (key, cm) in how.get("photos", {}).items()}
    sheet = finishes_draw.Sheet(how["size"], how["cm"], how.get("seed", 1), photos)
    getattr(finishes_draw, how["draw"])(sheet, **how.get("with", {}))
    built(name, "color").parent.mkdir(parents=True, exist_ok=True)
    sizes = []
    for role, picture in sheet.pictures().items():
        # The normal keeps its two channels apart at full resolution, the others may share colour between neighbours like any photo.
        picture.save(built(name, role), quality=how.get("quality", 88), subsampling=0 if role == "normal" else 2, optimize=True)
        sizes.append(built(name, role).stat().st_size)
    print(f"{name}: {how['size']} px for {how['cm']} cm, {sum(sizes) // 1024} KB ({' + '.join(str(size // 1024) for size in sizes)})", flush=True)


def described(name, role):
    data = built(name, role).read_bytes()
    return {"path": built(name, role).relative_to(BUILT).as_posix(), "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}


def entry_of(data, name, given=frozenset()):
    how = data["surfaces"][name]
    unknown = set(how) - FIELDS
    if unknown or how["on"] not in ("wall", "floor", "ceiling"):
        raise SystemExit(f"{name}: unknown fields {sorted(unknown)} or a wrong `on`")
    words = re.sub(r"(?<!^)([A-Z])", lambda m: " " + m[1].lower(), name)
    entry = {"id": f"Surfaces/{name}", "kind": "surface", "licence": "CC0-1.0"}
    if how["pictures"] in data["sources"]:
        source = data["sources"][how["pictures"]]
        files = {role: file for role, file in files_of(source).items() if role in ROLES}
        size = 1024 * int(re.search(r"_(\d+)[kK][_.]|_(\d+)K-", files["color"]["path"])[1])
        entry.update(tile_cm=how["cm"], max_texture=size, title=source["title"], author=source["author"], source=source["source"], changes="none")
    else:
        drawn = data["pictures"][how["pictures"]]
        files = {role: described(how["pictures"], role) for role in ROLES}
        used = [data["sources"][key] for key, _ in drawn.get("photos", {}).values()]
        credit = ", ".join("{title} by {author} ({licence})".format(**source) for source in used)
        if files["color"]["path"] not in given:  # what we draw ourselves is for this game only. Pictures that were given away before stay that way
            entry["licence"] = "none granted"
        entry.update(tile_cm=drawn["cm"], max_texture=drawn["size"], title=how.get("title", words), author="Off Kilter", source="https://github.com/oleroma/Peak",
                     changes=f"drawn by us, with pieces of {credit}" if used else "none")
    entry["materials"] = {"surface": {role: files[role]["path"] for role in ROLES}}
    entry["look"] = how["look"]
    entry["files"] = [files[role] for role in ROLES]
    return entry


def write_manifest(data):
    ready = [name for name, how in data["surfaces"].items() if how["pictures"] in data["sources"] or all(built(how["pictures"], role).is_file() for role in ROLES)]
    before = json.loads(MANIFEST.read_text(encoding="utf-8")) if MANIFEST.is_file() else []
    given = {file["path"] for entry in before if entry["licence"] == "CC0-1.0" for file in entry["files"]}
    entries = [entry_of(data, name, given) for name in ready]
    taken = {entry["id"] for path in decor.MANIFESTS.glob("*.json") if path != MANIFEST for entry in json.loads(path.read_text(encoding="utf-8"))}
    twice = taken & {entry["id"] for entry in entries}
    if twice:
        raise SystemExit(f"other manifests already have {', '.join(sorted(twice))}")
    MANIFEST.write_text(json.dumps(entries, indent=1, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    files = {file["path"]: file for entry in entries for file in entry["files"]}
    fetched, stored = (sum(file["bytes"] for file in files.values() if ("url" in file) == far) / 1e6 for far in (True, False))
    print(f"{len(entries)} of {len(data['surfaces'])} surfaces, {stored:.1f} MB in the repository, {fetched:.1f} MB to download")
    return entries


def build(options):
    data = load()
    wanted = {data["surfaces"][name]["pictures"] if name in data["surfaces"] else name for name in options.names}
    unknown = wanted - set(data["pictures"]) - set(data["sources"])
    if unknown:
        raise SystemExit(f"finishes.json has no {', '.join(sorted(unknown))}")
    for name in data["pictures"]:
        if name in wanted or not options.names and not all(built(name, role).is_file() for role in ROLES):
            draw(data, name)
    write_manifest(data)
    known = {how["pictures"] for how in data["surfaces"].values()}
    for path in (BUILT / "Finishes").glob("*.jpg"):
        if path.stem.rsplit("_", 1)[0] not in known:
            print(f"no surface uses {path.name}")


# ---------------------------------------------------------------- looking at them


def brightness(data, name):
    """The average colour that the game starts from: picture times tint, linear."""
    import numpy
    from finishes_draw import linear
    from PIL import Image

    entry = entry_of(data, name)
    picture = Image.open(decor.find_file(entry, entry["materials"]["surface"]["color"])).convert("RGB")
    picture.draft("RGB", (512, 512))
    return linear(numpy.asarray(picture)).reshape(-1, 3).mean(0) * numpy.array(entry["look"].get("Tint", (1, 1, 1)))


def listing(options):
    data = load()
    for name in options.names or data["surfaces"]:
        r, g, b = brightness(data, name)
        entry = entry_of(data, name)
        print(f"{name:20} {entry['tile_cm']:>5} cm  {entry['max_texture']} px  {0.2126 * r + 0.7152 * g + 0.0722 * b:.3f}  ({r:.2f} {g:.2f} {b:.2f})  {data['surfaces'][name].get('note', '')}")


WIDE, HIGH, DEEP = 300.0, 270.0, 340.0  # of the corner that is shown


def material_of(entry, wear):
    """M_RealSurface in Blender's nodes, without what happens at open edges, because nothing here has one."""
    import bpy

    numbers, colours = shader_defaults()
    look = {**numbers, **colours, **entry["look"]}
    material = bpy.data.materials.new(entry["id"])
    material.use_nodes = True
    tree = material.node_tree
    new, link = tree.nodes.new, tree.links.new

    def do(operation, a, b=0.0, c=0.0, clamp=False):
        node = new("ShaderNodeMath")
        node.operation, node.use_clamp = operation, clamp
        for socket, value in zip(node.inputs, (a, b, c)):
            if isinstance(value, (int, float)):
                socket.default_value = value
            else:
                link(value, socket)
        return node.outputs[0]

    def blend(kind, factor, a, b):
        node = new("ShaderNodeMix")
        node.data_type, node.blend_type, node.clamp_factor = "RGBA", kind, True
        for socket, value in ((node.inputs[0], factor), (node.inputs[6], a), (node.inputs[7], b)):
            if isinstance(value, (int, float)):
                socket.default_value = value
            elif isinstance(value, (tuple, list)):
                socket.default_value = (*value, 1)
            else:
                link(value, socket)
        return node.outputs[2]

    def picture(path, uv, colour=False):
        where, node = new("ShaderNodeUVMap"), new("ShaderNodeTexImage")
        where.uv_map = uv
        node.image = bpy.data.images.load(str(path), check_existing=True)
        node.image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
        link(where.outputs[0], node.inputs[0])
        return node.outputs[0]

    def split(colour):
        node = new("ShaderNodeSeparateColor")
        link(colour, node.inputs[0])
        return node.outputs

    maps = entry["materials"]["surface"]
    texel, bump, orm = (picture(decor.find_file(entry, maps[role]), "Uv", role == "color") for role in ROLES)
    near, far, shine = split(picture(wear, "Near")), split(picture(wear, "Far")), split(orm)
    place = new("ShaderNodeAttribute")
    place.attribute_name = "Place"  # to the next wall, to the floor (or the other wall), 1 on a wall and 2 on a floor
    spot = new("ShaderNodeSeparateXYZ")
    link(place.outputs["Vector"], spot.inputs[0])
    side, foot, kind = spot.outputs
    wall, floor = do("COMPARE", kind, 1.0, 0.1), do("COMPARE", kind, 2.0, 0.1)
    low = do("MULTIPLY", wall, do("LESS_THAN", foot, side))
    corner = do("MINIMUM", side, foot)
    reach = do("MULTIPLY", do("MULTIPLY_ADD", near[0], 1.3 * look["DirtCm"], 0.35 * look["DirtCm"]), do("MULTIPLY_ADD", low, 0.8, 0.6))
    dirt = do("MULTIPLY", do("EXPONENT", do("DIVIDE", do("MULTIPLY", corner, -1.0), do("MAXIMUM", reach, 0.1))), do("MULTIPLY_ADD", low, 0.45 * look["Dirt"], 0.55 * look["Dirt"]))
    streak = do("MULTIPLY", do("MULTIPLY_ADD", far[2], 2.0, -1.0, True), do("MULTIPLY", wall, 0.35 * look["Dirt"]))
    dust = do("MULTIPLY", do("MULTIPLY", do("MULTIPLY_ADD", far[0], 1.6, -0.35, True), floor), do("MULTIPLY_ADD", near[1], 0.4 * look["Dust"], 0.8 * look["Dust"]))
    cloud = do("MULTIPLY_ADD", far[0], 2 * look["Blotches"], 1 - look["Blotches"])
    grey = new("ShaderNodeCombineColor")
    for socket in grey.inputs[:3]:
        link(cloud, socket)
    colour = blend("MULTIPLY", 1.0, blend("MULTIPLY", 1.0, texel, look["Tint"]), grey.outputs[0])
    dirty = blend("ADD", 1.0, blend("MULTIPLY", 1.0, colour, (0.35, 0.35, 0.35)), [v * 0.5 for v in look["DirtColor"]])
    colour = blend("MIX", dust, blend("MIX", do("ADD", dirt, streak, 0, True), colour, dirty), look["DustColor"])
    grime = do("MULTIPLY", do("EXPONENT", do("MULTIPLY", corner, -1 / max(look["DirtCm"], 0.1))), look["Dirt"])
    rough = do("ADD", do("MULTIPLY", shine[1], look["Roughness"]), do("MULTIPLY_ADD", far[1], 0.12, -0.06), 0, True)
    matt = do("MULTIPLY_ADD", grime, 0.7, dust, True)
    rough = do("ADD", rough, do("MULTIPLY", matt, do("SUBTRACT", 0.95, rough)))
    metal = do("MULTIPLY", shine[2], do("SUBTRACT", 1.0, do("ADD", grime, dust, 0, True)))
    normal = new("ShaderNodeNormalMap")
    normal.uv_map = "Uv"
    normal.inputs["Strength"].default_value = look["NormalStrength"]
    link(bump, normal.inputs["Color"])
    bsdf = tree.nodes["Principled BSDF"]
    for value, socket in ((colour, "Base Color"), (rough, "Roughness"), (metal, "Metallic"), (normal.outputs[0], "Normal")):
        link(value, bsdf.inputs[socket])
    return material


def room(places, picture, samples=12):
    """A corner with these surfaces: {'wall': entry, 'low': entry, 'floor': entry, 'ceiling': entry}. In the game every wall starts at a place of
    its own on the picture. Here all start in the corner on the floor, or nobody would see whether the joints meet it."""
    import bpy  # isort: skip, the other two are inside it
    import bmesh
    import make_surfaces
    import mathutils

    scene = decor.library().reset(threads=3)
    wear = pathlib.Path(tempfile.gettempdir()) / "peak_finishes" / "Wear.png"
    if not wear.is_file():  # the stored one may be a mere note of Git LFS
        wear.parent.mkdir(exist_ok=True)
        make_surfaces.BUILT = wear.parent
        make_surfaces.draw_wear()

    def plain(name, colour, roughness=0.8):
        material = bpy.data.materials.new(name)
        material.use_nodes = True
        node = material.node_tree.nodes["Principled BSDF"]
        node.inputs["Base Color"].default_value = (*colour, 1)
        node.inputs["Roughness"].default_value = roughness
        return material

    def at(p):  # from the axes of the game, centimetres and left-handed, to those of Blender
        return mathutils.Vector((p[0], -p[1], p[2])) * 0.01

    def sheet_of(corner, along, up, entry, spare, kind):
        """A flat piece of wall, floor or ceiling from `corner`; `along` and `up` are its sides, in the axes of the game."""
        corner, along, up = (mathutils.Vector(v) for v in (corner, along, up))
        points = [corner, corner + along, corner + along + up, corner + up]
        mesh = bpy.data.meshes.new("sheet")
        mesh.from_pydata([at(p) for p in points], [], [(0, 1, 2, 3)])
        mesh.update()
        if (mesh.polygons[0].normal.dot(at((150, 150, 130)) - mesh.polygons[0].center)) < 0:
            mesh.flip_normals()
        inside = [points[mesh.loops[i].vertex_index] for i in range(4)]
        if kind == 1:
            flat = [(p.x if along.x else p.y, -p.z) for p in inside]
            spots = [(p.x if along.x else p.y, p.z, 1.0) for p in inside]
        else:
            flat = [(p.x, p.y) for p in inside]
            spots = [(p.x, p.y, kind) for p in inside]
        grain = entry["look"].get("Grain", 0.0) if entry else 0.0
        if grain > 0.5 and (up.length > along.length) == (grain < 1.5):
            turned = [(b, a) for a, b in flat]
        else:
            turned = flat
        tile = entry["tile_cm"] if entry else 100.0
        for word, values, size in (("Uv", turned, tile), ("Near", flat, 97.0), ("Far", flat, 97.0 / 0.23)):
            mesh.uv_layers.new(name=word).data.foreach_set("uv", [c for a, b in values for c in (a / size, -b / size)])  # Blender counts pictures from the bottom
        mesh.attributes.new("Place", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", [float(c) for spot in spots for c in spot])
        mesh.materials.append(material_of(entry, wear) if entry else spare)
        thing = bpy.data.objects.new("sheet", mesh)
        scene.collection.objects.link(thing)

    white, grey, dark = plain("plain wall", (0.62, 0.61, 0.58)), plain("plain floor", (0.25, 0.24, 0.23), 0.6), plain("dark", (0.02, 0.02, 0.022), 0.6)
    wide, deep, split = WIDE + 200, DEEP + 200, 100.0 if "low" in places else 0.0
    # The corner is at x 0, y 0. One wall runs along x, the other along y, and the eye stands inside.
    sheet_of((0, 0, split), (wide, 0, 0), (0, 0, HIGH - split), places.get("wall"), white, 1)
    sheet_of((0, 0, split), (0, deep, 0), (0, 0, HIGH - split), places.get("wall"), white, 1)
    if split:
        sheet_of((0, 0.5, 0), (wide, 0, 0), (0, 0, split), places["low"], white, 1)
        sheet_of((0.5, 0, 0), (0, deep, 0), (0, 0, split), places["low"], white, 1)
    sheet_of((0, 0, 0), (wide, 0, 0), (0, deep, 0), places.get("floor"), grey, 2)
    sheet_of((0, 0, HIGH), (wide, 0, 0), (0, deep, 0), places.get("ceiling"), white, 3)

    def ball(centre, size):
        shape = bmesh.new()
        bmesh.ops.create_uvsphere(shape, u_segments=24, v_segments=16, radius=0.5)
        mesh = bpy.data.meshes.new("ball")
        shape.to_mesh(mesh)
        shape.free()
        mesh.materials.append(dark)
        thing = bpy.data.objects.new("ball", mesh)
        thing.location, thing.scale = at(centre), [v * 0.01 for v in size]
        scene.collection.objects.link(thing)

    # For the size: the frame of a door, 90 by 210, and somebody of 180.
    for low, high in (((0, 150, 0), (1.5, 156, 210)), ((0, 246, 0), (1.5, 252, 210)), ((0, 150, 210), (1.5, 252, 216))):
        shape = bmesh.new()
        bmesh.ops.create_cube(shape, size=1.0)
        mesh = bpy.data.meshes.new("frame")
        shape.to_mesh(mesh)
        shape.free()
        mesh.materials.append(dark)
        thing = bpy.data.objects.new("frame", mesh)
        thing.location, thing.scale = at([(a + b) / 2 for a, b in zip(low, high)]), [(b - a) * 0.01 for a, b in zip(low, high)]
        scene.collection.objects.link(thing)
    for (dx, z), size in (((0, 168), (17, 20, 24)), ((0, 126), (42, 25, 66)), ((-9, 50), (16, 18, 104)), ((9, 50), (16, 18, 104)), ((-25, 112), (10, 12, 66)), ((25, 112), (10, 12, 66))):
        ball((62 + dx * 0.7, 36 - dx * 0.7, z), size)

    def lamp(where, look, watts, size, colour):
        light = bpy.data.lights.new("lamp", "AREA")
        light.energy, light.size, light.color = watts, size, colour
        thing = bpy.data.objects.new("lamp", light)
        thing.location = at(where)
        thing.rotation_euler = (at(look) - at(where)).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(thing)

    lamp((470, 230, 170), (0, 60, 110), 62, 1.5, (0.86, 0.93, 1.0))  # a window on the right
    lamp((215, 26, 206), (215, 14, 0), 2.6, 0.10, (1.0, 0.66, 0.36))  # a warm lamp close to the wall
    lamp((215, 26, 208), (215, 14, 300), 1.6, 0.10, (1.0, 0.66, 0.36))
    world = bpy.data.worlds.new("Air")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.75, 0.85, 1.0, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.16
    scene.world = world
    eye = bpy.data.cameras.new("eye")
    eye.lens_unit, eye.angle, eye.clip_start = "FOV", math.radians(72), 0.02
    thing = bpy.data.objects.new("eye", eye)
    stand = (262, 330, 165)
    aim = (60, 60, 190 if set(places) == {"ceiling"} else 102 if set(places) == {"floor"} else 118)
    thing.location = at(stand)
    thing.rotation_euler = (at(aim) - at(stand)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(thing)
    scene.camera = thing
    scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.max_bounces, scene.cycles.sample_clamp_indirect = samples, True, 3, 3.0
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = 1.1
    scene.render.resolution_x, scene.render.resolution_y = 480, 440
    scene.render.image_settings.file_format, scene.render.image_settings.quality = "JPEG", 93
    scene.render.filepath = str(picture)
    bpy.ops.render.render(write_still=True)


def shader_defaults():
    """The numbers of the shader and what they are when a surface does not say, read without Unreal."""
    code = (ROOT / "Content" / "Python" / "peak_surface.py").read_text(encoding="utf-8")
    space = {}
    exec(code[code.index("NUMBERS = {") : code.index("# Sorts out")], space)  # our own two tables
    return space["NUMBERS"], space["COLOURS"]


def shoot(options):
    """Pictures of several rooms in one process, because starting Blender takes longer than a picture."""
    data = load()
    for job in options.jobs:
        names, picture = job.split("=")
        places = {}
        for name in names.split("+"):
            place = data["surfaces"][name]["on"]
            places["low" if place == "wall" and "wall" in places else place] = entry_of(data, name)
        room(places, pathlib.Path(picture))


def sheet(options):
    from PIL import Image, ImageDraw, ImageFont

    data = load()
    names = options.names or list(data["surfaces"])
    unknown = {part for name in names for part in name.split("+")} - set(data["surfaces"])
    if unknown:
        raise SystemExit(f"finishes.json has no {', '.join(sorted(unknown))}")
    with tempfile.TemporaryDirectory() as folder:
        pictures = [pathlib.Path(folder) / f"{i}.jpg" for i in range(len(names))]
        done = subprocess.run([sys.executable, str(pathlib.Path(__file__).resolve()), "shoot", *(f"{name}={picture}" for name, picture in zip(names, pictures))], capture_output=True, text=True)
        if not all(picture.is_file() for picture in pictures):
            raise SystemExit(done.stdout[-1500:] + done.stderr[-2500:])
        across = min(options.across, len(names))
        wide, high = 480, 462
        out = Image.new("RGB", (across * wide, math.ceil(len(names) / across) * high), "#1c1c1c")
        pen, font = ImageDraw.Draw(out), ImageFont.load_default(14)
        for i, (name, picture) in enumerate(zip(names, pictures)):
            x, y = i % across * wide, i // across * high
            out.paste(Image.open(picture), (x, y))
            pen.text((x + 6, y + 442), name, fill="#e8e8e8", font=font)
        target = pathlib.Path(options.picture)
        target.parent.mkdir(parents=True, exist_ok=True)
        out.save(target, quality=90)
        print(f"{len(names)} rooms in {target}")


def flat(options):
    """The colour pictures themselves, two repeats each way and tinted, side by side."""
    import numpy
    from finishes_draw import linear, shown
    from PIL import Image, ImageDraw

    data, side = load(), 480
    names = options.names or list(data["surfaces"])
    out = Image.new("RGB", (min(4, len(names)) * side, math.ceil(len(names) / 4) * (side + 16)), "#1c1c1c")
    pen = ImageDraw.Draw(out)
    for i, name in enumerate(names):
        entry = entry_of(data, name)
        picture = Image.open(decor.find_file(entry, entry["materials"]["surface"][options.role])).convert("RGB").resize((side // options.repeat,) * 2, Image.LANCZOS)
        colour = numpy.tile(numpy.asarray(picture), (options.repeat, options.repeat, 1))
        if options.role == "color":
            colour = shown(linear(colour) * numpy.array(entry["look"].get("Tint", (1, 1, 1))))
        x, y = i % 4 * side, i // 4 * (side + 16)
        out.paste(Image.fromarray(colour), (x, y))
        pen.text((x + 4, y + side + 2), f"{name} {entry['tile_cm']} cm x {options.repeat}", fill="#e8e8e8")
    out.save(options.picture, quality=90)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words = parser.add_subparsers(dest="word", required=True)
    one = words.add_parser("pin")
    one.add_argument("keys", nargs="+")
    one.add_argument("--texture", default="2k")
    one.set_defaults(run=pin)
    for word, run in (("build", build), ("list", listing)):
        one = words.add_parser(word)
        one.add_argument("names", nargs="*")
        one.set_defaults(run=run)
    one = words.add_parser("sheet")
    one.add_argument("picture")
    one.add_argument("names", nargs="*")
    one.add_argument("--across", type=int, default=4)
    one.set_defaults(run=sheet)
    one = words.add_parser("flat")
    one.add_argument("picture")
    one.add_argument("names", nargs="*")
    one.add_argument("--repeat", type=int, default=2)
    one.add_argument("--role", default="color", choices=ROLES)
    one.set_defaults(run=flat)
    one = words.add_parser("shoot")
    one.add_argument("jobs", nargs="+")
    one.set_defaults(run=shoot)
    options = parser.parse_args()
    return options.run(options)


if __name__ == "__main__":
    sys.exit(main())
