"""Marks that lie flat on walls, floors and ceilings: soot, water, cracks, dirt, dust, papers, signs.

    python Tools/assets/decor/marks.py pin ambientcg/Fingerprints004 Opacity     note where a picture comes from
    python Tools/assets/decor/marks.py build [SootFan LeakRun]                   make all, or these
    python Tools/assets/decor/marks.py sheet picture.jpg [SootFan LeakRun]       look at them on a painted wall and on concrete

marks.json lists the sources and the choice, marks_shapes.py and marks_paper.py draw, marks_lib.py has the tools for it. The results
are Assets/Built/Marks/*.jpg and Assets/manifest/marks.json. Needs numpy and Pillow.

A mark is a picture and a mask (0 nothing, 1 full), both as large as `size_cm`. How `stain`: the colour below is multiplied by the
picture where the mask is 1, all in linear light. How `cover`: the picture hides what is below. The mask is 0 at every side that does
not repeat, except those named in `touches`.
"""
import argparse
import hashlib
import io
import json
import math
import pathlib
import re
import sys
import time
import urllib.request
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
BUILT = ROOT / "Assets" / "Built"
DOWNLOADED = ROOT / "Assets" / "Downloaded"
MANIFEST = ROOT / "Assets" / "manifest" / "marks.json"
CHOICE = HERE / "marks.json"
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True
AGENT = "peak-asset-fetch/1.0"
MIRROR = "https://raw.githubusercontent.com/zuujis-cc0"  # unchanged copies of ambientCG, as for the surfaces
SIDES = (256, 512, 1024, 2048)

from marks_lib import Canvas, over, sample, to_linear, to_srgb  # noqa: E402


