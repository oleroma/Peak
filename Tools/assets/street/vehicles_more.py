"""Makes the other shapes of the jam: python vehicles_more.py [names]. Needs bpy; run it in Blender's Python.

A street in which every second car is the same saloon looks copied. Hatchback, estate, off-roader and pick-up break the row.
Sizes in cm, x is the front, y negative the driver's side. Sources and licences are in SOURCES and end up in Assets/CREDITS.md.
"""
import math
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
sys.dont_write_bytecode = True

import vehicles_lib as vl
from vehicles_lib import Matrix, V, Vehicle, span
from build_vehicles import CHROME, DARK, TYRE, is_amber, is_red
import props_lib as lib

SOURCES = {
    "wagon": dict(uid="aa0becb6e854422596cac6b21bf79787", folder="000-124", title="'80s Generic USA Station wagon - Low poly model", author="Daniel Zhabotinsky"),
    "pack": dict(uid="e317cd11c0e44e328403718ba7e9b120", folder="000-065", title="Low Poly Vehicle Mini Pack 4", author="Vladek"),
    "fit": dict(uid="240e909a9180493ebdc1def6cbdde88f", folder="000-084", title="Honda Fit", author="Francesco Coldesina"),
}

PLATE = dict(colour="#b9b7a8", rough=0.45, metal=0.0)


def estate():
    """A long American estate of the eighties, a rack on its roof."""
    v = Vehicle("CarEstate", SOURCES["wagon"], turn=180)
    o = lambda *names: v.find([f"{n}_*" for n in names])
    v.drop(o("Body_badges", "Trunkdoor_badges"))
    v.fit((-247, -89), (247, 89), 139, among=o("body", "Trunkdoor", "hood", "Bumper_front", "Bumper_rear", "Door_FL_Body", "Door_FR_Body"),
          wheels=[o(f"Wheel_{k}") for k in ("FL", "FR", "RL", "RR")])
    v.look("Body", slot="Paint")
    v.look("UCB_GLASS_CLEAN", slot="Glass")
    v.look("UCB_BOTTOM", size=1024)
    v.look("GEN4DR_INTERIOR", size=512)
    v.look("Riverside88_lights", size=256)
    v.look("Numberplates", **PLATE)
    v.look("RM4_StragarSt8_rim", size=256)
    v.look("wp_tire_01", **TYRE)
    v.shine("LampWhite", o("Headlights_Glass"), lambda c, n, rgb: not is_amber(rgb) and n.x > 0.3)
    v.shine("LampRed", o("Glass_Brakelights"))
    door = o("Door_FL_Inner", "Door_FL_Body", "Doorcard_FL", "Door_Glass_FL")
    for q in o("Door_Glass_FL"):
        vl.solid(q, 0.4)
    v.part("Door", door)
    v.part("Windows", o("Trunkdoor_glass", "glass_body", "Windshield", "Door_Glass_FR", "Door_Glass_RL", "Door_Glass_RR"), glass=0.4)
    v.finish("Scaled to our size, badges removed, plates blank, tyres plain, panes, lamps and the driver's door separated, pictures packed into one sheet")


def plates(v, *places):
    """Blank number plates, 30 by 15 cm, on whatever is there: places are (1 for the front or -1 for the back, height of the middle)."""
    s = lib.Shape(2)
    vl.bpy.context.view_layer.update()
    for way, z in places:
        at = [vl.bpy.context.scene.ray_cast(vl.bpy.context.evaluated_depsgraph_get(), V((4 * way, y, (z + dz) / 100)), V((-way, 0, 0)))[1].x * 100 for y in (-0.12, 0, 0.12) for dz in (-6, 0, 6)]
        x = max(q * way for q in at) * way
        s.box((min(x, x + way * 0.6), -15, z - 7.5), (max(x, x + way * 0.6), 15, z + 7.5), "Plate", bevel=0.2)
    v.look("Plate", **PLATE)
    v.adopt(s)


def from_pack(name, which, lo, hi, top, plate, changes, slats=()):
    """One of the off-roaders of the pack, the paint ours. `slats` are the heights of bars across its grille."""
    v = Vehicle(name, SOURCES["pack"], turn=90)
    v.drop([o for o in v.objects if not o.name.startswith(which)])
    o = lambda kind: v.find([f"{which}_{kind}*"])
    v.fit(lo, hi, top, among=o("other"))
    for body in o("body"):
        v.cut([body], lambda c, n, m: c.x > 2.1 and n.x > 0.6 and 0.8 < c.z < 1.02 and abs(c.y) < 0.4, "mesh")
        v.pick([body], lambda q: v.seen(q)[:, :3].max(1) < 0.2, "tin")
    for q in v.find(["tin*"]):
        vl.only(q, "Tin")
    v.look("Tin", slot="Paint")
    for q in o("window"):
        vl.only(q, "Glass")
    for m in {m.name for q in v.objects for m in q.data.materials}:
        if m.startswith("other"):
            v.look(m, size=1024)
        elif m.startswith(("light", "body")):
            v.look(m, size=512)
    v.shine("LampRed", o("light"), lambda c, n, rgb: c.x < -2 and n.x < 0.2, between=(83.6, 94))
    v.shine("LampWhite", o("light"), lambda c, n, rgb: max(rgb) - min(rgb) < 0.06 and 0.15 < max(rgb) < 0.6 and c.x > 0 and n.x > 0.5 and c.z < 1.3)
    plates(v, *plate)
    if slats:
        front = max(vl.span([q])[1][0] for q in v.find(["mesh*"])) * 100
        s = lib.Shape(3)
        for z in slats:
            s.box((front - 0.5, -44, z - 0.8), (front + 2.2, 44, z + 0.8), "Slats", bevel=0.3)
        for y in (-44, 0, 44):
            s.box((front - 0.5, y - 0.9, slats[0] - 0.8), (front + 1.6, y + 0.9, slats[-1] + 0.8), "Slats", bevel=0.3)
        v.look("Slats", colour="#54575a", rough=0.35, metal=0.8)
        v.adopt(s)
    v.part("Windows", o("window"), glass=0.4)
    v.finish(changes)


