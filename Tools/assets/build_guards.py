"""Builds the armed guards from finished soldiers of other people: moves them onto our skeleton, swaps gear between them,
recolours them and packs their pictures.

    pip install bpy numpy scipy pillow
    python Tools/assets/build_guards.py --sources DIR [--only GuardA ...]

DIR has the files of SOURCES below. swat.glb is packed with meshopt in its repository; unpack it with gltf-transform first.
"""
import argparse
import hashlib
import json
import pathlib
import re
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools" / "assets" / "people"))
import adopt
import glb
import paint as c
import wear
from human import BONES, flip, smooth, unit

RAW = "https://raw.githubusercontent.com/"
# name: (file below --sources, title, author, licence, page, where it was taken from)
SOURCES = {
    "tac": ("soldier_tac.glb", "Military tactical suit (LowPolyGameReady)", "DanlyVostok", "CC-BY-4.0", "https://sketchfab.com/3d-models/military-tactical-suit-lowpolygameready-ef698ce36b1545a78ce592dd3db4c7ed",
            RAW + "MoLing14725/Magdump/e5d9ed85f7f51c31ef45c10db2840def8f88d8c8/public/assets/models/characters/soldier_tac.glb"),
    "swat": ("swat.glb", "S.W.A.T. Operator", "SpatialNeglect, with pieces by ErhanMatur, Bzovius, SrGeneroso, shedmon, Albin and Mayess", "CC-BY-4.0", "https://sketchfab.com/3d-models/swat-operator-9e82fabf26194896b5ad4a364d864eab",
             RAW + "nikolajevs/DPILS/0d7a7507b9ee614bcf947fb56ad4a7b58d4390f5/models/Soldier.glb"),
    "forest": ("enemy_soldier.glb", "Forest soldier (outdated)", "buh", "CC-BY-4.0", "https://sketchfab.com/3d-models/forest-soldier-outdated-b265975196394070837366de9a0ddb7c",
               RAW + "nyancat135/operation-nightfall/812c189db099b655a951dedf1ed6135098b67e80/public/assets/chars/enemy_soldier.glb"),
}


def palm_first(tips):
    """The forest soldier's fingers begin inside the palm, and their last joints have names of their own."""
    out = {}
    for side, numbers in tips.items():
        for f, number in zip(("Index", "Middle", "Ring", "Pinky"), numbers):
            for i, name in enumerate((f"{side}Hand{f}1", f"{side}Hand{f}2", f"{side}Hand{f}3", f"Bone.{number:03}")):
                out[name] = f"{f.lower()}_0{i}_{side[0].lower()}"
    return out


# move: parts that their author left lying beside the body, cm. swing: parts turned up about a hinge. round: how often the
# triangles of a part are split to smooth its outline, count: how many it may have in the end.
BASES = {
    "tac": dict(fit=dict(legs=.9, head=(-1.2, 0, 0)), move={7: (-1.5, 0, -21.5)}, round={5: 1, 8: 1, 9: 1, 13: 1, 1: 1, 6: 1, 4: 1}, count={2: 1600, 10: 1600, 7: 3000, 0: 1400}),
    "swat": dict(fit=dict(), swing={5: ((14.0, 0, 174.0), -62)}, move={5: (-1.5, 0, -1.0)}, round={6: 1, 7: 1, 4: 1}, count={0: 3000, 1: 5000, 2: 1800, 3: 800, 5: 2600, 6: 16000}),
    "forest": dict(fit=dict(), count={1: 30000, 2: 3000}, renamed=palm_first({"Left": (31, 32, 33, 34), "Right": (54, 55, 56, 57)})),
}


def bind_pose():
    """From the model that is in the game."""
    raw = (ROOT / "Assets" / "Built" / "People" / "PlayerArms" / "PlayerArms.glb").read_bytes()
    s = adopt.Source.__new__(adopt.Source)
    import struct
    size = struct.unpack("<I", raw[12:16])[0]
    s.doc, s.blob = json.loads(raw[20:20 + size]), raw[28 + size:]
    order = np.ix_([0, 2, 1, 3], [0, 2, 1, 3])
    out = []
    for m in s.read(s.doc["skins"][0]["inverseBindMatrices"]):
        m = np.linalg.inv(m.reshape(4, 4).T.astype(float))[order]
        m[:3, 3] *= 100
        out.append(flip(m))
    return out


