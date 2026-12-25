"""Writes Assets/manifest/surfaces.json and what belongs to it in Assets/Built/Surfaces. Only needed to change the choice.

    python Tools/assets/make_surfaces.py <folder with clones of the zuujis-cc0 mirrors>
    python Tools/assets/make_surfaces.py <the same folder> --close   also cuts the close-up pictures out of the largest scans, 360 MB

The pictures come from Poly Haven and ambientCG through the mirrors at github.com/zuujis-cc0, whose files are the unchanged
originals. "git clone --filter=blob:none --no-checkout" is enough of a clone. Poly Haven has occlusion, roughness and metal in one picture
already, for ambientCG they are packed here. The ceiling panels, the map of wear and a stand-in for the map of the street are
drawn here from nothing. Needs numpy and Pillow.
"""
import hashlib
import io
import json
import pathlib
import re
import subprocess
import sys
import urllib.request

import numpy
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
BUILT = ROOT / "Assets" / "Built" / "Surfaces"
CC0 = "CC0-1.0"

# name: set, resolution in K, centimetres per repeat, look
SURFACES = json.loads((pathlib.Path(__file__).with_name("surfaces_choice.json")).read_text(encoding="utf-8"))


def mirrors(folder):
    """{set: [(repository, commit, path, bytes, sha256)]}"""
    found = {}
    for repository in sorted(pathlib.Path(folder).iterdir()):
        if "-textures-" not in repository.name and "-materials-" not in repository.name:
            continue
        git = lambda *words: subprocess.run(["git", "-C", str(repository), *words], capture_output=True, text=True, encoding="utf-8", check=True).stdout  # noqa: B023, E731
        commit = git("rev-parse", "HEAD").strip()
        licence = git("show", "HEAD:LICENSE")
        if "CC0 1.0 Universal" not in licence:
            continue
        for line in git("show", "HEAD:MANIFEST.tsv").splitlines()[1:]:
            path, size, digest = line.split("\t")[:3]
            found.setdefault(path.split("/")[0], []).append((repository.name, commit, path, int(size), digest))
    return found


def pick(files, size):
    maps = {}
    for file in files:
        match = re.search(rf"_{size}K-JPG_(Color|NormalGL|Roughness|Metalness|AmbientOcclusion|Displacement)\.jpg$|_(diff|nor_gl|arm|disp)_{size}k\.jpg$", file[2])
        if match:
            maps[match.group(1) or match.group(2)] = file
    return maps


def described(file):
    repository, commit, path, size, digest = file
    return {"path": f"Surfaces/{path.split('/')[0]}/{path.rsplit('/', 1)[1]}", "sha256": digest, "bytes": size,
            "url": f"https://raw.githubusercontent.com/zuujis-cc0/{repository}/{commit}/{path}"}


def picture(file, mode="L", box=None):
    with urllib.request.urlopen(described(file)["url"], timeout=300) as answer:
        data = answer.read()
    if hashlib.sha256(data).hexdigest() != file[4]:
        raise ValueError(f"{file[2]} is not the expected file")
    image = Image.open(io.BytesIO(data))
    return numpy.asarray((image.crop(box) if box else image).convert(mode))


