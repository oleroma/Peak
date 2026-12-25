"""Makes the results of a tour (-PeakTour, see README.md) easy to look at.

    python Tools/tour/sheet.py Saved/Tour/NAME/High Saved/Tour/NAME/Low
    python Tools/tour/sheet.py --before OLD Saved/Tour/NAME/High

The first writes Saved/Tour/NAME/tour.html: every place on every level side by side, how fast it is, how much video memory
it takes, the settings, and what went wrong. OLD puts older pictures beside them: the folder of another tour or any folder with
pictures of the same names, jpg or png. Without it the last earlier tour on the same level is taken. summary.txt in the
folder of each tour says the same in words, for reading in a terminal.

With Pillow (pip install pillow) there are also pictures to send around: contact.jpg, pairs_1.jpg and so on, and
switches_PLACE.jpg. The page needs no Pillow, so the Python inside Unreal can write it too.
"""
import argparse
import csv
import html
import os
import re
import sys
from pathlib import Path
from urllib.parse import quote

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
        # A game that fell over may leave half a line at the end.
        return [row for row in csv.DictReader(file) if None not in row.values()]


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
    for path in sorted(folder.iterdir()) if folder.is_dir() else []:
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

    def level(self):
        return self.head.get("level") or self.folder.name

    def settings(self):
        """The engine's variables on this level by name."""
        return dict(line.split(" = ", 1) for line in self.parts.get("engine settings", []) if " = " in line)

    def complaint(self):
        """What went wrong, in a sentence, or nothing."""
        if not self.head:
            return "wrote nothing. The game did not start or fell over at once; its log says why (build/logs)."
        result = self.head.get("result", "")
        return "" if result == "complete" else "did not get to the end: %s." % (result or "it does not say why")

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


def memory(row):
    """How much of the card the game holds, of what Windows allows it."""
    used, allowed = number(row, "video_mb"), number(row, "video_limit_mb")
    if not known(used) or used <= 0.0:
        return ""
    return "%.1f of %.1f GB" % (used / 1024.0, allowed / 1024.0) if known(allowed) and allowed > 0.0 else "%.1f GB" % (used / 1024.0)


def summary(tour):
    lines = [tour.title(), "=" * len(tour.title()), ""]
    result = tour.head.get("result", "no about.txt")
    lines.append("Result: " + result)
    for name in ("driver", "hardware ray tracing", "in the pictures"):
        if tour.head.get(name):
            lines.append("%s: %s" % (name.capitalize(), tour.head[name]))

    lines += ["", "Fights: five guards, 30 seconds, frames a second"]
    if tour.fights:
        rows = [["", "average", "median", "worst 1 %", "worst 0.1 %", "GPU ms", "longest ms", "guards", "video memory"]]
        rows += [[row["fight"], row["fps"], row["median_fps"], row["worst1_fps"], row["worst01_fps"], row["gpu_ms"], row["longest_ms"], row["guards"], memory(row)] for row in tour.fights]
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


STYLE = """
body { background: #161618; color: #ebebeb; font: 15px/1.5 "Segoe UI", "DejaVu Sans", sans-serif; margin: 24px; }
h1 { font-size: 24px; margin: 0 0 4px; } h2 { font-size: 18px; margin: 32px 0 8px; } p { margin: 4px 0; color: #b4b4ba; }
table { border-collapse: collapse; margin: 8px 0; } td, th { padding: 4px 14px 4px 0; text-align: right; font-weight: normal; white-space: nowrap; }
td:first-child, th:first-child { text-align: left; } th { color: #96969b; border-bottom: 1px solid #3a3a3e; }
.bad { color: #ff8a70; } .good { color: #8fd694; } .changed { color: #ffb054; }
.places { display: grid; gap: 4px 12px; margin-bottom: 24px; } .places h3 { grid-column: 1 / -1; font-size: 15px; margin: 8px 0 0; }
figure { margin: 0; } img { width: 100%; display: block; background: #0c0c0d; } figcaption { color: #96969b; font-size: 13px; }
summary { cursor: pointer; margin-top: 16px; } pre { white-space: pre-wrap; color: #b4b4ba; font-size: 12px; }
"""


def cells(row, kind="td"):
    """One line of a table. A cell is text, or text and the name of its colour."""
    line = ""
    for cell in row:
        words, colour = cell if isinstance(cell, tuple) else (cell, "")
        line += "<%s%s>%s</%s>" % (kind, ' class="%s"' % colour if colour else "", html.escape(str(words)), kind)
    return "<tr>%s</tr>" % line


def speeds(tour):
    """The lines of one level: its fights, then its places."""
    for row in tour.fights:
        worst = number(row, "worst1_fps")
        colour = "" if tour.level() != "High" or not known(worst) else "good" if worst >= 60.0 else "bad"
        yield [tour.level(), "fight, " + row["fight"], row["fps"], (row["worst1_fps"], colour), row["worst01_fps"], row["longest_ms"], row["gpu_ms"], memory(row)]
    timed = [row for row in tour.places if known(number(row, "frame_ms"))]
    if timed:
        slowest = max(timed, key=lambda row: number(row, "frame_ms"))
        yield [tour.level(), "all %d places" % len(timed), "%.1f" % average([number(row, "fps") for row in timed]), "", "", "", "%.2f" % average([number(row, "gpu_ms") for row in timed]), ""]
        yield [tour.level(), "slowest, " + slowest["place"], slowest["fps"], slowest["worst1_fps"], slowest["worst01_fps"], slowest["longest_ms"], slowest["gpu_ms"], memory(slowest)]


