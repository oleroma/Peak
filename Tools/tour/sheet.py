"""Makes the results of a tour (-PeakTour, see README.md) easy to look at.

    python Tools/tour/sheet.py Saved/Tour/NAME                    one tour
    python Tools/tour/sheet.py --before OLD Saved/Tour/NAME       every picture beside the one from before
    python Tools/tour/sheet.py Saved/Tour/NAME_High Saved/Tour/NAME_Low

OLD may be the folder of another tour or any folder with pictures of the same names, jpg or png. Everything lands in the
folder of each tour: summary.txt, contact.jpg, pairs_1.jpg and so on, and switches_PLACE.jpg. Pictures need Pillow
(pip install pillow). Without it only summary.txt is written, which the Python inside Unreal can do too.
"""
import argparse
import csv
import re
import sys
from pathlib import Path

try:
    from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageStat
except ImportError:
    Image = None

PICTURES = (".png", ".jpg", ".jpeg")
DARK, LIGHT, GREY, ACCENT = (22, 22, 24), (235, 235, 235), (150, 150, 155), (255, 176, 84)
FULL = ("full", "full again")
SMALLEST_NOISE = 0.15  # of 255, for two pictures that should be the same


def read_table(path):
    """The rows of a csv file as dictionaries, or nothing."""
    if not path.is_file():
        return []
    with path.open(encoding="utf-8-sig", newline="") as file:
        return list(csv.DictReader(file))


def number(row, name):
    try:
        return float(row.get(name) or "nan")
    except ValueError:
        return float("nan")


def known(value):
    return value == value


def read_about(folder):
    """What stands before the first [part] of about.txt, and the lines of every part."""
    head, parts, part = {}, {}, None
    path = folder / "about.txt"
    for line in path.read_text(encoding="utf-8-sig", errors="replace").splitlines() if path.is_file() else []:
        if re.fullmatch(r"\[.+\]", line):
            part = parts.setdefault(line[1:-1], [])
        elif part is not None:
            if line.strip():
                part.append(line)
        elif ":" in line:
            name, value = line.split(":", 1)
            head[name.strip()] = value.strip()
    return head, parts


def pictures_in(folder):
    """The pictures of the places by name. Those of the switches and the fights are left out."""
    found = {}
    for path in sorted(folder.iterdir()):
        if path.suffix.lower() in PICTURES and re.match(r"[a-z]\d\d_", path.stem):
            found[path.stem] = path
    return found


def average(values):
    values = [value for value in values if known(value)]
    return sum(values) / len(values) if values else float("nan")


class Tour:
    def __init__(self, folder):
        self.folder = Path(folder)
        self.head, self.parts = read_about(self.folder)
        self.places = read_table(self.folder / "tour.csv")
        self.switches = read_table(self.folder / "switches.csv")
        self.fights = read_table(self.folder / "fight.csv")

    def title(self):
        wanted = ("level", "resolution", "graphics card", "commit", "date")
        return ", ".join(self.head[name] for name in wanted if self.head.get(name)) or self.folder.name


def load(path):
    with Image.open(path) as picture:
        return picture.convert("RGB")


def difference(a, b):
    """How far two pictures are apart: the average step of a pixel, of 255. Small, so that noise of single pixels goes under."""
    size = (320, 180)
    apart = ImageChops.difference(load(a).resize(size, Image.BOX), load(b).resize(size, Image.BOX))
    return average(ImageStat.Stat(apart).mean)


def brightness(path):
    return ImageStat.Stat(load(path).convert("L")).mean[0]


def switch_costs(tour):
    """For every switch: what it saves at each place, against the average of the two full pictures there."""
    places = {}
    for row in tour.switches:
        places.setdefault(row["place"], []).append(row)
    costs, noise = {}, {}
    for place, rows in places.items():
        full = [row for row in rows if row["switch"] in FULL and known(number(row, "gpu_ms"))]
        gpu, frame = average([number(row, "gpu_ms") for row in full]), average([number(row, "frame_ms") for row in full])
        shown = [tour.folder / row["picture"] for row in full if row["picture"] and (tour.folder / row["picture"]).is_file()]
        same = difference(shown[0], shown[1]) if Image and len(shown) == 2 else float("nan")
        noise[place] = {"gpu": max([abs(number(row, "gpu_ms") - gpu) for row in full], default=0.0) * 2.0, "picture": same, "full": gpu}
        for row in rows:
            if row["switch"] in FULL:
                continue
            cost = costs.setdefault(row["switch"], {"changes": row["changes"], "note": row["note"], "gpu": {}, "frame": {}, "picture": {}})
            if known(number(row, "gpu_ms")):
                cost["gpu"][place] = gpu - number(row, "gpu_ms")
                cost["frame"][place] = frame - number(row, "frame_ms")
            picture = tour.folder / row["picture"] if row["picture"] else None
            if Image and shown and picture and picture.is_file():
                cost["picture"][place] = difference(shown[0], picture)
    return costs, noise


