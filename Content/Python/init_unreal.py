"""Creates the project's materials the first time the editor opens.

Unreal runs this file on startup. Materials are binary assets, so generating them from here keeps the
repository readable. An existing material is left alone: edit or replace them freely in the editor.
The game falls back to a plain engine material when they are missing.
"""
import unreal

FOLDER = "/Game/Peak"
LIB = unreal.MaterialEditingLibrary
PROP = unreal.MaterialProperty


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


def build_surface(material):
    """Concrete, plaster and metal: stains at two sizes in world space, so tiles never repeat."""
    base = colour(material, -900, -200, (0.4, 0.4, 0.4, 1.0))
    position = node(material, unreal.MaterialExpressionWorldPosition, -1300, 100)
    stains = node(material, unreal.MaterialExpressionNoise, -1000, 60,
                  scale=0.004, levels=5, output_min=0.62, output_max=1.12, turbulence=False)
    grain = node(material, unreal.MaterialExpressionNoise, -1000, 320,
                 scale=0.09, levels=3, output_min=0.86, output_max=1.08, turbulence=False)
    LIB.connect_material_expressions(position, "", stains, "Position")
    LIB.connect_material_expressions(position, "", grain, "Position")
    pattern = node(material, unreal.MaterialExpressionMultiply, -650, 160)
    LIB.connect_material_expressions(stains, "", pattern, "A")
    LIB.connect_material_expressions(grain, "", pattern, "B")
    tinted = node(material, unreal.MaterialExpressionMultiply, -400, -60)
    LIB.connect_material_expressions(base, "", tinted, "A")
    LIB.connect_material_expressions(pattern, "", tinted, "B")
    rough = node(material, unreal.MaterialExpressionMultiply, -400, 300)
    LIB.connect_material_expressions(scalar(material, -650, 420, "Roughness", 0.85), "", rough, "A")
    LIB.connect_material_expressions(grain, "", rough, "B")
    LIB.connect_material_property(tinted, "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(rough, "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(scalar(material, -400, 520, "Metallic", 0.0), "", PROP.MP_METALLIC)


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


def main():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for name, build in (("M_Surface", build_surface), ("M_Glass", build_glass),
                        ("M_Blood", build_blood), ("M_Glow", build_glow)):
        path = f"{FOLDER}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            continue
        material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        try:
            material.set_editor_property("used_with_instanced_static_meshes", True)
            build(material)
            LIB.recompile_material(material)
            unreal.EditorAssetLibrary.save_asset(path)
            unreal.log(f"Peak: created {path}")
        except Exception as error:  # the game still runs on its fallback material
            unreal.EditorAssetLibrary.delete_asset(path)
            unreal.log_warning(f"Peak: could not create {path}: {error}")


# "UnrealEditor.exe -game" runs this file too, and the asset functions crash there.
if unreal.is_editor():
    main()
