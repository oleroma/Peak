"""Imports the models and textures that Assets/manifest lists into /Game/Peak/Real, where PeakAssets.cpp finds them.

    UnrealEditor-Cmd.exe <path>/Peak.uproject -run=pythonscript -script="<path>/Content/Python/peak_assets.py"
    in the open editor, Output Log set to Cmd:  py peak_assets.py
    only some of them:                          py peak_assets.py --only Weapons Surfaces/Plaster
    again, even if nothing changed:             py peak_assets.py --again

Each asset remembers the manifest entry it was made from, so a second run only does what changed. When one asset fails,
the log says why, the game keeps its generated shape for that one, and the others go on. Assets/README.md describes the
manifest. The models are taken apart by Tools/assets/glb.py before Unreal sees them, because Unreal's own rules for
merging, naming and origins differ from file to file.
"""
import hashlib
import importlib
import json
import pathlib
import re
import struct
import sys
import time
import zlib

import unreal

ROOT = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.dont_write_bytecode = True
for folder in (ROOT / "Tools" / "assets", ROOT / "Content" / "Python"):
    if str(folder) not in sys.path:
        sys.path.insert(0, str(folder))
import fetch  # noqa: E402
import glb  # noqa: E402

VERSION = 1  # of this importer. Raising it imports everything again.
MESH_VERSION = 2  # of how static meshes are built. Raising it imports only them again, their textures stay.
REAL = "/Game/Peak/Real"
MASTERS = f"{REAL}/Masters"
TEXTURES = f"{REAL}/Textures"
STAGING = ROOT / "Saved" / "PeakImport"
TAG = "PeakImport"
ASSETS = unreal.EditorAssetLibrary
LIB = unreal.MaterialEditingLibrary
PROP = unreal.MaterialProperty


# --- Small helpers -------------------------------------------------------------------------------------------------

def digest(*parts):
    return hashlib.sha256(json.dumps(parts, sort_keys=True).encode("utf-8")).hexdigest()[:16]


def clean(name):
    return re.sub(r"[^A-Za-z0-9]+", "_", name).strip("_") or "Unnamed"


def existing(path):
    return ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None


def tag_of(path):
    """The signature an asset was made with, or nothing."""
    asset = existing(path)
    return str(ASSETS.get_metadata_tag(asset, TAG)) if asset else ""


def finish(asset, signature):
    ASSETS.set_metadata_tag(asset, TAG, signature)
    if not ASSETS.save_loaded_asset(asset, False):
        raise RuntimeError(f"{asset.get_name()} could not be saved")


def optional(target, **properties):
    """For settings that only some versions of Unreal have and that make no difference to whether the asset works."""
    for name, value in properties.items():
        try:
            target.set_editor_property(name, value)
        except Exception as error:
            unreal.log(f"Peak: {type(target).__name__}.{name} is not available: {error}")


def run_import(filename, folder, options=None):
    """Imports one file and waits for it. Returns the new assets."""
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(filename))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("replace_existing_settings", True)
    task.set_editor_property("save", False)
    if options is not None:
        task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    paths = [str(path) for path in task.get_editor_property("imported_object_paths")]
    return [asset for asset in (ASSETS.load_asset(path) for path in paths) if asset]


def named(assets, kind, folder, name):
    """The one asset of this kind among the imported ones, under the wanted name."""
    found = [asset for asset in assets if isinstance(asset, kind)]
    path = f"{folder}/{name}"
    if not found:
        asset = existing(path)
        if isinstance(asset, kind):
            return asset
        raise RuntimeError(f"Unreal made no {kind.__name__} out of the file (it made {[a.get_name() for a in assets]})")
    if len(found) > 1:
        raise RuntimeError(f"Unreal made {len(found)} assets instead of one: {[a.get_name() for a in found]}")
    if found[0].get_name() != name:
        if ASSETS.does_asset_exist(path):
            ASSETS.delete_asset(path)
        if not ASSETS.rename_loaded_asset(found[0], path):
            raise RuntimeError(f"{found[0].get_name()} could not be renamed to {name}")
    return found[0]


# --- Textures ------------------------------------------------------------------------------------------------------