def smoother(points, normals, uv, weights, tris):
    """Every triangle as four, with the new points lifted onto the curve that the normals describe: a sleeve of eight
    sides gets a round outline, and bends in more places."""
    from scipy.spatial import cKDTree
    where = np.unique(np.round(points / (np.ptp(points, 0).max() * 1e-5)).astype(np.int64), axis=0, return_inverse=True)[1].ravel()
    shared = np.zeros((where.max() + 1, 3))
    np.add.at(shared, where, normals)
    lift = unit(shared)[where]  # both sides of a seam must move alike
    edges = np.sort(np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]]), 1)
    edges, back = np.unique(edges, axis=0, return_inverse=True)
    back = back.ravel().reshape(3, -1).T + len(points)
    a, b = edges.T
    middle = (points[a] + points[b]) / 2
    onto = lambda i: middle - lift[i] * ((middle - points[i]) * lift[i]).sum(1, keepdims=True)
    bent = (lift[a] * lift[b]).sum(1, keepdims=True) > .2
    middle = np.where(bent, middle + .75 * ((onto(a) + onto(b)) / 2 - middle), middle)
    join = lambda v: np.concatenate([v, (v[a] + v[b]) / 2])
    x, y, z = tris.T
    p, q, r = back.T
    more = np.concatenate([np.stack(t, 1) for t in ((x, p, r), (p, y, q), (r, q, z), (p, q, r))])
    return np.concatenate([points, middle]), unit(join(normals)), join(uv), join(weights), more


def fewer(part, count):
    """Simplified to about count triangles; the normals come from the nearest place of the original that faces the same way."""
    from scipy.spatial import cKDTree
    first, where = np.unique(np.round(part["points"] * 200).astype(np.int64), axis=0, return_index=True, return_inverse=True)[1:]
    where = where.ravel()
    faces = where[part["tris"]]
    good = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 2] != faces[:, 0])
    made = wear.reduce(wear.Part("part", part["points"][first], [list(f) for f in faces[good]], part["uv"], [list(t) for t in part["tris"][good]], part["weights"][first]), count)
    p, _, uv, w, tris = glb.corners(made.points, made.faces, made.uvs, made.face_uvs, made.weights, wear.vertex_normals(made))
    flat = np.cross(p[tris[:, 1]] - p[tris[:, 0]], p[tris[:, 2]] - p[tris[:, 0]])
    about = np.zeros_like(p)
    for k in range(3):
        np.add.at(about, tris[:, k], flat)
    about = unit(about)
    far, near = cKDTree(part["points"]).query(p, 8)
    normals = part["normals"][near]
    best = ((normals * about[:, None]).sum(-1) - far / (far.min(1, keepdims=True) + .3) * .15).argmax(1)
    return dict(part, points=p, normals=normals[np.arange(len(p)), best], uv=uv, weights=w, tris=tris)


class Soldier:
    """One source, already standing in our bind pose. parts: name to points, normals, uv (v up), weights, tris, material."""

    def __init__(self, folder, key, bind, girth=1.0):
        how = BASES[key]
        self.key, self.source = key, adopt.Source(folder / SOURCES[key][0], how.get("renamed"))
        self.fit = adopt.Adopted(self.source, bind, **how["fit"], girth=girth)
        self.parts = {}
        for i, p in enumerate(self.source.parts):
            size = np.max(np.ptp(p["points"][p["tris"]], 1), 1) * self.fit.size
            p["tris"] = p["tris"][size < 40]
            for _ in range(how.get("round", {}).get(i, 0)):
                p["points"], p["normals"], p["uv"], p["weights"], p["tris"] = smoother(*(p[k] for k in ("points", "normals", "uv", "weights", "tris")))
            at, normal = self.fit.place(p)
            v = at[p["tris"]]
            length = np.max([np.linalg.norm(v[:, a] - v[:, b], axis=1) for a, b in ((0, 1), (1, 2), (2, 0))], 0)
            size = np.max(np.ptp(p["points"][p["tris"]], 1), 1) * self.fit.size
            weights = self.fit.weights_of(p, at)
            at = at + how.get("move", {}).get(i, 0)
            if i in how.get("swing", {}):  # hinged up
                pivot, angle = how["swing"][i]
                a = np.radians(angle)
                turn = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
                at, normal = pivot + (at - pivot) @ turn.T, normal @ turn.T
            tris = p["tris"][length < 2.5 * size + 1.5]  # strayed points draw spikes
            used = np.unique(tris)
            new = np.zeros(len(at), int)
            new[used] = np.arange(len(used))
            part = dict(points=at[used], normals=normal[used], uv=(p["uv"] * [1, -1] + [0, 1])[used], weights=np.nan_to_num(weights[used]), tris=new[tris], material=p["material"])
            count = how.get("count", {}).get(i)
            self.parts[i] = fewer(part, count) if count and count < len(tris) else part

    def pictures(self, material, size):
        """Colour (linear), normal and shade, roughness, metal of one of its materials."""
        m = self.source.doc["materials"][material]
        surface = m.get("pbrMetallicRoughness", {})
        read = lambda kind: (lambda i: None if i is None else np.asarray(i.convert("RGB").resize((size, size), Image.LANCZOS), np.float32) / 255)(self.source.image(material, kind))
        colour, normal, orm = read("color"), read("normal"), read("orm")
        colour = np.ones((size, size, 3), np.float32) if colour is None else c.to_linear(colour).astype(np.float32)
        colour = colour * np.float32(surface.get("baseColorFactor", [1, 1, 1, 1])[:3])
        normal = np.zeros((size, size, 3), np.float32) + np.float32([0, 0, 1]) if normal is None else c.unpack(normal)
        orm = np.ones((size, size, 3), np.float32) if orm is None else orm
        return colour, normal, orm * np.float32([1, surface.get("roughnessFactor", 1), surface.get("metallicFactor", 1)])


