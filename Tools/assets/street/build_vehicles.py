"""Makes the vehicles of the street from free models: python build_vehicles.py [names]. Needs bpy; run it in Blender's Python.

Sizes in cm: x is the front, y negative the driver's side. Sources and licences are in SOURCES and end up in Assets/CREDITS.md.
"""
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
sys.dont_write_bytecode = True

import vehicles_lib as vl
from vehicles_lib import Matrix, V, Vehicle, span
import props_lib as lib

SOURCES = {
    "eclass": dict(uid="119c5e10733142b197aa53b86f6aeb04", folder="000-132", title="Mercedes E Class W212", author="Peter_D"),
    "baird": dict(uid="d4c035d5857f4b49baf2ee27f7051a16", folder="000-145", title="2008 Baird Silver Coronet Taxicab", author="Andrew Duong"),
    "interceptor": dict(uid="9f30d360cee343efb5a441978ddb57bd", folder="000-122", title="2001 Crown Victoria Police Interceptor", author="8sianDude"),
    "lorry": dict(uid="663a0953c038434a918cb85725c88ffa", folder="000-119", title="'90 Light Commercial Truck - Low poly model", author="Daniel Zhabotinsky"),
    "van": dict(uid="152f62800be34652af0545487129ca2e", folder="000-029", title="Mercedes-Benz Sprinter", author="Savelliy 07"),
    "bus": dict(uid="80ccd0ba61af4c0cbc862db81b85a3e1", folder="000-030", title="Transit Bus | Two Service Doors (variant)", author="kurtismedia"),
}


TYRE, DARK, CHROME = dict(colour="#17171a", rough=0.85, metal=0.0), dict(colour="#1b1c1e", rough=0.55, metal=0.0), dict(colour="#b9bcc0", rough=0.18, metal=1.0)


def sides(objects):
    """Objects in groups: front left, front right, rear left, rear right, by where they are."""
    groups = {}
    for o in objects:
        lo, hi = span([o])
        groups.setdefault((lo[0] + hi[0] > 0, lo[1] + hi[1] > 0), []).append(o)
    return list(groups.values())


def is_red(c):
    return c[0] > 0.3 and c[0] > 2.2 * c[1]


def is_amber(c):
    return c[0] > 0.45 and 0.4 * c[0] < c[1] < 0.85 * c[0] and c[2] < 0.4 * c[0]


def is_white(c):
    return min(c) > 0.42 and max(c) - min(c) < 0.12


def saloon(name="CarSaloon", change=None):
    """A saloon of the last ten years, five seats."""
    v = Vehicle(name, SOURCES["eclass"], turn=-90)
    v.drop(v.find(["mesh_Hood_mat_chrome_0"]))
    v.drop(v.loose(v.find(["mesh_Body_mat_chrome_0"]), lambda lo, hi, n: lo[0] > 2.2 and max(-lo[1], hi[1]) < 0.12 and hi[2] < 0.75, "star"))
    v.drop(v.loose(v.find(["mesh_Trunk_mat_chrome_0"]), lambda lo, hi, n: max(-lo[1], hi[1]) < 0.06, "star"))
    for names, target in {"mesh_Body_mat_salon_0": 9000, "mesh_Body_mat_leather_0": 7000, "mesh_Body_mat_chrome_0": 8000, "mesh_Body_mat_bottom_0": 2000,
                          "mesh_Body_mat_inside_*": 2800, "mesh_Body_mat_rubber_0": 3200, "mesh_Body_mat_plastic_0": 6000, "mesh_Body_mat_lights_glass_0": 4000,
                          "mesh_Wheel*_mat_wheels_0*": 3600, "mesh_Wheel*_mat_tires_0*": 2000, "mesh_Brake*": 300, "mesh_SteeringWheel*": 1000,
                          "mesh_Door*_mat_salon_0": 900, "mesh_Door*_mat_rubber_0": 700, "mesh_Door*_mat_plastic_0": 1500}.items():
        for o in v.find([names]):
            vl.fewer(o, target)
    v.fit((-222, -88), (222, 88), 142, among=v.find(["mesh_Body_mat_body_0", "mesh_Hood_mat_body_0", "mesh_Trunk_mat_body_0"]), wheels=sides(v.find(["mesh_Wheel*"])))
    disc = v.within((214, -11, 51), (222, 11, 72), v.find(["mesh_Body_mat_plastic_0"]))  # one still sees the star in its shading
    for q in disc:
        vl.flat(q)
        vl.only(q, "Disc")
    v.look("Disc", colour="#101113", rough=0.3, metal=0.0)
    v.look("mat_body", slot="Paint")
    v.look("mat_glass", slot="Glass")
    v.look("mat_lights_glass", slot="Glass")
    v.look("mat_lights_glass2", colour="#4a0406", rough=0.08)
    lens = v.loose(v.find(["mesh_Body_mat_lights_0"]), lambda lo, hi, n: lo[0] > 1 and n in (24, 486), "lens")
    v.shine("LampWhite", lens, out=0.2)
    v.shine("LampRed", v.find(materials=["mat_lights_glass2"]), lambda c, n, rgb: is_red(rgb) and c.z > 0.74)
    door = v.find(["mesh_DoorFL_*"])
    for o in door:
        if o.data.materials[0].name == "mat_glass":
            vl.solid(o, 0.4)
    v.part("Door", door)
    v.loose(v.find(["mesh_Body_mat_glass_0"]), lambda lo, hi, n: hi[2] < 0.9, "cover")  # over the headlamps: no window
    v.part("Windows", v.find(["mesh_Body_mat_glass_0", "mesh_Door*_mat_glass_0"]), glass=0.4)
    if change:
        return change(v)
    v.finish("Scaled to our size, badges removed, fewer triangles inside, panes, lamps and the driver's door separated, pictures packed into one sheet")


