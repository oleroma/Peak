"""Makes the wrecks among the vehicles: python vehicles_wrecks.py [names]. Needs bpy; run it in Blender's Python.

The burnt-out ones come from footage of real ones, the crushed, torn and overturned ones are ours, bent by vehicles_bend.py.
Sizes in cm, x is the front, y negative the driver's side. Sources and licences are in SOURCES and end up in Assets/CREDITS.md.
"""
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
sys.dont_write_bytecode = True

import vehicles_lib as vl
from vehicles_lib import Matrix, V, Vehicle, span
from PIL import ImageDraw
import build_vehicles as bv
import vehicles_bend as bend
import props_lib as lib

SOURCES = {
    "burnt": dict(uid="701066df6b914fd08318524c7ccd96a7", folder="000-083", title="Burned-out Cars", author="Renafox"),
    "burntpolice": dict(uid="ad16f7085cb047b494997cf9efed5059", folder="000-048", title="Free Burned Police Cars", author="Renafox"),
}


def natural(v, length):
    """The length in cm, everything else in proportion, straight along x, the middle of the body at the origin and its lowest point on the ground."""
    np = vl.numpy
    p = np.concatenate([vl.points(o) for o in v.objects])
    turns = np.radians(np.arange(-30, 30, 0.5))
    wide = [np.ptp(np.percentile(p[:, 0] * np.sin(a) + p[:, 1] * np.cos(a), (6, 94))) for a in turns]  # an open door does not count
    v.move(Matrix.Rotation(float(turns[int(np.argmin(wide))]), 4, "Z"))
    p = np.concatenate([vl.points(o) for o in v.objects])
    lo, hi = p.min(0), p.max(0)
    k, y = length / 100 / (hi[0] - lo[0]), np.percentile(p[:, 1], (6, 94)).mean()
    v.move(Matrix.Scale(float(k), 4) @ Matrix.Translation((-float(lo[0] + hi[0]) / 2, -float(y), -float(lo[2]))))


def burnt(name, which, turn, length):
    """A car after the fire: bare steel, white where it was hottest, down on its rims."""
    v = Vehicle(name, SOURCES["burnt"], turn=turn)
    v.drop([o for o in v.objects if not o.name.startswith(which)])
    natural(v, length)
    for m in ("Material_25", "Material_26"):
        v.look(m, size=1024)
    v.finish("One of the two cars, scaled to its real size")


def burnt_saloon():
    burnt("WreckBurntSaloon", "default002", 90, 450)


def burnt_wagon():
    burnt("WreckBurntWagon", "default001", -90, 484)


def police(name, which, turn=-90):
    """One of the two police cars, with the picture that has no slogans sprayed on."""
    v = Vehicle(name, SOURCES["burntpolice"], turn=turn)
    clean = next(o for o in v.objects if o.name.startswith("Object005")).data.materials[0]
    v.drop([o for o in v.objects if not o.name.startswith(which)])
    v.objects[0].data.materials[0] = clean
    v.look("Material_99", size=1024)
    return v


def burnt_police():
    """A police car after the fire, one door open."""
    v = police("WreckBurntPolice", "Object004")
    natural(v, 494)
    v.finish("One of the two cars with the picture of the other, scaled to its real size")


def on_roof():
    """Another one, thrown on its roof and burnt out."""
    v = police("WreckOnRoof", "Object005", turn=90)
    natural(v, 494)
    v.finish("One of the two cars, laid on its roof")


