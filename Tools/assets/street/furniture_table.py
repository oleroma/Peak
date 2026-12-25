"""Writes the table of street furniture in Source/Peak/Core/StreetThings.h from the manifests: what stops people and bullets, where
light comes from. Run it after a model of this kind was built again:

    python3 Tools/assets/street/furniture_table.py            (--check only says whether the table is up to date)
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
HEADER = ROOT / "Source" / "Peak" / "Core" / "StreetThings.h"
BEGIN, END = "\t// The table begins, written by Tools/assets/street/furniture_table.py\n", "\t// The table ends\n"

# What a bullet meets, where the entry has no "stuff" of its own for each box. Thin sheet round a hollow counts as White, which is what
# the game takes for the shells of appliances.
SHELLS = {"Barrel", "BasketFallen", "BasketFull", "FoodCart", "LinkKiosk", "LinkKioskDark", "MailBox", "MuniMeter", "NewsBoxes", "RelayBox", "SignalCabinet", "UtilityBox"}
STONE = {"BarrierJersey", "CourtBed", "CourtBedTree", "CourtFlagpole", "CourtSign", "CourtStage", "CourtWall", "CourtWallBroken", "CourtWallHigh", "Planter"}
WOOD = {"BarrierPolice", "Bench", "CourtBench", "ShedBay", "ShedBayBills", "ShedEnd", "ShedFallen"}


def stuff(name, low, high):
    if name in STONE and min(high[0] - low[0], high[1] - low[1]) > 20:  # a pole on a stone foot stays steel
        return "Concrete"
    return "White" if name in SHELLS else "Fabric" if name == "CafeUmbrella" else "Wood" if name in WOOD or name.startswith("Tree") else "Steel"


def number(v):
    return f"{round(v, 1) + 0:g}"


def vec(v):
    return "{" + ", ".join(number(x) for x in v) + "}"


def rows():
    models = {}
    for path in sorted((ROOT / "Assets" / "manifest").glob("street_*.json")):
        for entry in json.loads(path.read_text()):
            if "solid" in entry and path.name.startswith(("street_furniture", "street_ground.json", "street_alder.json", "street_birch.json")):
                models[entry["id"]] = entry
    for name, entry in sorted(models.items()):
        solid, short = entry.get("solid", True), name.split("/")[1]
        lens, lit = entry.get("lens", (0, 0, 0)), "lens" in entry and "Lamps" in entry.get("parts", {})
        for n, (low, high) in enumerate(entry.get("boxes") or [entry["box_cm"]]):
            if -2 < low[2] < 2:  # what sinks into the pavement a little, or hovers a little
                low = [*low[:2], 0]
            yield f'\t{{"{name}", {vec(low)}, {vec(high)}, {str(solid).lower()}, {vec(lens)}, {str(lit).lower()}, Surface::{entry["stuff"][n] if "stuff" in entry else stuff(short, low, high)}}},\n'


def main():
    text = HEADER.read_text()
    a, b = text.index(BEGIN) + len(BEGIN), text.index(END)
    new = text[:a] + "".join(rows()) + text[b:]
    if "--check" in sys.argv:
        sys.exit(0 if new == text else "StreetThings.h has an old table: run Tools/assets/street/furniture_table.py")
    HEADER.write_text(new)
    print(f"{new[a:].count('Street/', 0, new[a:].index(END))} boxes")


if __name__ == "__main__":
    main()