def taxi(name="CarTaxi", change=None):
    """The American taxi that every film knows, by an invented maker, with the advert on its roof."""
    v = Vehicle(name, SOURCES["baird"], turn=-90)
    o = lambda *numbers: v.find([f"defaultMaterial.{n:03d}" for n in numbers])
    v.fit((-245, -90), (245, 90), 146, among=o(21), wheels=[o(34), o(36), o(38), o(39)])

    def yellow(a):
        c = a.astype("float32")
        lime = (c[..., 1] > 1.6 * c[..., 2]) & (c[..., 0] > 1.3 * c[..., 2]) & (c[..., 1] >= c[..., 0] * 0.98)
        a[lime] = (c[lime][:, 1:2] / 197 * (243, 172, 8)).clip(0, 255).astype("uint8")
        a[870:884, 56:106] = a[932:944, 48:116] = (36, 134, 255)  # the name of a real province on the plate
        a[284:312, 450:480] = (243, 172, 8)  # a crest that looks like a real maker's
        return a

    def radio(a):
        a[792:809, 168:324] = a[776:778, 200:202].reshape(-1, 3)[0]  # the name of a real song on the display
        return a

    v.drop(v.within((228, -10, 58), (240, 10, 72), o(25)) + v.within((-240, 30, 70), (-230, 50, 80), o(42)))  # the maker's lozenges
    v.look("lambert7SG", size=1024, edit=yellow)
    v.look("lambert5SG", size=1024, edit=radio)
    v.look("lambert2SG", size=1024)
    v.look("lambert3SG", size=512)
    lenses = o(31, 35, 37, 51, 55)
    v.shine("LampRed", lenses, lambda c, n, rgb: is_red(rgb))
    v.shine("LampAmber", lenses, lambda c, n, rgb: is_amber(rgb))
    v.shine("LampWhite", lenses, lambda c, n, rgb: is_white(rgb) and c.x > 0)
    panes = o(9, 43, 44, 45, 47, 50, 53, 54, 60)
    for q in panes:
        vl.only(q, "Glass")
    door = o(18, 19, 20, 44)
    vl.solid(o(44)[0], 0.4)
    v.part("Door", door)
    v.part("Windows", [q for q in panes if q not in door], glass=0.4)
    if change:
        return change(v)
    v.finish("Painted yellow, a real province and a real song removed from plate and radio, scaled to our size, panes, lamps and the driver's door separated, pictures packed into one sheet")


