"""Builds the people of the game: the armed guard, the player's own arms and legs, and two guests.

    pip install bpy numpy scipy pillow
    python Tools/assets/build_people.py --sources DIR [--work DIR] [--only Crew PlayerArms GuestMan GuestWoman] [--fresh]

Everything is made in the bind pose of Core/PersonRig.h, which this script also writes (Core/PersonData.h, with the finger
poses that --grips finds by laying the hand around the grips of the real guns), together with a sample of the skin for Tests/PersonTests.cpp.
What DIR has to contain is listed in SOURCES below, with the pages and commits it came from. Cloth takes some minutes, so
its result is kept in --work until --fresh.
"""
import argparse
import hashlib
import json
import pathlib
import pickle
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools" / "assets" / "people"))

import bpy
import numpy as np

import bake
import garment as g
import gear as hard
import glb
import gloves as hands
import grip
import paint as c
import rig
import wear
from human import BONES, INDEX, SIDES, Human, deform, smooth, unit
from wear import Part

GIT = "https://github.com/"
MH = "http://www.makehumancommunity.org/clothes.html"
# name: (folder or file below --sources, title, author, licence, original page, the mirror and commit it was taken from)
SOURCES = {
    "body": ("mpfb/data", "MakeHuman base mesh, targets and weights", "MakeHuman team (Data Collection AB, Joel Palmius, Jonas Hauquier)", "CC0-1.0",
             "https://github.com/makehumancommunity/mpfb2/blob/master/LICENSE.md", GIT + "makehumancommunity/mpfb2 30c159e4632ce72a6c0c6ec9650987cf432608cc src/mpfb/data"),
    "vest": ("rpg/src/assets/clothes/mindfront_tactical_vest_male", "Tactical Vest", "Mindfront", "CC-BY-4.0", "http://www.makehumancommunity.org/node/848",
             GIT + "RavinMaddHatter/Madhatters-Table-Top-RPG-Mini-Maker 01e848fdb85cd270228027bf7e1bb8eb85ac47d4"),
    "trousers": ("glam/finalized_clothes/M_Trousers_02", "M Trousers 02", "Mindfront", "CC-BY-4.0", "http://www.makehumancommunity.org/node/1497",
                 GIT + "k3yg4n/glamcam-makehuman-clothing-assets 92118047e35fd678096eb861751dc58f75c67132"),
    "wardrobe": ("loh/data/wardrobe", "MakeHuman shoes, hair, eyes and eyebrows", "MakeHuman team", "CC0-1.0", MH,
                 GIT + "lohanidamodar/makehuman-threejs 1060cb933c8758404d0cd341da220fe4bb67369f"),
    "suit": ("loh/data/wardrobe/outfit/toigo_male_suit_3", "Male suit 3", "MRT (Toigo)", "CC0-1.0", MH, GIT + "lohanidamodar/makehuman-threejs 1060cb933c8758404d0cd341da220fe4bb67369f"),
    "dress": ("loh/data/wardrobe/dress/shift_dress", "Shift dress", "MRT (Toigo)", "CC0-1.0", MH, GIT + "lohanidamodar/makehuman-threejs 1060cb933c8758404d0cd341da220fe4bb67369f"),
    "tbar": ("loh/data/wardrobe/shoes/cortu_t-bar", "T-bar shoes", "Cortu Johnstone", "CC0-1.0", MH, GIT + "lohanidamodar/makehuman-threejs 1060cb933c8758404d0cd341da220fe4bb67369f"),
    "skins": ("ffunch/web/assets/textures", "MakeHuman skins and eyes", "MakeHuman team", "CC0-1.0", "http://www.makehumancommunity.org/",
              GIT + "ffunch/vrm-avatar-maker 1435345c66da752e0e7a3b6cbae2c09bb1766c98"),
    "fabric": ("fab", "Fabric002, Fabric005, Leather026", "ambientCG (Lennart Demes)", "CC0-1.0", "https://ambientcg.com/", GIT + "zuujis-cc0/ambientcg-materials-fabric e4c532a86293402c73d0af8a5152fa03bba8c745, zuujis-cc0/ambientcg-materials-leather 424dd18a8f2ae7505f1059bb915ae13967f8cc3c"),
}
MAN = {"macrodetails/caucasian-male-young": 1, "macrodetails/universal-male-young-averagemuscle-averageweight": .45, "macrodetails/universal-male-young-maxmuscle-averageweight": .55}
MAN_GUEST = {"macrodetails/caucasian-male-young": 1, "macrodetails/universal-male-young-averagemuscle-averageweight": 1}
WOMAN = {"macrodetails/caucasian-female-young": 1, "macrodetails/universal-female-young-averagemuscle-averageweight": 1}
HEAD, HANDS = (.632, .132, 1.0, .838), (.355, .003, .771, .205)  # where MakeHuman has them in its skin
FORM = 95  # of a .jpg


class Piece:
    """A Part with its pictures. All of them have the same size and cover the part's own 0..1."""

    def __init__(self, part, colour, normal=None, rough=.85, metal=0.0, shade=1.0, solid=None, mask=None):
        self.part, h, w = part, *colour.shape[:2]
        flat = np.zeros((h, w, 3), np.float32) + np.float32([0, 0, 1])
        full = lambda v: np.broadcast_to(np.asarray(v, np.float32), (h, w)).copy()
        self.colour, self.normal = colour, flat if normal is None else normal
        self.orm = np.stack([full(shade), full(rough), full(metal)], -1)
        self.solid = solid
        if mask is None:
            mask = coverage(part, (w, h))
        self.colour, self.normal, self.orm = (c.spread(a, mask) for a in (self.colour, self.normal, self.orm))


def corner_triangles(part):
    return np.array([(t[0], t[i], t[i + 1]) for t in part.face_uvs for i in range(1, len(t) - 1)])


def coverage(part, size):
    return c.raster(part.uvs, corner_triangles(part), np.zeros((len(part.uvs), 1), np.float32), size)[1]