def png(path, pixel):
    """A 4 x 4 picture of one colour."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = (b"\0" + bytes(pixel) * 4) * 4
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 4, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


# role: compression, sRGB, flip green, kind of texture group
ROLES = {
    "color": ("TC_DEFAULT", True, False, ""),
    "emissive": ("TC_DEFAULT", True, False, ""),
    "normal": ("TC_NORMALMAP", False, True, "_NORMAL_MAP"),  # ours are in the OpenGL form
    "orm": ("TC_MASKS", False, False, "_SPECULAR"),
    "mask": ("TC_MASKS", False, False, "_SPECULAR"),
    "sheet": ("TC_BC7", False, False, ""),  # numbers of a flipbook, see peak_fire.py
    "motion": ("TC_VECTOR_DISPLACEMENTMAP", False, False, ""),  # not compressed: 128 has to stay 128, or still smoke creeps
}


def texture_path(data, name, role, group="WORLD", most=0):
    """Where import_texture puts a picture, and its fingerprint."""
    signature = digest(VERSION, hashlib.sha256(data).hexdigest(), role, group, most)
    return f"{TEXTURES}/T_{clean(name)[:40]}_{role}_{signature[:8]}", signature


def import_texture(data, extension, name, role, group="WORLD", most=0):
    """Textures live together in one folder under a name with their fingerprint, so assets that share a picture share it here."""
    path, signature = texture_path(data, name, role, group, most)
    asset_name = path.rsplit("/", 1)[1]
    if tag_of(path) == signature:
        return ASSETS.load_asset(path)
    STAGING.mkdir(parents=True, exist_ok=True)
    staged = STAGING / f"{asset_name}{extension}"
    staged.write_bytes(data)
    texture = named(run_import(staged, TEXTURES), unreal.Texture2D, TEXTURES, asset_name)
    compression, colour, flip, suffix = ROLES[role]
    # Unreal guesses these from the picture, sometimes wrongly, so each is set here again.
    texture.set_editor_property("srgb", colour)
    texture.set_editor_property("compression_settings", getattr(unreal.TextureCompressionSettings, compression))
    texture.set_editor_property("flip_green_channel", flip)
    texture.set_editor_property("max_texture_size", int(most))
    optional(texture, lod_group=getattr(unreal.TextureGroup, f"TEXTUREGROUP_{group}{suffix}"), virtual_texture_streaming=False)
    finish(texture, signature)
    staged.unlink()
    return texture


def plain_texture(role):
    """What a master shows where an asset brings no picture. Its kind must match the sampler, so the engine's own won't do."""
    pixel = {"color": (255, 255, 255), "emissive": (255, 255, 255), "normal": (128, 128, 255), "orm": (255, 255, 255), "mask": (255, 255, 255),
             "sheet": (0, 0, 0), "motion": (128, 128, 0)}[role]
    STAGING.mkdir(parents=True, exist_ok=True)
    path = STAGING / "plain.png"
    png(path, pixel)
    return import_texture(path.read_bytes(), ".png", "Plain", role)


# --- Material graphs -----------------------------------------------------------------------------------------------

class Graph:
    """Builds a material node by node. A connection that Unreal refuses is an error, not a broken material."""

    def __init__(self, material):
        self.material = material
        self.at = 0

    def node(self, kind, **properties):
        self.at += 1
        node = LIB.create_material_expression(self.material, kind, -2400 + 260 * (self.at % 8), 160 * (self.at // 8))
        for name, value in properties.items():
            node.set_editor_property(name, value)
        return node

    def link(self, source, target, *names):
        """source is a node, or a node and the name of its output. The first input name that exists is used."""
        node, output = source if isinstance(source, tuple) else (source, "")
        for name in names or ("",):
            if LIB.connect_material_expressions(node, output, target, name):
                return target
        inputs = [str(name) for name in LIB.get_material_expression_input_names(target)]
        raise RuntimeError(f"{type(target).__name__} has no input {names}, only {inputs}")

    def out(self, source, name):
        node, output = source if isinstance(source, tuple) else (source, "")
        if not importlib.import_module("peak_shine").connect(node, output, name):
            raise RuntimeError(f"{name} could not be connected")

    def scalar(self, name, default):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=default)

    def vector(self, name, default):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*default))

    def constant(self, *value):
        if len(value) == 1:
            return self.node(unreal.MaterialExpressionConstant, r=value[0])
        return self.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*value, 0.0))

    def texture(self, name, role, uv=None):
        sampler = {"TC_DEFAULT": "COLOR", "TC_NORMALMAP": "NORMAL", "TC_MASKS": "MASKS"}[ROLES[role][0]]
        node = self.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=plain_texture(role),
                         sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}"))
        optional(node, sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        if uv is not None:
            self.link(uv, node, "UVs", "Coordinates")
        return node

    def code(self, code, output, **inputs):
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        node = self.node(unreal.MaterialExpressionCustom, code=code, inputs=pins,
                         output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_{output}"))
        for name, source in inputs.items():
            self.link(source, node, name)
        return node

    def mask(self, source, channels):
        node = self.node(unreal.MaterialExpressionComponentMask, **{channel: channel in channels for channel in "rgba"})
        return self.link(source, node)

    def cheap(self, full, low):
        """`full`, but `low` when r.MaterialQualityLevel is 0. What only `full` needs is not even computed then."""
        node = self.node(unreal.MaterialExpressionQualitySwitch)
        self.link(full, node, "Default")
        return self.link(low, node, "Low")

    def best(self, full, less):
        """`full` only when r.MaterialQualityLevel is 1 (high) or 3 (epic)."""
        node = self.node(unreal.MaterialExpressionQualitySwitch)
        self.link(less, node, "Default")
        self.link(full, node, "High")
        return self.link(full, node, "Epic")

    def picture(self, name, role):
        """A texture that the code of `code` samples by itself. An input called Map comes with its sampler MapSampler."""
        sampler = {"TC_DEFAULT": "COLOR", "TC_NORMALMAP": "NORMAL", "TC_MASKS": "MASKS"}[ROLES[role][0]]
        return self.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=plain_texture(role),
                         sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}"))

    def instance_data(self, first, default):
        """Numbers that belong to each instance, two or three of them. Only the vertex shader can read them, so they are handed on from there."""
        if len(default) == 3:
            read = self.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=first, const_default_value=unreal.LinearColor(*default, 0.0))
        else:
            read = self.node(unreal.MaterialExpressionAppendVector)
            for at, name in enumerate("AB"):
                self.link(self.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=first + at, const_default_value=default[at]), read, name)
        return self.link(read, self.node(unreal.MaterialExpressionVertexInterpolator))


def build_model(graph, cut_out=False):
    """Everything with its own texture coordinates: guns, people, furniture. Three texture samples, a fourth only for
    materials that are cut out by a mask or that glow, and two more for the damp ground outdoors."""
    import peak_surface
    colour, normal, orm = graph.texture("ColorMap", "color"), graph.texture("NormalMap", "normal"), graph.texture("OrmMap", "orm")
    # One model in many colours, such as the parts of a house front. The random number keeps two of the same colour apart.
    own = graph.code("return Colour * (1.0 + TintVary * (2.0 * Share - 1.0));", "FLOAT3", Colour=graph.instance_data(0, (1.0, 1.0, 1.0)),
                     Share=graph.node(unreal.MaterialExpressionPerInstanceRandom), TintVary=graph.scalar("TintVary", 0.06))
    tinted = graph.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name="TintPerInstance", default_value=False)
    graph.link(own, tinted, "True", "A")
    graph.link(graph.constant(1.0, 1.0, 1.0), tinted, "False", "B")
    base = graph.code(peak_surface.LIFT_DARK, "FLOAT3", Plain=graph.code("return Texel * Tint * Own;", "FLOAT3", Texel=(colour, "RGB"),
                                                                        Tint=graph.mask(graph.vector("Tint", (1.0, 1.0, 1.0, 1.0)), "rgb"), Own=tinted),
                      Lift=graph.scalar("Lift", 0.0))
    rest = graph.code("return float3(lerp(1.0, Orm.r, Occlusion), saturate(Orm.g * Roughness), saturate(Orm.b * Metallic));", "FLOAT3",
                      Orm=(orm, "RGB"), Occlusion=graph.scalar("Occlusion", 1.0), Roughness=graph.scalar("Roughness", 1.0),
                      Metallic=graph.scalar("Metallic", 1.0))
    bent = graph.code("return normalize(float3(Normal.xy * Strength, max(Normal.z, 0.05)));", "FLOAT3",
                      Normal=(normal, "RGB"), Strength=graph.scalar("NormalStrength", 1.0))
    # What lies out in the rain is damp in patches, which are laid over the city and not over the model.
    over = graph.mask(graph.node(unreal.MaterialExpressionWorldPosition), "rg")
    patches = {name: (graph.texture("WearMap", "mask", graph.link(over, graph.node(unreal.MaterialExpressionMultiply, const_b=1.0 / size), "A")), "RGB")
               for name, size in (("Near", 97.0), ("Far", 421.7))}
    film = graph.best(graph.code(peak_surface.RAIN_FILM, "FLOAT1", **patches, Up=graph.mask(graph.node(unreal.MaterialExpressionVertexNormalWS), "b"), Film=graph.scalar("Film", peak_surface.RAIN)),
                      graph.constant(0.0))
    rained = graph.code(peak_surface.RAIN_SHADE, "FLOAT2", Rain=film, Rough=graph.mask(rest, "g"))
    damp = graph.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name="Rained", default_value=False)
    graph.link(rained, damp, "True", "A")
    graph.link(graph.code("return float2(1.0, Rough);", "FLOAT2", Rough=graph.mask(rest, "g")), damp, "False", "B")
    graph.out(graph.code("return Base * Damp.x;", "FLOAT3", Base=base, Damp=damp), "MP_BASE_COLOR")
    graph.out(graph.mask(rest, "r"), "MP_AMBIENT_OCCLUSION")
    graph.out(graph.mask(damp, "g"), "MP_ROUGHNESS")
    graph.out(graph.mask(rest, "b"), "MP_METALLIC")
    graph.out(bent, "MP_NORMAL")
    glow = graph.code("return Texel * Glow;", "FLOAT3", Texel=(graph.texture("EmissiveMap", "emissive"), "RGB"),
                      Glow=graph.mask(graph.vector("Emissive", (0.0, 0.0, 0.0, 1.0)), "rgb"))
    switch = graph.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name="Glows", default_value=False)
    graph.link(glow, switch, "True", "A")
    graph.link(graph.constant(0.0, 0.0, 0.0), switch, "False", "B")
    # People get the light that a lit room throws back at them. PeakCharacter.cpp writes how much into their meshes, on all others it is 0.
    fill = graph.node(unreal.MaterialExpressionScalarParameter, parameter_name="Fill", default_value=0.0,
                      use_custom_primitive_data=True, primitive_data_index=0)
    lit = graph.code("return Glow + Base * (Rest.r * Fill * saturate(dot(Facing, Eye)));", "FLOAT3", Glow=switch, Base=base, Rest=rest, Fill=fill,
                     Facing=graph.node(unreal.MaterialExpressionPixelNormalWS), Eye=graph.node(unreal.MaterialExpressionCameraVectorWS))
    graph.out(lit, "MP_EMISSIVE_COLOR")
    if cut_out:
        graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        graph.material.set_editor_property("two_sided", True)
        choice = graph.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name="MaskInColorAlpha", default_value=False)
        graph.link((colour, "A"), choice, "True", "A")
        graph.link((graph.texture("MaskMap", "mask"), "R"), choice, "False", "B")
        graph.out(choice, "MP_OPACITY_MASK")


def build_model_cut_out(graph):
    build_model(graph, True)


def build_surface(graph):
    import peak_surface
    peak_surface.build(graph)


def build_street(graph):
    import peak_surface
    peak_surface.build_street(graph)


def build_flames(graph):
    import peak_fire
    peak_fire.build_flames(graph)


def build_smoke(graph):
    import peak_fire
    peak_fire.build_smoke(graph)


def build_mark(graph):
    import peak_marks
    peak_marks.build_stain(graph)


def build_mark_cover(graph):
    import peak_marks
    peak_marks.build_cover(graph)


MASTER_BUILDERS = {"M_RealModel": (5, build_model), "M_RealModelCutOut": (5, build_model_cut_out), "M_RealSurface": (4, build_surface), "M_RealStreet": (3, build_street),
                   "M_RealFlames": (2, build_flames), "M_RealSmoke": (2, build_smoke),
                   "M_RealMark": (1, build_mark), "M_RealMarkCover": (1, build_mark_cover)}
MADE = {}


def master(name):
    """The master material, built when it is missing or from an older recipe."""
    if name in MADE:
        if isinstance(MADE[name], str):
            raise RuntimeError(MADE[name])
        return MADE[name]
    version, build = MASTER_BUILDERS[name]
    path, signature = f"{MASTERS}/{name}", f"{VERSION}.{version}"
    material = existing(path)
    try:
        if tag_of(path) != signature:
            if material:
                for _ in range(20):  # one call can leave some behind
                    if LIB.get_num_material_expressions(material) == 0:
                        break
                    LIB.delete_all_material_expressions(material)
            else:
                material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MASTERS, unreal.Material, unreal.MaterialFactoryNew())
            material.set_editor_property("used_with_instanced_static_meshes", True)
            if name.startswith("M_RealModel"):
                material.set_editor_property("used_with_skeletal_mesh", True)
                material.set_editor_property("used_with_morph_targets", True)
            optional(material, used_with_static_mesh=True, used_with_nanite=name not in ("M_RealFlames", "M_RealSmoke", "M_RealMark"))
            build(Graph(material))
            LIB.recompile_material(material)
            finish(material, signature)
            unreal.log(f"Peak: built {name}")
        MADE[name] = material
    except Exception as error:
        MADE[name] = f"{name} could not be built: {error}"
        raise RuntimeError(MADE[name])
    return material


def make_instance(path, parent, textures, scalars, vectors, switches=None):
    folder, name = path.rsplit("/", 1)
    instance = existing(path)
    if not isinstance(instance, unreal.MaterialInstanceConstant):
        instance = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if not instance:
        raise RuntimeError(f"{name} could not be made")
    LIB.set_material_instance_parent(instance, parent)
    LIB.clear_all_material_instance_parameters(instance)

    # The setters may answer False although the value is set (UE-291403), so the value is read back instead.
    for parameter, value in textures.items():
        LIB.set_material_instance_texture_parameter_value(instance, parameter, value)
        if LIB.get_material_instance_texture_parameter_value(instance, parameter) != value:
            unreal.log_warning(f"Peak: {name} did not take the texture {parameter}")
    for parameter, value in scalars.items():
        LIB.set_material_instance_scalar_parameter_value(instance, parameter, float(value))
        if abs(LIB.get_material_instance_scalar_parameter_value(instance, parameter) - value) > 1e-3:
            unreal.log_warning(f"Peak: {name} did not take {parameter} = {value}")
    for parameter, value in vectors.items():
        wanted = [float(v) for v in value][:3]
        LIB.set_material_instance_vector_parameter_value(instance, parameter, unreal.LinearColor(*wanted, 1.0))
        now = LIB.get_material_instance_vector_parameter_value(instance, parameter)
        if max(abs(a - b) for a, b in zip((now.r, now.g, now.b), wanted)) > 1e-3:
            unreal.log_warning(f"Peak: {name} did not take {parameter} = {wanted}")
    for parameter, value in (switches or {}).items():
        LIB.set_material_instance_static_switch_parameter_value(instance, parameter, bool(value))
        if bool(LIB.get_material_instance_static_switch_parameter_value(instance, parameter)) != bool(value):
            unreal.log_warning(f"Peak: {name} did not take {parameter} = {value}")
    LIB.update_material_instance(instance)
    ASSETS.save_loaded_asset(instance, False)
    return instance


# --- Kinds of assets ------------------------------------------------------------------------------------------------

def group_of(entry):
    top = entry["id"].split("/")[0].lower()
    return "WEAPON" if top.startswith("weapon") else "CHARACTER" if entry["kind"] == "skeletal_mesh" else "WORLD"


def file_at(entry, path):
    for file in entry["files"]:
        if file["path"] == path:
            return fetch.place_of(file)
    raise ValueError(f"{path} is not among the files of the entry")


def paint_material(entry, name, path, folder):
    """Lacquer in the colour that the game gives it, with dust and wear painted for this model alone: see PAINT in peak_shine.py."""
    parent = existing("/Game/Peak/M_Paint")
    if not parent:
        raise RuntimeError("M_Paint is not there yet. init_unreal.py makes it when the editor starts")
    picture = file_at(entry, path)
    texture = import_texture(picture.read_bytes(), picture.suffix.lower(), picture.stem, "mask", group_of(entry), entry.get("max_texture", 0))
    return make_instance(f"{folder}/MI_{entry['id'].rsplit('/', 1)[-1]}_{clean(name)}", parent, {"MaskMap": texture}, {"Masked": 1.0}, {})


def model_material(entry, name, given, own, folder):
    """An instance for one material: pictures from the manifest, and what it doesn't name from the model file itself."""
    import peak_surface
    unknown = set(given) - {"color", "normal", "orm", "mask", "emissive", "tint", "tinted", "roughness", "metallic", "occlusion", "glow", "normal_strength"}
    if unknown:
        raise ValueError(f"material {name} has unknown fields {sorted(unknown)}")
    if name == "Paint" and "mask" in given:
        return paint_material(entry, name, given["mask"], folder)
    named_here = {role: given[role] for role in ROLES if given.get(role, "alpha") != "alpha"}
    if named_here:  # pictures in the manifest replace all of the file's own, which are often the same in worse form
        own = {}
        paths = {role: file_at(entry, path) for role, path in named_here.items()}
        pictures = {role: (path.read_bytes(), path.suffix.lower(), path.stem) for role, path in paths.items()}
    else:
        pictures = {role: (*picture, f"{entry['id']}_{name}") for role, picture in own["pictures"].items()}
    glow = given.get("glow", own.get("emissive", (1.0, 1.0, 1.0) if "emissive" in named_here else (0.0, 0.0, 0.0)))
    glows = any(value > 0.0 for value in glow)
    if not glows:
        pictures.pop("emissive", None)
    textures = {f"{role.capitalize()}Map": import_texture(data, extension, title, role, group_of(entry), entry.get("max_texture", 0))
                for role, (data, extension, title) in pictures.items()}
    # With a picture these are factors, without one they are the values themselves.
    has_orm = "orm" in pictures
    scalars = {"Occlusion": given.get("occlusion", own.get("occlusion", 1.0)) if has_orm else 0.0,
               "Roughness": given.get("roughness", own.get("roughness", 1.0 if has_orm else 0.7)),
               "Metallic": given.get("metallic", own.get("metallic", 1.0 if has_orm else 0.0)),
               "NormalStrength": given.get("normal_strength", 1.0), "Lift": peak_surface.lift_of(entry)}
    in_alpha = given.get("mask") == "alpha" or (own.get("cut_out", False) and "mask" not in given)
    cut_out = in_alpha or "mask" in given
    vectors = {"Tint": given.get("tint", own.get("tint", (1.0, 1.0, 1.0))), "Emissive": glow}
    switches = {"Glows": glows, "TintPerInstance": bool(given.get("tinted")), "Rained": peak_surface.is_rained(entry)}
    if switches["Rained"]:
        textures["WearMap"] = import_texture(peak_surface.WEAR_MAP.read_bytes(), ".png", "Wear", "mask")
    if cut_out:
        switches["MaskInColorAlpha"] = in_alpha
    asset = f"{folder}/MI_{entry['id'].rsplit('/', 1)[-1]}_{clean(name)}"
    return make_instance(asset, master("M_RealModelCutOut" if cut_out else "M_RealModel"), textures, scalars, vectors, switches)