def suv():
    """A big off-roader for people who never leave the city."""
    from_pack("CarSuv", "SUV5Door", (-242, -88), (242, 88), 183, ((1, 53), (-1, 84)),
              "One of the four cars, scaled to our size, painted by the game, bars and plates added, panes and lamps separated, pictures packed into one sheet", slats=(84, 88, 92, 96, 100))


def pickup():
    """A pick-up with a rack, lamps on its roof and a spare wheel."""
    from_pack("CarPickup", "PickupModern", (-249, -99), (249, 99), 207, ((1, 53), (-1, 84)),
              "One of the four cars, scaled to our size, painted by the game, plates added, panes and lamps separated, pictures packed into one sheet")


def plain(a):
    """The hatchback's picture without blue and white in the gaps and without writing on its plates."""
    a[(a[..., 2] > 70) & (a[..., 2] > a[..., 0] * 1.6) | (a.min(-1) > 236)] = (14, 14, 15)
    for r0, r1, c0, c1 in ((145, 163, 806, 853), (341, 354, 452, 485), (354, 373, 849, 921)):
        a[r0:r1, c0:c1] = (185, 183, 168)
    return a


def hatchback():
    """A small one with four doors and a tailgate, as they stand in every row."""
    v = Vehicle("CarHatchback", SOURCES["fit"], turn=-90)
    car = [v.whole("fit")]
    v.drop(v.loose(car, lambda lo, hi, n: n < 4000 and (max(abs(lo[1]), abs(hi[1])) < 4 and lo[0] > 103.5 and hi[2] < 0 or hi[0] < -102.5 and lo[2] > 12 and hi[2] < 18), "badge"))
    wheels = []
    for x in (64, -75):
        for y in (1, -1):
            wheels.append(v.loose(car, lambda lo, hi, n: lo[0] > x - 20 and hi[0] < x + 20 and min(lo[1] * y, hi[1] * y) > 30 and hi[2] < -5, "wheel"))
    shell = v.loose(car, lambda lo, hi, n: n > 100000, "shell")
    v.fit((-203, -84.5), (203, 84.5), 151, among=shell, wheels=wheels)
    caps = lib.Shape(7)
    for w in wheels:  # the maker's emblem sits in the middle of each rim: a plain cap instead
        lo, hi = span(w)
        x, y, z = (lo + hi) / 2
        way = 1 if y > 0 else -1
        v.drop(v.cut(w, lambda c, n, m: math.hypot(c.x - x, c.z - z) < 0.034 and c.y * way > y * way, "hub"))
        caps.rod((x * 100, -y * 100, z * 100), (x * 100, (-hi[1] if y > 0 else -lo[1]) * 100 + way * 3.2, z * 100), 3.6, "Cap", sides=20, bevel=0.3)
    v.look("Cap", colour="#141516", rough=0.35, metal=0.6)
    v.adopt(caps)
    for objects, many in ((shell, 60000), (car, 45000), *((w, 7000) for w in wheels)):
        for q in objects:
            vl.slim(q, min(1, many / lib.triangles(q)))
    for q in v.pick(shell + car, lambda q: v.seen(q)[:, 3] < 0.95, "pane"):
        vl.only(q, "Glass")
    for q in v.pick(shell + car, lambda q: (lambda c: (c[:, 2] > 0.3) & (c[:, 2] > 2 * c[:, 0]))(v.seen(q)), "tin"):
        vl.only(q, "Tin")
    for q in v.cut(v.find(["shell*"]), lambda c, n, m: 0.2 < c.x < 1.3 and abs(c.y) < 0.68 and c.z > 0.95 and n.x > 0.25, "rim"):
        vl.only(q, "Rim")  # the black edge that hides the glue of the windscreen
    v.look("Rim", colour="#0b0c0d", rough=0.12, metal=0.0)
    lens = v.cut(v.pick(shell, lambda q: [c[0] > 0.3 and c[0] > 1.5 * c[1] and c[2] < 0.5 * c[0] for c in v.seen(q)], "amber"), lambda c, n, m: c.x < -1.5 and abs(c.y) > 0.42 and 0.75 < c.z < 1.1, "lens")
    for q in lens:
        vl.only(q, "Lens")
    v.look("Lens", colour="#6b0c0a", rough=0.12, metal=0.0)
    v.shine("LampRed", lens, lambda c, n, rgb: n.x < -0.2, between=(84, 99))
    v.loose(v.find(["pane*"]), lambda lo, hi, n: lo[0] > 1.35 and hi[2] < 1.0, "cover")
    s = lib.Shape(5)
    for y in (-1, 1):
        s.rod((168, y * 62.5, 80), (170, y * 62.5, 80), 7.5, "LampWhite", sides=20)
        s.rod((180, y * 51, 71), (181, y * 51, 71), 4, "LampWhite", sides=16)
    v.part("Lamps", v.adopt(s))
    v.look("Tin", slot="Paint")
    v.look("material", size=1024, edit=plain)
    v.part("Windows", v.find(["pane*"]), glass=0.4)
    v.finish("Scaled to our size, painted by the game, badges and writing removed, fewer triangles, tail lamps red, panes and lamps separated")


MADE = {"CarEstate": estate, "CarSuv": suv, "CarPickup": pickup, "CarHatchback": hatchback}

if __name__ == "__main__":
    for made in sys.argv[1:] or MADE:
        MADE[made]()
