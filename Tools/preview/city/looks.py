"""The materials of the game for Blender: the scanned surfaces, the pictures of the real models, and near relatives of the
materials that Content/Python/init_unreal.py draws in shader code."""
import ast
import json
import math
import re

import bpy

from sheet import Sheet

KINDS = ["Concrete", "DarkConcrete", "Drywall", "Glass", "Steel", "Asphalt", "Wood", "Rubble", "Light", "Fabric", "White", "WarmLight", "Ember",
         "TileFloor", "Carpet", "WarmCarpet"]  # Surface in Core/Ballistics.h


# The haze of PeakSky.cpp and in it the engine's own air in moonlight, which is brighter. Measured in pictures of the game: over
# the roofs where nothing burns, and on walls that only the sky lights.
HAZE = (0.050, 0.090, 0.118)
FOGS = ((0.022, 0.05), (0.05, 0.25))  # density and falloff, both per 1000 cm as the engine has them
MOST_FOG = 0.96
FLOOR_LIGHT = (0.0185, 0.0265, 0.0252)  # what comes from below, where no surface is hit
SKY_TINT = tuple(((v / 255.0 + 0.055) / 1.055) ** 2.4 for v in (255, 205, 195))
LEAK = 0.35  # how much of 1.5 times the sky's light Lumen lets into closed rooms, all of it from surfaces 10 m away


def table_of(code, name):
    """The rows of a table in PeakCity.cpp, so the picture shows what the game would."""
    body = re.search(rf"\b{name}\[\] = \{{(.*?)\}};", code, re.S)
    if not body:
        raise RuntimeError(f"PeakCity.cpp has no table {name}")
    return body.group(1)


