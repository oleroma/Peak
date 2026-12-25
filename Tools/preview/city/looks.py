"""The materials of the game for Blender: the scanned surfaces, the pictures of the real models, and near relatives of the
materials that Content/Python/init_unreal.py draws in shader code."""
import json
import re

import bpy

from sheet import Sheet

KINDS = ["Concrete", "DarkConcrete", "Drywall", "Glass", "Steel", "Asphalt", "Wood", "Rubble", "Light", "Fabric", "White", "WarmLight", "Ember",
         "TileFloor", "Carpet", "WarmCarpet"]  # Surface in Core/Ballistics.h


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
        self.surfaces = {entry["id"].split("/")[1]: entry for entry in json.loads((manifest / "surfaces.json").read_text(encoding="utf-8"))}
        self.props = {entry["id"]: entry for file in (manifest / "props.json", *sorted(manifest.glob("street_*.json")))
                      for entry in json.loads(file.read_text(encoding="utf-8"))}
        source = (root / "Content" / "Python" / "peak_surface.py").read_text(encoding="utf-8")
        space = {}
        exec(source[source.index("NUMBERS = {"):source.index("# Sorts out")], space)  # our own two tables, without importing unreal
        self.numbers, self.colours = space["NUMBERS"], space["COLOURS"]
        self.car_lights, self.shades = level["car_lights"], level["shades"]
        self.glass_finish, self.glow_finish = level["glass_finish"], level["glow_finish"]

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
            s.finish(s.principled(colour, rough, metal, bent))
        return self.once(name, build)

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
        if name in ("M_Glow", "M_LitPane"):
            return self.glow(s, colour, own_light)
        if name == "M_Glass":
            return self.glass(s, colour, roughness)
        if name == "M_Paint":
            side = s.out(s.node("ShaderNodeLayerWeight", {"Blend": 0.5}), "Facing")
            return s.finish(s.principled(colour, s.most((1.0 - s.power(side, 3.0) * 0.45) * roughness, 0.08), metallic, specular=0.6))
        place = s.place()
        grime = s.saturate((s.noise(place * (1.0, 1.0, 0.4), 0.006, 2.0) - 0.5) * 1.6 + 0.5)
        low, high = {"M_Concrete": ((0.52, 0.49, 0.45), (1.17, 1.16, 1.15)), "M_Break": ((0.72, 0.69, 0.65), (1.16, 1.15, 1.13)),
                     "M_Plaster": ((0.8, 0.77, 0.72), (1.07, 1.06, 1.05)), "M_Wood": ((0.78, 0.76, 0.74), (1.12, 1.1, 1.06)),
                     "M_Metal": ((0.72, 0.66, 0.6), (1.08, 1.09, 1.1)), "M_Fabric": ((0.88, 0.88, 0.89), (1.06, 1.05, 1.04)),
                     "M_Tiles": ((0.8, 0.78, 0.74), (1.06, 1.05, 1.04)), "M_Body": ((0.86, 0.86, 0.86), (1.14, 1.14, 1.14))}.get(name, ((0.55, 0.51, 0.46), (1.17, 1.16, 1.15)))
        tint = s.lerp(self.solid(s, low), self.solid(s, high), grime)
        s.finish(s.principled(tint * colour, roughness, metallic, specular=0.18 if name == "M_Fabric" else 0.5))

    def glow(self, s, colour, own_light):
        """Where a lamp has a light of its own, its mesh is there for the eye and for mirrors, and lets that light pass."""
        shine = s.emission(colour)
        if own_light:
            seen = s.saturate(s.ray("Is Camera Ray") + s.ray("Is Glossy Ray") + s.ray("Is Transmission Ray"))
            shine = s.mix(s.clear(), shine, seen)
        s.finish(shine)

    def glass(self, s, colour, roughness):
        """Clear in the middle, dusty in streaks, and more of a mirror from the side."""
        streaks = s.noise(s.place() * (1.0, 1.0, 0.25), 0.02, 1.0)
        side = s.power(s.out(s.node("ShaderNodeLayerWeight", {"Blend": 0.5}), "Facing"), 4.0)
        cover = s.saturate((streaks * streaks * 1.4 + 0.5) * 0.2 + side * 0.35) * (1.0 - s.ray("Is Shadow Ray"))
        s.finish(s.mix(s.clear(), s.principled(colour, streaks * streaks * 0.3 + roughness), cover))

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
            if "mask" in given or own.get("cut_out"):
                hole = s.image(pictures["mask"], uv)[0][0] if "mask" in pictures else alpha
                surface = s.mix(s.clear(), surface, s.above(hole, 0.3333))
            s.finish(surface)
        return self.once(f"{entry['id']} {name}", build)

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

    def flames(self):
        def build(s):
            card, seed = s.attribute("Card")[0], s.attribute("Seed")[2]
            x, y = card[0] * 2.0 - 1.0, card[1]
            lick = s.noise(s.join(card[0] * 3.0 + seed, y * 1.6 + seed * 3.0, seed), 1.0, 3.0)
            body = s.saturate(((1.0 - s.power(s.size(x), 1.6)) * (1.0 - y * 0.9) + (lick - 0.5) * 1.7 - y * 0.35) * 2.2) * s.saturate((1.0 - s.size(x)) * 5.0) * s.saturate((1.0 - y) * 4.0)
            hot = s.lerp(self.solid(s, (1.6, 0.28, 0.03)), self.solid(s, (4.5, 2.0, 0.55)), body * body)
            s.finish(s.mix(s.clear(), s.emission(hot), body))
        return self.once("Flames", build)

    def sky(self):
        world = bpy.data.worlds.new("Night")
        bpy.context.scene.world = world
        s = Sheet(world)
        s.finish(s.node("ShaderNodeBackground", {"Color": (0.018, 0.0275, 0.0275), "Strength": 1.0}).outputs[0], "ShaderNodeOutputWorld")