def materials_for(entry, model, folder):
    given, own = entry.get("materials", {}), glb.looks(model)
    absent = sorted(set(given) - set(own))
    if absent:
        raise ValueError(f"the file has no material {', '.join(absent)}, only {sorted(own)}")
    return {clean(name): model_material(entry, name, given.get(name, {}), own[name], folder) for name in own}


def mesh_options(name, skeletal):
    """Import settings: only the mesh, without materials, textures or anything else that Unreal would add."""
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    optional(pipeline, asset_name=name, use_source_name_for_asset=True)
    mesh = pipeline.get_editor_property("mesh_pipeline")
    optional(mesh, import_static_meshes=not skeletal, import_skeletal_meshes=skeletal, build_nanite=False, generate_lightmap_u_vs=False,
             collision=False, import_collision=False, create_physics_asset=False)
    if skeletal:
        optional(mesh, import_morph_targets=True)
    else:
        optional(mesh, combine_static_meshes=True)
    common = pipeline.get_editor_property("common_meshes_properties")
    optional(common, recompute_normals=False, recompute_tangents=True, use_mikk_t_space=True, bake_meshes=True)
    material = pipeline.get_editor_property("material_pipeline")
    optional(material, import_materials=False)
    optional(material.get_editor_property("texture_pipeline"), import_textures=False)
    if not skeletal:
        optional(pipeline.get_editor_property("animation_pipeline"), import_animations=False)
    options = unreal.InterchangePipelineStackOverride()
    options.add_pipeline(pipeline)
    return options