def built(name):
    data = (BUILT / name).read_bytes()
    return {"path": f"Surfaces/{name}", "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}


def noise(size, cells, seed, stretch=1):
    """Smooth noise that repeats without a seam."""
    values = numpy.random.default_rng(seed).random((max(cells // stretch, 1), cells))
    out = values
    for axis, count in ((0, values.shape[0]), (1, values.shape[1])):
        at = numpy.arange(size) * count / size
        low = at.astype(int)
        t = at - low
        t = t * t * (3 - 2 * t)
        shape = [1, 1]
        shape[axis] = size
        out = numpy.take(out, low, axis) * (1 - t.reshape(shape)) + numpy.take(out, (low + 1) % count, axis) * t.reshape(shape)
    return out


def layered(size, cells, seed, octaves, stretch=1):
    total = sum(0.5 ** n * noise(size, cells * 2 ** n, seed + n, stretch) for n in range(octaves))
    return (total - total.min()) / (total.max() - total.min())


def draw_wear():
    """Red: blotches. Green: chips, mostly low with peaks. Blue: streaks that run down."""
    size = 512
    chips = layered(size, 24, 20, 4)
    chips = numpy.clip(0.5 + (chips - 0.5) * 1.5 + 0.3 * (layered(size, 5, 30, 2) - 0.5), 0, 1)
    streaks = layered(size, 48, 40, 2, 16) * (0.4 + 0.6 * layered(size, 4, 50, 3))
    rgb = numpy.stack([layered(size, 4, 10, 6), chips, streaks / streaks.max()], -1)
    Image.fromarray((rgb * 255 + 0.5).astype("uint8")).save(BUILT / "Wear.png", optimize=True)


def slope(height, per_pixel):
    """The two slopes of a height, both in the units of per_pixel, across the seam as well."""
    return ((numpy.roll(height, -1, 1) - numpy.roll(height, 1, 1)) / (2 * per_pixel), (numpy.roll(height, -1, 0) - numpy.roll(height, 1, 0)) / (2 * per_pixel))


def smaller(values, by):
    h, w = values.shape[0] // by, values.shape[1] // by
    return values.reshape(h, by, w, by, *values.shape[2:]).mean((1, 3))


def save(name, values, **options):
    Image.fromarray((numpy.clip(values, 0, 1) * 255 + 0.5).astype("uint8")).save(BUILT / name, **options)


def draw_ceiling():
    """60 cm of white mineral fibre board: sand-like grain, pinholes, and the short crooked fissures that swallow the sound."""
    size, cm = 2048, 60.0
    per_pixel, random = cm / size, numpy.random.default_rng(7)
    depth = numpy.zeros((size, size))

    def dent(x, y, r, deep):
        reach = numpy.arange(-int(r * 1.6 + 2), int(r * 1.6 + 3))
        rows, columns = numpy.ix_((int(y) + reach) % size, (int(x) + reach) % size)
        away = numpy.hypot(reach[:, None] - y % 1, reach[None] - x % 1) / r
        depth[rows, columns] = numpy.maximum(depth[rows, columns], deep * numpy.clip(1.6 - 1.2 * away, 0, 1))
    for _ in range(5200):
        dent(*random.random(2) * size, random.uniform(1.0, 2.6), random.uniform(0.3, 0.8))
    for _ in range(900):
        x, y = random.random(2) * size
        way, wide, steps = random.normal(0.3, 0.55), random.uniform(1.6, 4.2), int(random.gamma(2.2, 9.0)) + 3
        for step in range(steps):
            r = wide * (0.45 + 0.55 * numpy.sin(numpy.pi * (step + 0.7) / (steps + 0.4))) * random.uniform(0.75, 1.25)
            dent(x, y, r, random.uniform(0.7, 1.0))
            way += random.normal(0, 0.38)
            x, y = x + numpy.cos(way) * wide * 0.8, y + numpy.sin(way) * wide * 0.8
    grain = layered(size, 256, 3, 3) - 0.5
    height = -0.12 * depth + 0.03 * grain + 0.02 * (layered(size, 24, 9, 3) - 0.5)
    across, down = slope(height, per_pixel)
    normal = numpy.stack([-across, down, numpy.ones_like(height)], -1)  # OpenGL: green points up in the picture
    normal = smaller(normal / numpy.linalg.norm(normal, axis=-1, keepdims=True), 2)
    shade = 0.80 + 0.05 * grain + 0.03 * (layered(size, 6, 60, 4) - 0.5) - 0.52 * depth ** 1.5
    colour = smaller(shade[..., None] * numpy.array([1.0, 0.99, 0.96]), 2)
    hollow = smaller(depth, 2)
    save("CeilingPanels_Color.jpg", numpy.clip(colour, 0, 1) ** (1 / 2.2), quality=93, subsampling=0)
    save("CeilingPanels_NormalGL.jpg", normal * 0.5 + 0.5, quality=93, subsampling=0)
    save("CeilingPanels_ORM.jpg", numpy.stack([1 - 0.7 * hollow, 0.93 + 0.05 * hollow, 0 * hollow], -1), quality=90, subsampling=0)


def draw_street():
    """A stand-in for the map of the street, 5.5 cm a pixel: the channels are described in Content/Python/peak_surface.py."""
    width, height = 2048, 1232
    random = numpy.random.default_rng(12)
    cm = 11300.0 / width
    x, y = numpy.meshgrid(numpy.arange(width) * cm, numpy.arange(height) * cm)
    cut = lambda values: values[:height, :width]  # noqa: E731
    mended = numpy.zeros((height, width))
    for _ in range(70):  # trenches and squares that were dug up and filled
        long, wide = random.uniform(120, 900), random.uniform(60, 220)
        a, b = (long, wide) if random.random() < 0.5 else (wide, long)
        inside = numpy.minimum(a / 2 - abs(x - random.uniform(0, 11300)), b / 2 - abs(y - random.uniform(0, 6800)))
        mended = numpy.maximum(mended, numpy.clip(inside / cm + 0.5, 0, 1))
    crack = numpy.zeros((height, width))
    for _ in range(150):
        px, py, way = random.uniform(0, width), random.uniform(0, height), random.uniform(0, 2 * numpy.pi)
        for _ in range(int(random.gamma(2.0, 90.0))):
            way += random.normal(0, 0.16)
            px, py = px + 0.5 * numpy.cos(way), py + 0.5 * numpy.sin(way)
            i, j = int(py) % height, int(px) % width
            crack[i, j] = max(crack[i, j], random.uniform(0.3, 0.5))
            if random.random() < 0.004:
                way += random.choice((-1, 1)) * random.uniform(0.6, 1.3)
    marks = numpy.zeros((height, width))
    for lane in numpy.arange(260, 6800, 340):  # where the wheels run, a little darker
        for side in (-75, 75):
            marks = numpy.maximum(marks, 0.22 * numpy.exp(-((y - lane - side) / 26) ** 2))
    for _ in range(26):  # someone braked
        start, lane, length, bend = random.uniform(0, 10000), random.uniform(200, 6600), random.uniform(300, 1300), random.uniform(-2e-4, 2e-4)
        along = x - start
        for side in (-72, 72):
            off = abs(y - lane - side - bend * along ** 2)
            marks = numpy.maximum(marks, numpy.clip(1.5 - off / 7, 0, 1) * numpy.clip(along / 120, 0, 1) * numpy.clip((length - along) / 40, 0, 1) * 0.85)
    for _ in range(90):  # oil
        r = random.gamma(2.0, 9.0)
        marks = numpy.maximum(marks, random.uniform(0.4, 0.9) * numpy.exp(-((x - random.uniform(0, 11300)) ** 2 + (y - random.uniform(0, 6800)) ** 2) / (2 * r * r)))
    blotch = cut(layered(width, 14, 70, 5))
    marks *= 0.6 + 0.8 * cut(layered(width, 90, 71, 3))
    dust = numpy.clip(1.6 * cut(layered(width, 10, 80, 6)) - 0.68 - 0.5 * marks, 0, 1)
    low = numpy.clip(0.62 + 0.9 * (cut(layered(width, 16, 90, 4)) - 0.5) + 0.12 * (blotch - 0.5) + 0.05 * (mended > 0.5) - 0.3 * crack, 0, 1)
    save("Street_StandIn.png", numpy.stack([numpy.maximum(mended, crack), marks, dust, low], -1), optimize=True)


# Close-up pictures: set, resolution in K, pixels per centimetre there, the corner of an even stretch, and its size in centimetres.
CLOSE = {
    "Paint": ("plastered_wall_02", 8, 36.7, (2784, 5336), 22.0),
    "Concrete": ("concrete_floor_worn_001", 16, 54.6, (14000, 10360), 18.0),
    "Asphalt": ("worn_asphalt", 8, 41.0, (6160, 280), 24.0),
    "Wood": ("oak_veneer_01", 8, 44.8, (3360, 2240), 22.0),
}


def blurred(values, radius):
    """Around the edges it goes on with the other side."""
    size = values.shape[0]
    away = numpy.minimum(numpy.arange(size), size - numpy.arange(size))
    weight = numpy.exp(-0.5 * (away / radius) ** 2)
    turn = numpy.fft.fft(weight / weight.sum())
    return numpy.fft.ifft2(numpy.fft.fft2(values, axes=(0, 1)) * (turn[:, None] * turn[None])[(...,) + (None,) * (values.ndim - 2)], axes=(0, 1)).real


def cut_close(sets):
    """Red and green: the slope, in Unreal's form. Blue: lighter or darker. All without what is broader than a few centimetres, which would show as a repeat."""
    for name, (source, size, density, corner, cm) in CLOSE.items():
        side, seam = int(cm * density), int(cm * density * 0.15)
        box = (*corner, corner[0] + side + seam, corner[1] + side + seam)
        maps = pick(sets[source], size)
        colour, normal = picture(maps["diff"], "RGB", box) / 255.0, picture(maps["nor_gl"], "RGB", box) / 127.5 - 1.0
        tone = numpy.log(numpy.maximum((colour ** 2.2).mean(-1), 1e-3))
        data = numpy.stack([normal[..., 0], -normal[..., 1], tone], -1)
        data -= data.mean((0, 1))
        for _ in range(2):  # what stands over at one side fades into the other, without losing contrast
            fade = numpy.linspace(0, 1, seam)[:, None, None]
            data[:seam] = (data[:seam] * fade + data[side:side + seam] * (1 - fade)) / numpy.sqrt(fade ** 2 + (1 - fade) ** 2)
            data = data[:side].transpose(1, 0, 2)
        data -= blurred(data, side * 0.09)
        spread = numpy.sqrt((data ** 2).mean((0, 1)))
        data = numpy.clip(data / numpy.array([max(spread[:2])] * 2 + [spread[2]]) * 0.27, -1, 1)
        image = Image.fromarray((data * 127.5 + 127.5).round().astype("uint8")).resize((1024, 1024), Image.LANCZOS)
        image.save(BUILT / f"Close_{name}.jpg", quality=90, subsampling=0)


def packed(maps, name, blue):
    """Occlusion, roughness and a third picture in one. Without a picture of the occlusion it is made from the height."""
    rough = picture(maps["Roughness"])
    third = picture(maps[blue]) if blue in maps else numpy.zeros_like(rough)
    if "AmbientOcclusion" in maps:
        shade = picture(maps["AmbientOcclusion"])
    elif "Displacement" in maps:
        high = picture(maps["Displacement"]) / 255.0
        shade = (numpy.clip(1 - 1.5 * numpy.maximum(blurred(high, 6) - high, 0), 0, 1) * 255).astype("uint8")
    else:
        shade = numpy.full_like(rough, 255)
    Image.fromarray(numpy.stack([shade, rough, third], -1)).save(BUILT / name, quality=88)


def main(folder, close=False):
    BUILT.mkdir(parents=True, exist_ok=True)
    draw_wear()
    draw_ceiling()
    draw_street()
    sets, entries = mirrors(folder), []
    if close:
        cut_close(sets)
    for name, choice in SURFACES.items():
        source, size = choice["set"], choice.get("k", 1)
        entry = {"id": f"Surfaces/{name}", "kind": "surface", "licence": CC0, "tile_cm": choice["tile_cm"], "max_texture": size * 1024}
        if source == "CeilingPanels":
            files = {role: built(f"CeilingPanels_{suffix}.jpg") for role, suffix in (("color", "Color"), ("normal", "NormalGL"), ("orm", "ORM"))}
            entry.update(title="Ceiling panels", author="Off Kilter", source="https://github.com/oleroma/Peak", changes="none")
        else:
            maps = pick(sets[source], size)
            if "arm" in maps:
                files = {"color": described(maps["diff"]), "normal": described(maps["nor_gl"]), "orm": described(maps["arm"])}
                entry.update(title=source.replace("_", " ").capitalize(), author="Poly Haven", source=f"https://polyhaven.com/a/{source}", changes="none")
            else:
                street = "patch" in choice  # its stones stand out of water and dust, so their height is needed, and nothing on it is metal
                pack = f"{source}_ORH.jpg" if street else f"{source}_ORM.jpg"
                packed(maps, pack, "Displacement" if street else "Metalness")
                files = {"color": described(maps["Color"]), "normal": described(maps["NormalGL"]), "orm": built(pack)}
                entry.update(title=source, author="ambientCG (Lennart Demes)", source=f"https://ambientcg.com/view?id={source}",
                             changes="occlusion, roughness and metal packed into one picture")
            if choice["look"].get("ReliefCm"):
                files["height"] = described(maps.get("disp") or maps["Displacement"])
        if "patch" in choice:
            second = pick(sets[choice["patch"]], size)
            packed(second, f"{choice['patch']}_ORH.jpg", "Displacement")
            files.update(patch_color=described(second["Color"]), patch_normal=described(second["NormalGL"]), patch_orm=built(f"{choice['patch']}_ORH.jpg"),
                         street=built("Street_StandIn.png"))
            entry.update(title=f"{source} and {choice['patch']}", changes="occlusion, roughness and height packed into one picture")
        if "close" in choice:
            files["detail"] = built(f"Close_{choice['close']}.jpg")
            also = f"close-up picture cut out of Poly Haven's {CLOSE[choice['close']][0]} (CC0)"
            entry["changes"] = also if entry["changes"] == "none" else f"{entry['changes']}; {also}"
        entry["materials"] = {"surface": {role: file["path"] for role, file in files.items()}}
        entry["look"] = choice.get("look", {})
        entry["files"] = list(files.values())
        entries.append(entry)
    (ROOT / "Assets" / "manifest").mkdir(exist_ok=True)
    (ROOT / "Assets" / "manifest" / "surfaces.json").write_text(json.dumps(entries, indent=1) + "\n", encoding="utf-8", newline="\n")
    unique = {file["path"]: file["bytes"] for entry in entries for file in entry["files"] if "url" in file}
    print(f"{len(entries)} surfaces, {sum(unique.values()) / 1e6:.0f} MB to download")


if __name__ == "__main__":
    main(sys.argv[1], "--close" in sys.argv)