def changes_nothing(cost, noise):
    """True when no place looks different beyond the noise, None when that is not known."""
    if not cost["picture"]:
        return None
    return all(apart < max(SMALLEST_NOISE, 1.5 * (noise[place]["picture"] if known(noise[place]["picture"]) else 0.0)) for place, apart in cost["picture"].items())


def short(place):
    return re.sub(r"_\d+$", "", place)


def table(rows, right):
    """Lines with straight columns. Those from number right on stand on the right."""
    widths = [max(len(row[i]) for row in rows) for i in range(len(rows[0]))]
    return ["  ".join(cell.rjust(widths[i]) if i >= right else cell.ljust(widths[i]) for i, cell in enumerate(row)).rstrip() for row in rows]


def summary(tour):
    lines = [tour.title(), "=" * len(tour.title()), ""]
    result = tour.head.get("result", "no about.txt")
    lines.append("Result: " + result)
    for name in ("driver", "hardware ray tracing", "in the pictures"):
        if tour.head.get(name):
            lines.append("%s: %s" % (name.capitalize(), tour.head[name]))

    lines += ["", "Fights: five guards, 30 seconds, frames a second"]
    if tour.fights:
        rows = [["", "average", "median", "worst 1 %", "worst 0.1 %", "GPU ms", "longest ms", "guards"]]
        rows += [[row["fight"], row["fps"], row["median_fps"], row["worst1_fps"], row["worst01_fps"], row["gpu_ms"], row["longest_ms"], row["guards"]] for row in tour.fights]
        lines += table(rows, 1)
    else:
        lines.append("not measured")

    costs, noise = switch_costs(tour)
    lines += ["", "What each feature costs: GPU milliseconds a frame that go away without it, the largest first"]
    if noise:
        places = list(noise)
        rows = [["", "average"] + [short(place) for place in places] + ["changes the picture"]]
        rows.append(["(the full picture)", "%.2f" % average([noise[place]["full"] for place in places])] + ["%.2f" % noise[place]["full"] for place in places] + [""])
        rows.append(["(differences below this are noise)", "%.2f" % average([noise[place]["gpu"] for place in places])] + ["%.2f" % noise[place]["gpu"] for place in places] + [""])
        measured = {name: cost for name, cost in costs.items() if cost["gpu"]}
        for name, cost in sorted(measured.items(), key=lambda entry: -average(entry[1]["gpu"].values())):
            nothing = changes_nothing(cost, noise)
            rows.append([name, "%+.2f" % average(cost["gpu"].values())] + ["%+.2f" % cost["gpu"][place] if place in cost["gpu"] else "" for place in places]
                + ["?" if nothing is None else "NO, broken or not in view" if nothing else "yes"])
        lines += table(rows, 1)
        left_out = [(name, cost) for name, cost in costs.items() if not cost["gpu"]]
        if left_out:
            lines += ["", "Switches that were left out"]
            lines += ["%s (%s): %s" % (name, cost["changes"], cost["note"]) for name, cost in left_out]
        partly = [(name, cost) for name, cost in costs.items() if cost["gpu"] and cost["note"]]
        lines += ["%s only in part: %s" % (name, cost["note"]) for name, cost in partly]
    else:
        lines.append("not measured")

    lines += ["", "Places, the slowest first"]
    if tour.places:
        black = set()
        if Image:
            black = {row["place"] for row in tour.places if (tour.folder / row["picture"]).is_file() and brightness(tour.folder / row["picture"]) < 1.0}
        rows = [["", "GPU ms", "frame ms", "game ms", "render ms", "average fps", "worst 1 %", ""]]
        for row in sorted(tour.places, key=lambda entry: -number(entry, "frame_ms")):
            rows.append([row["place"], row["gpu_ms"], row["frame_ms"], row["game_ms"], row["render_ms"], row["fps"], row["worst1_fps"], "BLACK PICTURE" if row["place"] in black else ""])
        lines += table(rows, 1)
    else:
        lines.append("not measured")
    for name in ("problems of the tour", "warnings of the engine and the game"):
        if tour.parts.get(name):
            lines += ["", name.capitalize()] + tour.parts[name][:60]
            if len(tour.parts[name]) > 60:
                lines.append("and %d more in about.txt" % (len(tour.parts[name]) - 60))
    return "\n".join(lines) + "\n"