def police():
    """A police car of an invented city."""
    v = Vehicle("CarPolice", SOURCES["interceptor"], turn=90)
    wheels = v.loose(v.find(["glass_low_wheels_and_parts_0"]), lambda lo, hi, n: hi[2] < 0 and hi[2] - lo[2] > 0.2 and hi[0] - lo[0] < 0.9 and lo[0] < 3, "wheel")
    # Body, mirrors and push bar are one mesh in the source: only the wings, bumpers and roof tell the size.
    shell = v.loose(v.find(["glass_low_main_frame_0"]), lambda lo, hi, n: 2.2 < hi[1] - lo[1] < 2.5 and hi[0] < 3.5 or hi[2] > 0.9, "shell")
    v.fit((-245, -91), (245, 91), 146, among=shell, wheels=sides([q for w in wheels for q in halves(v, w)]))
    v.drop(v.within((222, -10, 62), (238, 10, 80)) + v.within((-245, -10, 84), (-226, 10, 101)) + v.within((-250, -72, 58), (-222, -38, 82)))  # the maker's ovals and a plate with his name for it
    glass = v.find(["glass_low_glass_0"])
    panes = v.loose(glass, lambda lo, hi, n: hi[2] > 1.25 and n not in (80,) or hi[2] > 1.25 and hi[1] - lo[1] > 0.5, "pane")
    for q in panes:
        vl.only(q, "Glass")

    def plain(a):
        c = a.astype("int32")
        a[(c[..., 2] > c[..., 0] + 14) & (c[..., 2] > c[..., 1] + 14)] = (34, 34, 36)  # the maker's oval
        return a

    v.look("wheels_and_parts", size=1024, edit=plain)
    v.look("main_frame", size=1024)
    v.shine("LampRed", glass, lambda c, n, rgb: is_red(rgb) and c.x < 0)
    v.shine("LampAmber", glass, lambda c, n, rgb: is_amber(rgb))
    v.shine("LampWhite", glass, lambda c, n, rgb: c.x > 1.7 and abs(c.y) < 0.75 and n.x > 0.3)
    bar = v.find(["fs_vector*"])
    v.shine("LampRed", bar, lambda c, n, rgb: is_red(rgb), out=0.3)
    v.shine("LampBlue", bar, lambda c, n, rgb: rgb[2] > 0.4 and rgb[2] > 2 * rgb[0], out=0.3)
    v.part("Windows", panes, glass=0.4)
    v.finish("Scaled to our size, the maker's badge removed, panes and lamps separated, pictures packed into one sheet")


def halves(v, o):
    """An object that lies on both sides of the car or at both axles, one piece for each wheel."""
    out = []
    for front in (True, False):
        for left in (True, False):
            out += v.cut([q for q in [o] if q in v.objects], lambda c, n, m: (c.x > 0) == front and (c.y > 0) == left, "wheel")
    return out


def lorry():
    """A box lorry for removals, its doors swung open, the hold lit and half full."""
    v = Vehicle("BoxLorry", SOURCES["lorry"])
    v.drop(v.find(["Badge_*"]))
    wheels = sides(v.find(["wheel_*"]))
    body = v.find(["Cargo_box_bodycolor_0", "Bumper_front*", "Bumper_rear*", "Frame_*"])
    v.fit((-310, -118), (310, 118), 316, among=body, wheels=wheels)
    for side, turn in (("left", -262), ("right", 262)):
        leaf = v.find([f"Cargodoor_{side}_*"])
        lo, hi = span(leaf)
        hinge = Matrix.Translation(((lo[0] + hi[0]) / 2, hi[1] + 0.02 if side == "left" else lo[1] - 0.02, 0))
        v.move(hinge @ Matrix.Rotation(vl.math.radians(turn), 4, "Z") @ hinge.inverted(), leaf)
    v.shine("LampWhite", v.find(["Headlights_Glass*"]))
    v.shine("LampAmber", v.find(["Glass_Turnsignal_Front*", "Turnsignals_glass_rear*"]))
    v.shine("LampRed", v.find(["Brakelights_Glass*", "Stoplights_Glass*"]))
    box = v.find(["Cargobox_inner*"])
    lo, hi = span(box)
    x0, x1, y0, y1, z0, z1 = lo[0] * 100, hi[0] * 100, lo[1] * 100, hi[1] * 100, lo[2] * 100, hi[2] * 100
    print("hold", [round(q) for q in (x0, x1, y0, y1, z0, z1)])
    s = lib.Shape(4)
    cargo(s, x0 + 60, x1 - 6, y0 + 6, y1 - 6, z0 + 3, z1 - 40)
    s.box((x0 + 100, -9, z1 - 5), (x1 - 60, 9, z1 - 1), "LampRoom", bevel=0.5)
    s.box((x0 + 96, -12, z1 - 3), (x1 - 56, 12, z1 + 1), "Frame", bevel=0.5)
    made = v.adopt(s)
    v.part("Lamps", [o for o in made if o.data.materials[0].name == "LampRoom"])
    for name, look in CARGO.items():
        v.look(name, **look)
    v.look("Frame", colour="#8d9092", rough=0.5)
    v.look("bodycolor", colour="#d9d7cf", rough=0.22, metal=0.0)
    v.look("UCB_BOTTOM", size=1024)
    v.look("krmlgtbdy85_headlights", size=512)
    v.part("Windows", v.find(materials=["UCB_GLASS_CLEAN"]), glass=0.4)
    for q in v.parts["Windows"]:
        vl.only(q, "Glass")
    v.finish("Badges removed, scaled to our size, back doors opened, cargo and light added, panes and lamps separated, pictures packed into one sheet")