def draw_page(tours, before, path):
    """One page for all levels, which any browser opens."""
    def figure(picture, caption):
        if not picture:
            return "<figure><figcaption>%s: no picture</figcaption></figure>" % html.escape(caption)
        link = quote(Path(os.path.relpath(picture, path.parent)).as_posix())
        return '<figure><a href="%s"><img src="%s" loading="lazy" alt=""></a><figcaption>%s</figcaption></figure>' % (link, link, html.escape(caption))

    first = next((tour for tour in tours if tour.head), tours[0])
    body = ["<h1>Peak, the tour through the city</h1>"]
    body.append("<p>%s</p>" % html.escape(", ".join(first.head[name] for name in ("date", "graphics card", "driver", "resolution", "commit") if first.head.get(name))))
    for tour in tours:
        if tour.complaint():
            body.append('<p class="bad">%s %s</p>' % (html.escape(tour.level()), html.escape(tour.complaint())))

    body.append("<h2>How fast</h2><p>Frames a second. High should keep 60 in the worst 1 % of a fight.</p><table>")
    body.append(cells(["", "", "average", "worst 1 %", "worst 0.1 %", "longest frame, ms", "GPU, ms", "video memory"], "th"))
    body += [cells(row) for tour in tours for row in speeds(tour)] + ["</table>"]

    for tour in tours:
        costs, noise = switch_costs(tour)
        measured = [(name, cost) for name, cost in costs.items() if cost["gpu"]]
        if measured:
            body.append("<h2>What each feature costs on %s</h2><p>Milliseconds of the graphics card that go away without it. Less than %.2f is noise.</p><table>" % (html.escape(tour.level()), max(entry["gpu"] for entry in noise.values())))
            body.append(cells(["", "average"] + [short(place) for place in noise], "th"))
            for name, cost in sorted(measured, key=lambda entry: -average(entry[1]["gpu"].values())):
                body.append(cells([name, "%.2f" % average(cost["gpu"].values())] + ["%.2f" % cost["gpu"][place] if place in cost["gpu"] else "" for place in noise]))
            body.append("</table>")

    names = []
    for tour in tours:
        names += [name for name in [row["place"] for row in tour.places] + list(pictures_in(tour.folder)) if name not in names]
    old = pictures_in(before) if before else {}
    old_rows = {row["place"]: row for row in read_table(before / "tour.csv")} if before else {}
    shown = [(tour, pictures_in(tour.folder), {row["place"]: row for row in tour.places}) for tour in tours if tour.head]
    body.append("<h2>Every place</h2><p>%s</p>" % html.escape("On the left how it looked before, from %s." % "/".join(before.parts[-2:]) if old else "There are no pictures from before."))
    for name in names:
        body.append('<div class="places" style="grid-template-columns: repeat(%d, 1fr)"><h3>%s</h3>' % (len(shown) + bool(old), html.escape(name)))
        if old:
            body.append(figure(old.get(name), ", ".join(filter(None, ("before", speed(old_rows.get(name)))))))
        body += [figure(pictures.get(name), ", ".join(filter(None, (tour.level(), speed(rows.get(name)))))) for tour, pictures, rows in shown] + ["</div>"]

    every = [tour.settings() for tour in tours]
    body.append("<details><summary>Settings of the engine on each level</summary><table>" + cells([""] + [tour.level() for tour in tours], "th"))
    for name in dict.fromkeys(name for settings in every for name in settings):
        values = [settings.get(name, "") for settings in every]
        body.append(cells([name] + [(value, "changed" if len(set(values)) > 1 else "") for value in values]))
    body.append("</table></details>")
    for tour in tours:
        for part in ("problems of the tour", "warnings of the engine and the game"):
            if tour.parts.get(part):
                body.append("<details><summary>%s: %d %s</summary><pre>%s</pre></details>" % (html.escape(tour.level()), len(tour.parts[part]), part, html.escape("\n".join(tour.parts[part]))))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><title>Peak, tour</title><style>%s</style></head><body>\n%s\n</body></html>\n' % (STYLE, "\n".join(body)), encoding="utf-8")
    print(path)


def earlier(tour):
    """The last tour on the same level before this one, wherever it lies beside it."""
    found = []
    for about in set(tour.folder.parent.glob("*/about.txt")) | set(tour.folder.parent.parent.glob("*/*/about.txt")):
        head = read_about(about.parent)[0]
        if head.get("level") == tour.level() and head.get("date", "") < tour.head.get("date", "") and pictures_in(about.parent):
            found.append((head["date"], about.parent))
    return max(found)[1] if found else None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("tours", nargs="+", type=Path, help="folders in Saved/Tour, one for each level")
    parser.add_argument("--before", type=Path, help="folder with older pictures of the same places")
    parser.add_argument("--page", type=Path, help="where to write the page, tour.html beside the first folder if not given")
    options = parser.parse_args()
    sys.stdout.reconfigure(errors="replace")  # a log may hold letters that the window of Windows cannot show
    if options.before and not options.before.is_dir():
        sys.exit("%s is not a folder" % options.before)
    tours = [Tour(folder.resolve()) for folder in options.tours]
    before = options.before.resolve() if options.before else next(filter(None, map(earlier, tours)), None)
    for tour in tours:
        if not tour.folder.is_dir():
            print("%s %s" % (tour.level(), tour.complaint()))
            continue
        text = summary(tour)
        (tour.folder / "summary.txt").write_text(text, encoding="utf-8")
        print(text)
        if Image:
            draw_contact(tour)
            draw_switches(tour)
            if before:
                draw_pairs(tour, before)
    draw_page(tours, before, options.page.resolve() if options.page else tours[0].folder.parent / "tour.html")


if __name__ == "__main__":
    main()