def assign(mesh, field, materials):
    """Puts our materials into the slots of the mesh, which are named after the materials in the file."""
    slots = mesh.get_editor_property(field)
    changed = []
    for index, slot in enumerate(slots):
        names = [clean(str(slot.get_editor_property(key))) for key in ("imported_material_slot_name", "material_slot_name")]
        found = next((materials[name] for name in names if name in materials), None)
        if found is None and len(slots) == 1 and len(materials) == 1:
            found = next(iter(materials.values()))
        if found is None:
            if "None" in names:  # triangles without a material
                found = master("M_RealModel")
            else:
                raise RuntimeError(f"slot {index} of {mesh.get_name()} is called {names}, the materials {sorted(materials)}")
        slot.set_editor_property("material_interface", found)
        changed.append(slot)
    mesh.set_editor_property(field, changed)


def check_bounds(mesh, low, high):
    """Axes and size can only be wrong together with the bounds, so this finds an importer that sees glTF differently than we do."""
    box = mesh.get_bounding_box()
    got = [[getattr(corner, axis) for axis in "xyz"] for corner in (box.min, box.max)]
    slack = 0.5 + 0.01 * max(b - a for a, b in zip(low, high))
    if any(abs(a - b) > slack for a, b in zip(got[0] + got[1], low + high)):
        said = "{} to {}".format(*[[round(value, 1) for value in corner] for corner in got])
        raise RuntimeError(f"{mesh.get_name()} reaches from {said} cm, expected {[round(v, 1) for v in low]} to {[round(v, 1) for v in high]}")