CARGO = {"Cardboard": dict(colour="#9a7748", rough=0.85, metal=0.0), "CardboardPale": dict(colour="#b08f5f", rough=0.85, metal=0.0), "Tape": dict(colour="#c9b27a", rough=0.35, metal=0.0),
         "Blanket": dict(colour="#39465a", rough=0.95, metal=0.0), "Wood": dict(colour="#6b4a2f", rough=0.6, metal=0.0), "Crate": dict(colour="#24508a", rough=0.5, metal=0.0)}


def cargo(s, x0, x1, y0, y1, z0, top):
    """Boxes stacked by people in a hurry: high at the front end of the hold, two or three rows deep, open towards the back door."""
    r = s.random
    x = x1
    while x > x0 + 45:
        deep = r.uniform(38, 60)
        share = (x - x0) / (x1 - x0)
        y = y0 + r.uniform(0, 6)
        while y < y1 - 30:
            wide, z = min(r.uniform(36, 72), y1 - y), z0
            limit = z0 + (top - z0) * (0.25 + 0.75 * share) * r.uniform(0.7, 1.0)
            while z < limit - 22:
                high = r.uniform(24, 52)
                if z + high > top:
                    break
                turn = ("z", r.uniform(-5, 5), (x - deep / 2, y + wide / 2, z))
                kind = r.choice(["Cardboard", "Cardboard", "CardboardPale", "CardboardPale", "Crate", "Blanket"])
                lo, hi = (x - deep + 1, y + 1, z), (x - 1, y + wide - 2, z + high)
                s.box(lo, hi, kind, bevel=2.5 if kind == "Blanket" else 0.5, segments=2 if kind == "Blanket" else 1, turn=turn)
                if kind.startswith("Cardboard"):
                    middle = (lo[1] + hi[1]) / 2
                    s.box((lo[0] - 0.15, middle - 2.5, z + 0.5), (hi[0] + 0.15, middle + 2.5, z + high + 0.15), "Tape", bevel=0, turn=turn)
                z += high + 0.3
                if r.random() < 0.12:
                    break
            y += wide + r.uniform(1, 5)
        x -= deep + r.uniform(1, 6)