# Linear colours of cloth and kit.
BLACK, GRAPHITE, SLATE = (.018, .019, .021), (.034, .036, .040), (.052, .058, .066)
OLIVE, RANGER, TAN, BROWN = (.060, .062, .040), (.050, .056, .040), (.165, .128, .082), (.060, .046, .034)


class Dye:
    """What happens to one material. rules: list of (where, colour, contrast, how much of its own hue stays); a later one
    wins. where takes the picture's colour, the place of every texel on the body and its part's number."""

    def __init__(self, size, rules=(), weave=.5, worn=1.0, dust=0.0, rough=None, keep=None, tint=None):
        self.size, self.rules, self.weave, self.worn, self.dust, self.rough, self.keep, self.tint = size, rules, weave, worn, dust, rough, keep, tint


everywhere = lambda colour, place, part: np.ones(part.shape, bool)
part_is = lambda *n: lambda colour, place, part: np.isin(part, n)


def tanned(colour, place, part):
    """The yellow panels of the tactical suit's shirt."""
    return ndimage.gaussian_filter((colour[..., 0] > 1.75 * colour[..., 2]).astype(np.float32), 2) > .5


def ripstop(size, per_cm, square=.55):
    """Tightly woven cloth with a stronger thread every few millimetres, as uniforms have it: height in cm."""
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / per_cm
    thread = max(.09, 2.6 / per_cm)  # no finer than the picture can hold
    twill = .5 + .5 * np.sin(2 * np.pi * (x + y) / thread)
    line = np.maximum(*(np.exp(-((v / square - np.round(v / square)) * square / max(.045, .8 / per_cm)) ** 2) for v in (x, y)))
    return .006 * twill + .016 * line


