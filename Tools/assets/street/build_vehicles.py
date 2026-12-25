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


def saloon():
    """A saloon of the last ten years, five seats."""
    v = Vehicle("CarSaloon", SOURCES["eclass"], turn=-90)
    v.drop(v.find(["mesh_Hood_mat_chrome_0"]))
    v.drop(v.loose(v.find(["mesh_Body_mat_chrome_0"]), lambda lo, hi, n: lo[0] > 2.2 and max(-lo[1], hi[1]) < 0.12 and hi[2] < 0.75, "star"))
    v.drop(v.loose(v.find(["mesh_Trunk_mat_chrome_0"]), lambda lo, hi, n: max(-lo[1], hi[1]) < 0.06, "star"))
    for names, target in {"mesh_Body_mat_salon_0": 14000, "mesh_Body_mat_leather_0": 9000, "mesh_Body_mat_chrome_0": 11000, "mesh_Body_mat_bottom_0": 5000,
                          "mesh_Body_mat_inside_*": 5000, "mesh_Body_mat_rubber_0": 5000, "mesh_Body_mat_plastic_0": 9000, "mesh_Wheel*_mat_wheels_0*": 5200,
                          "mesh_Wheel*_mat_tires_0*": 2600, "mesh_Brake*": 500, "mesh_SteeringWheel*": 1200, "mesh_Door*_mat_salon_0": 1300, "mesh_Door*_mat_rubber_0": 1200,
                          "mesh_Door*_mat_plastic_0": 2600}.items():
        for o in v.find([names]):
            vl.fewer(o, target)
    v.fit((-222, -88), (222, 88), 142, among=v.find(["mesh_Body_mat_body_0", "mesh_Hood_mat_body_0", "mesh_Trunk_mat_body_0"]), wheels=sides(v.find(["mesh_Wheel*"])))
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
    v.part("Windows", v.find(["mesh_Body_mat_glass_0", "mesh_Door*_mat_glass_0"]), glass=0.4)
    v.finish("Scaled to our size, badges removed, fewer triangles inside, panes, lamps and the driver's door separated, pictures packed into one sheet")


def taxi():
    """The American taxi that every film knows, by an invented maker, with the advert on its roof."""
    v = Vehicle("CarTaxi", SOURCES["baird"], turn=-90)
    o = lambda *numbers: v.find([f"defaultMaterial.{n:03d}" for n in numbers])
    v.fit((-245, -92), (245, 92), 146, among=o(21), wheels=[o(34), o(36), o(38), o(39)])

    def yellow(a):
        c = a.astype("float32")
        lime = (c[..., 1] > 1.6 * c[..., 2]) & (c[..., 0] > 1.3 * c[..., 2]) & (c[..., 1] >= c[..., 0] * 0.98)
        a[lime] = (c[lime][:, 1:2] / 197 * (243, 172, 8)).clip(0, 255).astype("uint8")
        a[870:884, 56:106] = a[932:944, 48:116] = (36, 134, 255)  # the name of a real province on the plate
        return a

    def radio(a):
        a[792:809, 168:324] = a[776:778, 200:202].reshape(-1, 3)[0]  # the name of a real song on the display
        return a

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
        for s in q.material_slots:
            s.material = vl.bpy.data.materials.get("Glass") or vl.bpy.data.materials.new("Glass")
    door = o(18, 19, 20, 44)
    vl.solid(o(44)[0], 0.4)
    v.part("Door", door)
    v.part("Windows", [q for q in panes if q not in door], glass=0.4)
    v.finish("Painted yellow, a real province and a real song removed from plate and radio, scaled to our size, panes, lamps and the driver's door separated, pictures packed into one sheet")


def police():
    """A police car of an invented city."""
    v = Vehicle("CarPolice", SOURCES["interceptor"], turn=90)
    wheels = v.loose(v.find(["glass_low_wheels_and_parts_0"]), lambda lo, hi, n: hi[2] < 0 and hi[2] - lo[2] > 0.2 and hi[0] - lo[0] < 0.9 and lo[0] < 3, "wheel")
    v.fit((-245, -92), (245, 92), 146, among=v.find(["glass_low_main_frame_0"]), wheels=sides([q for w in wheels for q in halves(v, w)]))
    glass = v.find(["glass_low_glass_0"])
    panes = v.loose(glass, lambda lo, hi, n: hi[2] > 1.25 and n not in (80,) or hi[2] > 1.25 and hi[1] - lo[1] > 0.5, "pane")
    for q in panes:
        lib.one_material(q, "Glass")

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
        lib.one_material(q, "Glass")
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
    v.drop(v.find(materials=["Color_A07"]))  # the maker's star
    print("van", span(v.objects))
    v.fit((-250, -93), (250, 93), 232, among=v.find(materials=["Color_A01_1", "Color_A10"], where=lambda lo, hi: hi[1] < 44 and lo[1] > -44), wheels=sides(v.find(materials=["Color_B02", "Color_A25"])))
    v.finish("Mirrored, scaled to our size, badges removed, the side door opened, the hold lined, lit and loaded, panes and lamps separated")


MADE = {"CarSaloon": saloon, "CarTaxi": taxi, "CarPolice": police, "BoxLorry": lorry, "DeliveryVan": van}

if __name__ == "__main__":
    for name in sys.argv[1:] or MADE:
        MADE[name]()