def van():
    """A delivery van with its side door slid back on the driver's side and the hold lit."""
    v = Vehicle("DeliveryVan", SOURCES["van"], turn=90, mirror=True)
    o = lambda *numbers: v.find([f"Object_{n}" for n in numbers])
    v.drop(v.find(materials=["Color_A07"]) + o(116))  # the maker's star and the dark box he had for a hold
    v.drop(o(156, 543, 688) + o(215, 233, 577, 702))  # the same star again, in the grille and on every hub
    v.move(Matrix.Scale(-1, 4, (0, 1, 0)), o(607, 581, 277, 553, 292))  # the driver goes back to the left
    v.fit((-250, -93), (250, 93), 232, among=v.find(materials=["Color_A01_1", "Color_A10"], where=lambda lo, hi: hi[1] < 44 and lo[1] > -44), wheels=sides(v.find(materials=["Color_B02", "Color_A25"]) + [q for q in v.find(materials=["FrontColor"]) if span([q])[1][2] < 23]))
    paint = v.find(materials=["Color_A01_1"]) + o(96)
    for q in paint:
        vl.only(q, "Paint")
    door = o(320, 96, 587, 616, 314, 253)
    side, heights, wide = o(320)[0].data, [54, 80, 110, 140, 170, 195, 212, 222], []
    for z in heights:  # the lining keeps 4 cm from the sheet metal, whatever way that leans
        at = max(72, min(z, 206)) / 100
        ends = [(side.vertices[a].co, side.vertices[b].co) for a, b in (e.vertices for e in side.edges)]
        wide.append(min(a.y + (b.y - a.y) * (at - a.z) / (b.z - a.z) for a, b in ends if (a.z - at) * (b.z - at) < 0) * 100 - 4)
    wide[-2:] = [wide[-3] - 6, wide[-3] - 18]
    ring = [(-w, z) for w, z in zip(wide[::-1], heights[::-1])] + list(zip(wide, heights))  # layout y: the open side is negative, first
    s = lib.Shape(7)
    stations = [-232, -160, -86, 46]
    b = vl.bmesh.new()
    rows = [[b.verts.new((x, y, z)) for y, z in ring] for x in stations]
    half = len(heights)
    for i, (p, q) in enumerate(zip(rows, rows[1:])):
        for j in range(len(ring) - 1):
            if i == 2 and 1 <= j < half - 1:
                continue  # here the door was
            b.faces.new((p[j], q[j], q[j + 1], p[j + 1]))
    lining = s.add(b, "Lining")
    vl.lib.select([lining])
    m = lining.modifiers.new("solid", "SOLIDIFY")
    m.thickness, m.offset = 0.015, 0
    vl.bpy.ops.object.modifier_apply(modifier="solid")
    w = min(wide[:5])
    s.box((-232, -w, 34), (46, w, 55), "Floor", bevel=0.5)
    s.box((46, -w - 1, 34), (49, w + 1, 196), "Bulkhead", bevel=0.4)
    s.box((46, -wide[-1], 196), (49, wide[-1], 220), "Bulkhead", bevel=0.4)
    for x in (-88, 44):
        s.box((x, -w - 5, 34), (x + 4, -w + 6, 200), "Frame", bevel=0.8, segments=2)
    for z in (54, 96, 138):  # shelves along the far wall
        s.box((-226, w - 42, z + 2), (30, w - 1, z + 4), "Frame", bevel=0.3)
        parcels(s, -222, 26, w - 40, w - 3, z + 4, 34)
    for x in (-226, -140, -56, 27):
        s.box((x, w - 42, 55), (x + 3, w - 39, 182), "Frame", bevel=0.3)
    parcels(s, -226, -150, -w + 6, w - 48, 55, 60)
    s.box((-120, -6, 213), (-40, 6, 217), "LampRoom", bevel=0.5)
    s.rod((239, 0.1, 77.5), (245.6, 0.1, 77.5), 10.2, "Cap", sides=32, bevel=1.2)  # plain caps where the star was
    for x in (164.1, -146.2):
        for side in (-1, 1):
            s.rod((x, side * 80, 32.9), (x, side * 88.6, 32.9), 6.4, "HubCap", sides=24, bevel=0.8)
    v.look("Cap", colour="#17181a", rough=0.4)
    v.look("HubCap", colour="#74787c", rough=0.4, metal=0.8)
    v.look("Lining", colour="#a9a59a", rough=0.7)
    v.look("Bulkhead", colour="#8f8c84", rough=0.6)
    v.look("Floor", colour="#4b4640", rough=0.8)
    v.look("Frame", colour="#6f7376", rough=0.45, metal=0.6)
    made = v.adopt(s)
    v.move(Matrix.Translation((-1.32, 0.07, 0)), door)
    v.shine("LampRoom", [q for q in made if q.data.materials[0].name == "LampRoom"], out=0.05)
    v.drop([q for q in made if q.data.materials[0].name == "LampRoom"])
    for name, look in CARGO.items():
        v.look(name, **look)
    for name, look in {"Color_A10": DARK, "Color_B02": TYRE, "FrontColor": dict(colour="#2a2b2d", rough=0.7), "Color_A25": dict(colour="#8b8f93", rough=0.35, metal=0.9), "Color_A11": DARK, "Color_A18": dict(colour="#2c2f36", rough=0.9),
                       "Color_A13": dict(colour="#3a3b3e", rough=0.8), "Color_B01": DARK, "material": CHROME, "Color_007": CHROME, "Color_000": dict(colour="#e8e8e0", rough=0.2), "Color_004": dict(colour="#b9bcc0", rough=0.1, metal=1.0),
                       "Color_C12": CHROME, "Color_A23": dict(colour="#5a0608", rough=0.12), "Color_B04": dict(colour="#d8dadb", rough=0.03, metal=1.0), "Translucent_Glass_Gray_2": dict(colour="#8a3a05", rough=0.12),
                       "Color_F19": dict(colour="#e8e8e0", rough=0.2), "Color_002": DARK, "Color_A01": dict(colour="#8a3a05", rough=0.12)}.items():
        v.look(name, **look)
    v.look("Translucent_Glass_Gray", slot="Glass")
    v.shine("LampWhite", o(142, 634), out=0.1)
    v.shine("LampRed", v.find(materials=["Color_A23"]), out=0.2)
    v.shine("LampAmber", v.find(materials=["Translucent_Glass_Gray_2"]), out=0.2)
    panes = [q for q in v.find(materials=["Material*", "Translucent_Glass_Gray_1"]) if q not in door]
    for q in panes:
        vl.only(q, "Glass")
    v.part("Windows", panes, glass=0.4)
    v.finish("Mirrored, scaled to our size, badges removed, the side door opened, the hold lined, lit and loaded, panes and lamps separated")