def takes_nanite(entry, mesh, materials):
    """Nanite draws no glass, and the slots called Glass get the game's own. Guns are few, small and always close, so it gains them nothing."""
    names = {clean(str(slot.get_editor_property(key))) for slot in mesh.get_editor_property("static_materials")
             for key in ("imported_material_slot_name", "material_slot_name")}
    if entry["id"].startswith("Weapons/") or "Glass" in names:
        return False
    shown = [material for name, material in materials.items() if name in names or len(materials) == 1]
    return all(material.get_base_material().get_editor_property("blend_mode") in (unreal.BlendMode.BLEND_OPAQUE, unreal.BlendMode.BLEND_MASKED)
               for material in shown)


def import_static(entry, folder, name):
    model = glb.Model(file_at(entry, entry["main"]))
    pieces = glb.split(model, entry.get("parts"), entry.get("place"))
    materials = materials_for(entry, model, folder)
    tools = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    meshes = []
    for part, piece in pieces.items():
        asset_name = f"SM_{name}_{part}" if part else f"SM_{name}"
        staged = STAGING / f"{asset_name}.glb"
        glb.write_piece(staged, asset_name, model, piece)
        mesh = named(run_import(staged, folder, mesh_options(asset_name, False)), unreal.StaticMesh, folder, asset_name)
        staged.unlink()
        check_bounds(mesh, *piece.bounds_cm())

        low, high = piece.bounds_cm()
        size = max(end - start for start, end in zip(low, high))
        settings = tools.get_lod_build_settings(mesh, 0)
        # Distance fields are for cards that trace no rays, and one of a cup is only memory.
        optional(settings, generate_lightmap_u_vs=False, recompute_normals=False, recompute_tangents=True, use_mikk_t_space=True,
                 distance_field_resolution_scale=1.0 if size > 60.0 else 0.0)
        tools.set_lod_build_settings(mesh, 0, settings)
        nanite = tools.get_nanite_settings(mesh)
        nanite.set_editor_property("enabled", takes_nanite(entry, mesh, materials))
        # What rays meet is a simple copy. It must not be much simpler than what one sees, or shadows float beside their things.
        nanite.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
        nanite.set_editor_property("fallback_percent_triangles", min(1.0, 20000.0 / max(piece.triangles, 1)))
        nanite.set_editor_property("fallback_relative_error", 0.0)
        if entry.get("keep_area"):  # leaves, which would thin out with the distance
            shapes = getattr(unreal, "NaniteShapePreservation", None)
            optional(nanite, **({"shape_preservation": shapes.PRESERVE_AREA} if shapes else {"preserve_area": True}))
        tools.set_nanite_settings(mesh, nanite, True)
        shares = entry.get("lods", [1.0])
        # Small parts gain nothing from levels of detail, each level is a draw call of its own.
        if len(shares) > 1 and piece.triangles > 300:
            options = unreal.StaticMeshReductionOptions()
            options.set_editor_property("auto_compute_lod_screen_size", False)
            levels = []
            for index, share in enumerate(shares):
                level = unreal.StaticMeshReductionSettings()
                level.set_editor_property("percent_triangles", float(share))
                level.set_editor_property("screen_size", float(entry.get("lod_sizes", (1.0, 0.25, 0.08, 0.03))[index]))
                levels.append(level)
            options.set_editor_property("reduction_settings", levels)
            if tools.set_lods(mesh, options) != len(shares):
                unreal.log_warning(f"Peak: {asset_name} did not get its {len(shares)} levels of detail")
        tools.remove_collisions(mesh)
        collision = entry.get("collision", "none")
        if collision == "box":
            tools.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
        elif collision == "convex":
            tools.set_convex_decomposition_collisions(mesh, 6, 16, 100000)
        elif collision != "none":
            raise ValueError(f"collision is {collision}, not box, convex or none")
        assign(mesh, "static_materials", materials)
        ASSETS.save_loaded_asset(mesh, False)
        meshes.append(mesh)
        unreal.log(f"Peak: {asset_name}, {piece.triangles} triangles, {tools.get_lod_count(mesh)} levels of detail")
    return meshes