def dyed(soldier, material, parts, dye):
    """The pictures of one material after its Dye: colour, normal, orm."""
    size = dye.size
    if dye.rules is None:  # one flat colour, for glass
        full = lambda v: np.zeros((size, size, 3), np.float32) + np.float32(v)
        return full(dye.tint), full([0, 0, 1]), full([1, dye.rough, 0])
    colour, normal, orm = soldier.pictures(material, size)
    place, number, mask = np.zeros((size, size, 3), np.float32), np.full((size, size), -1), np.zeros((size, size), bool)
    dense = []
    for i in parts:
        p = soldier.parts[i]
        at, inside = c.raster(p["uv"], p["tris"], p["points"], size)
        place[inside], number[inside] = at[inside], i
        mask |= inside
        v, q = p["points"][p["tris"]], p["uv"][p["tris"]] * size
        area = np.linalg.norm(np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0]), axis=1)
        a, b = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]
        flat = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0])
        dense.append((flat.sum(), area.sum()))
    per_cm = (sum(d[0] for d in dense) / sum(d[1] for d in dense)) ** .5
    if dye.tint is not None:  # skin
        colour = colour * np.float32(dye.tint)
        pores = ndimage.gaussian_filter(np.random.default_rng(4).normal(size=(size, size)).astype(np.float32), 1.0)
        colour *= (1 + .35 * pores + .5 * (c.clouds(place, 2.5, 61) - .5))[..., None]
        normal = c.blend_normals(normal, c.normal_from(pores * .010, per_cm))
        orm = orm * np.float32([1, 0, 0]) + np.float32([0, 1, 0]) * (.47 + .3 * pores)[..., None]
    light = c.luminance(colour)
    out, woven = colour.copy(), np.zeros((size, size), np.float32)
    for where, target, contrast, hue in dye.rules:
        chosen = where(colour, place, number) & mask
        if not chosen.any():
            continue
        tone = np.clip(1 + (light / max(light[chosen].mean(), 1e-4) - 1) * contrast, .25, 2.6)[..., None]
        own = colour / np.maximum(light, 1e-4)[..., None]
        soft = ndimage.gaussian_filter(chosen.astype(np.float32), .8)[..., None]
        out = out * (1 - soft) + np.float32(target) * tone * (1 + (own - 1) * hue) * soft
        woven = np.maximum(woven, soft[..., 0])
    if dye.keep is not None:  # skin, eyes and glass are not cloth
        kept = ndimage.gaussian_filter((dye.keep(colour, place, number) & mask).astype(np.float32), 1.0)
        out, woven = out * (1 - kept[..., None]) + colour * np.float32([.70, .66, .62]) * kept[..., None], woven * (1 - kept)
    height = ripstop(size, per_cm)
    grain, bumps = 1 + height * 14, c.normal_from(height, per_cm)
    normal = c.blend_normals(normal, bumps, (dye.weave * woven)[..., None])
    big, small = c.clouds(place, 16, 41) - .5, c.clouds(place, 2.2, 43) - .5
    out *= (1 + woven * (dye.worn * (.5 * big + .45 * small) + .5 * dye.weave * (grain / grain.mean() - 1)))[..., None]
    fade = woven * dye.worn * smooth((c.clouds(place, 7, 47) - .56) / .25)
    out += np.float32([.020, .018, .015]) * fade[..., None]
    low = smooth((70 - place[..., 2]) / 70 + (c.clouds(place, 6, 51) - .5) * 1.2) * dye.dust * woven
    out = out * (1 - low[..., None]) + np.float32([.095, .085, .072]) * low[..., None]
    orm = orm.copy()
    if dye.rough is not None:
        orm[..., 1] = orm[..., 1] * (1 - woven) + dye.rough * woven
    orm[..., 1] = np.clip(orm[..., 1] + woven * (.10 * small + .08 * low), .08, 1)
    return [c.spread(a.astype(np.float32), mask) for a in (out, normal, orm)]