def letters(size):
    for name in ("segoeui.ttf", "DejaVuSans.ttf", "Arial.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


class Sheet:
    """Pictures in rows with a line of text under each."""

    def __init__(self, title, columns, wide, high, note=""):
        self.columns, self.wide, self.high = columns, wide, high
        self.title, self.note, self.cells = title, note, []

    def add(self, path, caption, detail="", mark=False):
        self.cells.append((path, caption, detail, mark))

    def save(self, path):
        gap, words, top = 12, 40, 62
        rows = (len(self.cells) + self.columns - 1) // self.columns
        sheet = Image.new("RGB", (gap + self.columns * (self.wide + gap), top + rows * (self.high + words + gap)), DARK)
        draw = ImageDraw.Draw(sheet)
        draw.text((gap, 10), self.title, LIGHT, letters(20))
        draw.text((gap, 36), self.note, GREY, letters(14))
        for index, (picture, caption, detail, mark) in enumerate(self.cells):
            x = gap + index % self.columns * (self.wide + gap)
            y = top + index // self.columns * (self.high + words + gap)
            if picture:
                small = load(picture)
                small.thumbnail((self.wide, self.high), Image.LANCZOS)
                sheet.paste(small, (x + (self.wide - small.width) // 2, y + (self.high - small.height) // 2))
            draw.text((x, y + self.high + 3), caption, ACCENT if mark else LIGHT, letters(14))
            draw.text((x, y + self.high + 20), detail, GREY, letters(13))
        sheet.save(path, quality=88)
        print(path)


def speed(row):
    return "%s fps, GPU %s ms" % (row["fps"], row["gpu_ms"]) if row and row.get("fps") else ""


def draw_contact(tour):
    pictures = pictures_in(tour.folder)
    if not pictures:
        return
    rows = {row["place"]: row for row in tour.places}
    sheet = Sheet("The way down", 4, 480, 270, tour.title())
    for name, path in pictures.items():
        sheet.add(path, name, speed(rows.get(name)))
    sheet.save(tour.folder / "contact.jpg")


def draw_pairs(tour, before):
    old, new = pictures_in(before), pictures_in(tour.folder)
    both = [name for name in new if name in old]
    print("%d places are in both folders, %d only in one" % (len(both), len(set(old) ^ set(new))))
    rows, old_rows = {row["place"]: row for row in tour.places}, {row["place"]: row for row in read_table(before / "tour.csv")}
    each = 6
    for first in range(0, len(both), each):
        sheet = Sheet("Before and after", 2, 800, 450, "left %s, right %s" % (before.name, tour.title()))
        for name in both[first:first + each]:
            sheet.add(old[name], name + ", before", speed(old_rows.get(name)))
            sheet.add(new[name], name + ", after", speed(rows.get(name)))
        sheet.save(tour.folder / ("pairs_%d.jpg" % (first // each + 1)))


def draw_switches(tour):
    costs, noise = switch_costs(tour)
    for place in noise:
        sheet = Sheet("What each feature does at " + place, 4, 480, 270, tour.title())
        rows = [row for row in tour.switches if row["place"] == place and row["picture"] and (tour.folder / row["picture"]).is_file()]
        rows.sort(key=lambda row: (row["switch"] not in FULL, -costs[row["switch"]]["gpu"].get(place, 0.0) if row["switch"] in costs else 0.0))
        for row in rows:
            if row["switch"] in FULL:
                sheet.add(tour.folder / row["picture"], row["switch"], speed(row))
                continue
            cost = costs[row["switch"]]
            apart = cost["picture"].get(place, float("nan"))
            same = apart < max(SMALLEST_NOISE, 1.5 * (noise[place]["picture"] if known(noise[place]["picture"]) else 0.0))
            sheet.add(tour.folder / row["picture"], row["switch"], "saves %.2f ms GPU, picture differs by %.1f%s" % (cost["gpu"].get(place, float("nan")), apart, ": looks the same" if same else ""), same)
        if sheet.cells:
            sheet.save(tour.folder / ("switches_%s.jpg" % place))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("tours", nargs="+", type=Path, help="folders in Saved/Tour")
    parser.add_argument("--before", type=Path, help="folder with older pictures of the same places")
    options = parser.parse_args()
    for folder in options.tours + ([options.before] if options.before else []):
        if not folder.is_dir():
            sys.exit("%s is not a folder" % folder)
    for folder in options.tours:
        tour = Tour(folder)
        text = summary(tour)
        (folder / "summary.txt").write_text(text, encoding="utf-8")
        print(text)
        if not Image:
            print("Without Pillow there are no sheets of pictures: pip install pillow")
            continue
        draw_contact(tour)
        draw_switches(tour)
        if options.before:
            draw_pairs(tour, options.before)


if __name__ == "__main__":
    main()
