"""Fire and smoke from flipbooks: M_RealFlames and M_RealSmoke.

Tools/assets/build_fire.py burned them and says what the channels hold. Each fire in Assets/manifest/fire.json becomes one
material instance, such as /Game/Peak/Real/Fire/GroundFire/MI_GroundFire. PeakEffects.cpp draws it on cards that turn with
the eye. As long as one of them is not imported, the game keeps M_Flame and M_Plume of init_unreal.py.

A sheet has 8 x 8 pictures that run without a seam. Between two pictures both are pulled along the way things move, or one
would see two flames at once. That makes four texture reads for a pixel, and no noise.

Each card brings three numbers: where in the loop it starts, 0 to 1 and negative for a mirrored card, how bright it is, and
how fast it runs.
"""
import unreal

NUMBERS = {
    "Rate": 30.0,     # pictures a second
    "Reach": 0.1,     # how far things move until the next picture at most, in shares of a picture
    "Opacity": 1.0,
}
FLAMES = {"Glow": 72.0}  # candela per square metre of thick flame at 1600 K: together about as much light as LightOfFire in Core/Lamps.h gives
SMOKE = {"Heat": 0.45}   # light of the fire below, on smoke that is right above it

# Where in the sheet the two pictures are that belong to this moment, and what they hold there: a and b.
FLIP = """
float at = frac(Clock * Rate * Own.z / 64.0 + abs(Own.x)) * 64.0;
float now = min(floor(at), 63.0), part = at - now;
float next = now > 62.5 ? 0.0 : now + 1.0;
float2 card = clamp(Own.x < 0.0 ? float2(1.0 - Card.x, Card.y) : Card, 0.004, 0.996);
float2 first = float2(fmod(now, 8.0), floor(now / 8.0)), second = float2(fmod(next, 8.0), floor(next / 8.0));
float2 goes = (Texture2DSample(Motion, MotionSampler, (first + card) / 8.0).rg * 255.0 - 128.0) / 127.0 * Reach;
float2 came = (Texture2DSample(Motion, MotionSampler, (second + card) / 8.0).rg * 255.0 - 128.0) / 127.0 * Reach;
float3 a = Texture2DSample(Sheet, SheetSampler, (first + clamp(card - goes * part, 0.004, 0.996)) / 8.0).rgb;
float3 b = Texture2DSample(Sheet, SheetSampler, (second + clamp(card + came * (1.0 - part), 0.004, 0.996)) / 8.0).rgb;
float shown = Opacity * Own.y * Near * Behind;
"""

# Red is how hot, green how much of it, blue how much black smoke. rgb is light, a is how much of what is behind it hides.
# Glowing soot in linear light: below 1200 K one sees next to nothing, and only thick, fresh flame gets nearly white.
FLAME = FLIP + """
float2 kelvin = 900.0 + 1000.0 * float2(a.r, b.r);
float3 steep = float3(23024.0, 27058.0, 33000.0), tone = float3(1.0, 0.19, 0.012) * Glow;
float3 one = tone * exp(steep * (1.0 / 1600.0 - 1.0 / kelvin.x)) * a.g * a.g;
float3 other = tone * exp(steep * (1.0 / 1600.0 - 1.0 / kelvin.y)) * b.g * b.g;
float2 solid = lerp(a.gb * a.gb, b.gb * b.gb, part);
return float4(lerp(one, other, part) + Color * solid.y, 1.0 - (1.0 - solid.x) * (1.0 - solid.y)) * shown;
"""

# Red is how thick, green the light from the fire below, blue the light from above.
CLOUD = FLIP + """
float cover = lerp(a.r * a.r, b.r * b.r, part);
float2 light = lerp(a.gb * a.gb, b.gb * b.gb, part);
float flicker = 0.88 + 0.08 * sin(Clock * 7.0 + Own.x * 40.0) + 0.05 * sin(Clock * 17.3 + Own.x * 90.0);
float3 look = Color * (0.15 + 0.85 * light.y) + float3(1.0, 0.30, 0.055) * (Heat * flicker * light.x);
return float4(look, 1.0) * (cover * shown);
"""

NEAR = "return saturate((Depth - From) / Over);"  # nobody gets a wall in the face who walks through it


def sheet(graph, name, role):
    import peak_assets
    return graph.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=peak_assets.plain_texture(role),
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)


def build(graph, code, colour, numbers, soft, near):
    material = graph.material
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    material.set_editor_property("two_sided", True)
    # Only the vertex shader can read the numbers of a card, so they are handed on from there.
    own = None
    for index, value in enumerate((0.0, 1.0, 1.0)):
        number = graph.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=index, const_default_value=value)
        if own is None:
            own = number
        else:
            pair = graph.node(unreal.MaterialExpressionAppendVector)
            graph.link(own, pair, "A")
            own = graph.link(number, pair, "B")
    own = graph.link(own, graph.node(unreal.MaterialExpressionVertexInterpolator))
    look = graph.code(code, "FLOAT4", Sheet=sheet(graph, "Sheet", "sheet"), Motion=sheet(graph, "Motion", "motion"), Own=own,
                      Card=graph.node(unreal.MaterialExpressionTextureCoordinate), Clock=graph.node(unreal.MaterialExpressionTime),
                      Near=graph.code(NEAR, "FLOAT1", Depth=graph.node(unreal.MaterialExpressionPixelDepth), From=graph.constant(near[0]), Over=graph.constant(near[1])),
                      Behind=graph.node(unreal.MaterialExpressionDepthFade, opacity_default=1.0, fade_distance_default=soft),
                      Color=graph.mask(graph.vector("Color", (*colour, 1.0)), "rgb"),
                      **{name: graph.scalar(name, value) for name, value in {**NUMBERS, **numbers}.items()})
    graph.out(graph.mask(look, "rgb"), "MP_EMISSIVE_COLOR")
    graph.out(graph.mask(look, "a"), "MP_OPACITY")


def build_flames(graph):
    build(graph, FLAME, (0.012, 0.0115, 0.011), FLAMES, 30.0, (40.0, 110.0))


def build_smoke(graph):
    build(graph, CLOUD, (0.016, 0.0155, 0.015), SMOKE, 60.0, (70.0, 250.0))


# What a material in the manifest is called: the master, and the numbers only it has.
MASTERS = {"flames": ("M_RealFlames", FLAMES), "smoke": ("M_RealSmoke", SMOKE)}


def parameters(entry):
    """The master material of one fire, its pictures and its numbers."""
    (kind, given), = entry["materials"].items()
    name, own = MASTERS[kind]
    known, look = {**NUMBERS, **own}, {**entry.get("look", {}), "Rate": entry["rate"], "Reach": entry["motion"]}
    if set(look) - set(known):
        raise ValueError(f"look has unknown fields {sorted(set(look) - set(known))}")
    return name, given, {**known, **look}


def prepare():
    """Imports what is missing as soon as the editor is up. While it still starts, that is not safe. The importer does the
    same when it is run by hand."""
    import fetch
    import peak_assets
    missing = [entry for entry in fetch.entries() if entry["kind"] == "flipbook" and not peak_assets.is_done(entry)]
    if not missing:
        return

    def once(_):
        unreal.unregister_slate_post_tick_callback(handle)
        for entry in missing:
            try:
                peak_assets.import_entry(entry)
                unreal.log(f"Peak: imported {entry['id']}")
            except Exception as error:
                unreal.log_warning(f"Peak: could not import {entry['id']}, the drawn flames stay: {error}")
    handle = unreal.register_slate_post_tick_callback(once)