def import_skeletal(entry, folder, name):
    if entry.get("parts"):
        raise ValueError("a skeletal mesh cannot have parts")
    model = glb.Model(file_at(entry, entry["main"]))
    materials = materials_for(entry, model, folder)
    asset_name = f"SK_{name}"
    staged = STAGING / f"{asset_name}.glb"
    glb.write_skinned(staged, model, entry.get("place"))
    made = run_import(staged, folder, mesh_options(asset_name, True))
    mesh = named(made, unreal.SkeletalMesh, folder, asset_name)
    staged.unlink()
    assign(mesh, "materials", materials)
    shares = entry.get("lods", [1.0])
    if len(shares) > 1:
        # Skeletal levels take Unreal's standard steps: each has half the triangles of the one before.
        if not unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).regenerate_lod(mesh, len(shares)):
            unreal.log_warning(f"Peak: {asset_name} did not get its {len(shares)} levels of detail")
    for asset in made:
        if asset != mesh:
            ASSETS.save_loaded_asset(asset, False)
    ASSETS.save_loaded_asset(mesh, False)
    return [mesh]


def street_map():
    """The entry with the map of the whole street, which another thread draws. Until there is one, the street uses the picture it names itself."""
    return next((entry for entry in fetch.entries() if entry["id"].endswith("/StreetMap")), None)


