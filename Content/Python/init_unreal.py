"""Creates the project's materials the first time the editor opens.

Unreal runs this file on startup. Materials are binary assets, so generating them from here keeps the
repository readable. Each material remembers the version of the recipe it was made from. One of the current
version is left alone, so edit it freely in the editor; raising the version below rebuilds it in place.
The game falls back to a plain engine material when they are missing.
"""
import unreal

FOLDER = "/Game/Peak"
LIB = unreal.MaterialEditingLibrary
PROP = unreal.MaterialProperty
VERSION_TAG = "PeakVersion"


def node(material, kind, x, y, **properties):
    expression = LIB.create_material_expression(material, kind, x, y)
    for name, value in properties.items():
        expression.set_editor_property(name, value)
    return expression


def colour(material, x, y, default):
    return node(material, unreal.MaterialExpressionVectorParameter, x, y,
                parameter_name="Color", default_value=unreal.LinearColor(*default))


def scalar(material, x, y, name, default):
    return node(material, unreal.MaterialExpressionScalarParameter, x, y,
                parameter_name=name, default_value=default)


def noise(material, x, y, position, footprint, **properties):
    """Unreal's cheapest noise: one lookup per level in a small texture that the engine always has."""
    expression = node(material, unreal.MaterialExpressionNoise, x, y,
                      noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX3D, turbulence=False, **properties)
    LIB.connect_material_expressions(position, "", expression, "Position")
    if not LIB.connect_material_expressions(footprint, "", expression, "FilterWidth"):
        unreal.log_warning("Peak: noise is not filtered, so distant walls may flicker")
    return expression


def blend(material, x, y, low, high, amount):
    """Between two colours."""
    ends = [node(material, unreal.MaterialExpressionConstant3Vector, x - 250, y + 90 * index,
                 constant=unreal.LinearColor(*end)) for index, end in enumerate((low, high))]
    mix = node(material, unreal.MaterialExpressionLinearInterpolate, x, y)
    LIB.connect_material_expressions(ends[0], "", mix, "A")
    LIB.connect_material_expressions(ends[1], "", mix, "B")
    LIB.connect_material_expressions(amount, "", mix, "Alpha")
    return mix


def times(material, x, y, a, b=None, **properties):
    product = node(material, unreal.MaterialExpressionMultiply, x, y, **properties)
    LIB.connect_material_expressions(a, "", product, "A")
    if b is not None:
        LIB.connect_material_expressions(b, "", product, "B")
    return product


