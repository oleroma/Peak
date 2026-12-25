"""The materials of the game for Blender: what its own shaders have worked out (pixels.py), the pictures of the real models, and near
relatives of the plain materials that Content/Python/init_unreal.py draws in shader code."""
import ast
import json
import math
import re

import bpy

from pixels import SLOTS, STAGE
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

    def __init__(self, root, level, pixels):
        self.root, self.made, self.pixels = root, {}, pixels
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
        self.film = dict(zip(("bloom_strength", "darkest", "brightest", "highlights", "shadows", "shoulder"), lens[2:8]))

    def path(self, entry, name):
        for file in entry["files"]:
            if file["path"] == name:
                return self.root / "Assets" / ("Downloaded" if "url" in file else "Built") / name
        raise RuntimeError(f"{entry['id']} has no file {name}")

    def once(self, name, build):
        if name not in self.made:
            material = bpy.data.materials.new(name)
            build(Sheet(material))
            self.made[name] = material
        return self.made[name]

    # ------------------------------------------------------------ what the game's own shaders draw

    def on_blocks(self, kind, other, own_light, which):
        """The material of these blocks, all of one kind, and what each of them glows for bounced light where it does."""
        surface = self.real_names[other][kind]
        name, *colour, roughness, _ = self.looks[kind]
        if surface:
            run, shine = self.pixels.surface(self.surfaces[surface]), None
            base, _ = self.pixels.mean(run, which[::max(1, len(which) // 300)], 24)
            material, number = self.skinned(surface, run, tuple(base.mean(0)), boxed=True)
        elif name == "M_Glass":
            material, number = self.pane(name, colour, roughness, boxed=True, Cube=1.0, Soot=1.0)
            shine = None
        elif name == "M_LitPane":
            run = self.pixels.shine(name, Color=colour)
            _, shine = self.pixels.mean(run, which)
            material, number = self.skinned(f"{name}{kind}{own_light}", run, (0.05, 0.05, 0.05), lambda s: s.attribute("Shine")[0], own_light, True)
        else:
            return self.paint(self.looks[kind]), None
        self.pixels.owner[which] = number
        return material, shine

    def skinned(self, name, run, plain, glow=None, own_light=False, boxed=False, lacquer=False):
        """A surface that the eye sees as pixels.py has worked it out, and its number there. Bounced light and mirrors find plain and glow: colours, or what gives one."""
        if name not in self.made:
            number = self.pixels.skin(run)

            def build(s):
                code = self.tell(s, number, boxed)
                found, read = self.worked_out(s, code, "solid")
                (colour, rough), (bent, metal), (light, shine) = read("Base"), read("Bend"), read("Glow")
                far, coat = plain(s) if callable(plain) else plain, None
                if not boxed:  # beside a crease the pixel may show the next face, and with the normal of that one there would be a dark line
                    bent = s.lerp(s.facing(), bent, s.above(s.dot(s.facing(), bent), 0.5))
                if lacquer:
                    _, thick, dull = s.parts(read("Code")[0])
                    coat = thick, dull
                surface = s.principled(colour, rough, metal, bent, shine, glow=light if glow is not None else None, coat=coat)
                surface = s.mix(s.node("ShaderNodeBsdfDiffuse", {"Color": far}).outputs[0], surface, found)
                self.end(s, self.seen(s, surface, far, glow(s) if callable(glow) else glow, own_light))
            self.once(name, build)
            self.made[name] = self.made[name], number
        return self.made[name]

    def pane(self, name, colour, roughness, boxed=False, **more):
        """M_Glass. What it mirrors comes on top of what is seen through it. It throws no shadow, and mirrors do not see it."""
        name = f"{name} {more}"
        if name not in self.made:
            given = {"Color": colour, "Roughness": roughness, "Cube": 0.0, "Shade": 0.0, "Frost": 0.0, "Soot": 0.0, "Dirt": 1.0, **more}
            number = self.pixels.skin(self.pixels.shine("M_Glass", **given), pane=True)

            def build(s):
                code = self.tell(s, number, boxed, pane=True)
                found, read = self.worked_out(s, code, "pane")
                (base, rough), (bent, _), (_, cover) = read("Base"), read("Bend"), read("Code")
                mirror = s.principled(base * found, s.lerp(0.05, rough, found), 0.0, s.lerp(s.facing(), bent, found), 1.0)
                left = 1.0 - s.lerp(0.1, cover, found)
                eye = s.add(s.mix(s.emission((0.0, 0.0, 0.0)), mirror, self.clearness(s)), s.node("ShaderNodeBsdfTransparent", {"Color": s.join(left, left, left)}).outputs[0])
                through = s.node("ShaderNodeBsdfTransparent", {"Color": (0.86 * (1.0 - given["Shade"]),) * 3}).outputs[0]
                s.owner.cycles.emission_sampling = "NONE"
                self.end(s, s.mix(through, eye, s.ray("Is Camera Ray")), pane=True)
            self.once(name, build)
            self.made[name] = self.made[name], number
        return self.made[name]

    def tell(self, s, number, boxed, pane=False):
        """The code of what is hit, which pixels.py explains. Its first pass writes it down, with the place on a model."""
        code = s.attribute("Code")[2] if boxed else (s.out(s.node("ShaderNodeObjectInfo"), "Object Index") * SLOTS + float(number)) * -1.0
        counts = s.calc("LESS_THAN", s.scene(STAGE), 1.5) if pane else 1.0  # panes keep still while the things behind them are written down
        s.node("ShaderNodeOutputAOV", {"Value": code * counts}, aov_name="Code")
        if not boxed:
            s.node("ShaderNodeOutputAOV", {"Color": s.out(s.node("ShaderNodeNewGeometry"), "Normal", True) * counts}, aov_name="Facing")
            s.node("ShaderNodeOutputAOV", {"Color": s.out(s.node("ShaderNodeUVMap"), 0, True) * counts}, aov_name="Uv")
        return code

    def end(self, s, surface, pane=False):
        """In the first pass nothing is lit, and panes are solid once and then not there at all."""
        stage, still = s.scene(STAGE), s.emission((1.0, 1.0, 1.0))  # a black one would count as nothing, and the ray would go on
        s.finish(s.mix(surface, s.mix(still, s.clear(), s.above(stage, 1.5)) if pane else still, s.above(stage, 0.5)))

    def worked_out(self, s, code, layer):
        """How to read the maps at this point of the picture. At an outline the point beside it counts when it shows the same thing; found is 0 where none does."""
        maps, (wide, high) = self.pixels.maps[layer], self.pixels.size
        window = s.out(s.node("ShaderNodeTexCoord"), "Window", True)
        place, found = window, 0.0
        for right, up in ((0.0, 0.0), (1.0, 0.0), (-1.0, 0.0), (0.0, 1.0), (0.0, -1.0)):
            step = (right / wide, up / high, 0.0)
            agrees = s.calc("LESS_THAN", s.size(s.texel(maps["Code"], window + step)[0][0] - code), 0.5) * (1.0 - found)
            place, found = place + s.calc("MULTIPLY", step, agrees), found + agrees
        return found, lambda name: s.texel(maps[name], place)

    def seen(self, s, surface, colour, glow=None, own_light=False):
        """The whole surface for the eye, and for bounced light and mirrors only its colour. Lumen does the same, and it saves
        half of the time. Bounced light also finds a little of the sky on every surface, so that no room is quite black.
        Where a lamp has a light of its own, only the eye and mirrors see its glow, and that light passes."""
        plain = s.node("ShaderNodeBsdfDiffuse", {"Color": colour}).outputs[0]
        if glow is None:
            leak = tuple(self.leak * self.ambient * sky * tint for sky, tint in zip(HAZE, SKY_TINT))
            plain = s.add(plain, s.emission(leak, s.saturate(s.ray("Ray Length") * 0.1) * s.ray("Is Diffuse Ray")))
        else:
            plain = s.add(plain, s.emission(glow))
        if own_light:
            plain = s.mix(s.clear(), plain, s.saturate(s.ray("Is Glossy Ray") + s.ray("Is Transmission Ray")))
        if glow is None or own_light:
            s.owner.cycles.emission_sampling = "NONE"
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

    # ------------------------------------------------------------ paints and finishes of models

    def paint(self, look, lamp=False, vehicle=False):
        """A paint or finish of PropModels.h with the numbers that PeakProps.cpp sets."""
        name, *colour, roughness, metallic = look
        colour = tuple(colour)
        title = f"{name} {colour} {roughness} {metallic} {lamp} {vehicle}"
        if name == "M_Glass":
            return self.pane(name, colour, roughness, Shade=0.35 if vehicle else 0.0)[0]
        if name == "M_Paint":
            given = {"Color": colour, "Roughness": roughness, "Metallic": metallic, "Dirt": float(vehicle), "Ash": float(vehicle), "Wet": 0.5 * vehicle, "Own": (0.0, 1.0, 0.0)}
            return self.skinned(title, self.pixels.shine(name, **given), colour, lacquer=True)[0]
        if name == "M_Shade":
            return self.skinned(title, self.pixels.shine(name, Color=colour), (0.52, 0.46, 0.36), tuple(value * 0.9 for value in colour), lamp)[0]
        return self.once(title, lambda s: self.pattern(s, name, colour, roughness, metallic, lamp))

    def pattern(self, s, name, colour, roughness, metallic, own_light=False):
        if name == "M_Glow":
            return s.finish(self.seen(s, s.emission(colour), (0.05, 0.05, 0.05), colour, own_light))
        grime = self.grime(s)
        low, high = {"M_Concrete": ((0.52, 0.49, 0.45), (1.17, 1.16, 1.15)), "M_Break": ((0.72, 0.69, 0.65), (1.16, 1.15, 1.13)),
                     "M_Plaster": ((0.8, 0.77, 0.72), (1.07, 1.06, 1.05)), "M_Wood": ((0.78, 0.76, 0.74), (1.12, 1.1, 1.06)),
                     "M_Metal": ((0.72, 0.66, 0.6), (1.08, 1.09, 1.1)), "M_Fabric": ((0.88, 0.88, 0.89), (1.06, 1.05, 1.04)),
                     "M_Body": ((0.86, 0.86, 0.86), (1.14, 1.14, 1.14))}.get(name, ((0.55, 0.51, 0.46), (1.17, 1.16, 1.15)))
        tint = s.lerp(self.solid(s, low), self.solid(s, high), grime)
        s.finish(self.seen(s, s.principled(tint * colour, roughness, metallic, specular=0.18 if name == "M_Fabric" else 0.5), colour))

    def grime(self, s):
        return s.saturate((s.noise(s.place() * (1.0, 1.0, 0.4), 0.006, 2.0) - 0.5) * 1.6 + 0.5)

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

    # ------------------------------------------------------------ slots that every place colours for itself

    @staticmethod
    def place_tint(s):
        return s.out(s.shared("place info", lambda: s.node("ShaderNodeObjectInfo")), "Color", True)

    def own_paint(self):
        """Car paint in the tint of its place, with the numbers of PeakOutdoor.cpp."""
        given = {"Color": (1.0, 1.0, 1.0), "Roughness": 0.3, "Metallic": 0.0, "Dirt": 0.0, "Ash": 0.0, "Wet": 0.0, "Own": (0.0, 1.0, 0.0)}
        return self.skinned("Own paint", self.pixels.shine("M_Paint", **given), self.place_tint, lacquer=True)[0]

    def room(self, colour):
        """M_Room: the window with a room behind it."""
        run = self.pixels.shine("M_Room", Color=colour, Level=-1.0, Lit=0.35, Bars=0.0)
        return self.skinned(f"Room {colour}", run, (0.05, 0.05, 0.05), tuple(value * 0.12 for value in colour))[0]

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