def web(size=1024, seed=2):
    """The picture of a windscreen that broke but did not fall: rays and rings round two hits, splinters everywhere else."""
    np = vl.numpy
    r = np.random.default_rng(seed)
    image = vl.Image.new("L", (size, size), 0)
    pen = ImageDraw.Draw(image)
    hits = [((0.34, 0.55), 1.0), ((0.72, 0.40), 0.7)]
    for at, strong in hits:
        turns = np.sort(r.uniform(0, 2 * np.pi, int(30 * strong) + 6))
        far = 0.012 * 1.33 ** np.arange(17) * strong
        far = far[far < 0.9]
        knots = np.array([[(at[0] + d * r.uniform(0.88, 1.12) * np.cos(a + r.normal(0, 0.035)), at[1] + d * r.uniform(0.88, 1.12) * np.sin(a + r.normal(0, 0.035))) for d in far] for a in turns]) * size
        for k, ray in enumerate(knots):
            for i in range(len(ray) - 1):
                if far[i] < r.uniform(0.25, 0.95):
                    pen.line([tuple(ray[i]), tuple(ray[i + 1])], fill=int(r.uniform(150, 255)), width=2)
                if far[i] < r.uniform(0.05, 0.45):
                    pen.line([tuple(ray[i]), tuple(knots[(k + 1) % len(knots)][i])], fill=int(r.uniform(110, 230)), width=2 if far[i] < 0.1 else 1)
    for _ in range(420):
        p, a = r.uniform(0, size, 2), r.uniform(0, 2 * np.pi)
        for _ in range(r.integers(2, 6)):
            q = p + r.uniform(8, 34) * np.array([np.cos(a), np.sin(a)])
            pen.line([tuple(p), tuple(q)], fill=int(r.uniform(40, 130)), width=1)
            p, a = q, a + r.normal(0, 0.7)
    line = np.asarray(image, np.float32)[..., None] / 255
    y, x = np.mgrid[0:size, 0:size] / size
    milk = sum(strong * np.exp(-((x - at[0]) ** 2 + (y - at[1]) ** 2) / (0.13 * strong) ** 2) for at, strong in hits)[..., None].clip(0, 1)
    shade = np.array([52, 62, 60]) * (1 - milk) + np.array([148, 158, 154]) * milk
    return vl.Image.fromarray((shade * (1 - line) + np.array([214, 222, 219]) * line).astype(np.uint8))