def parcels(s, x0, x1, y0, y1, z, most):
    """Parcels side by side on a shelf, not one like the other."""
    r, x = s.random, x0
    while x < x1 - 14:
        long = min(r.uniform(14, 46), x1 - x)
        high, deep = r.uniform(9, most), r.uniform(0.55, 0.95) * (y1 - y0)
        turn = ("z", r.uniform(-7, 7), (x + long / 2, (y0 + y1) / 2, z))
        kind = r.choice(["Cardboard", "CardboardPale", "Cardboard", "Crate"])
        s.box((x, y0 + 2, z), (x + long, y0 + 2 + deep, z + high), kind, bevel=0.4, turn=turn)
        if kind != "Crate":
            s.box((x + long / 2 - 2.5, y0 + 1.9, z + 0.3), (x + long / 2 + 2.5, y0 + 2.1 + deep, z + high + 0.12), "Tape", bevel=0, turn=turn)
        x += long + r.uniform(0.5, 9)


def bus(name="CityBus", change=None):
    """A low-floor city bus, white with a blue band, everybody has just got off: doors shut, lights on."""
    v = Vehicle(name, SOURCES["bus"], turn=90, mirror=True)
    v.drop(v.find(materials=["material_0", "Viewport_*", "Brush", "Passenger_Lights_Blue", "Bus_Stopping_Sign"]))
    o = lambda *numbers: v.find([f"Object_{n}" for n in numbers])
    v.drop(o(456, 495, 497, 667, 870))  # patterns of small parts that lie at the origin, under the road
    wheels = [o(141, 143, 145, 147), o(151, 153, 155, 157), o(161, 163, 165), o(169, 171, 173)]
    for q in v.objects:
        of, n = q.data.materials[0].name, lib.triangles(q)
        share = {"Chair": 0.023, "Seat_Base": 0.055, "Chair_Mounts": 0.04, "Rubber": 0.1, "Wall_Panel": 0.2, "Wheel_Rims": 0.22, "Driver_Casing": 0.3, "Drivers_Wall_Panel": 0.3, "Door_Parts": 0.25, "Roof_Panel": 0.4, "Hinge": 0.15,
                 "Vent": 0.3, "Steering_Wheel": 0.3, "Passenger_Poles": 0.5, "Driver_Dials_Glass": 0.2, "Roof_Dividers": 0.5, "Exterior_Light_Casing": 0.15, "Black_Hardware": 0.4, "Drivers_Carpet": 0.05}.get(of, 1)
        if share < 1 and n > 700:
            vl.fewer(q, max(300, n * share))
    v.fit((-560, -118), (560, 118), 296, among=v.find(materials=["Exterior_Main"]), wheels=wheels)
    metal = v.find(materials=["Exterior_Main"])
    v.band(metal, 85, 105, "Blue")
    v.band(metal, 107.5, 110, "Blue")
    v.band(metal, 258, 280, "Blue")
    for material, look in {"Blue": dict(colour="#12306b", rough=0.16), "Exterior_Main": dict(colour="#e4e6e6", rough=0.16), "Chair": dict(colour="#23407a", rough=0.7), "Seat_Base": dict(colour="#5d6268", rough=0.5), "Chair_Mounts": dict(colour="#8b9094", rough=0.35, metal=0.8),
                       "Rubber": TYRE, "Wall_Panel": dict(colour="#b9bab4", rough=0.55), "Wheel_Rims": dict(colour="#a9acae", rough=0.35, metal=0.9), "Drivers_Wall_Panel": dict(colour="#4d5054", rough=0.7), "Door_Parts": DARK, "Black_Hardware": DARK,
                       "Window_Frames": dict(colour="#141517", rough=0.3), "Roof_Panel": dict(colour="#c9cac6", rough=0.6), "Hinge": CHROME, "Passenger_Poles": dict(colour="#d8a712", rough=0.25), "Vent": DARK, "Steering_Wheel": DARK, "Roof_Dividers": dict(colour="#9aa0a4", rough=0.4, metal=0.7),
                       "Driver_Dials_Glass": DARK, "Drivers_Carpet": dict(colour="#26282b", rough=0.95), "Interior_Floor": dict(colour="#55585c", rough=0.7), "Rails": CHROME, "Exterior_Light_Casing": dict(colour="#2a2c2f", rough=0.3), "MIrrors": dict(colour="#d8dadb", rough=0.03, metal=1.0),
                       "Orange_Light_Glass": dict(colour="#8a3a05", rough=0.12), "Orange_Light_Glass.001": dict(colour="#8a3a05", rough=0.12), "Red_Light_Glass": dict(colour="#5a0608", rough=0.12), "Red_Light_Glass.001": dict(colour="#5a0608", rough=0.12),
                       "White_Light_Glass": dict(colour="#c9ccd0", rough=0.1), "White_Light_Glass.001": dict(colour="#c9ccd0", rough=0.1), "Light_Casing_Frames": DARK, "Light_Casing_Frames.001": DARK, "Hud_Dials": DARK, "Registration_Plates": dict(colour="#d9c46a", rough=0.4),
                       "Metal_Grips": CHROME, "Passenger_Signs": dict(colour="#0c0c0d", rough=0.4), "Passenger_Lights_White": dict(colour="#e8e8e4", rough=0.4), "Stop_Button_Casing": dict(colour="#d8a712", rough=0.4)}.items():
        v.look(material, **look)
    for bulb in ("Bulb_Side_Lamps.001", "Bulb_Break_Light", "Bulb_Indicator_Left", "Bulb_Indicator_RIGHT", "Bulb_High_Beam_Lights", "Bulb_Fog_Light_Rear", "Bulb_Reverse_Light", "Bulb_Passenger_Cabin_Lights", "Bulb_Door_Lights"):
        v.drop(v.find(materials=[bulb]))  # inside the lenses, nobody sees them
    v.shine("LampRed", v.find(materials=["Red_Light_Glass", "Red_Light_Glass.001"]))
    v.shine("LampAmber", v.find(materials=["Orange_Light_Glass.001"]))
    v.shine("LampWhite", v.find(materials=["White_Light_Glass"]), lambda c, n, rgb: c.x > 0)
    v.shine("LampWhite", v.find(materials=["White_Light_Glass.001"]))
    v.shine("LampRoom", v.find(materials=["Passenger_Lights_White"]), out=0.2)
    panes = v.find(materials=["Windows"])
    # The narrow panes at the front corners are blanked out: behind them a face can hide.
    for q in v.loose(panes, lambda lo, hi, n: lo[0] > 5.2 and hi[0] - lo[0] < 0.3 and hi[1] - lo[1] < 0.1, "corner"):
        vl.only(q, "Window_Frames")
        vl.solid(q, 0.5)
    panes = v.find(materials=["Windows"])
    for q in panes:
        vl.only(q, "Glass")
    v.part("Windows", panes, glass=0.5)
    if change:
        return change(v)
    v.finish("Mirrored for driving on the right, scaled to our size, far fewer triangles, painted white and blue, panes and lamps separated")


MADE = {"CarSaloon": saloon, "CarTaxi": taxi, "CarPolice": police, "BoxLorry": lorry, "DeliveryVan": van, "CityBus": bus}

if __name__ == "__main__":
    for name in sys.argv[1:] or MADE:
        MADE[name]()
