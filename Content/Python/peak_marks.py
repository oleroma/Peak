"""M_RealMark and M_RealMarkCover: soot, cracks, stains and dust that lie on walls and floors, one card for each of them.

A "stain" of Assets/manifest/marks.json darkens what is already drawn and lit, so soot is as shiny or as bright as the paint below
it allows. A "cover" hides what is below it: torn plaster, dust, broken glass. It is lit like any other surface, and fine dust ends in
single grains instead of a cut edge.

PeakIndoors.cpp gives five numbers to each card: 0 to 2 its colour, 3 its strength, 4 how often the picture repeats along it.
"""
import unreal


def place_on(graph):
    """Where on the picture, and how strong it is here."""
    own = graph.instance_data(3, (1.0, 1.0))
    uv = graph.code("return float2(Uv.x * Own.y, Uv.y);", "FLOAT2", Uv=graph.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=0), Own=own)
    cover = graph.code("return saturate(Texel * Own.x);", "FLOAT1", Texel=(graph.texture("MaskMap", "mask", uv), "R"), Own=own)
    colour = graph.code("return Texel * Colour;", "FLOAT3", Texel=(graph.texture("ColorMap", "color", uv), "RGB"), Colour=graph.instance_data(0, (1.0, 1.0, 1.0)))
    return uv, cover, colour


def build_stain(graph):
    set_up = graph.material.set_editor_property
    set_up("blend_mode", unreal.BlendMode.BLEND_MODULATE)
    set_up("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    set_up("translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    _, cover, colour = place_on(graph)
    graph.out(graph.code("return lerp(float3(1.0, 1.0, 1.0), Colour, Cover);", "FLOAT3", Colour=colour, Cover=cover), "MP_EMISSIVE_COLOR")


def build_cover(graph):
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    uv, cover, colour = place_on(graph)
    graph.out(colour, "MP_BASE_COLOR")
    graph.out(graph.scalar("Roughness", 0.95), "MP_ROUGHNESS")
    # The card's first tangent runs against the picture, because PeakShapes.cpp gives every shape any one that fits.
    graph.out(graph.code("return normalize(float3(-Normal.xy, max(Normal.z, 0.05)));", "FLOAT3", Normal=(graph.texture("NormalMap", "normal", uv), "RGB")), "MP_NORMAL")
    graph.out(graph.code("""
        float2 Place = Parameters.SvPosition.xy + 5.588238 * float(View.StateFrameIndexMod8);
        float Dice = frac(52.9829189 * frac(dot(Place, float2(0.06711056, 0.00583715))));
        return Cover - lerp(0.02, 0.98, Dice) + 0.3333;""", "FLOAT1", Cover=cover), "MP_OPACITY_MASK")


def parameters(entry):
    """The master material of one mark and its numbers."""
    given, how = entry["materials"]["mark"], entry["how"]
    if how not in ("stain", "cover"):
        raise ValueError(f"how is {how}, not stain or cover")
    unknown = set(given) - {"color", "mask", "normal", "roughness"}
    if unknown or not {"color", "mask"} <= set(given):
        raise ValueError(f"the mark needs color and mask, and does not know {sorted(unknown)}")
    return ("M_RealMarkCover", {"Roughness": given.get("roughness", 0.95)}) if how == "cover" else ("M_RealMark", {})