def density(part, size):
    """Texels per centimetre, as most of the part has it."""
    v = np.array([(f[0], f[i], f[i + 1]) for f in part.faces for i in range(1, len(f) - 1)])
    t = corner_triangles(part)
    p, q = part.points[v], part.uvs[t] * size
    area = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1)
    a, b = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]
    flat = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0])
    return float((flat.sum() / area.sum()) ** .5)


def crop(part, box):
    """box: u0, v0, u1, v1 of the texture becomes the whole of it."""
    part.uvs = (part.uvs - box[:2]) / (np.array(box[2:]) - box[:2])
    return part


def crop_object(ob, box):
    layer = ob.data.uv_layers[0]
    uv = np.empty(len(ob.data.loops) * 2, np.float32)
    layer.data.foreach_get("uv", uv)
    uv = (uv.reshape(-1, 2) - box[:2]) / (np.array(box[2:]) - box[:2])
    layer.data.foreach_set("uv", uv.astype(np.float32).ravel())


def resize(image, size):
    from PIL import Image
    if (image.shape[1], image.shape[0]) == tuple(size):
        return image
    return np.stack([np.asarray(Image.fromarray(image[..., k].astype(np.float32)).resize(size, Image.LANCZOS)) for k in range(image.shape[2])], -1)


class Material:
    """Several pieces side by side in one set of pictures. placed: (piece, (x, y, w, h)) in texels from the top left."""

    def __init__(self, name, placed, size=2048):
        self.name, self.size = name, size
        self.colour, self.normal, self.orm = np.zeros((size, size, 3), np.float32) + .02, np.zeros((size, size, 3), np.float32) + np.float32([0, 0, 1]), np.zeros((size, size, 3), np.float32) + np.float32([1, .85, 0])
        self.solid = np.ones((size, size), np.float32) if any(p.solid is not None for p, _ in placed) else None
        self.parts = []
        for piece, (x, y, w, h) in placed:
            for name_ in ("colour", "normal", "orm"):
                getattr(self, name_)[y:y + h, x:x + w] = resize(getattr(piece, name_), (w, h))
            if self.solid is not None and piece.solid is not None:
                self.solid[y:y + h, x:x + w] = resize(piece.solid[..., None], (w, h))[..., 0]
            p = piece.part
            uv = np.stack([(x + p.uvs[:, 0] * w) / size, 1 - (y + (1 - p.uvs[:, 1]) * h) / size], 1)
            self.parts.append(Part(p.name, p.points, p.faces, uv, p.face_uvs, p.weights))

    def save(self, folder):
        self.files = {"color": folder / f"T_{self.name}_Color.jpg", "normal": folder / f"T_{self.name}_Normal.jpg", "orm": folder / f"T_{self.name}_ORM.jpg"}
        n = self.normal / np.maximum(np.linalg.norm(self.normal, axis=-1, keepdims=True), 1e-6)
        c.save(self.files["color"], self.colour, True, FORM - 3)
        c.save(self.files["normal"], c.pack(n), False, FORM)
        c.save(self.files["orm"], self.orm, False, FORM - 5)
        if self.solid is not None:
            self.files["mask"] = folder / f"T_{self.name}_Mask.jpg"
            c.save(self.files["mask"], np.repeat(self.solid[..., None], 3, -1), False, FORM - 3)

    def section(self):
        """All parts as one, for the .glb."""
        out, start = [[], [], [], []], 0
        tris = []
        for p in self.parts:
            a = glb.corners(p.points, p.faces, p.uvs, p.face_uvs, p.weights, wear.vertex_normals(p))
            for k in range(4):
                out[k].append(a[k])
            tris.append(a[4] + start)
            start += len(a[0])
        return *(np.concatenate(a) for a in out), np.concatenate(tris)


def gentle(normal, most=1.0, gain=1.0):
    """Baked slopes, none of them steeper than most (1 is 45 degrees)."""
    n = c.unpack(normal)
    slope = gain * np.linalg.norm(n[..., :2], axis=-1, keepdims=True) / np.maximum(n[..., 2:], .02)
    n = np.concatenate([n[..., :2] / np.maximum(np.linalg.norm(n[..., :2], axis=-1, keepdims=True), 1e-6) * np.minimum(slope, most), np.ones_like(slope)], -1)
    return (n / np.linalg.norm(n, axis=-1, keepdims=True)).astype(np.float32)