def crazed(v, panes):
    """A windscreen is two panes with a foil between them: it does not fall out, it turns white with cracks and hangs in its frame."""
    np = vl.numpy
    picture = np.asarray(web().convert("RGBA"), np.float32)[::-1] / 255
    image = vl.bpy.data.images.new("web", picture.shape[1], picture.shape[0])
    image.pixels.foreach_set(picture.reshape(-1))
    m = vl.bpy.data.materials.new("Crazed")
    m.use_nodes = True
    n = m.node_tree.nodes.new("ShaderNodeTexImage")
    n.image = image
    m.node_tree.links.new(n.outputs[0], m.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    for q in panes:
        vl.only(q, "Crazed")
        p, corner = vl.points(q), np.empty(len(q.data.loops), np.int32)
        q.data.loops.foreach_get("vertex_index", corner)
        long, wide, high = np.ptp(p, 0)
        at = np.stack([(p[:, 1] - p[:, 1].min()) / wide, 0.5 + ((p[:, 2] - p[:, 2].min()) / high - 0.5) * float(np.hypot(long, high)) / wide], 1)
        layer = q.data.uv_layers[0] if q.data.uv_layers else q.data.uv_layers.new()
        layer.data.foreach_set("uv", (at[corner].clip(0, 1) * 0.98 + 0.01).astype(np.float32).reshape(-1))
    v.look("Crazed", rough=0.2, metal=0.0, size=1024)
    return v.take(panes)


def across(o):
    lo, hi = span([o])
    return hi[1] - lo[1] > 0.7


def slab(size, seed=3):
    """A piece of floor out of one of the towers: broken all round, steel hanging out of it. Its middle below is the origin; in cm."""
    s = lib.Shape(seed)
    s.box((-size[0] / 2, -size[1] / 2, 0), (size[0] / 2, size[1] / 2, size[2]), "Concrete", bevel=0)
    o = next(iter(s.parts.values()))[0]
    np, b = vl.numpy, vl.bmesh.new()
    b.from_mesh(o.data)
    for _ in range(5):
        vl.bmesh.ops.subdivide_edges(b, edges=[e for e in b.edges if e.calc_length() > 0.14], cuts=1, use_grid_fill=True)
    half = [q / 200 for q in size[:2]]
    noise = vl.mathutils.noise
    for p in b.verts:
        q = p.co.copy()
        rim = min(half[0] - abs(q.x), half[1] - abs(q.y))
        jag = noise.fractal(q * 2.1 + V((seed, 0, 0)), 1.0, 2.0, 4) * 0.22 + noise.noise(q * 9) * 0.05
        if rim < 0.02:
            way = V((q.x / half[0], q.y / half[1], 0))
            way = V((round(way.x * 0.999), round(way.y * 0.999), 0))
            p.co -= way * abs(jag) * 0.9
        p.co += V((0, 0, noise.noise(q * 14) * 0.006))
    b.to_mesh(o.data)
    b.free()
    r = s.random
    for side in (-1, 1):
        for along, other in ((0, 1), (1, 0)):
            t = -half[other] + 0.1
            while t < half[other] - 0.1:
                if r.random() < 0.55:
                    start = [0, 0, size[2] * r.uniform(0.25, 0.75)]
                    start[along], start[other] = side * half[along] * 100 - side * 22, t * 100
                    path, way = [tuple(start)], [0, 0, 0]
                    way[along] = side
                    for step in range(r.randint(3, 6)):
                        way = [w + r.uniform(-0.35, 0.35) for w in way]
                        path.append(tuple(a + w * 11 for a, w in zip(path[-1], way)))
                    s.pipe(path, 0.8, "Rebar", sides=5)
                t += r.uniform(0.16, 0.3)
    return s


def crumbs(v, areas, seed=5):
    """What is left of a side window: `areas` are (x, y, reach along x, reach along y, how many) on the ground, in the layout's cm."""
    s = lib.Shape(seed)
    r = s.random
    for x, y, a, b, many in areas:
        for _ in range(many):
            q, h = (r.gauss(x, a / 2), r.gauss(y, b / 2)), r.uniform(0.35, 0.8)
            s.box((q[0] - h, q[1] - h, 0), (q[0] + h, q[1] + h, h * 1.4), "Crumbs", bevel=0, turn=("z", r.uniform(0, 90), (*q, 0)))
    v.look("Crumbs", colour="#b4c4bf", rough=0.12, metal=0.0)
    return v.adopt(s)


def under(v, size, at, tilt, cell=6, way=90, down=7, wheels=(), **more):
    """Presses a slab onto everything the vehicle has; `at` is where the middle of its underside ends up, `down` how far the springs give.
    The slab is the part Slab."""
    lamps = v.parts["Lamps"]
    v.move(Matrix.Translation((0, 0, -down / 100)), [o for o in v.objects + lamps if o not in wheels])
    for o in v.objects:
        bend.dense(o, cell)
    net = bend.Net(v.objects, cell=cell, hard=[((105, -52, 20), (200, 52, 66))])
    net.press(bend.Slab(at, size, tilt), way=way, **more)
    net.follow(v.objects + lamps)
    piece = slab(size)
    made = [o for parts in piece.parts.values() for o in parts]
    made = v.adopt(piece)
    v.move(Matrix.Translation(V(at) / 100) @ vl.mathutils.Euler([vl.math.radians(a) for a in tilt]).to_matrix().to_4x4(), made)
    v.look("Concrete", colour="#8b8883", rough=0.92, metal=0.0)
    v.look("Rebar", colour="#5b3c2a", rough=0.8, metal=0.4)
    v.part("Slab", made)


def lighter(v, most):
    """Bending needs many triangles, looking at it does not."""
    whole = v.objects + v.parts.get("Lamps", []) + v.parts.get("Windows", [])
    now = sum(lib.triangles(o) for o in whole)
    for o in whole:
        glass = v.rules.get(o.data.materials[0].name, {}).get("slot") == "Glass"
        if lib.triangles(o) > 400 and not glass:
            vl.slim(o, most / now)


def open_up(v, keep=lambda o: False):
    """The panes of a car that was hit: windscreen and rear window hang crazed in their frames, those at the sides are gone, but for some."""
    v.take(v.parts.pop("Door", []))
    panes = v.parts.pop("Windows")
    crazed(v, [o for o in panes if across(o)])
    side = [o for o in panes if not across(o)]
    whole = [o for o in side if keep(o)]
    v.drop(v.take([o for o in side if o not in whole]))
    if whole:
        v.parts["Windows"] = whole


SALOON = "Scaled to our size, badges removed, fewer triangles, pictures packed into one sheet, "
TAXI = "Painted yellow, a real province and a real song removed from plate and radio, scaled to our size, "


def crushed():
    """A saloon under a piece of floor that came down flat."""
    v = bv.saloon("WreckCrushed", change=lambda v: v)
    open_up(v)
    under(v, (330, 400, 30), (-30, 4, 66), (5, 4, -11), wheels=v.find(["mesh_Wheel*", "mesh_Brake*"]))
    lighter(v, 130000)
    crumbs(v, [(-20, -120, 130, 40, 120), (-30, 118, 130, 40, 120)])
    v.finish(SALOON + "crushed under a slab")


def crushed_taxi():
    """The taxi that a piece of floor leans on, one end of it on the road."""
    v = bv.taxi("WreckTaxiCrushed", change=lambda v: v)
    open_up(v)
    under(v, (236, 440, 26), (-8, -6, 80), (17, -3, 7), wheels=v.find([f"defaultMaterial.{n:03d}" for n in (34, 36, 38, 39)]))
    lighter(v, 100000)
    crumbs(v, [(-10, -125, 120, 40, 140)])
    v.finish(TAXI + "crushed under a slab")


def roof_in():
    """A saloon that something fell on from behind: the back of the roof is down on the seats."""
    v = bv.saloon("WreckRoofIn", change=lambda v: v)
    open_up(v)
    under(v, (150, 210, 60), (-128, 10, 84), (6, -16, 12), wheels=v.find(["mesh_Wheel*", "mesh_Brake*"]), way=80)
    lighter(v, 130000)
    crumbs(v, [(-60, -115, 120, 35, 110), (-60, 115, 120, 35, 110), (60, 0, 60, 60, 40)])
    v.finish(SALOON + "its roof pushed in at the back")


def on_side():
    """A taxi thrown on its driver's side, its lamps still on."""
    v = bv.taxi("WreckTaxiSide", change=lambda v: v)
    open_up(v, keep=lambda o: span([o])[0][1] < 0)
    everything = v.objects + v.parts["Lamps"] + v.parts["Windows"]
    for o in v.objects:
        bend.dense(o, 6)
    net = bend.Net(v.objects, cell=6, firm=0)
    net.yields[net.rest[:, 1] < 0.1] = 0.05
    net.press(bend.Slab((0, 83, 70), (700, 400, 60), (-88, 0, 0), way=(0, -1, 0)), way=30)
    net.follow(everything)
    lighter(v, 100000)
    v.move(Matrix.Rotation(vl.math.radians(-88), 4, "X"))
    for part in v.parts.values():
        v.move(Matrix.Rotation(vl.math.radians(-88), 4, "X"), part)
    lo, hi = span(v.objects)
    for part in [v.objects, *v.parts.values()]:
        v.move(Matrix.Translation((0, -float(lo[1] + hi[1]) / 2, -float(lo[2]))), part)
    crumbs(v, [(-20, -80, 160, 60, 160)])
    v.finish(TAXI + "thrown on its side, one side dented")


def engine(v):
    """What one sees under a bonnet: covers, hoses, tanks, a radiator."""
    s = lib.Shape(9)
    r = s.random
    s.box((104, -62, 24), (190, 62, 30), "Bay", bevel=0.5)
    for y in (-1, 1):
        s.box((102, y * 56 - 6, 28), (182, y * 56 + 6, 72), "Bay", bevel=3, segments=2)
        s.rod((136, y * 54, 60), (133, y * 52, 84), 9, "Bay", sides=20)
        s.rod((133, y * 52, 84), (133, y * 52, 86), 4, "Steel", sides=16)
    s.box((98, -64, 28), (103, 64, 90), "Bay", bevel=1)
    s.box((192, -40, 32), (197, 40, 66), "Fins", bevel=0.6)
    s.box((189, -37, 33), (192, 37, 65), "Bay", bevel=0.6)
    s.box((118, -25, 34), (182, 25, 62), "Block", bevel=3, segments=2)
    s.box((121, -21, 62), (180, 21, 76), "Cover", bevel=3.5, segments=3)
    for y in (-13, -6.5, 0, 6.5, 13):
        s.box((126, y - 1.6, 75.5), (174, y + 1.6, 77), "Cover", bevel=0.5)
    s.box((109, 30, 40), (137, 50, 72), "Battery", bevel=1)
    s.box((110, 31, 72), (136, 49, 74), "Cover", bevel=0.6)
    for x, colour in ((114, "Red"), (132, "Cover")):
        s.rod((x, 44, 74), (x, 44, 77), 1.8, colour, sides=10)
    s.box((146, 28, 44), (182, 50, 70), "Cover", bevel=2.5, segments=2)
    s.pipe([(170, 30, 66), (166, 22, 71), (156, 12, 74), (146, 4, 76)], 4.2, "Hose", sides=12)
    s.pipe([(193, -24, 60), (188, -26, 66), (182, -20, 69), (174, -8, 64)], 2.6, "Hose", sides=10)
    s.pipe([(193, 18, 40), (186, 24, 46), (178, 22, 52)], 2.6, "Hose", sides=10)
    s.box((164, -50, 48), (182, -32, 68), "Tank", bevel=2.5, segments=2)
    s.rod((173, -41, 68), (173, -41, 71), 3, "Blue", sides=14)
    s.box((112, -48, 50), (128, -34, 66), "Tank", bevel=2, segments=2)
    s.rod((120, -41, 66), (120, -41, 69), 2.6, "Cover", sides=14)
    for _ in range(9):
        x, y = r.uniform(110, 180), r.uniform(-34, 34)
        s.pipe([(x, y, 70), (x + r.uniform(4, 12), y + r.uniform(-10, 10), 79), (x + r.uniform(14, 28), y + r.uniform(-16, 16), 71)], 0.6, "Hose", sides=6)
    made = v.adopt(s)
    for name, look in {"Bay": dict(colour="#26282a", rough=0.6), "Fins": dict(colour="#5a5d60", rough=0.5, metal=0.7), "Block": dict(colour="#6d6f70", rough=0.45, metal=0.8), "Cover": dict(colour="#17181a", rough=0.5),
                       "Battery": dict(colour="#1c1d20", rough=0.4), "Red": dict(colour="#8c1512", rough=0.4), "Blue": dict(colour="#1d3f8a", rough=0.4), "Hose": dict(colour="#101112", rough=0.7), "Tank": dict(colour="#cfd0c8", rough=0.35),
                       "Steel": dict(colour="#8f9296", rough=0.35, metal=0.9)}.items():
        v.look(name, **look)
    return made


def bonnet_up():
    """A saloon whose driver wanted to know why it stopped. The windscreen lies in pieces on the dashboard."""
    v = bv.saloon("WreckBonnetUp", change=lambda v: v)
    front = [o for o in v.parts["Windows"] if across(o) and span([o])[1][0] > 0.4]
    v.parts["Windows"] = [o for o in v.parts["Windows"] if o not in front]
    v.drop(v.take(front))
    hood = v.find(["mesh_Hood_*"])
    hinge = Matrix.Translation((0.94, 0, 0.955))
    v.move(hinge @ Matrix.Rotation(vl.math.radians(-52), 4, "Y") @ hinge.inverted(), hood)
    engine(v)
    s = lib.Shape(4)
    s.rod((186, 47, 70), (165, 46, 136), 0.5, "Stay", sides=8)
    v.look("Stay", colour="#8f9296", rough=0.35, metal=0.9)
    v.adopt(s)
    crumbs(v, [(238, 10, 40, 70, 60), (120, -115, 60, 30, 60)])
    v.finish(SALOON + "panes, lamps and the driver's door separated, bonnet opened, an engine added, windscreen gone")


MADE = {"WreckBurntSaloon": burnt_saloon, "WreckBurntWagon": burnt_wagon, "WreckBurntPolice": burnt_police, "WreckOnRoof": on_roof, "WreckCrushed": crushed, "WreckTaxiCrushed": crushed_taxi, "WreckRoofIn": roof_in, "WreckTaxiSide": on_side, "WreckBonnetUp": bonnet_up}

if __name__ == "__main__":
    for made in sys.argv[1:] or MADE:
        MADE[made]()