class Shelf:
    """Every material is made once, when something first needs it."""

    def __init__(self, root, level):
        self.root, self.made = root, {}
        code = (root / "Source" / "Peak" / "PeakCity.cpp").read_text(encoding="utf-8")
        names = [[None if word == "nullptr" else word[6:-2] for word in re.findall(r'nullptr|TEXT\("\w+"\)', table_of(code, table))] for table in ("Real", "RealOther")]
        number = r"(-?[\d.]+)f"
        looks = re.findall(rf'TEXT\("(\w+)"\), TEXT\("\w+"\), FLinearColor\({number}, {number}, {number}\), {number}, {number}', table_of(code, "Looks"))
        if any(len(rows) != len(KINDS) for rows in (*names, looks)):
            raise RuntimeError("PeakCity.cpp has other surfaces than looks.py knows")
        self.real_names, self.looks = names, [(row[0], *(float(value) for value in row[1:])) for row in looks]
        manifest = root / "Assets" / "manifest"
        self.surfaces = {entry["id"].split("/")[1]: entry for file in ("surfaces.json", "finishes.json") for entry in json.loads((manifest / file).read_text(encoding="utf-8"))}
        self.props = {entry["id"]: entry for file in (manifest / "props.json", *sorted(manifest.glob("street_*.json")), *sorted(manifest.glob("interior_*.json")))
                      for entry in json.loads(file.read_text(encoding="utf-8"))}
        self.marks = {entry["id"]: entry for entry in json.loads((manifest / "marks.json").read_text(encoding="utf-8"))}
        source = (root / "Content" / "Python" / "peak_surface.py").read_text(encoding="utf-8")
        space = {}
        exec(source[source.index("NUMBERS = {"):source.index("# Sorts out")], space)  # our own two tables, without importing unreal
        self.numbers, self.colours = space["NUMBERS"], space["COLOURS"]
        self.fires = json.loads((manifest / "fire.json").read_text(encoding="utf-8"))
        source = (root / "Content" / "Python" / "peak_fire.py").read_text(encoding="utf-8")
        self.fire_numbers = {name: ast.literal_eval(re.search(rf"^{name} = (\{{.*?\}})", source, re.M | re.S).group(1)) for name in ("FLAMES", "SMOKE")}
        self.car_lights, self.shades = level["car_lights"], level["shades"]
        self.glass_finish, self.glow_finish = level["glass_finish"], level["glow_finish"]
        self.eye = level["eye"]
        # The sky and the moon as strong as LensFor has them beside real lamps, in its last line.
        quality = (root / "Source" / "Peak" / "Core" / "Quality.h").read_text(encoding="utf-8")
        lens = [float(number) for number in re.findall(r"-?[\d.]+(?=f)", re.findall(r"return \{([^}]*)\}", quality[quality.index("LensFor"):])[1])]
        self.ambient, self.leak, self.moon = lens[0], LEAK * 1.5 / lens[0], lens[-1]

    def path(self, entry, name):
        for file in entry["files"]:
            if file["path"] == name:
                return self.root / "Assets" / ("Downloaded" if "url" in file else "Built") / name
        raise RuntimeError(f"{entry['id']} has no file {name}")

    def surface_of(self, kind, other):
        return self.real_names[other][kind]

    def once(self, name, build):
        if name not in self.made:
            material = bpy.data.materials.new(name)
            build(Sheet(material))
            self.made[name] = material
        return self.made[name]

    # ------------------------------------------------------------ M_RealSurface

    def real_surface(self, name):
        entry = self.surfaces[name]
        look = {**self.numbers, **self.colours, **entry.get("look", {})}
        maps = entry["materials"]["surface"]

        def build(s):
            uv, near = s.attribute("Uv")[0], s.attribute("Near")[0]
            texel = s.image(self.path(entry, maps["color"]), uv, True)[0]
            bump = s.image(self.path(entry, maps["normal"]), uv)[0]
            orm = s.image(self.path(entry, maps["orm"]), uv)[0]
            wear_map = self.root / "Assets" / "Built" / "Surfaces" / "Wear.png"
            wear_near, wear_far = s.image(wear_map, near)[0], s.image(wear_map, near * 0.23)[0]
            up, pixel, facing = s.facing()[2], s.pixel(), s.facing()
            upwards = s.above(up, 0.7)
            (e0, e1, e2), e3 = s.parts(s.attribute("Edges")[0]), s.attribute("Edges")[1]
            (c0, c1, c2), c3 = s.parts(s.attribute("Corners")[0]), s.attribute("Corners")[1]
            edge, others = s.least(e0, e1, e2, e3), s.least(c0, c1, c2)
            corner = s.least(others, c3)
            foot = s.calc("LESS_THAN", c3, others) * s.calc("LESS_THAN", s.size(up), 0.6)  # the dirt at the foot of a wall is higher

            wear = look["Wear"]
            worn = 0.0
            if wear > 0.0:
                bite = s.saturate(wear_near[1] * 4.0 - (2.6 - wear)) * s.saturate(wear_near[0] * 4.0 - (2.4 - wear)) * look["WearCm"]
                chip = s.saturate((bite - edge) / s.most(pixel, 0.4)) * s.saturate(bite * 4.0) * (min(wear * 5.0, 1.0) * 0.6)
                rub = s.saturate(1.0 - edge / max(look["WearCm"] * 0.6, 0.01)) * s.saturate(1.5 - pixel) * (wear * 0.35)
                worn = s.saturate(s.most(chip, rub))
            reach = (wear_near[0] * 1.3 + 0.35) * (foot * 0.8 + 0.6) * look["DirtCm"]
            dirt = s.exp(-corner / s.most(reach, 0.1)) * (foot * 0.45 + 0.55) * look["Dirt"]
            streak = s.saturate(wear_far[2] * 2.0 - 1.0) * s.saturate(1.0 - s.size(up) * 2.0) * (look["Dirt"] * 0.35)
            settled = s.saturate(wear_far[0] * 1.6 - 0.35) * upwards * look["Dust"]
            shade = (s.attribute("Share")[2] * (2.0 * look["Vary"]) + (1.0 - look["Vary"])) * ((wear_far[0] - 0.5) * (2.0 * look["Blotches"]) + 1.0)
            colour = texel * tuple(look["Tint"]) * shade
            if wear > 0.0:
                colour = s.lerp(colour, tuple(look["WearColor"]) * (wear_near[0] * 0.5 + 0.75), worn)
            colour = s.lerp(colour, colour * 0.35 + tuple(value * 0.5 for value in look["DirtColor"]), s.saturate(dirt + streak))
            colour = s.lerp(colour, self.solid(s, look["DustColor"]), settled * (wear_near[1] * 0.4 + 0.8))

            dirty = s.exp(corner * (-1.0 / max(look["DirtCm"], 0.1))) * look["Dirt"]
            rough = s.saturate(orm[1] * look["Roughness"] + (wear_far[1] - 0.5) * 0.12)
            metal = orm[2]
            if wear > 0.0:
                rough = rough + (look["WearRoughness"] - rough) * worn
                metal = metal + (look["WearMetallic"] - metal) * worn
            rough = rough + (0.95 - rough) * s.saturate(dirty * 0.7 + settled)
            metal = metal * (1.0 - s.saturate(dirty + settled))

            # The rounding of an edge is as wide as the box allows, which matters only for what is thinner than it.
            radius = look["EdgeCm"]
            seen = s.saturate(2.0 * radius / s.most(pixel, 0.001) - 0.5)
            ramps = [s.power(s.saturate(1.0 - side / radius), 2.0) * seen for side in (e0, e1, e2, e3)]
            tilt = bump * 2.0 - 1.0
            strength = look["NormalStrength"]
            # The texture's second way runs down the picture, and its normals are in the form of OpenGL, where that is up.
            bent = s.normalize(facing * s.most(tilt[2], 0.2) + s.attribute("Along")[0] * (tilt[0] * strength + ramps[0] - ramps[1])
                               + s.attribute("Across")[0] * (ramps[2] - ramps[3] - tilt[1] * strength))
            s.finish(self.seen(s, s.principled(colour, rough, metal, bent), texel * tuple(look["Tint"])))
        return self.once(name, build)

    def seen(self, s, surface, colour):
        """The whole surface for the eye, and for bounced light and mirrors only its colour. Lumen does the same, and it saves
        half of the time. Bounced light also finds a little of the sky on every surface, so that no room is quite black."""
        s.owner.cycles.emission_sampling = "NONE"
        plain = s.node("ShaderNodeBsdfDiffuse", {"Color": colour}).outputs[0]
        leak = tuple(self.leak * self.ambient * sky * tint for sky, tint in zip(HAZE, SKY_TINT))
        plain = s.add(plain, s.emission(leak, s.saturate(s.ray("Ray Length") * 0.1) * s.ray("Is Diffuse Ray")))
        return s.mix(plain, self.fogged(s, surface), s.ray("Is Camera Ray"))

    def clearness(self, s):
        """How much of what lies here the haze lets through to the eye, as HeightFogCommon.ush reckons it."""
        def make():
            height = s.place()[2] - self.eye[2]
            far = s.out(s.node("ShaderNodeCameraData"), "View Distance") * 100.0
            thick = 0.0
            for density, falloff in FOGS:
                fall = height * (falloff * 0.001)
                even = s.calc("LESS_THAN", s.size(fall), 0.01)
                fall = fall + even * 0.02  # not to divide by nothing
                here = density * 0.001 * 2.0 ** (-falloff * 0.001 * self.eye[2])
                thick = thick + s.lerp((1.0 - s.power(2.0, -fall)) / fall, math.log(2.0), even) * here
            return s.most(s.power(2.0, -(thick * far)), 1.0 - MOST_FOG)
        return s.shared("clearness", make)

    def fogged(self, s, surface):
        return s.mix(s.emission(HAZE), surface, self.clearness(s))

    @staticmethod
    def solid(s, colour):
        node = s.node("ShaderNodeCombineXYZ", dict(enumerate(colour)))
        return s.out(node, 0, True)

    # ------------------------------------------------------------ everything drawn in shader code

    def simple_surface(self, kind, has_light, level):
        name, *colour, roughness, metallic = self.looks[kind]
        colour = tuple(value * level for value in colour) if name in ("M_LitPane", "M_Glow") else tuple(colour)
        wet = 1.0 if KINDS[kind] in ("Asphalt", "Rubble") else 0.0
        return self.once(f"{KINDS[kind]}{has_light}{level}", lambda s: self.pattern(s, name, colour, roughness, metallic, wet, boxed=True, own_light=has_light))

    def paint(self, look, lamp=False):
        name, *colour, roughness, metallic = look
        return self.once(f"{name} {colour} {roughness} {metallic} {lamp}", lambda s: self.pattern(s, name, tuple(colour), roughness, metallic, 0.0, own_light=lamp))

    def pattern(self, s, name, colour, roughness, metallic, wet, boxed=False, own_light=False):
        if name == "M_LitPane":
            colour = self.lit_pane(s, colour, boxed)
        if name in ("M_Glow", "M_LitPane"):
            return self.glow(s, colour, own_light)
        if name == "M_Surface" and wet:
            return self.street(s, colour, roughness)
        if name == "M_Tiles":
            return self.tiles(s, colour, roughness)
        if name == "M_Glass":
            return self.glass(s, colour, roughness)
        if name == "M_Paint":
            side = s.out(s.node("ShaderNodeLayerWeight", {"Blend": 0.5}), "Facing")
            return s.finish(self.seen(s, s.principled(colour, s.most((1.0 - s.power(side, 3.0) * 0.45) * roughness, 0.08), metallic, specular=0.6), colour))
        grime = self.grime(s)
        low, high = {"M_Concrete": ((0.52, 0.49, 0.45), (1.17, 1.16, 1.15)), "M_Break": ((0.72, 0.69, 0.65), (1.16, 1.15, 1.13)),
                     "M_Plaster": ((0.8, 0.77, 0.72), (1.07, 1.06, 1.05)), "M_Wood": ((0.78, 0.76, 0.74), (1.12, 1.1, 1.06)),
                     "M_Metal": ((0.72, 0.66, 0.6), (1.08, 1.09, 1.1)), "M_Fabric": ((0.88, 0.88, 0.89), (1.06, 1.05, 1.04)),
                     "M_Tiles": ((0.8, 0.78, 0.74), (1.06, 1.05, 1.04)), "M_Body": ((0.86, 0.86, 0.86), (1.14, 1.14, 1.14))}.get(name, ((0.55, 0.51, 0.46), (1.17, 1.16, 1.15)))
        tint = s.lerp(self.solid(s, low), self.solid(s, high), grime)
        s.finish(self.seen(s, s.principled(tint * colour, roughness, metallic, specular=0.18 if name == "M_Fabric" else 0.5), colour))

    def glow(self, s, colour, own_light):
        """Where a lamp has a light of its own, its mesh is there for the eye and for mirrors, and lets that light pass."""
        shine = s.mix(s.emission(colour), self.fogged(s, s.emission(colour)), s.ray("Is Camera Ray"))
        if own_light:
            s.owner.cycles.emission_sampling = "NONE"
            seen = s.saturate(s.ray("Is Camera Ray") + s.ray("Is Glossy Ray") + s.ray("Is Transmission Ray"))
            shine = s.mix(s.clear(), shine, seen)
        s.finish(shine)

    def lit_pane(self, s, colour, boxed):
        """Lamps, lit windows and screens. No two are equally bright. Windows have a blind, a curtain or a frame, screens a dim picture."""
        share = s.attribute("Share")[2] if boxed else s.out(s.node("ShaderNodeObjectInfo"), "Random")
        share = s.calc("FLOOR", share * 64.0) / 64.0
        light = s.lerp(0.6, 1.25, share)
        upright = s.calc("LESS_THAN", s.size(s.facing()[2]), 0.5)
        if not boxed:
            return s.calc("MULTIPLY", colour, light * s.lerp(1.0, 1.1, upright))
        card = s.attribute("Card")[0]
        x, y = card[0], card[1]
        bar = s.lerp(1.0, s.lerp(0.35, 1.0, s.smoothstep(0.03, 0.05, s.size(x - 0.5))), s.above(share, 0.5))
        curtain = s.lerp(1.0, s.sin(x * 40.0) * 0.25 + 0.75, s.calc("LESS_THAN", share, 0.3))
        window = s.lerp(1.0, bar * curtain * s.lerp(1.1, 0.7, y), upright)
        row = s.calc("FLOOR", y * 22.0)
        text = (s.calc("LESS_THAN", s.calc("FRACT", y * 22.0), 0.45) * s.above(x, 0.24) * s.above(y, 0.14)
                * s.calc("LESS_THAN", x, s.dice(row * 12.9898 + share * 9.0) * 0.62 + 0.3))
        shown = self.solid(s, (0.10, 0.13, 0.17)) + text * 0.16
        shown = s.lerp(shown, self.solid(s, (0.05, 0.07, 0.10)), s.calc("LESS_THAN", x, 0.2))
        shown = s.lerp(shown, self.solid(s, (0.06, 0.12, 0.2)), s.calc("LESS_THAN", y, 0.09))
        shown = shown * s.lerp(0.8, 1.2, share)
        return s.lerp(s.calc("MULTIPLY", colour, light * window), shown, s.attribute("Screen")[2])

    def bumpy(self, s, unevenness):
        """Two slow noises tilt the ground, so that a lamp does not draw a perfect circle on it."""
        place = s.place()
        ways = [self.solid(s, way) * ((s.noise(place + offset, 0.035) - 0.5) * 3.2 * unevenness) for way, offset in (((0.8, 0.5, 0.33), 37.0), ((0.45, -0.8, -0.4), 91.0))]
        return s.normalize(s.facing() + ways[0] + ways[1])

    def grime(self, s):
        return s.saturate((s.noise(s.place() * (1.0, 1.0, 0.4), 0.006, 2.0) - 0.5) * 1.6 + 0.5)

    def street(self, s, colour, roughness):
        """Puddles in the dirtiest places of whatever lies level, with damp ground around them."""
        def ramp(value, start, end):
            t = s.saturate((value - start) / (end - start))
            return t * t * (3.0 - t * 2.0)
        grime, grain = self.grime(s), s.noise(s.place(), 0.09, 1.0) * 0.26 + 0.84
        flat = s.saturate(s.facing()[2] * 12.0 - 11.0)
        damp, wet = ramp(grime, 0.46, 0.24) * flat, ramp(grime, 0.32, 0.22) * flat
        tint = s.lerp(self.solid(s, (0.55, 0.51, 0.46)), self.solid(s, (1.17, 1.16, 1.15)), grime) * (grain * (1.0 - damp * 0.34))
        dry = (grime * 0.3 + 0.78) * grain * roughness
        rough = s.lerp(dry, 0.1, s.saturate(wet / 0.65))
        shine = s.lerp(0.5 - damp * 0.48, 0.3, s.saturate((wet - 0.65) / 0.35))
        bent = self.bumpy(s, (1.0 - wet * 0.88) * 0.12)
        s.finish(self.seen(s, s.principled(tint * colour, rough, 0.0, bent, specular=shine), colour))

    def tiles(self, s, colour, roughness):
        """Glazed tiles in grey grout: 30 cm in kitchens and halls, and clouded slabs of stone on the ground floor."""
        place, facing, pixel, grime = s.place(), s.facing(), s.pixel(), self.grime(s)
        level = s.above(s.size(facing[2]), 0.6)
        across = s.lerp(s.lerp(place[0], place[1], s.above(s.size(facing[0]), s.size(facing[1]))), place[0], level)
        down = s.lerp(place[2], place[1], level)
        stone = level * s.calc("LESS_THAN", place[2], 200.0)
        size = stone * 50.0 + 30.0
        cu, cv = s.calc("FLOOR", across / size), s.calc("FLOOR", down / size)
        iu, iv = across - cu * size, down - cv * size
        tone = s.dice(cu * 12.9898 + cv * 78.233)
        grout = s.saturate((0.2 - s.least(iu, size - iu, iv, size - iv)) / s.most(pixel, 0.15) + 0.5) * s.saturate(0.8 / s.most(pixel, 0.01))
        swap = s.calc("LESS_THAN", tone, 0.5)
        tu, tv = s.lerp(down, across, swap) + tone * 700.0, s.lerp(across, down, swap) + tone * 700.0
        cloud = (s.sin(tu * 0.047 + tv * 0.029 + s.sin(tv * 0.061 - tu * 0.036) * 1.7)
                 + s.sin(tu * 0.13 - tv * 0.11 + s.sin(tu * 0.09) * 2.0) * 0.5) * (stone * 0.025 + 0.01)
        shade = s.lerp((tone * 0.09 + 0.95) * (cloud + 1.0), 0.42, grout)
        dust = s.saturate(grime * 1.7 - 0.5) * 0.6 * s.above(facing[2], 0.7)
        tint = s.lerp(self.solid(s, (0.8, 0.78, 0.74)), self.solid(s, (1.06, 1.05, 1.04)), grime) * shade * colour
        rough = s.lerp(tone * 0.3 + 0.85 + s.saturate(grime * 1.6 - 0.4) * 0.35, 2.5, grout) + dust * 0.2
        s.finish(self.seen(s, s.principled(s.lerp(tint, self.solid(s, (0.3, 0.28, 0.25)), dust), s.saturate(rough * roughness), 0.0, self.bumpy(s, 0.02)), colour))

    def glass(self, s, colour, roughness):
        """Clear in the middle, dusty in streaks, and more of a mirror from the side."""
        streaks = s.noise(s.place() * (1.0, 1.0, 0.25), 0.02, 1.0)
        side = s.power(s.out(s.node("ShaderNodeLayerWeight", {"Blend": 0.5}), "Facing"), 4.0)
        cover = s.saturate((streaks * streaks * 1.4 + 0.5) * 0.2 + side * 0.35) * (1.0 - s.ray("Is Shadow Ray"))
        s.owner.cycles.emission_sampling = "NONE"
        s.finish(s.mix(s.clear(), self.fogged(s, s.principled(colour, streaks * streaks * 0.3 + roughness)), cover))

    # ------------------------------------------------------------ real models

    def model_material(self, entry, name, own):
        """Pictures and factors as peak_assets.py puts them together."""
        given = entry.get("materials", {}).get(name, {})
        pictures = {role: self.path(entry, given[role]) for role in ("color", "normal", "orm", "mask", "emissive") if given.get(role, "alpha") != "alpha"}
        if pictures:
            own = {}

        def build(s):
            uv = s.out(s.node("ShaderNodeUVMap"), 0, True)
            tint = given.get("tint", own.get("tint", (1.0, 1.0, 1.0)))
            colour, alpha = tuple(tint), None
            if "color" in pictures:
                texel, alpha = s.image(pictures["color"], uv, True)
                colour = texel * tuple(tint)
            orm = s.image(pictures["orm"], uv)[0] if "orm" in pictures else None
            if given.get("tinted"):
                colour = s.calc("MULTIPLY", colour, self.place_tint(s))
            rough = given.get("roughness", own.get("roughness", 1.0 if orm else 0.7))
            metal = given.get("metallic", own.get("metallic", 1.0 if orm else 0.0))
            if orm:
                rough, metal = s.saturate(orm[1] * rough), s.saturate(orm[2] * metal)
            normal = None
            if "normal" in pictures:
                normal = s.node("ShaderNodeNormalMap", {"Color": s.image(pictures["normal"], uv)[0], "Strength": given.get("normal_strength", 1.0)}).outputs[0]
            glow = given.get("glow", own.get("emissive", (1.0, 1.0, 1.0) if "emissive" in pictures else (0.0, 0.0, 0.0)))
            if "emissive" in pictures:
                glow = s.image(pictures["emissive"], uv, True)[0] * tuple(glow)
            elif not any(glow):
                glow = None
            surface = s.principled(colour, rough, metal, normal, glow=glow)
            if glow is None:
                surface = self.seen(s, surface, colour)
            if "mask" in given or own.get("cut_out"):
                hole = s.image(pictures["mask"], uv)[0][0] if "mask" in pictures else alpha
                surface = s.mix(s.clear(), surface, s.above(hole, 0.3333))
            s.finish(surface)
        return self.once(f"{entry['id']} {name}", build)

    def mark(self, name):
        """M_Mark and M_MarkCover: soot and cracks darken what lies under them, torn plaster hides it."""
        entry = self.marks[name]
        given = entry["materials"]["mark"]

        def build(s):
            uv, strength = s.attribute("Card")[0], s.attribute("Strength")[2]
            colour = s.image(self.path(entry, given["color"]), uv, True)[0] * s.attribute("Tint")[0]
            cover = s.image(self.path(entry, given["mask"]), uv)[0][0] * strength
            if entry["how"] == "cover":
                s.finish(s.mix(s.clear(), self.seen(s, s.principled(colour, given.get("roughness", 0.95), 0.0, None), colour), s.above(cover, 0.3333)))
            else:
                left = colour * cover + (1.0 - cover)
                s.finish(s.node("ShaderNodeBsdfTransparent", {"Color": left}).outputs[0])
        return self.once(name, build)

    # ------------------------------------------------------------ slots that every place colours for itself

    @staticmethod
    def place_tint(s):
        return s.out(s.shared("place info", lambda: s.node("ShaderNodeObjectInfo")), "Color", True)

    @staticmethod
    def place_chance(s):
        return s.out(s.shared("place info", lambda: s.node("ShaderNodeObjectInfo")), "Alpha")

    def own_paint(self):
        """Car paint in the tint of its place, with the dust of a street on what faces up."""
        def build(s):
            side = s.out(s.node("ShaderNodeLayerWeight", {"Blend": 0.5}), "Facing")
            dust = s.saturate(s.facing()[2]) * 0.35 * s.noise(s.place(), 0.02, 3.0)
            colour = s.lerp(self.place_tint(s), self.solid(s, (0.2, 0.18, 0.15)), dust)
            s.finish(s.principled(colour, s.most((1.0 - s.power(side, 3.0) * 0.45) * 0.3, 0.08) + dust, 0.0, specular=0.6))
        return self.once("Own paint", build)

    def room(self):
        """A stand-in for the game's window with a room behind it: a lit or dark box with walls, a lamp, curtains and now and then a blind."""
        def build(s):
            uv = s.out(s.node("ShaderNodeUVMap"), 0, True)
            chance = self.place_chance(s)
            cell = s.place() * (1 / 97.0, 1 / 97.0, 1 / 331.0)
            spot = s.out(s.node("ShaderNodeTexWhiteNoise", {"Vector": s.calc("FLOOR", cell + s.join(chance * 17.0, chance * 5.0, chance * 11.0))}, noise_dimensions="3D"), "Color", True)
            one, two, three = s.parts(spot)
            normal, tangent = s.facing(), s.out(s.node("ShaderNodeTangent", direction_type="UV_MAP"), 0, True)
            up = s.out(s.node("ShaderNodeVectorMath", {0: normal, 1: tangent}, operation="CROSS_PRODUCT"), 0, True)
            towards = s.out(s.node("ShaderNodeNewGeometry"), "Incoming", True)
            # The way of the glance into the room, in window widths and heights.
            dx, dy, dz = s.dot(towards, tangent) * -1.0 / 1.1, s.dot(towards, up) * -1.0 / 1.7, s.most(s.dot(towards, normal), 0.02)
            left, right, floor, ceiling, back = -0.9, 1.9, -0.55, 1.12, 3.6
            tx = s.most((s.above(dx, 0.0) * (right - left) + left - uv[0]) / (dx + s.above(dx, 0.0) * 2e-4 - 1e-4), 0.0)
            ty = s.most((s.above(dy, 0.0) * (ceiling - floor) + floor - uv[1]) / (dy + s.above(dy, 0.0) * 2e-4 - 1e-4), 0.0)
            tz = back / dz
            t = s.least(tx, ty, tz)
            hit = s.join(uv[0] + dx * t, uv[1] + dy * t, dz * t)
            side_wall = s.calc("LESS_THAN", tx, s.least(ty, tz) + 1e-5)
            level = s.calc("LESS_THAN", ty, s.least(tx, tz) + 1e-5) * (1.0 - side_wall)
            wall = s.lerp(self.solid(s, (0.62, 0.52, 0.4)), self.solid(s, (0.5, 0.55, 0.52)), s.above(two, 0.5))
            colour = s.lerp(wall, s.lerp(self.solid(s, (0.16, 0.1, 0.06)), self.solid(s, (0.8, 0.78, 0.74)), s.above(dy, 0.0)), level)
            # A picture or a cupboard on the wall at the back.
            thing = s.above(hit[0], 0.1) * s.calc("LESS_THAN", hit[0], one * 0.7 + 0.5) * s.above(hit[1], 0.0) * s.calc("LESS_THAN", hit[1], two * 0.4 + 0.35)
            colour = colour * (1.0 - thing * (1.0 - side_wall) * (1.0 - level) * 0.6)
            lamp = s.join(0.5 + (one - 0.5) * 0.8, 1.0, 1.6)
            away = hit - lamp
            shine = 1.0 / (s.dot(away, away) * 0.9 + 0.35)
            lit = s.calc("LESS_THAN", three, 0.3)
            warm = s.lerp(self.solid(s, (1.0, 0.62, 0.3)), self.solid(s, (0.82, 0.9, 1.0)), s.above(one, 0.8))
            light = warm * (shine * (two * 1.1 + 0.5)) * lit + 0.006
            room = colour * light
            # Curtains hang left and right, a blind comes down from the top.
            fold = s.sin(uv[0] * 95.0 + two * 6.0) * 0.18 + 0.82
            drawn = s.above(s.size(uv[0] - 0.5), 0.5 - (one * one * 0.42))
            blind = s.above(uv[1], 1.0 - s.above(two, 0.6) * (one * 0.9))
            cloth = s.lerp(self.solid(s, (0.7, 0.62, 0.5)), self.solid(s, (0.42, 0.4, 0.42)), s.above(one, 0.6))
            hung = s.most(drawn, blind)
            seen = s.lerp(room, cloth * fold * (warm * lit * 0.42 + 0.004), hung)
            mirror = s.node("ShaderNodeBsdfGlossy", {"Color": (0.9, 0.95, 1.0), "Roughness": 0.03}).outputs[0]
            glance = s.saturate(s.power(1.0 - s.dot(towards, normal), 4.0) * 0.9 + 0.05)
            s.finish(s.mix(s.emission(seen), mirror, glance))
        return self.once("Room", build)

    # ------------------------------------------------------------ fire and sky

    def burning(self, number):
        """M_RealFlames and M_RealSmoke of peak_fire.py, with the picture that belongs to this moment."""
        entry = self.fires[number]
        (kind, given), = entry["materials"].items()

        def build(s):
            sheet, power = s.image(self.path(entry, given["sheet"]), s.attribute("Sheet")[0])[0], s.attribute("Power")[2]
            shown = power * self.clearness(s)
            if kind == "smoke":
                cover, below, above = (part * part for part in s.parts(sheet))
                light = self.solid(s, (0.016, 0.0155, 0.015)) * (above * 0.85 + 0.15) + self.solid(s, (1.0, 0.30, 0.055)) * (below * 0.9 * self.fire_numbers["SMOKE"]["Heat"])
                light, cover = light * cover, cover
            else:
                heat, thick, soot = s.parts(sheet)
                thick, soot, kelvin = thick * thick, soot * soot, heat * 1000.0 + 900.0
                part = 1.0 / 1600.0 - 1.0 / kelvin
                tones = [s.exp(part * steep) * (tone * self.fire_numbers["FLAMES"]["Glow"]) for steep, tone in ((23024.0, 1.0), (27058.0, 0.19), (33000.0, 0.012))]
                light = s.join(*tones) * thick + self.solid(s, (0.012, 0.0115, 0.011)) * soot
                cover = 1.0 - (1.0 - thick) * (1.0 - soot)
            left = 1.0 - s.saturate(cover * power)
            s.finish(s.add(s.node("ShaderNodeBsdfTransparent", {"Color": s.join(left, left, left)}).outputs[0], s.emission(light * shown)))
            s.owner.cycles.emission_sampling = "NONE"
        return self.once(f"Burning{number}", build)

    def sky(self):
        """The haze for the eye. Everything else gets the light of PeakSky.cpp's sky light, which is stronger and tinted."""
        world = bpy.data.worlds.new("Night")
        bpy.context.scene.world = world
        s = Sheet(world)
        up = s.above(s.out(s.node("ShaderNodeTexCoord"), "Generated", True)[2], 0.0)
        light = s.lerp(self.solid(s, FLOOR_LIGHT), self.solid(s, HAZE), up) * tuple(self.ambient * v for v in SKY_TINT)
        colour = s.lerp(light, self.solid(s, HAZE), s.ray("Is Camera Ray"))
        s.finish(s.node("ShaderNodeBackground", {"Color": colour, "Strength": 1.0}).outputs[0], "ShaderNodeOutputWorld")

    # ------------------------------------------------------------ the city behind the arena

    def far(self, name, build):
        """Unlit, only for the eye."""
        def drawn(s):
            s.owner.cycles.emission_sampling = "NONE"
            build(s)
        return self.once(name, drawn)

    def district(self, name, colour, window, lit, fire):
        """M_City: a silhouette in moonlight with windows in it."""
        def build(s):
            facing, place, pixel = s.facing(), s.place(), s.pixel()
            share = s.calc("FLOOR", s.attribute("Share")[2] * 64.0) / 64.0
            moonlit = s.saturate(s.dot(facing, (-0.522, 0.668, 0.530)))
            body = (self.solid(s, (0.22, 0.31, 0.345)) * moonlit + (0.11, 0.145, 0.16)) * colour * (share * 0.7 + 0.6)
            sideways = s.above(s.size(facing[0]), s.size(facing[1]))
            at = [s.lerp(place[0], place[1], sideways) / 310.0, place[2] / 350.0]
            cell = [s.calc("FLOOR", way) for way in at]
            inside = [way - corner for way, corner in zip(at, cell)]
            wide = [s.most(pixel / size, 0.0001) for size in (310.0, 350.0)]
            cover = [s.saturate((s.least(inside[n] + wide[n] * 0.5, high) - s.most(inside[n] - wide[n] * 0.5, low)) / wide[n]) for n, (low, high) in enumerate(((0.18, 0.82), (0.28, 0.74)))]
            pane, distant = cover[0] * cover[1], s.smoothstep(0.5, 1.3, wide[1])
            dice = s.dice(cell[0] * 12.9898 + cell[1] * 78.233 + share * 40.0 + sideways * 3.0)
            kind = s.calc("FRACT", dice * 997.0)
            cold = tuple(v * (0.4 * window[0] + 0.4 * window[1] + 0.2 * window[2]) for v in (0.75, 0.95, 1.0))
            tone = s.lerp(self.solid(s, window), self.solid(s, cold), s.above(kind, 0.8) * (1.0 - fire))
            burn = 1.0 - fire * 0.4 * (1.0 - s.sin(kind * 40.0))
            on = s.lerp(s.calc("LESS_THAN", dice, lit) * pane * (kind + 0.4), lit * 0.27, distant)
            walls = body * (1.0 - pane * (1.0 - distant) * 0.45) + tone * (on * burn)
            if fire:
                walls = walls + self.solid(s, window) * (s.exp(s.most(place[2], 0.0) / -1600.0) * 0.1)
            s.finish(self.fogged(s, s.emission(s.lerp(walls, body, s.above(facing[2], 0.6)))))
        return self.far(name, build)

    def bulb(self, name, colour):
        return self.far(name, lambda s: s.finish(self.fogged(s, s.emission(colour))))

    def column(self, number, foot, height, heat, seed, lean):
        """M_Column: smoke with the glow of its fire at the foot."""
        def build(s):
            x, up = s.attribute("Card")[0][0] * 2.0 - 1.0, s.saturate((s.place()[2] - foot) / height)
            root = s.power(up, 0.5)
            off = (x - up * root * lean * 0.5)
            u, v, puff, weight = off * 3.2 + seed, up * 9.0 + seed, 0.0, 0.55
            for _ in range(3):
                puff, weight = s.value(u, v) * weight + puff, weight * 0.5
                u, v = u * 2.03 + 17.3, v * 2.03 + 17.3
            off = off / (root * 0.34 + 0.10)
            cover = (s.smoothstep(0.0, 0.45, puff + 0.12 - off * off * 0.62) * (1.0 - s.smoothstep(0.55, 1.0, up)) * s.smoothstep(1.0, 0.85, s.size(x))) * 0.9
            hot = tuple(v * heat * 0.88 for v in (1.0, 0.34, 0.07))
            smoke = self.solid(s, (0.012, 0.014, 0.015)) * (puff + 0.5) + self.solid(s, hot) * ((puff * puff * 1.8 + 0.2) * s.exp(up * -9.0) * 1.2)
            edge = 1.0 - x * x
            shine = s.exp(-((x * 2.6) * (x * 2.6) + (up * 6.0) * (up * 6.0))) * edge * edge * 0.55 * self.clearness(s)
            s.finish(s.add(s.mix(s.clear(), self.fogged(s, s.emission(smoke)), cover), s.emission(hot, shine)))
        return self.far(f"Column{number}", build)

    def horizon(self, number, colour, foot, height):
        """M_Horizon: light in the haze above whole quarters that burn. It is that haze, so none lies in front of it."""
        def build(s):
            x, y = s.attribute("Card")[0][0] * 2.0 - 1.0, s.saturate((s.place()[2] - foot) / height)
            edge = s.saturate(1.0 - x * x)
            s.finish(s.add(s.clear(), s.emission(colour, edge * edge * s.exp(y * -4.5) * s.saturate((1.0 - y) * 3.0))))
        return self.far(f"Horizon{number}", build)

    def pall(self, middle, fires):
        """M_Pall: the smoke of the whole city hangs over it as one sheet, lit from below where something burns."""
        def build(s):
            place = s.place()
            x, y = (place[0] - middle[0]) * 0.01, (place[1] - middle[1]) * 0.01
            u, v = x / 310.0 + 200.0, y / 310.0 + 200.0
            u, v = u + (s.value(u * 0.8 + 3.1, v * 0.8 + 3.1) - 0.5) * 0.9, v + (s.value(u * 0.8 + 41.7, v * 0.8 + 41.7) - 0.5) * 0.9
            away = x * x + y * y
            distant = s.saturate(s.power(away, 0.5) / 2600.0)
            puff = s.value(u, v) * 0.52 + s.value(u * 2.2 + 5.2, v * 2.2 + 5.2) * 0.30 + s.lerp(s.value(u * 4.9 + 9.1, v * 4.9 + 9.1), 0.5, distant) * 0.18
            hang = s.smoothstep(0.30, 0.72, puff)
            glow = 0.0
            for foot_x, foot_y, _, _, height, heat, _ in fires:
                dx, dy, wide = x - (foot_x - middle[0]) * 0.01, y - foot_y * 0.01, 170.0 + height / 250.0
                reach = 1.0 / ((dx * dx + dy * dy) / (wide * wide) + 1.0)
                glow = reach * reach * heat + glow
            slant = s.power(away + 810000.0, 0.5) / 900.0
            glow = glow * s.least(s.exp((slant - 1.0) * 0.36), 9.0) * 0.93
            colour = self.solid(s, (0.012, 0.0135, 0.0145)) * (hang * 1.1 + 0.45) + self.solid(s, (0.34, 0.112, 0.03)) * (glow * (hang * hang * 1.25 + 0.10))
            s.finish(self.fogged(s, s.emission(colour)))
        return self.far("Pall", build)