def import_surface(entry, folder, name):
    import peak_surface
    pictures = {role: file_at(entry, path) for role, path in entry["materials"]["surface"].items()}
    absent = {"color", "normal", "orm"} - set(pictures)
    if absent and entry["id"] != "Surfaces/StreetMap":
        raise ValueError(f"the surface has no {', '.join(sorted(absent))}")
    drawn = street_map() if "street" in pictures else None
    if drawn:
        problem = next(filter(None, map(fetch.fetch, drawn["files"])), None)
        if problem:
            raise RuntimeError(problem)
        pictures["street"] = file_at(drawn, drawn["materials"]["surface"]["street"])
    textures = {}
    for role, path in pictures.items():
        parameter, kind = peak_surface.PICTURES[role]
        most = 0 if role in ("street", "detail") else entry.get("max_texture", 0)
        textures[parameter] = import_texture(path.read_bytes(), path.suffix.lower(), path.stem, kind, "WORLD", most)
    textures["WearMap"] = import_texture(peak_surface.WEAR_MAP.read_bytes(), ".png", "Wear", "mask")
    scalars, vectors = peak_surface.parameters(entry)
    parent = master("M_RealStreet" if peak_surface.is_street(entry) else "M_RealSurface")
    return [make_instance(f"{folder}/MI_{name}", parent, textures, scalars, vectors, peak_surface.switches(entry))]


def import_flipbook(entry, folder, name):
    import peak_fire
    parent, given, scalars = peak_fire.parameters(entry)
    textures = {}
    for role in ("sheet", "motion"):
        path = file_at(entry, given[role])
        textures[role.capitalize()] = import_texture(path.read_bytes(), path.suffix.lower(), path.stem, role, "EFFECTS")
    return [make_instance(f"{folder}/MI_{name}", master(parent), textures, scalars, {})]


def import_mark(entry, folder, name):
    import peak_marks
    parent, scalars = peak_marks.parameters(entry)
    textures = {}
    for role, path in entry["materials"]["mark"].items():
        if role in ROLES:
            picture = file_at(entry, path)
            textures[f"{role.capitalize()}Map"] = import_texture(picture.read_bytes(), picture.suffix.lower(), picture.stem, role, "WORLD", entry.get("max_texture", 0))
    if parent == "M_RealMark":
        textures.pop("NormalMap", None)
    return [make_instance(f"{folder}/MI_{name}", master(parent), textures, scalars, {})]