def build_surface(material):
    """Concrete, plaster, metal and wood: grime, grain and a slightly uneven face, all in world space, so blocks never repeat."""
    position = node(material, unreal.MaterialExpressionWorldPosition, -1900, 100)
    # The width of a pixel in the world at 720p. Noise finer than that fades out instead of flickering.
    footprint = times(material, -1700, 500, node(material, unreal.MaterialExpressionPixelDepth, -1900, 500), const_b=0.002)

    # Grime is stretched downwards, the way rain draws it.
    stretch = node(material, unreal.MaterialExpressionConstant3Vector, -1900, -60, constant=unreal.LinearColor(1.0, 1.0, 0.4, 0.0))
    grime = noise(material, -1400, -60, times(material, -1650, -60, position, stretch), footprint,
                  scale=0.006, levels=3, output_min=0.0, output_max=1.0)
    grain = noise(material, -1400, 160, position, footprint, scale=0.09, levels=2, output_min=0.84, output_max=1.1)

    tint = blend(material, -1000, -100, (0.55, 0.51, 0.46, 0.0), (1.17, 1.16, 1.15, 0.0), grime)
    base = times(material, -600, -160, colour(material, -900, -300, (0.4, 0.4, 0.4, 1.0)), times(material, -800, -60, tint, grain))
    LIB.connect_material_property(base, "", PROP.MP_BASE_COLOR)

    # Dirty places shine a little more, as if still damp.
    damp = node(material, unreal.MaterialExpressionLinearInterpolate, -1000, 260, const_a=0.78, const_b=1.08)
    LIB.connect_material_expressions(grime, "", damp, "Alpha")
    rough = times(material, -600, 260, scalar(material, -900, 380, "Roughness", 0.85), times(material, -800, 200, damp, grain))
    LIB.connect_material_property(rough, "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(scalar(material, -600, 420, "Metallic", 0.0), "", PROP.MP_METALLIC)

    # Two noises tilt the surface. They use the axes unevenly, so every wall, floor and slope gets some of it.
    tilts = []
    for index, offset in enumerate((37.0, 91.0)):
        shifted = node(material, unreal.MaterialExpressionAdd, -1650, 640 + 160 * index, const_b=offset)
        LIB.connect_material_expressions(position, "", shifted, "A")
        tilts.append(noise(material, -1400, 640 + 160 * index, shifted, footprint,
                           scale=0.035, levels=1, output_min=-1.0, output_max=1.0))
    directions = []
    for index, (tilt, direction) in enumerate(zip(tilts, ((0.8, -0.5, 0.33, 0.0), (0.45, 0.8, -0.4, 0.0)))):
        axis = node(material, unreal.MaterialExpressionConstant3Vector, -1200, 700 + 160 * index, constant=unreal.LinearColor(*direction))
        directions.append(times(material, -1000, 640 + 160 * index, tilt, axis))
    bend = node(material, unreal.MaterialExpressionAdd, -800, 700)
    LIB.connect_material_expressions(directions[0], "", bend, "A")
    LIB.connect_material_expressions(directions[1], "", bend, "B")
    normal = node(material, unreal.MaterialExpressionAdd, -400, 640)
    LIB.connect_material_expressions(node(material, unreal.MaterialExpressionVertexNormalWS, -600, 560), "", normal, "A")
    LIB.connect_material_expressions(times(material, -600, 700, bend, scalar(material, -800, 860, "Unevenness", 0.12)), "", normal, "B")
    unit = node(material, unreal.MaterialExpressionNormalize, -250, 640)
    LIB.connect_material_expressions(normal, "", unit, "")
    material.set_editor_property("tangent_space_normal", False)
    LIB.connect_material_property(unit, "", PROP.MP_NORMAL)


def build_body(material):
    """People and guns. They move, so a pattern fixed in the world would slide over them."""
    LIB.connect_material_property(colour(material, -400, -100, (0.4, 0.4, 0.4, 1.0)), "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(scalar(material, -400, 120, "Roughness", 0.75), "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(scalar(material, -400, 220, "Metallic", 0.0), "", PROP.MP_METALLIC)


def build_glass(material):
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    LIB.connect_material_property(colour(material, -400, -100, (0.32, 0.45, 0.47, 1.0)), "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(scalar(material, -400, 120, "Opacity", 0.22), "", PROP.MP_OPACITY)
    LIB.connect_material_property(scalar(material, -400, 220, "Roughness", 0.06), "", PROP.MP_ROUGHNESS)


def build_blood(material):
    LIB.connect_material_property(colour(material, -400, -100, (0.11, 0.003, 0.002, 1.0)), "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(scalar(material, -400, 120, "Roughness", 0.18), "", PROP.MP_ROUGHNESS)


def build_glow(material):
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    LIB.connect_material_property(colour(material, -400, -100, (40.0, 18.0, 5.0, 1.0)), "", PROP.MP_EMISSIVE_COLOR)


def build_blob(material, blend_mode, target, opacity):
    """Soft-edged and unlit: spheres that fade towards their outline read as flames and smoke."""
    material.set_editor_property("blend_mode", blend_mode)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    edge = node(material, unreal.MaterialExpressionFresnel, -900, 100, exponent=1.0, base_reflect_fraction=0.0)
    middle = node(material, unreal.MaterialExpressionOneMinus, -700, 100)
    LIB.connect_material_expressions(edge, "", middle, "")
    soft = node(material, unreal.MaterialExpressionPower, -520, 100, const_exponent=2.5)
    LIB.connect_material_expressions(middle, "", soft, "Base")
    fade = node(material, unreal.MaterialExpressionMultiply, -300, 100)
    LIB.connect_material_expressions(soft, "", fade, "A")
    LIB.connect_material_expressions(scalar(material, -520, 260, "Opacity", opacity), "", fade, "B")
    LIB.connect_material_property(fade, "", PROP.MP_OPACITY)
    LIB.connect_material_property(colour(material, -400, -100, target), "", PROP.MP_EMISSIVE_COLOR)


def build_fire(material):
    build_blob(material, unreal.BlendMode.BLEND_ADDITIVE, (9.0, 2.6, 0.45, 1.0), 0.6)


def build_smoke(material):
    build_blob(material, unreal.BlendMode.BLEND_TRANSLUCENT, (0.02, 0.022, 0.022, 1.0), 0.55)


def version_of(material):
    """Materials from before versions were kept have no tag and count as the first."""
    tag = str(unreal.EditorAssetLibrary.get_metadata_tag(material, VERSION_TAG))
    return int(tag) if tag.isdigit() else 1


def clear(material):
    """Empties a material for rebuilding, keeping the asset and so everything that points to it."""
    for _ in range(20):  # a single call can leave some behind
        if LIB.get_num_material_expressions(material) == 0:
            return
        LIB.delete_all_material_expressions(material)
    raise RuntimeError("old nodes could not be removed")


# Raise a version to replace the materials that older copies of this script left on someone's disk.
MATERIALS = (
    ("M_Surface", 2, build_surface),
    ("M_Body", 1, build_body),
    ("M_Glass", 1, build_glass),
    ("M_Blood", 1, build_blood),
    ("M_Glow", 1, build_glow),
    ("M_Fire", 1, build_fire),
    ("M_Smoke", 1, build_smoke),
)


def main():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for name, version, build in MATERIALS:
        path = f"{FOLDER}/{name}"
        try:
            if unreal.EditorAssetLibrary.does_asset_exist(path):
                material = unreal.EditorAssetLibrary.load_asset(path)
                if version_of(material) >= version:
                    continue
                clear(material)
            else:
                material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
            material.set_editor_property("used_with_instanced_static_meshes", True)
            build(material)
            errors = LIB.recompile_material(material)
            if errors:
                raise RuntimeError("; ".join(str(error) for error in errors))
            unreal.EditorAssetLibrary.set_metadata_tag(material, VERSION_TAG, str(version))
            unreal.EditorAssetLibrary.save_asset(path)
            unreal.log(f"Peak: created {path}, version {version}")
        except Exception as error:  # the game still runs on its fallback material
            unreal.EditorAssetLibrary.delete_asset(path)
            unreal.log_warning(f"Peak: could not create {path}: {error}")


# "UnrealEditor.exe -game" runs this file too, and the asset functions crash there.
if unreal.is_editor():
    main()