class Build:
    def __init__(self, sources, work, fresh):
        self.sources, self.work, self.fresh = sources, work, fresh
        self.rig = None
        work.mkdir(parents=True, exist_ok=True)

    def at(self, name):
        return self.sources / SOURCES[name][0]

    def kept(self, name, make):
        path = self.work / (name + ".pickle")
        if self.fresh or not path.exists():
            path.write_bytes(pickle.dumps(make()))
        return pickle.loads(path.read_bytes())

    def human(self, targets=MAN, **more):
        return Human(self.at("body"), targets, **more)

    def fabric(self, name, size, step):
        f = next((self.at("fabric") / name).rglob("*Color.jpg")).parent
        read = lambda kind, linear: c.load(next(f.glob(f"*{kind}.jpg")), linear=linear)
        return c.tile(read("Color", False), size, step), c.unpack(c.tile(read("NormalGL", True), size, step)), c.tile(read("Roughness", True), size, step)[..., 0]

    # ------------------------------------------------------------ cloth

    def sewn(self, name, human, triangles, size, **how):
        """Shirt or sleeves: simulated, baked and carried back. Returns Part, normal picture, shade."""
        def make():
            now, _ = self.rig.pose()
            bpy.ops.wm.read_factory_settings(use_empty=True)
            dense, light = wear.sleeves(human, now, triangles, **how)
            normal = bake.bake("NORMAL", light, dense, size, 1)
            shade = bake.bake("AO", light, dense, size // 2, 16, distance=6)[..., 0]
            return wear.finish(human, light, now, name), normal.astype(np.float16), shade.astype(np.float16)
        return self.kept(name, make)

    def cloth(self, part, normal, shade, colour, human, size, collar=False, worn=1.0):
        """Twill with seams, stitches, wear on the folds and dust."""
        n = gentle(normal.astype(np.float32), 1.0, 1.35)
        shade = np.clip(resize(shade.astype(np.float32)[..., None], (size, size))[..., 0], .3, 1)
        mask = coverage(part, (size, size))
        place, _ = c.raster(part.uvs, corner_triangles(part), points_by_corner(part), (size, size))
        per_cm = density(part, size)
        twill = self.fabric("Fabric005", (size, size), 7 * per_cm)
        from scipy import ndimage
        rim = ndimage.distance_transform_edt(np.pad(mask, 1))[1:-1, 1:-1] / per_cm
        side = np.where(place[..., 1:2] > 0, 1, 0)[..., 0]
        along = np.where(side == 1, *(wear.local(human, s + "Forearm", place.reshape(-1, 3))[:, 2].reshape(size, size) for s in SIDES))
        arm = np.abs(place[..., 1]) > 29
        cuff = np.where(arm, along, 99.0)
        lines = [hands.line(rim - d, .035) for d in (.28, .75)] + [hands.line(cuff - d, .035) for d in (1.55, 4.35, 5.0)]
        edge = hands.line(cuff - 4.65, .06) + hands.line(rim, .10)
        phase = np.sin(place @ np.float32([1, .8, 1.2]) * 2 * np.pi / .34) > -.3
        stitch = np.clip(sum(lines), 0, 1)
        height = -.03 * stitch + .035 * stitch * phase - .05 * np.clip(edge, 0, 1) + .03 * smooth((4.65 - cuff) / .1) * (cuff < 50)
        height += .05 * (c.clouds(place, 1.6, 5) - .5)
        n = c.blend_normals(n, c.normal_from(np.where(mask, height, 0), per_cm))
        n = c.blend_normals(n, twill[1], .4)
        big, small = c.clouds(place, 16, 11) - .5, c.clouds(place, 2.2, 17) - .5
        weave = c.luminance(twill[0])
        # Ridges of the folds are rubbed pale, hollows stay dark.
        ridge = smooth((shade - .72) / .25)
        tone = (1 + .30 * (weave / weave.mean() - 1)) * (1 + .5 * big + .35 * small) * (.80 + .32 * ridge * worn)
        tone *= 1 - .4 * stitch * ~phase
        base = np.float32(colour) * np.clip(tone, .3, 2)[..., None]
        base += np.float32([.020, .017, .013]) * smooth((c.clouds(place, 7, 29) - .52) / .3)[..., None] * worn
        base *= (1 + .5 * stitch * phase)[..., None]
        return Piece(part, base, n, .84 + .14 * small, 0, .35 + .65 * shade, mask=mask)

    def dyed(self, part, picture, normal, colour, size, contrast=.75, step=9, worn=.8, even=None):
        """A garment that came with pictures: its pattern stays, its colour is ours."""
        mask = coverage(part, (size, size))
        tone = c.luminance(c.load(picture, size))
        tone = tone / np.mean(tone[mask])
        tone = np.clip(1 + (tone - 1) * contrast, .3, 2.2)
        place, _ = c.raster(part.uvs, corner_triangles(part), points_by_corner(part), (size, size))
        per_cm = density(part, size)
        weave = self.fabric("Fabric002", (size, size), step * per_cm)
        n = gentle(c.load(normal, size, True), 1.0) if normal else np.zeros((size, size, 3), np.float32) + np.float32([0, 0, 1])
        n = c.blend_normals(n, weave[1], .5)
        big, small = c.clouds(place, 14, 41) - .5, c.clouds(place, 1.8, 43) - .5
        grain = c.luminance(weave[0])
        base = np.float32(colour) * (tone * (1 + .45 * worn * big + .35 * worn * small) * (1 + .3 * (grain / grain.mean() - 1)))[..., None]
        base += np.float32([.022, .018, .013]) * (smooth((c.clouds(place, 6, 47) - .54) / .28) * worn)[..., None]
        return Piece(part, base, n, .87 + .12 * small, mask=mask), place, mask

    def dirt(self, piece, place, height, amount, colour=(.075, .062, .045)):
        """Dust that creeps up from the floor."""
        low = smooth((height - place[..., 2]) / height + (c.clouds(place, 5, 51) - .5) * 1.1) * amount
        piece.colour = piece.colour * (1 - low[..., None]) + np.float32(colour) * low[..., None]
        return piece

    def shoes(self, human, folder, triangles, size, tint=1.0, rough=.55, boot=False):
        folder = self.at("wardrobe") / "shoes" / folder if isinstance(folder, str) else folder
        part = wear.item(human, next(folder.glob("*.mhclo")), next(folder.glob("*.obj")), "shoes")
        if boot:
            # The sock becomes the shaft of a boot, as wide as the shoe it comes out of.
            shaft = smooth((part.points[:, 2] - 7.5) / 2.5)
            part.points[:, 0] = part.points[:, 0] + (part.points[:, 0] + 2.4) * .16 * shaft
            part.points[:, 1] = part.points[:, 1] + (part.points[:, 1] - np.sign(part.points[:, 1]) * 10.6) * .22 * shaft
        light = wear.reduce(part, triangles)
        colour = c.load(next(folder.glob("*diff*")), size) * np.float32(tint)
        normal = gentle(c.load(next(folder.glob("*norm*")), size, True), 1.2)
        place, mask = c.raster(light.uvs, corner_triangles(light), points_by_corner(light), (size, size))
        if boot:
            sock = smooth((c.luminance(colour) - .16) / .12) * smooth((place[..., 2] - 3) / 1.5)
            sock = np.maximum(sock, smooth((place[..., 2] - 11) / 1.5))[..., None]
            leather = self.fabric("Leather026", (size, size), 9 * density(light, size))
            colour = colour * (1 - sock) + np.float32([.030, .028, .026]) * (.75 + .5 * c.clouds(place, 2.5, 67))[..., None] * sock
            normal = normal * (1 - sock) + leather[1] * sock
        grey = c.luminance(colour)
        dust = smooth((c.clouds(place, 3, 61) - .5) / .3) * .3 + smooth((3.4 - place[..., 2]) / 3) * .35
        colour = colour * (1 - dust[..., None]) + np.float32([.06, .052, .04]) * dust[..., None]
        return Piece(light, colour, normal, np.clip(rough + .35 * dust - .3 * grey, .3, 1), mask=mask)

    def gloves(self, human, triangles, size, colours, fabric_step=5.0):
        """size: of one hand; the picture is twice as wide."""
        box = HANDS
        dense, light, fields = hands.gloves(human, triangles * 2)
        for ob in (dense, light):
            crop_object(ob, box)
        normal = bake.bake("NORMAL", light, dense, (size * 2, size), 1, .4, .9)
        shade = bake.bake("AO", light, dense, (size, size // 2), 24, .4, .9, distance=2.5)
        drawn, mask = hands.drawn(dense, fields, (size * 2, size))
        drawn = c.spread(drawn, mask)
        from scipy import ndimage
        for k in (hands.FIELDS.index("back"), hands.FIELDS.index("tip")):
            drawn[..., k] = ndimage.gaussian_filter(drawn[..., k], size / 170)  # seams are smooth lines
        part = wear.to_part(light, "gloves")
        per_cm = density(part, np.array([size * 2, size]))
        leather = self.fabric("Leather026", (size * 2, size), 14 * per_cm)
        cloth = self.fabric("Fabric002", (size * 2, size), fabric_step * per_cm)
        base, n, rough, dark = hands.paint_gloves(drawn, mask, per_cm, cloth, leather, colours)
        n = c.blend_normals(gentle(normal, 1.3), n)
        shade = np.clip(resize(shade, (size * 2, size))[..., 0], .25, 1)
        base = base * (.7 + .3 * shade)[..., None]
        part = hands.into_sleeve(human, part)
        return Piece(part, base, n, rough, 0, shade * dark, mask=mask)

    # ------------------------------------------------------------ people

    def player(self):
        human = self.human()
        sleeves = self.sewn("sleeves", human, 3900, 2048)
        cloth = self.cloth(*sleeves, (.040, .046, .058), human, 2048)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        gloves = self.gloves(human, 2700, 1024, [(.060, .062, .064), (.106, .102, .080), (.030, .031, .033), (.036, .037, .038)])
        trousers, place, _ = self.trousers(human, 2600, (.052, .049, .043), 1024)
        shoes = self.shoes(human, "shoes04", 1100, 1024)
        return [Material("PlayerSleeves", [(cloth, (0, 0, 2048, 2048))]),
                Material("PlayerHands", [(gloves, (0, 0, 2048, 1024)), (trousers, (0, 1024, 1024, 1024)), (shoes, (1024, 1024, 1024, 1024))])]

    def trousers(self, human, triangles, colour, size, name="trousers", tucked=False):
        f = self.at("trousers")
        part = wear.item(human, f / "m_trousers_02.mhclo", f / "m_trousers_02.obj", name)
        part.points = wear.snug(part.points, self.rig.zones())
        if tucked:
            into_boots(part)
        light = wear.reduce(part, triangles)
        piece, place, mask = self.dyed(light, f / "M_Trousers_02.png", f / "M_Trousers_02_NRM.png", colour, size, contrast=.5, step=16)
        piece.part = lined(light, lambda p: (abs(p[1]) < 11) & (p[2] > 66) & (p[2] < 97))
        return self.dirt(piece, place, 38, .55), place, part

    def crew(self):
        human = self.human()
        f = self.at("vest")
        shirt = self.sewn("shirt", human, 4800, 2048, torso=True, level=2, frames=45)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        whole = wear.item(human, f / "mindfront_tactical_vest_male.mhclo", f / "tactical_vest_male.obj", "vest")
        whole.weights[:] = 0
        whole.weights[:, INDEX["Torso"]] = 1
        whole.points = wear.snug(whole.points, self.rig.zones())
        vest = wear.reduce(whole, 7800)
        armour, place, _ = self.dyed(vest, f / "Tactical_Vest.png", f / "Tactical_Vest_NRM.png", (.098, .098, .058), 2048, contrast=.45, step=9, worn=.9)
        shirt = (tuck(shirt[0], whole), *shirt[1:])
        cloth = self.cloth(*shirt, (.034, .036, .039), human, 2048)
        legs, _, trousers = self.trousers(human, 3000, (.036, .037, .040), 2048, tucked=True)
        boots = self.shoes(human, "shoes04", 1200, 1024, (.9, .85, .78), .62, boot=True)
        gloves = self.gloves(human, 1100, 768, [(.050, .050, .046), (.104, .101, .077), (.022, .022, .023), (.03, .03, .03)])
        cap, light, fields = hands.balaclava(human, 1300)
        box = HEAD
        for ob in (cap, light):
            crop_object(ob, box)
        normal = bake.bake("NORMAL", light, cap, (640, 1280), 1, .5, 1.0)
        shade = bake.bake("AO", light, cap, (640, 1280), 16, .5, 1.0, distance=4)[..., 0]
        mask_part = hands.neck(wear.to_part(light, "balaclava"))
        place, solid = hands.drawn(cap, fields, (640, 1280))
        per_cm = density(mask_part, np.array([640, 1280]))
        knit = self.fabric("Fabric002", (640, 1280), 6 * per_cm)
        tone = 1 + .6 * (c.clouds(place, 9, 71) - .5) + .5 * (c.clouds(place, 1.4, 73) - .5)
        # Ribs of the knit, and creases where it hangs together.
        rib = .014 * np.sin(np.arctan2(place[..., 1], place[..., 0] - 1) * 8.5 * 2 * np.pi / .42)
        crease = .10 * (c.clouds(place * np.float32([1, .45, 1.6]), 2.6, 77) - .5)
        normal = c.pack(c.blend_normals(gentle(normal, 1), c.normal_from(np.where(solid, rib + crease, 0), per_cm)))
        head = Piece(mask_part, np.float32([.030, .031, .032]) * tone[..., None] * (.6 + .4 * shade)[..., None], c.blend_normals(gentle(normal, 1), knit[1], .7), .93, 0, shade, mask=solid)
        kit = self.gear(human, light, [trousers, whole], boots.part, 7600)
        return [Material("CrewCloth", [(cloth, (0, 0, 1408, 1408)), (gloves, (0, 1408, 1280, 640)), (head, (1408, 0, 640, 1280))]),
                Material("CrewVest", [(armour, (0, 0, 2048, 2048))]),
                Material("CrewLegs", [(legs, (0, 0, 2048, 2048))]),
                Material("CrewGear", [(kit, (0, 0, 1536, 2048)), (boots, (1536, 0, 512, 512))])]

    def skin(self, part, picture, size, tone=(1, 1, 1), rough=.52):
        """Bare skin with its own picture; pores and creases come from what is dark in it."""
        from scipy import ndimage
        colour = c.load(picture, size) * np.float32(tone)
        light = c.luminance(colour)
        fine = light - ndimage.gaussian_filter(light, 4)
        n = c.normal_from(ndimage.gaussian_filter(np.clip(fine / .2, -1, 1), .6) * .05, density(part, size))
        noise = np.random.default_rng(4).normal(size=light.shape).astype(np.float32)
        n = c.blend_normals(n, c.normal_from(ndimage.gaussian_filter(noise, 1.1) * .012, density(part, size)))
        return Piece(part, colour, n, np.clip(rough + fine * -1.2 + .05 * (ndimage.gaussian_filter(noise, 6) * 12), .3, .8))

    def bare(self, human, name, keep):
        body = np.zeros(len(human.rest), bool)
        body[sorted(human.body.groups["body"])] = True
        part = wear.skin_part(human, name, body & keep)
        # The inside of the mouth is never seen.
        chosen = [i for i, t in enumerate(part.face_uvs) if not (part.uvs[t][:, 0].max() < .16 and .53 < part.uvs[t].mean(0)[1] < .65) and part.uvs[t].mean(0)[1] > 0]
        part.faces, part.face_uvs = [part.faces[i] for i in chosen], [part.face_uvs[i] for i in chosen]
        return wear.tidy(part)

    def worn(self, human, folder, name, triangles, size, weave=.35, step=7, snug=True, tint=None, rough=.85):
        """Clothes that keep the colours they came with."""
        part = wear.item(human, next(folder.glob("*.mhclo")), next(folder.glob("*.obj")), name)
        if snug:
            part.points = wear.snug(part.points, self.rig.zones(), trunk=.5, arms=wear.arm_share(part.weights, "Left") + wear.arm_share(part.weights, "Right"))
        whole, light = part, wear.reduce(part, triangles)
        pictures = sorted(folder.glob("*.webp"))
        colour = c.load(next(p for p in pictures if "norm" not in p.name), size)
        if tint:
            tone = c.luminance(colour)
            colour = np.float32(tint) * np.clip(tone / np.median(tone[coverage(light, (size, size))]), .4, 1.8)[..., None]
        bumps = [p for p in pictures if "norm" in p.name]
        n = gentle(c.load(bumps[0], size, True), 1) if bumps else None
        twill = self.fabric("Fabric005", (size, size), step * density(light, size))
        n = twill[1] * 1.0 if n is None else c.blend_normals(n, twill[1], weave)
        if not bumps:
            n = c.blend_normals(np.zeros_like(n) + np.float32([0, 0, 1]), twill[1], weave)
        place, mask = c.raster(light.uvs, corner_triangles(light), points_by_corner(light), (size, size))
        tone = 1 + .25 * (c.clouds(place, 12, 15) - .5) + .25 * (c.luminance(twill[0]) / c.luminance(twill[0]).mean() - 1)
        return Piece(light, colour * tone[..., None], n, rough, mask=mask), whole

    def cards(self, human, kind, name, triangles, size, tint, strength=1.0):
        """Hair and eyebrows: strands painted on sheets, cut out where there are none."""
        folder = self.at("wardrobe") / kind / name
        part = wear.item(human, next(folder.glob("*.mhclo")), next(folder.glob("*.obj")), kind)
        if part.triangles > triangles:
            part = wear.reduce(part, triangles)
        picture = next(folder.glob("*.webp"))
        rgba = c.load(picture, size, True, "RGBA")
        solid = np.clip(rgba[..., 3] * strength, 0, 1)
        colour = c.to_linear(rgba[..., :3])
        tone = c.luminance(colour)
        seen = solid > .5
        colour = np.float32(tint) * np.clip(tone / np.median(tone[seen]), .25, 2.5)[..., None]
        colour = c.spread(colour, seen)
        from scipy import ndimage
        n = c.normal_from(ndimage.gaussian_filter(np.where(seen, tone / tone[seen].mean(), 1), .7) * .025, density(part, size))
        return Piece(part, colour, n, .55, solid=solid)

    def eyes(self, human, size=512):
        folder = self.at("wardrobe") / "eyes" / "high-poly"
        part = wear.item(human, folder / "high-poly.mhclo", folder / "high-poly.obj", "eyes")
        # A shell of clear cornea lies over the ball, in a corner of the picture; the ball is enough.
        chosen = [i for i, t in enumerate(part.face_uvs) if not (part.uvs[t][:, 0].min() > .85 and part.uvs[t][:, 1].max() < .15)]
        part.faces, part.face_uvs = [part.faces[i] for i in chosen], [part.face_uvs[i] for i in chosen]
        part = wear.tidy(part)
        colour = c.load(self.at("skins") / "eye_brown.jpg", size) * .75
        return Piece(wear.reduce(part, 500), colour, rough=.12)

    def man(self):
        human = self.human(MAN_GUEST)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        suit, _ = self.worn(human, self.at("suit"), "suit", 8200, 1536)
        shoes = self.shoes(human, "shoes04", 1200, 512, (.8, .7, .6), .4)
        skins = self.at("skins") / "skin_middleage_caucasian_male.jpg"
        p = human.rest
        arms = wear.arm_share(human.weights, "Left") + wear.arm_share(human.weights, "Right")
        along = np.where(p[:, 1] > 0, *(wear.local(human, s + "Forearm", p)[:, 2] for s in SIDES))
        bare = wear.reduce(self.bare(human, "skin", ((p[:, 2] > 143) & (np.abs(p[:, 1]) < 9)) | ((arms > .5) & (along < 5))), 5600)
        red = suit.colour[..., 0] > 2.5 * suit.colour[..., 1]
        suit.colour[red] *= np.float32([.30, .22, .30])  # a quieter tie
        return [Material("GuestManSkin", [(self.skin(bare, skins, 2048), (0, 0, 2048, 2048))]),
                Material("GuestManClothes", [(suit, (0, 0, 2048, 1536)), (shoes, (0, 1536, 512, 512)), (self.eyes(human), (512, 1536, 512, 512))]),
                Material("GuestManHair", [(self.cards(human, "hair", "short02", 3000, 768, (.040, .030, .024), 1.3), (0, 0, 1024, 768)), (self.cards(human, "eyebrows", "eyebrow001", 300, 256, (.035, .026, .02)), (0, 768, 256, 256))], 1024)]

    def woman(self):
        human = self.human(WOMAN)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        dress, whole = self.worn(human, self.at("dress"), "dress", 6000, 1536, snug=False, tint=(.050, .008, .014), weave=.3, rough=.7)
        waisted(dress.part)
        waisted(whole)
        shoes = self.shoes(human, self.at("tbar"), 1200, 512, 1.0, .35)
        body = self.bare(human, "body", np.ones(len(human.rest), bool))
        waisted(body)
        body = wear.reduce(uncovered(body, whole), 8200)
        skin = self.skin(body, self.at("skins") / "skin_young_caucasian_female.jpg", 2048)
        return [Material("GuestWomanSkin", [(skin, (0, 0, 2048, 2048))]),
                Material("GuestWomanClothes", [(dress, (0, 0, 2048, 1536)), (shoes, (0, 1536, 512, 512)), (self.eyes(human), (512, 1536, 512, 512))]),
                Material("GuestWomanHair", [(self.cards(human, "hair", "ponytail01", 5000, 768, (.060, .036, .022), 1.3), (0, 0, 1024, 768)), (self.cards(human, "eyebrows", "eyebrow001", 300, 256, (.05, .032, .022)), (0, 768, 256, 256))], 1024)]

    def gear(self, human, face, clothes, boots, triangles):
        skull = wear.to_part(face, "face")
        dense = hard.dress(hard.Surface([skull]), hard.Surface(clothes), hard.Surface([boots])).object()
        light = dense.copy()
        light.data = dense.data.copy()
        bpy.context.scene.collection.objects.link(light)
        wear.decimate(light, triangles)
        g.select_only(light)
        light.data.uv_layers.new(name="UV")
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=np.radians(58), island_margin=.003, area_weight=.3)
        bpy.ops.uv.average_islands_scale()
        bpy.ops.uv.pack_islands(margin=.004, rotate=True)
        bpy.ops.object.mode_set(mode="OBJECT")
        size = (1536, 2048)
        normal = bake.bake("NORMAL", light, dense, size, 1, .35, .8)
        shade = np.clip(bake.bake("AO", light, dense, size, 20, .35, .8, distance=3.5)[..., 0], .15, 1)
        ids = np.eye(7)
        slots = np.empty(len(dense.data.polygons), np.int32)
        dense.data.polygons.foreach_get("material_index", slots)
        layers = []
        for start in (0, 3, 6):
            bake.emit(dense, [ids[k][start:start + 3] if start < 6 else (ids[k][6], 0, 0) for k in range(7)])
            dense.data.polygons.foreach_set("material_index", slots)
            layers.append(bake.bake("EMIT", light, dense, size, 1, .35, .8))
        which = np.concatenate(layers, -1)[..., :7]
        mask = which.sum(-1) > .5
        which = which / np.maximum(which.sum(-1, keepdims=True), 1e-6)
        bake.edges(dense)
        bulge = bake.bake("EMIT", light, dense, size, 1, .35, .8)[..., 0]
        bulge = np.where(mask, bulge, .5)
        part = wear.to_part(light, "gear")
        place, _ = c.raster(part.uvs, corner_triangles(part), points_by_corner(part), size)
        per_cm = density(part, np.array(size))
        weave, web = self.fabric("Fabric002", size, 8 * per_cm), self.fabric("Fabric005", size, 6 * per_cm)
        K = hard
        colours = np.zeros((7, 3), np.float32)
        colours[K.COVER], colours[K.PLASTIC], colours[K.WEBBING] = (.058, .058, .044), (.020, .020, .021), (.052, .050, .036)
        colours[K.LENS], colours[K.NYLON], colours[K.SHELL], colours[K.STEEL] = (.006, .007, .010), (.080, .078, .048), (.030, .031, .030), (.035, .035, .037)
        rough = which @ np.float32([.92, .56, .90, .10, .90, .62, .42])
        metal = which @ np.float32([0, 0, 0, 0, 0, 0, .75])
        soft = which[..., K.COVER] + which[..., K.NYLON]
        strap = which[..., K.WEBBING]
        n = gentle(normal, 1.4)
        n = c.blend_normals(n, weave[1], .55 * soft[..., None])
        n = c.blend_normals(n, web[1], .7 * strap[..., None])
        big, small, tiny = (c.clouds(place, s, k) - .5 for s, k in ((9, 81), (1.7, 83), (.35, 87)))
        n = c.blend_normals(n, c.normal_from(.012 * tiny * (which[..., K.PLASTIC] + which[..., K.SHELL]), per_cm))
        base = which @ colours
        grain = c.luminance(weave[0])
        glass = which[..., K.LENS]
        base = base * ((1 + .4 * soft * (grain / grain.mean() - 1)) * (1 + (.55 * big + .4 * small) * (1 - glass)))[..., None]
        # Edges are rubbed: cloth to pale threads, plastic to grey, steel bare.
        rub = smooth((bulge - .515) / .05 + small * .9) * (1 - glass)
        base = base * (1 - .45 * rub[..., None]) + (which @ np.float32([[.15, .145, .115], [.075, .075, .075], [.13, .125, .095], [0] * 3, [.17, .165, .115], [.11, .108, .10], [.32, .32, .32]])) * .45 * rub[..., None]
        dust = smooth((c.clouds(place, 5, 91) - .5) / .3) * (1 - .85 * glass)
        base = base + np.float32([.020, .017, .012]) * dust[..., None]
        base = base * (.55 + .45 * shade)[..., None]
        rough = np.clip(rough + .10 * dust + .15 * small - .08 * rub * (1 - soft), .08, 1)
        return Piece(part, base, n, rough, metal, shade, mask=mask)


def points_by_corner(part):
    out = np.zeros((len(part.uvs), 3), np.float32)
    out[np.concatenate([np.ravel(t) for t in part.face_uvs]).astype(int)] = part.points[np.concatenate([np.ravel(f) for f in part.faces]).astype(int)]
    return out


def waisted(part):
    part.points[:, 1] *= 1 - .13 * np.exp(-((part.points[:, 2] - 113) / 10) ** 2)


def uncovered(skin, clothes):
    """Drops the skin that lies well inside the clothes."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    tree = BVHTree.FromPolygons([tuple(p) for p in clothes.points], [list(map(int, f)) for f in clothes.faces])
    normal = wear.vertex_normals(skin)
    near = np.array([tree.ray_cast(Vector(p - n * .5), Vector(n), 14)[0] is not None for p, n in zip(skin.points, normal)])
    near &= skin.points[:, 2] < 145
    for _ in range(3):
        safe = near.copy()
        for f in skin.faces:
            if not all(near[f]):
                safe[f] = False
        near = safe
    chosen = [i for i, f in enumerate(skin.faces) if not all(near[f])]
    skin.faces, skin.face_uvs = [skin.faces[i] for i in chosen], [skin.face_uvs[i] for i in chosen]
    return wear.tidy(skin)


def tuck(shirt, vest):
    """Pushes the shirt below the vest and drops what is far inside it."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    tree = BVHTree.FromPolygons([tuple(p) for p in vest.points], [list(map(int, f)) for f in vest.faces])
    normal = wear.vertex_normals(shirt)
    hidden = np.zeros(len(shirt.points), bool)
    trunk = (shirt.weights[:, [INDEX["Torso"], INDEX["Hips"]]].sum(1) > .15) & (np.abs(shirt.points[:, 1]) < 23)
    for i in np.nonzero(trunk)[0]:
        p, n = shirt.points[i], normal[i] * [1, 1, .3]
        axis = np.array([0, 0, p[2]])
        way = unit((p - axis) * [1, 1, 0]) if p[2] < 140 else np.array([0, 0, 1.0])
        # From well inside towards the outside: how far is the vest's inner side?
        hit = tree.ray_cast(Vector(p - way * 4), Vector(way), 12)
        if hit[0] is None:
            continue
        room = hit[3] - 4
        if room < 1.0:
            shirt.points[i] = p + way * (room - 1.0)
        hidden[i] = not (p[2] > 138 and abs(p[1]) < 10)  # one sees into the collar
    # What the vest covers stays below it when an arm goes up or back.
    joined = [np.zeros(0, int) for _ in shirt.points]
    for f in shirt.faces:
        for i in f:
            joined[i] = np.union1d(joined[i], f)
    stay = hidden.astype(float)
    for _ in range(3):
        stay = np.maximum(hidden, [stay[j].mean() if len(j) else 0 for j in joined])
    arms = [i for name, i in INDEX.items() if "Arm" in name or "Forearm" in name or "Elbow" in name]
    moved = shirt.weights[:, arms] * stay[:, None]
    shirt.weights[:, arms] -= moved
    shirt.weights[:, INDEX["Torso"]] += moved.sum(1)
    # Below the vest it is tucked into the trousers.
    low = trunk & (shirt.points[:, 2] < 106)
    shirt.points[low, :2] *= (1 - .3 * smooth((106 - shirt.points[low, 2]) / 8))[:, None]
    # A face goes if all around it is covered, too, so that no edge of the vest shows a hole.
    near = hidden.copy()
    for _ in range(2):
        safe = near.copy()
        for f in shirt.faces:
            if not all(near[f]):
                safe[f] = False
        near = safe
    chosen = [i for i, f in enumerate(shirt.faces) if not all(near[f]) and max(shirt.points[f, 2]) > 98]
    shirt.faces, shirt.face_uvs = [shirt.faces[i] for i in chosen], [shirt.face_uvs[i] for i in chosen]
    return wear.tidy(shirt)


def lined(part, where):
    """Draws the inside of some of it as well: a crotch folds over when a thigh turns far, and would show a hole."""
    chosen = [i for i, f in enumerate(part.faces) if where(part.points[f].mean(0))]
    first = len(part.points)
    return wear.tidy(wear.Part(part.name, np.concatenate([part.points, part.points - wear.vertex_normals(part) * .3]), part.faces + [[int(v) + first for v in part.faces[i]][::-1] for i in chosen],
                               part.uvs, part.face_uvs + [list(part.face_uvs[i])[::-1] for i in chosen], np.concatenate([part.weights, part.weights])))


def into_boots(part):
    """The legs end in the boots, whose rim is 22 cm up, and hang over it a little."""
    p = part.points
    side = np.where(p[:, 1] > 0, 1.0, -1.0)
    way = np.stack([(p[:, 0] + 2.4) / 1.15, p[:, 1] - side * 10.6], 1)
    r = np.linalg.norm(way, axis=1)
    folds = .35 * np.sin(4 * np.arctan2(way[:, 1], way[:, 0]) + side) * np.exp(-((p[:, 2] - 25) / 3) ** 2)
    most = np.interp(p[:, 2], [20.5, 22.5, 24.5, 28, 33, 36], [2.9, 4.4, 5.7, 5.9, 6.4, 99]) + folds
    way *= (np.minimum(r, most) / np.maximum(r, 1e-6))[:, None]
    low = p[:, 2] < 36
    p[low, 0], p[low, 1] = way[low, 0] * 1.15 - 2.4, way[low, 1] + side[low] * 10.6
    p[:, 2] = np.where(p[:, 2] < 21, 21 - (21 - p[:, 2]) * .35, p[:, 2])
    # What hides in the shaft stays there when the foot bends.
    for name in ("Left", "Right"):
        part.weights[:, INDEX[name + "Shin"]] += part.weights[:, INDEX[name + "Foot"]]
        part.weights[:, INDEX[name + "Foot"]] = 0


# What a person is made of, and what was done to it.
MADE_OF = {
    "Crew": ("Armed guard", ["vest", "trousers", "body", "wardrobe", "fabric"],
             "vest and trousers fitted to the game's skeleton, simplified, recoloured without any marks. Off Kilter: shirt, gloves, mask, helmet, goggles, ear protection, belt, holster, knee pads and radio made for the game"),
    "PlayerArms": ("The player's arms and legs", ["trousers", "body", "wardrobe", "fabric"], "trousers fitted, simplified, recoloured. Off Kilter: sleeves and gloves made for the game"),
    "GuestMan": ("Guest in a suit", ["suit", "body", "wardrobe", "skins", "fabric"], "fitted to the game's skeleton, simplified, tie and hair recoloured, normal maps added"),
    "GuestWoman": ("Guest in a dress", ["dress", "tbar", "body", "wardrobe", "skins", "fabric"], "fitted to the game's skeleton, simplified, dress and hair recoloured, normal maps added"),
}


def entry(name, folder, materials):
    built = ROOT / "Assets" / "Built"
    title, parts, changes = MADE_OF[name]
    sources = [dict(zip(("title", "author", "licence", "source", "taken_from"), SOURCES[p][1:])) for p in parts]
    by = [s for s in sources if s["licence"] != "CC0-1.0"]
    lead = by or sources
    files = [folder / f"{name}.glb"] + [f for m in materials for f in m.files.values()]
    path = lambda f: f.relative_to(built).as_posix()
    count = {p.name: p.triangles for m in materials for p in m.parts}
    return {
        "id": f"People/{name}", "kind": "skeletal_mesh", "title": f"{title}, with {', '.join(dict.fromkeys(s['title'] for s in lead))}",
        "author": ", ".join(dict.fromkeys(s["author"] for s in sources)), "licence": "CC-BY-4.0" if by else "CC0-1.0", "source": lead[0]["source"], "changes": changes,
        "sources": sources,
        "files": [{"path": path(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in files],
        "main": path(files[0]), "materials": {m.name: {kind: path(f) for kind, f in m.files.items()} for m in materials},
        "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]}, "triangles": {"whole": sum(count.values()), **count},
        "lods": [1.0, .4, .1], "max_texture": 2048}


def samples(name, materials, count=90):
    """Some points of the skin for the tests, spread evenly, in the game's frame."""
    rows = []
    rng = np.random.default_rng(1)
    for m in materials:
        for p in m.parts:
            used = p.points[np.unique(np.concatenate([np.ravel(f) for f in p.faces]))]
            weights = p.weights[np.unique(np.concatenate([np.ravel(f) for f in p.faces]))]
            chosen = [int(rng.integers(len(used)))]
            far = np.linalg.norm(used - used[chosen[0]], axis=1)
            for _ in range(min(count, len(used)) - 1):
                chosen.append(int(far.argmax()))
                far = np.minimum(far, np.linalg.norm(used - used[chosen[-1]], axis=1))
            for i in chosen:
                order = np.argsort(-weights[i])[:4]
                x, y, z = used[i] * [1, -1, 1]
                bones = ", ".join(str(int(b)) for b in order)
                shares = ", ".join(rig.number(w) for w in weights[i][order])
                rows.append(f"\t{{\"{p.name}\", {{{x:.2f}, {y:.2f}, {z:.2f}}}, {{{bones}}}, {{{shares}}}}},")
    return [f"inline const SkinPoint {name}Skin[] = {{", *rows, "};", ""]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--sources", type=pathlib.Path, required=True)
    a.add_argument("--work", type=pathlib.Path, default=pathlib.Path("/tmp/peak-people"))
    a.add_argument("--only", nargs="*", default=["Crew", "PlayerArms", "GuestMan", "GuestWoman"])
    a.add_argument("--fresh", action="store_true")
    a.add_argument("--grips", action="store_true", help="find the finger poses again and write Core/PersonData.h")
    o = a.parse_args()
    b = Build(o.sources, o.work, o.fresh)
    base = b.human()
    if o.grips:
        # The bind pose has to be written first, because the hands are bent with the game's own code.
        rig.write_data(base.bones, {shape: (np.eye(4), grip.RELAXED) for shape in rig.SHAPES})
        body = sorted(base.body.groups["body"])
        rig.write_data(base.bones, grip.all_hands(rig.Rig(), base.rest[body], base.weights[body], base.bones))
    b.rig = rig.Rig()
    makers = {"Crew": b.crew, "PlayerArms": b.player, "GuestMan": b.man, "GuestWoman": b.woman}
    manifest = ROOT / "Assets" / "manifest" / "people.json"
    known = {e["id"]: e for e in json.loads(manifest.read_text(encoding="utf-8"))} if manifest.exists() else {}
    for name in o.only:
        materials = makers[name]()
        folder = ROOT / "Assets" / "Built" / "People" / name
        for m in materials:
            m.save(folder)
        glb.write(folder / f"{name}.glb", name, {m.name: m.section() for m in materials}, base.bones)
        known[f"People/{name}"] = made = entry(name, folder, materials)
        if name in ("Crew", "GuestMan"):
            (ROOT / "Tests" / f"{name}Skin.inl").write_text("\n".join(["// Written by Tools/assets/build_people.py: points of the drawn skin in the bind pose, their bones and weights."] + samples(name, materials)), encoding="utf-8", newline="\n")
        print(name, made["triangles"], flush=True)
    manifest.parent.mkdir(parents=True, exist_ok=True)
    manifest.write_text(json.dumps([known[k] for k in sorted(known)], indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