IMPORTERS = {"static_mesh": import_static, "skeletal_mesh": import_skeletal, "surface": import_surface, "flipbook": import_flipbook, "mark": import_mark}
PREFIXES = {"static_mesh": "SM_", "skeletal_mesh": "SK_", "surface": "MI_", "flipbook": "MI_", "mark": "MI_"}


def signature_of(entry):
    """Changes with everything that can change the asset, but not with its credits."""
    import peak_surface
    kept = {key: value for key, value in entry.items() if key not in ("title", "author", "licence", "source", "sources", "changes", "files", "decor")}
    files = list(entry["files"])
    if "street" in entry.get("materials", {}).get("surface", {}):
        files += (street_map() or {"files": []})["files"]
    recipe = f"{VERSION}.{MESH_VERSION}" if entry["kind"] == "static_mesh" else VERSION
    if entry["kind"] == "static_mesh" and peak_surface.is_rained(entry):
        recipe += " rained on"
    if peak_surface.lift_of(entry):
        recipe = f"{recipe} lifted {peak_surface.lift_of(entry)}"
    return digest(recipe, kept, sorted((file["path"], file["sha256"]) for file in files))


def expected(entry):
    """The assets that must exist for the entry to count as done. The first carries the signature."""
    name = entry["id"].rsplit("/", 1)[-1]
    first = f"{REAL}/{entry['id']}/{PREFIXES[entry['kind']]}{name}"
    parts = [f"{first}_{part}" for part in sorted(set(entry.get("parts", {}).values()))]
    return [first, *parts]


def is_done(entry):
    """Whether everything of it was made, and from this very entry."""
    return tag_of(expected(entry)[0]) == signature_of(entry) and all(ASSETS.does_asset_exist(path) for path in expected(entry))


def import_entry(entry):
    problems = [problem for problem in (fetch.fetch(file) for file in entry["files"]) if problem]
    if problems:
        raise RuntimeError("; ".join(problems))
    folder, name = f"{REAL}/{entry['id']}", entry["id"].rsplit("/", 1)[-1]
    made = IMPORTERS[entry["kind"]](entry, folder, name)
    absent = [path for path in expected(entry) if not ASSETS.does_asset_exist(path)]
    if absent:
        # A file whose triangles all belong to parts has no main mesh, and nobody would find the signature.
        raise RuntimeError(f"nothing was made for {', '.join(absent)}")
    main = ASSETS.load_asset(expected(entry)[0])
    finish(main, signature_of(entry))
    return made


def main(arguments):
    only = [word for word in arguments if not word.startswith("--")]
    again = "--again" in arguments
    started, done, kept, failed = time.time(), 0, 0, []
    try:
        entries = fetch.entries()
    except Exception as error:
        unreal.log_error(f"Peak: the manifest cannot be read, nothing was imported: {error}")
        return 1
    entries = [entry for entry in entries if entry["kind"] not in ("motion", "sound")]  # listed for the credits: the game reads them itself
    if only:
        entries = [entry for entry in entries if any(entry["id"] == word or entry["id"].startswith(word.rstrip("/") + "/") for word in only)]
    STAGING.mkdir(parents=True, exist_ok=True)
    # Without a window there is no content browser to show the new assets in, and asking for it ends the program.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.SyncToBrowser 0")
    # It brings the StaticMeshEditorSubsystem, and only the open editor has loaded it by itself.
    unreal.load_module("StaticMeshEditor")
    with unreal.ScopedSlowTask(max(len(entries), 1), "Importing real models") as progress:
        for entry in entries:
            progress.enter_progress_frame(1, entry["id"])
            try:
                if entry["kind"] not in IMPORTERS:
                    raise ValueError(f"kind {entry['kind']} is unknown")
                if not again and is_done(entry):
                    kept += 1
                    continue
                import_entry(entry)
                done += 1
                unreal.log(f"Peak: imported {entry['id']}")
            except Exception as error:
                failed.append(entry["id"])
                unreal.log_warning(f"Peak: could not import {entry['id']}: {error}")
            if (done + len(failed)) % 10 == 0:
                unreal.SystemLibrary.collect_garbage()
    for name in MASTER_BUILDERS:  # a new recipe reaches the assets that did not change, too
        if existing(f"{MASTERS}/{name}"):
            try:
                master(name)
            except Exception as error:
                failed.append(name)
                unreal.log_warning(f"Peak: {error}")
    try:
        importlib.import_module("peak_shine").renew()
    except Exception as error:
        failed.append("Shine")
        unreal.log_warning(f"Peak: {error}")
    summary = f"Peak: {done} imported, {kept} unchanged, {len(failed)} failed of {len(entries)} assets in {time.time() - started:.0f} s"
    (unreal.log_warning if failed else unreal.log)(summary + (f". Failed: {', '.join(failed)}" if failed else ""))
    return 1 if failed else 0


# "UnrealEditor.exe -game" cannot make assets.
if __name__ == "__main__" and unreal.is_editor():
    main(sys.argv[1:])