def guard(name, soldiers, plan):
    """plan: material of ours to a list of (soldier, its material, parts, Dye, (x, y) in the picture)."""
    out = ROOT / "Assets" / "Built" / "People" / name
    sections, files, hanging, labels = {}, {}, {}, {}
    for material, pieces in plan.items():
        size = 2048
        sheet = [np.zeros((size, size, 3), np.float32) + np.float32(v) for v in ([.02] * 3, [0, 0, 1], [1, .85, 0])]
        arrays, start, loose, label = [[], [], [], [], []], 0, [], []
        for who, theirs, parts, dye, (x, y) in pieces:
            s, w = soldiers[who], dye.size
            for whole, a in zip(sheet, dyed(s, theirs, parts, dye)):
                whole[y:y + w, x:x + w] = a
            for i in parts:
                p = s.parts[i]
                if dye.rules is None:
                    p = dict(p, uv=np.full_like(p["uv"], .5))
                uv = np.stack([(x + p["uv"][:, 0] * w) / size, 1 - (y + (1 - p["uv"][:, 1]) * w) / size], 1)
                for k, a in enumerate((p["points"], p["normals"], uv, p["weights"], p["tris"] + start)):
                    arrays[k].append(a)
                start += len(p["points"])
                kind = LABELS[s.key].get(i, "gear")
                loose.append(np.full(len(p["tris"]), kind == "gear"))
                label += [kind] * len(p["points"])
        arrays = [np.concatenate(a) for a in arrays]
        loose = np.concatenate(loose)
        arrays[4] = np.concatenate([arrays[4][~loose], arrays[4][loose]])  # what hangs from him comes last
        sections[material], hanging[material], labels[material] = tuple(arrays), int(loose.sum()), label
        made = files[material] = {kind: out / f"T_{material}_{label}.jpg" for kind, label in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
        c.save(made["color"], sheet[0], True, 92)
        c.save(made["normal"], c.pack(sheet[1] / np.maximum(np.linalg.norm(sheet[1], axis=-1, keepdims=True), 1e-6)), False, 94)
        c.save(made["orm"], sheet[2], False, 90)
    glb.write(out / f"{name}.glb", name, sections, bind_pose(), {"gear": hanging})  # how many triangles at the end are gear, for outline/meshes.py
    return sections, files, labels


# What the parts are, for the tests. All others are gear: pouches, headsets and goggles, which a bullet passes without harm.
LABELS = {"tac": {0: "skin", 1: "balaclava", 4: "vest", 5: "shirt", 6: "balaclava", 8: "trousers", 9: "arm", 10: "vest", 2: "vest", 13: "shoes"},
          "swat": {0: "shoes", 1: "balaclava", 2: "skin", 3: "skin", 4: "balaclava", 6: "vest", 7: "arm"}, "forest": {0: "balaclava", 1: "vest", 2: "vest"}}


def entry(name, how, sections, files):
    built = ROOT / "Assets" / "Built"
    sources = [dict(zip(("title", "author", "licence", "source", "taken_from"), SOURCES[k][1:])) for k in how["use"]]
    paths = [built / "People" / name / f"{name}.glb"] + [f for m in files.values() for f in m.values()]
    path = lambda f: f.relative_to(built).as_posix()
    count = {k: len(v[4]) for k, v in sections.items()}
    return {"id": f"People/{name}", "kind": "skeletal_mesh", "title": f"{how['title']}, with {', '.join(s['title'] for s in sources)}", "author": "; ".join(s["author"] for s in sources),
            "licence": "CC-BY-4.0", "source": sources[0]["source"], "changes": "moved onto the game's skeleton, simplified or smoothed, recoloured without marks, cloth, dirt and wear added", "sources": sources,
            "files": [{"path": path(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in paths], "main": path(paths[0]),
            "materials": {m: {kind: path(f) for kind, f in v.items()} for m, v in files.items()}, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]},
            "triangles": {"whole": sum(count.values()), **count}, "lods": [1.0, .4, .1], "max_texture": 2048}


def samples(sections, labels, count=90):
    """Some points of the skin for Tests/PersonTests.cpp, spread evenly, in the game's frame."""
    rows, rng = [], np.random.default_rng(1)
    points, weights = (np.concatenate([s[k] for s in sections.values()]) for k in (0, 3))
    kinds = np.array(sum(labels.values(), []))
    for kind in dict.fromkeys(kinds):
        p, w = points[kinds == kind], weights[kinds == kind]
        chosen = [int(rng.integers(len(p)))]
        far = np.linalg.norm(p - p[chosen[0]], axis=1)
        for _ in range(min(count, len(p)) - 1):
            chosen.append(int(far.argmax()))
            far = np.minimum(far, np.linalg.norm(p - p[chosen[-1]], axis=1))
        for i in chosen:
            order = np.argsort(-w[i])[:4]
            x, y, z = p[i] * [1, -1, 1]
            rows.append(f"\t{{\"{kind}\", {{{x:.2f}, {y:.2f}, {z:.2f}}}, {{{', '.join(str(int(b)) for b in order)}}}, {{{', '.join(f'{v:.4g}' for v in w[i][order])}}}}},")
    return "\n".join(["// Written by Tools/assets/build_guards.py: points of the drawn skin in the bind pose, their bones and weights.", "inline const SkinPoint CrewSkin[] = {", *rows, "};", ""])


def plans():
    face = lambda colour, place, part: (place[..., 2] > 160) & (colour[..., 0] > 1.45 * colour[..., 1]) & (colour[..., 0] > .08) | part_is(0)(colour, place, part)
    boots, gloves, whole = part_is(13), part_is(9), everywhere
    glass = Dye(16, None, tint=(.006, .007, .009), rough=.12)
    skin = (.62, .50, .43)

    def suit(name, cloth, shirt, shoes, kit, plates, pads=None, dust=.35):
        """The tactical suit in other colours; pads None leaves the knee and elbow pads away."""
        pieces = {name + "Cloth": [("tac", 4, [5, 8, 9, 13], Dye(2048, [(whole, cloth, .9, .1), (tanned, shirt, .8, .1), (gloves, BLACK, .9, .1), (boots, shoes, .9, .2)], dust=dust), (0, 0))],
                  name + "Kit": [("tac", 2, [3, 11, 12], Dye(1024, [(whole, kit, 1.0, .2)], weave=.8), (0, 0)), ("tac", 3, [4], Dye(1024, [(whole, plates, 1.0, .2)], weave=.8), (1024, 0))]}
        if pads is not None:
            pieces[name + "Kit"].append(("tac", 1, [2, 10], Dye(1024, [(whole, pads, .9, 0)], dust=dust), (0, 1024)))
        return pieces

    def capped(cap, mask):
        return [("tac", 0, [0, 1], Dye(1024, [(whole, mask, .9, 0)], keep=face), (0, 0)), ("tac", 5, [6], Dye(1024, [(whole, cap, 1.0, .15)], weave=.8), (1024, 0))]

    def helmeted(shell, mask):
        return [("swat", 1, [1], Dye(1024, [(whole, shell, 1.0, .2)], weave=.05, rough=.68), (0, 0)), ("swat", 2, [2], Dye(1024, tint=skin), (1024, 0)), ("swat", 4, [4], Dye(1024, [(whole, mask, 1, 0)], rough=.9), (0, 1024))]

    first, heavy, light = suit("Crew", GRAPHITE, GRAPHITE, BROWN, RANGER, OLIVE, BLACK), suit("CrewHeavy", SLATE, SLATE, BLACK, TAN, TAN), suit("CrewBrown", (.105, .082, .056), (.030, .031, .033), BROWN, BLACK, BLACK, BLACK)
    return {
        "Crew": dict(title="Armed guard with ear protection", use=["tac"], plan={**first, "CrewHead": capped(OLIVE, BLACK) + [("tac", 6, [7], Dye(1024), (0, 1024))]}),
        "CrewDark": dict(title="Armed guard with night vision", use=["swat"], plan={
            "CrewDarkCloth": [("swat", 6, [6], Dye(2048, [(whole, BLACK, 1.0, .1)], dust=.2, rough=.86), (0, 0))],
            "CrewDarkHead": helmeted(BLACK, BLACK) + [("swat", 7, [7], Dye(1024, [(whole, BLACK, 1, 0)], rough=.75), (1024, 1024))],
            "CrewDarkGear": [("swat", 0, [0], Dye(1024, [(whole, BLACK, .8, 0)], weave=.1, dust=.25, rough=.6), (0, 0)), ("swat", 5, [5], Dye(1024), (1024, 0)), ("swat", 3, [3], Dye(1024), (0, 1024))]}),
        "CrewCamo": dict(title="Armed guard in camouflage", use=["forest"], plan={
            "CrewCamoAll": [("forest", 0, [1, 2], Dye(2048, [(whole, (.056, .058, .052), 1.0, .45)], dust=.3, rough=.86), (0, 0)), ("forest", 1, [0], glass, (4, 4))]}),
        "CrewHeavy": dict(title="Armed guard with a helmet", use=["tac", "swat"], girth=1.05, plan={**heavy, "CrewHeavyHead": helmeted(TAN, SLATE) + [("swat", 3, [3], Dye(1024), (1024, 1024))]}),
        "CrewBrown": dict(title="Armed guard with a cap", use=["tac"], girth=.96, plan={**light, "CrewBrownHead": capped(BLACK, (.105, .082, .056))}),
    }


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--sources", type=pathlib.Path, required=True)
    a.add_argument("--only", nargs="*")
    o = a.parse_args()
    bind, made = bind_pose(), {}
    for name, how in plans().items():
        if o.only and name not in o.only:
            continue
        soldiers = {k: Soldier(o.sources, k, bind, how.get("girth", 1.0)) for k in how["use"]}
        sections, files, labels = guard(name, soldiers, how["plan"])
        made[f"People/{name}"] = entry(name, how, sections, files)
        if name == "Crew":
            (ROOT / "Tests" / "CrewSkin.inl").write_text(samples(sections, labels), encoding="utf-8", newline="\n")
        print(name, {k: len(v[4]) for k, v in sections.items()}, flush=True)
    manifest = ROOT / "Assets" / "manifest" / "people.json"
    known = {e["id"]: e for e in json.loads(manifest.read_text(encoding="utf-8"))} | made
    manifest.write_text(json.dumps([known[k] for k in sorted(known)], indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