def answer(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": AGENT}), timeout=180) as reply:
        return reply.read()


def choice():
    return json.loads(CHOICE.read_text(encoding="utf-8")) if CHOICE.is_file() else {"sources": {}, "marks": {}}


def keep(data):
    """One line for each picture and each mark, so that a change can be read."""
    lines = ["{", ' "sources": {']
    for i, (key, source) in enumerate(sorted(data["sources"].items())):
        lines.append(f'  {json.dumps(key)}: {{"title": {json.dumps(source["title"])}, "author": {json.dumps(source["author"], ensure_ascii=False)}, "licence": "{source["licence"]}", "source": "{source["source"]}", "files": {{')
        files = [f'   {json.dumps(kind)}: {json.dumps(file)}' for kind, file in sorted(source["files"].items())]
        lines.append(",\n".join(files))
        lines.append("  }}" + ("," if i < len(data["sources"]) - 1 else ""))
    lines += [" },", ' "marks": {']
    lines.append(",\n".join(f"  {json.dumps(name)}: {json.dumps(mark, ensure_ascii=False)}" for name, mark in data["marks"].items()))
    lines += [" }", "}"]
    text = "\n".join(lines) + "\n"
    assert json.loads(text) == data
    CHOICE.write_text(text, encoding="utf-8", newline="\n")


# ---------------------------------------------------------------- sources


def pin(options):
    """Notes address and sum of pictures of a source: ambientcg/<id> Color Opacity ... or polyhaven/<id> Diffuse Displacement ..., and
    polyhaven/<id> hdri for a landscape that prints and posters show a part of."""
    data = choice()
    home, name = options.key.split("/")
    if home == "ambientcg":
        plan = json.loads(answer(f"{MIRROR}/cc0-mirror/HEAD/plan/ambientcg.json"))["assets"][name]
        commit = options.commit or re.search(r"([0-9a-f]{40}) HEAD", answer(f"https://github.com/zuujis-cc0/{plan['repo']}.git/info/refs?service=git-upload-pack").decode("utf-8", "replace")).group(1)
        listed = {}
        for line in answer(f"{MIRROR}/{plan['repo']}/{commit}/MANIFEST.tsv").decode().splitlines()[1:]:
            path, size, digest = line.split("\t")[:3]
            if path.startswith(f"{name}/{options.resolution}K-JPG/") and path.endswith(".jpg"):
                listed[path.rsplit("_", 1)[1][:-4]] = {"url": f"{MIRROR}/{plan['repo']}/{commit}/{path}", "sha256": digest, "bytes": int(size)}
        found = {"title": plan["meta"]["name"], "author": "ambientCG (Lennart Demes)", "licence": "CC0-1.0", "source": f"https://ambientcg.com/view?id={name}"}
    elif home == "polyhaven":
        about, files, listed = json.loads(answer(f"https://api.polyhaven.com/info/{name}")), json.loads(answer(f"https://api.polyhaven.com/files/{name}")), {}
        for kind in options.kinds:
            part = files[kind][f"{options.resolution}k"]
            url = (part.get("jpg") or part.get("png") or part["hdr"])["url"]
            picture = answer(url)
            listed[kind] = {"url": url, "sha256": hashlib.sha256(picture).hexdigest(), "bytes": len(picture)}
        found = {"title": about["name"], "author": ", ".join(about["authors"]) + " (Poly Haven)", "licence": "CC0-1.0", "source": f"https://polyhaven.com/a/{name}"}
    else:
        raise SystemExit("a source is ambientcg/<id> or polyhaven/<id>")
    missing = [kind for kind in options.kinds if kind not in listed]
    if missing:
        raise SystemExit(f"{options.key} has no {', '.join(missing)}, only {', '.join(listed)}")
    old = data["sources"].get(options.key, {}).get("files", {})
    data["sources"][options.key] = {**found, "files": {**old, **{kind: listed[kind] for kind in options.kinds}}}
    keep(data)
    for kind in options.kinds:
        fetched(options.key, kind, data["sources"])
        print(options.key, kind, listed[kind]["bytes"])


def fetched(key, kind, sources):
    file = sources[key]["files"][kind]
    path = DOWNLOADED / "MarkSources" / key / file["url"].rsplit("/", 1)[1]
    if not (path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest() == file["sha256"]):
        data = answer(file["url"])
        if hashlib.sha256(data).hexdigest() != file["sha256"]:
            raise SystemExit(f"{key} {kind}: the download is not the expected file")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return path


class Pictures:
    """The pictures of the sources: grey ones as 0 to 1 as they are stored, coloured ones in linear light."""

    def __init__(self, sources, allowed=None):
        self.sources, self.allowed, self.kept, self.used = sources, allowed, {}, []

    def _open(self, key, kind):
        if key not in self.used:
            self.used.append(key)
        return Image.open(fetched(key, kind, self.sources))

    def grey(self, key, kind="Opacity"):
        if (key, kind, "L") not in self.kept:
            self.kept[key, kind, "L"] = np.asarray(self._open(key, kind).convert("L"), np.float32) / 255
        return self.kept[key, kind, "L"]

    def view(self, key, turn, up, wide, size):
        """A photograph `size` pixels large out of a panorama: where it looks (degrees), how wide. As it comes out of a camera, 0 to 1."""
        if key not in self.kept:
            if key not in self.used:
                self.used.append(key)
            self.kept[key] = panorama(fetched(key, "hdri", self.sources).read_bytes())
        whole = self.kept[key]
        w, h = size
        x, y = np.meshgrid((np.arange(w) + 0.5) / w * 2 - 1, (1 - (np.arange(h) + 0.5) / h * 2) * h / w)
        far = 1 / math.tan(math.radians(wide) / 2)
        a = math.radians(up)
        ahead, high = far * math.cos(a) - y * math.sin(a), far * math.sin(a) + y * math.cos(a)
        u = (np.arctan2(x, ahead) + math.radians(turn)) / (2 * math.pi) % 1
        v = 0.5 - np.arctan2(high, np.hypot(x, ahead)) / math.pi
        light = sample(whole, u * whole.shape[1] - 0.5, v * whole.shape[0] - 0.5, True, False)
        grey = light.mean(-1)
        light = light * 0.20 / math.exp(float(np.log(np.clip(grey, 1e-4, None)).mean()))
        light = light / (1 + light * 0.16) * 1.06
        shown = np.clip(light * (2.51 * light + 0.03) / (light * (2.43 * light + 0.59) + 0.14), 0, 1)  # the curve of a film
        shown = np.clip(shown.mean(-1, keepdims=True) + (shown - shown.mean(-1, keepdims=True)) * 1.12, 0, 1)
        return to_srgb(shown).astype(np.float32)

    def color(self, key, kind="Color"):
        if (key, kind) not in self.kept:
            self.kept[key, kind] = to_linear(np.asarray(self._open(key, kind).convert("RGB"), np.float32) / 255)
        return self.kept[key, kind]


def panorama(data):
    """Reads a Radiance picture (.hdr): three channels of light, 32 bit."""
    head, rest = data.split(b"\n\n", 1)
    size, rest = rest.split(b"\n", 1)
    high, wide = int(size.split()[1]), int(size.split()[3])
    if not head.startswith(b"#?") or wide * high > 2 ** 26:
        raise SystemExit("not a panorama")
    out, at = np.zeros((high, 4, wide), np.uint8), 0
    for row in range(high):
        if rest[at] != 2 or rest[at + 1] != 2:
            raise SystemExit("a panorama of another kind")
        at += 4
        for channel in range(4):
            x, line = 0, out[row, channel]
            while x < wide:
                count = rest[at]
                if count > 128:
                    line[x:x + count - 128] = rest[at + 1]
                    x, at = x + count - 128, at + 2
                else:
                    line[x:x + count] = np.frombuffer(rest, np.uint8, count, at + 1)
                    x, at = x + count, at + 1 + count
    scale = np.ldexp(1.0, out[:, 3].astype(int) - 136).astype(np.float32)
    return np.stack([out[:, k] * scale for k in range(3)], -1)


# ---------------------------------------------------------------- making


def makers():
    import marks_paper
    import marks_shapes
    return {name: made for module in (marks_shapes, marks_paper) for name, made in vars(module).items() if callable(made) and getattr(made, "mark", False)}


def jpeg(array, quality, sharp):
    picture = Image.fromarray((np.clip(array, 0, 1) * 255 + 0.5).astype(np.uint8))
    out = io.BytesIO()
    picture.save(out, "JPEG", quality=quality, optimize=True, **({"subsampling": 0 if sharp else 2} if picture.mode == "RGB" else {}))
    return out.getvalue()


def make(name, mark, sources, known):
    pixels = mark["pixels"]
    if any(side not in SIDES for side in pixels):
        raise SystemExit(f"{name}: the sides have to be out of {SIDES}")
    pictures = Pictures(sources)
    canvas = Canvas(mark["size_cm"], pixels, mark.get("seed", zlib.crc32(name.encode()) % 1000), mark.get("repeat", ""))
    result = known[mark["make"]](canvas, pictures, **mark.get("numbers", {}))
    folder = BUILT / "Marks"
    folder.mkdir(parents=True, exist_ok=True)
    paper = mark.get("crisp", False)
    files = {"color": jpeg(to_srgb(result["color"]), 90 if paper else 86, paper), "mask": jpeg(result["mask"], 94, False)}
    if result.get("normal") is not None:
        files["normal"] = jpeg(result["normal"], 88, True)
    for kind in ("color", "mask", "normal"):
        path = folder / f"{name}_{kind}.jpg"
        if kind in files:
            path.write_bytes(files[kind])
        else:
            path.unlink(missing_ok=True)
    return pictures.used, files, check(name, mark)


def check(name, mark):
    """What is wrong with the stored mask: it must be empty at the sides, or join itself."""
    mask = np.asarray(Image.open(BUILT / "Marks" / f"{name}_mask.jpg"), int)
    wrong = []
    ring = {"left": mask[:, :2], "right": mask[:, -2:], "top": mask[:2], "bottom": mask[-2:]}
    repeat = mark.get("repeat", "") == "x"
    for side, values in ring.items():
        if repeat and side in ("left", "right") or side in mark.get("touches", []):
            continue
        if values.max() > 6:
            wrong.append(f"{side} side has {values.max()}")
    if repeat:
        seam, usual = np.abs(mask[:, 0] - mask[:, -1]).mean(), np.abs(np.diff(mask, axis=1)).mean()
        if seam > usual * 2.2 + 2.5:
            wrong.append(f"seam {seam:.1f} against {usual:.1f}")
    if mask.max() < 60:
        wrong.append(f"faint, at most {mask.max()}")
    return wrong


def entry(name, mark, sources, used, given=frozenset()):
    files = []
    for kind in ("color", "mask", "normal"):
        path = BUILT / "Marks" / f"{name}_{kind}.jpg"
        if path.is_file():
            data = path.read_bytes()
            files.append({"path": f"Marks/{path.name}", "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)})
    material = {file["path"].rsplit("_", 1)[1][:-4]: file["path"] for file in files}
    homes = {"ambientcg": "ambientcg.com", "polyhaven": "polyhaven.com"}
    parts = [f"{', '.join(key.split('/')[1] for key in used if key.startswith(home))} from {site}" for home, site in homes.items() if any(key.startswith(home) for key in used)]
    return {"id": f"Marks/{name}", "kind": "mark", "title": mark["title"], "author": "Off Kilter", "licence": "CC0-1.0" if f"Marks/{name}" in given else "none granted", "source": "Tools/assets/decor/marks.py",
            "changes": f"Made by us, with the CC0 pictures {' and '.join(parts)}." if parts else "Made by us.",
            "size_cm": mark["size_cm"], "how": mark["how"], "repeat": mark.get("repeat", ""), "max_texture": max(mark["pixels"]),
            "materials": {"mark": {**material, "roughness": mark.get("roughness", 0.95)}}, "files": files}


def build(options):
    data, known = choice(), makers()
    names = options.names or list(data["marks"])
    listed = {found["id"]: found for found in json.loads(MANIFEST.read_text(encoding="utf-8"))} if MANIFEST.is_file() else {}
    given = {key for key, found in listed.items() if found["licence"] == "CC0-1.0"}  # what we drew before that was given away stays that way
    bad = 0
    for name in names:
        mark, start = data["marks"][name], time.time()
        used, files, wrong = make(name, mark, data["sources"], known)
        listed[f"Marks/{name}"] = entry(name, mark, data["sources"], used, given)
        bad += bool(wrong)
        print(f"{name:18s} {mark['size_cm'][0]:>4} x {mark['size_cm'][1]:<4} {mark['how']:6s} {'+'.join(f'{kind} {len(part) // 1024}K' for kind, part in files.items()):42s} {time.time() - start:4.1f} s  {'; '.join(wrong)}", flush=True)
    MANIFEST.parent.mkdir(parents=True, exist_ok=True)
    order = [listed[f"Marks/{name}"] for name in data["marks"] if f"Marks/{name}" in listed]
    MANIFEST.write_text("[\n" + ",\n".join(" " + json.dumps(found, ensure_ascii=False) for found in order) + "\n]\n", encoding="utf-8", newline="\n")
    keep_only = {file["path"].split("/")[1] for found in order for file in found["files"]}
    for path in (BUILT / "Marks").glob("*.jpg"):
        if path.name not in keep_only:
            path.unlink()
    total = sum(file["bytes"] for found in order for file in found["files"])
    print(f"{len(order)} marks, {total / 1e6:.1f} MB, {bad} with something wrong")
    return 1 if bad else 0


# ---------------------------------------------------------------- looking


def backdrops():
    """A light painted wall and a grey concrete floor, each as (picture in linear light, centimetres per repeat)."""
    data = choice()["sources"]
    pictures = Pictures(data)
    wall = pictures.color("polyhaven/painted_plaster_wall", "Diffuse")
    wall = (wall / wall.mean((0, 1))) ** 0.55 * np.array([0.66, 0.645, 0.60], np.float32)
    floor = pictures.color("polyhaven/concrete_floor_worn_001", "Diffuse")
    floor = (floor / floor.mean((0, 1))) ** 1.1 * np.array([0.205, 0.2, 0.19], np.float32)
    return (wall, 200.0), (floor, 300.0)


def load(name, kind, size):
    path = BUILT / "Marks" / f"{name}_{kind}.jpg"
    if not path.is_file():
        return None
    picture = np.asarray(Image.open(path), np.float32) / 255
    if kind == "color":
        picture = to_linear(picture)
    planes = [picture] if picture.ndim == 2 else [picture[..., k] for k in range(3)]
    small = [np.asarray(Image.fromarray(plane).resize(size, Image.Resampling.BOX if plane.shape[1] > size[0] * 1.2 else Image.Resampling.BICUBIC, reducing_gap=None), np.float32) for plane in planes]
    return small[0] if picture.ndim == 2 else np.stack(small, -1)


def lay(under, name, mark, corner, scale, light=(-0.5, 0.62, 0.62), size_cm=None, flip=False):
    """Lays a mark on a picture in linear light, exactly as the game does, then lights its normal map and its gloss. corner in pixels."""
    w, h = (max(1, round(side * scale)) for side in (size_cm or mark["size_cm"]))
    color, mask, normal = load(name, "color", (w, h)), load(name, "mask", (w, h)), load(name, "normal", (w, h))
    if flip:
        color, mask = color[:, ::-1], mask[:, ::-1]
        if normal is not None:
            normal = normal[:, ::-1].copy()
            normal[..., 0] = 1 - normal[..., 0]
    x, y = corner
    x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, under.shape[1]), min(y + h, under.shape[0])
    if x1 <= x0 or y1 <= y0:
        return
    part = np.s_[y0 - y:y1 - y, x0 - x:x1 - x]
    color, mask = np.clip(color[part], 0, 1), np.clip(mask[part], 0, 1)
    spot = under[y0:y1, x0:x1]
    done = spot * (1 - mask[..., None] * (1 - color)) if mark["how"] == "stain" else over(spot, color, mask)
    n = np.zeros(mask.shape + (3,), np.float32)
    n[..., 2] = 1
    if normal is not None:
        n = n * (1 - mask[..., None]) + (normal[part] * 2 - 1) * mask[..., None]
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
    toward = np.array(light) / np.linalg.norm(light)
    done = done * (0.25 + 0.75 * np.clip(n @ toward, 0, None) / toward[2])[..., None]
    gloss = np.clip(1 - mark.get("roughness", 0.95), 0, 1) ** 2
    if gloss > 0.2:  # a window mirrored in what is wet
        half = toward + np.array([0, 0, 1])
        half /= np.linalg.norm(half)
        yy, xx = np.mgrid[y0:y1, x0:x1] / max(under.shape[:2])
        window = np.exp(-(((xx - 0.42) / 0.16) ** 2 + ((yy - 0.36) / 0.22) ** 2) * 0.8)
        done = done + (mask * gloss * (0.10 * window + 0.5 * np.clip(n @ half, 0, 1) ** 260 + 0.012))[..., None]
    under[y0:y1, x0:x1] = done


def ground(picture, tile, w, h, scale, offset=(0, 0)):
    canvas = Canvas((w / scale, h / scale), (w, h))
    return np.stack([canvas.spread(picture[..., k], tile, offset) for k in range(3)], -1)


def panel(name, mark, backdrop, size=480, zoom=1.0, middle=(0.5, 0.5)):
    fine = 2 if zoom == 1 else 1
    w, h = mark["size_cm"]
    scale = size * fine / (max(w, h) * 1.12) * zoom
    under = ground(*backdrop, size * fine, size * fine, scale, (13, 37))
    lay(under, name, mark, (round(size * fine / 2 - w * scale * middle[0]), round(size * fine / 2 - h * scale * middle[1])), scale)
    if mark.get("repeat") == "x" and zoom == 1:
        for side in (-1, 1):
            lay(under, name, mark, (round(size * fine / 2 - w * scale / 2) + side * round(w * scale), round(size * fine / 2 - h * scale / 2)), scale)
    if fine == 2:
        under = (under[::2, ::2] + under[1::2, ::2] + under[::2, 1::2] + under[1::2, 1::2]) / 4
    return Image.fromarray((to_srgb(under) * 255 + 0.5).astype(np.uint8))


def busiest(name):
    """The place with the most to see, as shares of width and height, for a close look."""
    mask = np.asarray(Image.open(BUILT / "Marks" / f"{name}_mask.jpg").convert("L").resize((64, 64)), float)
    lively = np.abs(np.gradient(mask, axis=0)) + np.abs(np.gradient(mask, axis=1)) + mask * 0.05
    small = lively[4:60, 4:60].reshape(7, 8, 7, 8).mean((1, 3))
    y, x = np.unravel_index(small.argmax(), small.shape)
    return (4 + x * 8 + 4) / 64, (4 + y * 8 + 4) / 64


def sheet(options):
    """Every mark on a wall and on a floor; --close adds a piece of it as large as its pixels."""
    data = choice()["marks"]
    names, both = options.names or list(data), backdrops()
    size = 480
    wide = size * (3 if options.close else 2) + 12
    columns = max(1, min(options.columns, len(names)))
    rows = math.ceil(len(names) / columns)
    out = Image.new("RGB", (columns * wide, rows * (size + 26)), "#f4f4f2")
    pen = ImageDraw.Draw(out)
    try:
        font = ImageFont.truetype("DejaVuSans.ttf", 15)
    except OSError:
        font = ImageFont.load_default(15)
    for i, name in enumerate(names):
        mark = data[name]
        x, y = i % columns * wide, i // columns * (size + 26)
        pen.text((x + 4, y + 3), f"{name}   {mark['size_cm'][0]} x {mark['size_cm'][1]} cm   {mark['how']}   {mark.get('repeat') and 'repeats' or ''}", fill="black", font=font)
        for k, backdrop in enumerate(both):
            out.paste(panel(name, mark, backdrop), (x + k * (size + 4), y + 24))
        if options.close:
            zoom = max(mark["pixels"][0] / mark["size_cm"][0], mark["pixels"][1] / mark["size_cm"][1]) * max(mark["size_cm"]) * 1.12 / size
            out.paste(panel(name, mark, both[options.floor], zoom=max(zoom, 1.01), middle=busiest(name)), (x + 2 * (size + 4), y + 24))
    pathlib.Path(options.picture).parent.mkdir(parents=True, exist_ok=True)
    out.save(options.picture, quality=88)
    print(options.picture, out.size)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    pinning = commands.add_parser("pin")
    pinning.add_argument("key")
    pinning.add_argument("kinds", nargs="+")
    pinning.add_argument("--resolution", default="1")
    pinning.add_argument("--commit")
    building = commands.add_parser("build")
    building.add_argument("names", nargs="*")
    showing = commands.add_parser("sheet")
    showing.add_argument("picture")
    showing.add_argument("names", nargs="*")
    showing.add_argument("--columns", type=int, default=2)
    showing.add_argument("--close", action="store_true")
    showing.add_argument("--floor", type=int, default=0)
    options = parser.parse_args()
    return {"pin": pin, "build": build, "sheet": sheet}[options.command](options)


if __name__ == "__main__":
    sys.exit(main())
