"""The materials of the game for Blender: what its own shaders have worked out (pixels.py), the pictures of the real models, and near
relatives of the few plain materials that Content/Python/init_unreal.py draws in shader code."""
import ast
import hashlib
import json
import math
import pathlib
import re

import bpy

from pixels import SLOTS, STAGE, peak_stuff
from sheet import Sheet

KINDS = ["Concrete", "DarkConcrete", "Drywall", "Glass", "Steel", "Asphalt", "Wood", "Rubble", "Light", "Fabric", "White", "WarmLight", "Ember",
         "TileFloor", "Carpet", "WarmCarpet"]  # Surface in Core/Ballistics.h


SKY_TINT = tuple(((v / 255.0 + 0.055) / 1.055) ** 2.4 for v in (230, 226, 240))


def dust_numbers():
    """How the volumetric fog is set up in PeakSky.cpp."""
    code = (pathlib.Path(__file__).resolve().parents[3] / "Source" / "Peak" / "PeakSky.cpp").read_text(encoding="utf-8")
    numbers = {name: float(re.search(rf"VolumetricFog{name} = ([\d.]+)f", code)[1]) for name in ("ScatteringDistribution", "Distance", "ExtinctionScale")}
    albedo = re.search(r"VolumetricFogAlbedo = FColor\((\d+), (\d+), (\d+)\)", code).groups()
    numbers["Albedo"] = tuple(((int(value) / 255.0 + 0.055) / 1.055) ** 2.4 for value in albedo)
    return numbers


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
        self.surfaces = {entry["id"].split("/")[1]: entry for file in ("surfaces.json", "finishes.json") for entry in json.loads((manifest / file).read_text(encoding="utf-8"))}
        self.finishes = {}  # which kinds of block are linings, and of what
        self.marks = {entry["id"]: entry for entry in json.loads((manifest / "marks.json").read_text(encoding="utf-8"))}
        self.props = {entry["id"]: entry for file in (*(manifest / f"{kind}.json" for kind in ("props", "people", "weapons")), *sorted(manifest.glob("street_*.json")), *sorted(manifest.glob("interior_*.json")))
                      for entry in json.loads(file.read_text(encoding="utf-8"))}
        self.fires = json.loads((manifest / "fire.json").read_text(encoding="utf-8"))
        source = (root / "Content" / "Python" / "peak_fire.py").read_text(encoding="utf-8")
        self.fire_numbers = {name: ast.literal_eval(re.search(rf"^{name} = (\{{.*?\}})", source, re.M | re.S).group(1)) for name in ("FLAMES", "SMOKE")}
        source = (root / "Content" / "Python" / "peak_surface.py").read_text(encoding="utf-8")
        self.rained, self.rain = (ast.literal_eval(re.search(rf"^{name} = (\(.*?\)|[\d.]+)", source, re.M | re.S).group(1)) for name in ("RAINED", "RAIN"))
        self.lift = float(re.search(r"^LIFT = ([\d.]+)", source, re.M).group(1))
        self.car_lights, self.shades = level["car_lights"], level["shades"]
        self.glass_finish, self.glow_finish = level["glass_finish"], level["glow_finish"]
        self.eye = level["eye"]
        # The sky and the moon as strong as LensFor has them beside real lamps, in its last line.
        quality = (root / "Source" / "Peak" / "Core" / "Quality.h").read_text(encoding="utf-8")
        lens = [float(number) for number in re.findall(r"-?[\d.]+(?=f)", re.findall(r"return \{([^}]*)\}", quality[quality.index("LensFor"):])[1])]
        self.air = level["sky"]
        self.ambient, self.leak = lens[0] * self.air["sky_light"], lens[1]  # the leak is what Lumen lets into closed rooms, all of it from surfaces 10 m away
        self.moon, self.moon_bounce = lens[8] * self.air["moon"], lens[9]
        self.film = dict(zip(("bloom_strength", "darkest", "brightest", "highlights", "shadows", "shoulder"), lens[2:8]), bias=lens[10], contrast=lens[11])
        if not level["inside"]:
            self.film["darkest"] = lens[12]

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
        surface = self.finishes.get(kind) or self.real_names[other][kind]
        name, *colour, roughness, _ = self.looks[kind if kind < len(self.looks) else 0]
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
            leak = tuple(self.leak * self.ambient * sky * tint for sky, tint in zip(self.air["mean"], SKY_TINT))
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
            far = s.most(s.out(s.node("ShaderNodeCameraData"), "View Distance") * 100.0 - self.air["starts"], 0.0)  # nearer it is the dust of draw.py
            thick = 0.0
            for density, falloff in self.air["fogs"]:
                fall = height * (falloff * 0.001)
                even = s.calc("LESS_THAN", s.size(fall), 0.01)
                fall = fall + even * 0.02  # not to divide by nothing
                here = density * 0.001 * 2.0 ** (-falloff * 0.001 * self.eye[2])
                thick = thick + s.lerp((1.0 - s.power(2.0, -fall)) / fall, math.log(2.0), even) * here
            return s.most(s.power(2.0, -(thick * far)), 1.0 - self.air["most_fog"])
        return s.shared("clearness", make)

    def dust(self, height):
        def build(s):
            numbers = dust_numbers()
            thick = sum(density * 0.001 * 2.0 ** (-falloff * 0.001 * height) for density, falloff in self.air["fogs"]) * 100.0
            thick *= 0.5 * numbers["ExtinctionScale"]  # the half is the engine's, in VolumetricFog.usf
            node = s.node("ShaderNodeVolumeScatter", {"Color": (*numbers["Albedo"], 1.0), "Density": thick, "Anisotropy": numbers["ScatteringDistribution"]})
            s.finish(node.outputs[0], target="Volume")
        return self.once("Dust", build)

    def fogged(self, s, surface):
        return s.mix(s.emission(self.air["haze"]), surface, self.clearness(s))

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
            return self.pane(name, colour, roughness, Shade=0.35 if vehicle else 0.0, Dirt=0.35 if vehicle else 1.0)[0]
        if name == "M_Paint":
            given = {"Color": colour, "Roughness": roughness, "Metallic": metallic, "Dirt": float(vehicle), "Ash": float(vehicle), "Wet": 0.5 * vehicle, "Own": (0.0, 1.0, 0.0)}
            return self.skinned(title, self.pixels.shine(name, **given), colour, lacquer=True)[0]
        if name == "M_Shade":
            return self.skinned(title, self.pixels.shine(name, Color=colour), (0.52, 0.46, 0.36), tuple(value * 0.9 for value in colour), lamp)[0]
        if name in peak_stuff.SHADERS:
            return self.skinned(title, self.pixels.shine(name, Color=colour, Roughness=roughness, Metallic=metallic, Cube=0.0), colour)[0]
        return self.once(title, lambda s: self.pattern(s, name, colour, roughness, metallic, lamp))

    def pattern(self, s, name, colour, roughness, metallic, own_light=False):
        if name == "M_Glow":
            return s.finish(self.seen(s, s.emission(colour), (0.05, 0.05, 0.05), colour, own_light))
        grime = self.grime(s)
        low, high = {"M_Plaster": ((0.8, 0.77, 0.72), (1.07, 1.06, 1.05)), "M_Tiles": ((0.8, 0.78, 0.74), (1.06, 1.05, 1.04)),
                     "M_Body": ((0.86, 0.86, 0.86), (1.14, 1.14, 1.14))}.get(name, ((0.55, 0.51, 0.46), (1.17, 1.16, 1.15)))
        tint = s.lerp(self.solid(s, low), self.solid(s, high), grime)
        s.finish(self.seen(s, s.principled(tint * colour, roughness, metallic), colour))

    def grime(self, s):
        return s.saturate((s.noise(s.place() * (1.0, 1.0, 0.4), 0.006, 2.0) - 0.5) * 1.6 + 0.5)

    # ------------------------------------------------------------ real models

    @staticmethod
    def unpacked(data, extension):
        """A picture from inside a model as a file of its own, which Blender keeps until it ends."""
        path = pathlib.Path(bpy.app.tempdir) / (hashlib.sha256(data).hexdigest()[:16] + extension)
        path.write_bytes(data)
        return path

    def model_material(self, entry, name, own, fill=0.0):
        """Pictures and factors as peak_assets.py puts them together. Fill is the light that PeakCharacter.cpp gives people."""
        given = entry.get("materials", {}).get(name, {})
        pictures = {role: self.path(entry, given[role]) for role in ("color", "normal", "orm", "mask", "emissive") if given.get(role, "alpha") != "alpha"}
        if pictures:
            own = {}
        else:
            pictures = {role: self.unpacked(*picture) for role, picture in own["pictures"].items()}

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
            if entry["id"].startswith("People/"):  # LIFT_DARK of peak_surface.py
                lift = s.calc("ADD", 1.0, s.calc("DIVIDE", self.lift, s.calc("ADD", s.dot(colour, (0.2126, 0.7152, 0.0722)), 0.02)))
                colour = s.calc("MULTIPLY", colour, s.join(lift, lift, lift))
            rough = given.get("roughness", own.get("roughness", 1.0 if orm else 0.7))
            metal = given.get("metallic", own.get("metallic", 1.0 if orm else 0.0))
            if orm:
                rough, metal = s.saturate(orm[1] * rough), s.saturate(orm[2] * metal)
            if entry["id"].startswith(self.rained):
                colour, rough = self.rained_on(s, colour, rough)
            normal = None
            if "normal" in pictures:
                normal = s.node("ShaderNodeNormalMap", {"Color": s.image(pictures["normal"], uv)[0], "Strength": given.get("normal_strength", 1.0)}).outputs[0]
            glow = given.get("glow", own.get("emissive", (1.0, 1.0, 1.0) if "emissive" in pictures else (0.0, 0.0, 0.0)))
            if "emissive" in pictures:
                glow = s.image(pictures["emissive"], uv, True)[0] * tuple(glow)
            elif not any(glow):
                glow = None
            surface = s.principled(colour, rough, metal, normal, glow=glow)
            if fill > 0.0:
                place = s.node("ShaderNodeNewGeometry").outputs
                front = s.saturate(s.dot(normal or place["Normal"], place["Incoming"]))
                surface = s.add(surface, s.emission(s.calc("MULTIPLY", colour, front * fill * (orm[0] if orm else 1.0))))
            if glow is None:
                surface = self.seen(s, surface, colour)
            if "mask" in given or own.get("cut_out"):
                hole = s.image(pictures["mask"], uv)[0][0] if "mask" in pictures else alpha
                surface = s.mix(s.clear(), surface, s.above(hole, 0.3333))
            s.finish(surface)
        return self.once(f"{entry['id']} {name} {fill:.3f}", build)

    def rained_on(self, s, colour, rough):
        """RAIN_FILM and RAIN_SHADE of peak_surface.py: what lies flat outdoors is damp in patches that are laid over the city."""
        place = s.node("ShaderNodeNewGeometry")
        wear, at = self.root / "Assets" / "Built" / "Surfaces" / "Wear.png", s.out(place, "Position", True)
        near, far = (s.image(wear, at * ((1.0 / size,) * 3))[0][0] for size in (0.97, 4.217))
        film = s.saturate(1.15 - 4.0 * (far - 0.5) - 1.4 * (near - 0.5)) * s.saturate(s.out(place, "Normal", True)[2] * 5.0 - 3.5) * self.rain
        dark = s.lerp(1.0, 0.5, film)
        return s.calc("MULTIPLY", colour, s.join(dark, dark, dark)), s.lerp(rough, 0.45, 0.85 * film)

    def mark(self, name):
        """M_Mark and M_MarkCover of peak_assets.py: soot and cracks darken what lies under them, torn plaster hides it."""
        entry = self.marks[name]
        given = entry["materials"]["mark"]

        def build(s):
            uv, strength = s.attribute("Card")[0], s.attribute("Strength")[2]
            colour = s.image(self.path(entry, given["color"]), uv, True)[0] * s.attribute("Tint")[0]
            cover = s.image(self.path(entry, given["mask"]), uv)[0][0] * strength
            if entry["how"] == "cover":
                s.finish(s.mix(s.clear(), self.seen(s, s.principled(colour, given.get("roughness", 0.95)), colour), s.saturate(cover)))
            else:
                s.finish(s.node("ShaderNodeBsdfTransparent", {"Color": colour * cover + (1.0 - cover)}).outputs[0])
        return self.once(name, build)

    # ------------------------------------------------------------ slots that every place colours for itself

    @staticmethod
    def place_tint(s):
        return s.out(s.shared("place info", lambda: s.node("ShaderNodeObjectInfo")), "Color", True)

    def own_paint(self):
        """Car paint in the tint of its place, with the numbers of PeakOutdoor.cpp."""
        given = {"Color": (1.0, 1.0, 1.0), "Roughness": 0.3, "Metallic": 0.0, "Dirt": 1.0, "Ash": 1.0, "Wet": 0.5, "Own": (0.0, 1.0, 0.0)}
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

    def sky(self, around, dome):
        """The night and the far city for the eye and for mirrors. Everything else gets the light of PeakSky.cpp's sky light, which
        knows only the dome, is stronger and tinted."""
        world = bpy.data.worlds.new("Night")
        bpy.context.scene.world = world
        s = Sheet(world)
        way = s.out(s.node("ShaderNodeTexCoord"), "Generated", True)
        seen, light = (s.out(s.node("ShaderNodeTexEnvironment", {"Vector": way}, image=picture), "Color", True) for picture in (around, dome))
        light = s.lerp(self.solid(s, self.air["floor"]), light, s.above(way[2], 0.0)) * tuple(self.ambient * v for v in SKY_TINT)
        colour = s.lerp(light, seen, s.most(s.ray("Is Camera Ray"), s.ray("Is Glossy Ray")))
        s.finish(s.node("ShaderNodeBackground", {"Color": colour, "Strength": 1.0}).outputs[0], "ShaderNodeOutputWorld")

    def bulb(self, name, colour):
        """Unlit, only for the eye."""
        def build(s):
            s.owner.cycles.emission_sampling = "NONE"
            s.finish(self.fogged(s, s.emission(colour)))
        return self.once(name, build)
