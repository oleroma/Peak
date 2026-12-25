"""Writes Assets/manifest/surfaces.json and what belongs to it in Assets/Built/Surfaces. Only needed to change the choice.

    python Tools/assets/make_surfaces.py <folder with clones of the zuujis-cc0 mirrors>

The pictures come from Poly Haven and ambientCG through the mirrors at github.com/zuujis-cc0, whose files are the unchanged
originals. Poly Haven has occlusion, roughness and metal in one picture already, for ambientCG they are packed here.
Three more pictures are drawn here from nothing: the ceiling panels and the map of wear. Needs numpy and Pillow.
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
        match = re.search(rf"_{size}K-JPG_(Color|NormalGL|Roughness|Metalness|AmbientOcclusion)\.jpg$|_(diff|nor_gl|arm)_{size}k\.jpg$", file[2])
        if match:
            maps[match.group(1) or match.group(2)] = file
    return maps


def described(file):
    repository, commit, path, size, digest = file
    return {"path": f"Surfaces/{path.split('/')[0]}/{path.rsplit('/', 1)[1]}", "sha256": digest, "bytes": size,
            "url": f"https://raw.githubusercontent.com/zuujis-cc0/{repository}/{commit}/{path}"}


def picture(file):
    with urllib.request.urlopen(described(file)["url"], timeout=120) as answer:
        data = answer.read()
    if hashlib.sha256(data).hexdigest() != file[4]:
        raise ValueError(f"{file[2]} is not the expected file")
    return numpy.asarray(Image.open(io.BytesIO(data)).convert("L"))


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


def draw_ceiling():
    """Four mineral fibre panels of 60 cm in a thin white grid, with pinholes and the odd water stain."""
    size, tile = 1024, 120.0
    cm = (numpy.arange(size) + 0.5) * tile / size
    x, y = numpy.meshgrid(cm, cm)
    inside = numpy.minimum(numpy.minimum(x % 60, 60 - x % 60), numpy.minimum(y % 60, 60 - y % 60))
    grid = numpy.clip((1.2 - inside) / 0.15 + 0.5, 0, 1)
    gap = numpy.exp(-((inside - 1.35) / 0.16) ** 2)
    random = numpy.random.default_rng(7)
    holes = numpy.zeros((size, size))
    for _ in range(9000):
        a, b, r = random.integers(0, size), random.integers(0, size), random.uniform(0.7, 2.2)
        reach = numpy.arange(-3, 4)
        dent = numpy.exp(-(reach[:, None] ** 2 + reach[None] ** 2 * random.uniform(0.4, 1.0)) / r ** 2)
        rows, columns = numpy.ix_((a + reach) % size, (b + reach) % size)
        holes[rows, columns] = numpy.maximum(holes[rows, columns], dent * random.uniform(0.4, 1.0))
    holes *= (1 - grid) * (inside > 1.6)
    grain = layered(size, 128, 3, 3) - 0.5
    height = -0.10 * holes - 0.35 * gap + 0.02 * grain * (1 - grid) + 0.15 * grid
    per_pixel = tile / size
    slope_x = (numpy.roll(height, -1, 1) - numpy.roll(height, 1, 1)) / (2 * per_pixel)
    slope_y = (numpy.roll(height, -1, 0) - numpy.roll(height, 1, 0)) / (2 * per_pixel)
    normal = numpy.stack([-slope_x, slope_y, numpy.ones_like(height)], -1)  # OpenGL: green points up in the picture
    normal /= numpy.linalg.norm(normal, axis=-1, keepdims=True)
    stain = numpy.clip(layered(size, 3, 60, 4) * 2.4 - 1.75, 0, 1)
    ring = numpy.exp(-((stain - 0.12) / 0.07) ** 2) * (1 - grid)
    shade = 0.80 + 0.05 * grain + 0.05 * grid - 0.35 * holes - 0.45 * gap
    colour = shade[..., None] * numpy.array([1.0, 0.985, 0.95])
    colour *= 1 - ring[..., None] * numpy.array([0.12, 0.2, 0.33]) - (stain * (1 - grid))[..., None] * numpy.array([0.05, 0.09, 0.16])
    srgb = numpy.clip(colour, 0, 1) ** (1 / 2.2)
    orm = numpy.stack([1 - 0.6 * gap - 0.5 * holes, 0.95 - 0.45 * grid, 0 * grid], -1)
    for name, data in (("CeilingPanels_Color", srgb), ("CeilingPanels_NormalGL", normal * 0.5 + 0.5), ("CeilingPanels_ORM", orm)):
        Image.fromarray((numpy.clip(data, 0, 1) * 255 + 0.5).astype("uint8")).save(BUILT / f"{name}.jpg", quality=93, subsampling=0)


def main(folder):
    BUILT.mkdir(parents=True, exist_ok=True)
    draw_wear()
    draw_ceiling()
    sets, entries = mirrors(folder), []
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
                rough = picture(maps["Roughness"])
                full = numpy.full_like(rough, 255)
                shade = picture(maps["AmbientOcclusion"]) if "AmbientOcclusion" in maps else full
                metal = picture(maps["Metalness"]) if "Metalness" in maps else full * 0
                Image.fromarray(numpy.stack([shade, rough, metal], -1)).save(BUILT / f"{source}_ORM.jpg", quality=88)
                files = {"color": described(maps["Color"]), "normal": described(maps["NormalGL"]), "orm": built(f"{source}_ORM.jpg")}
                entry.update(title=source, author="ambientCG (Lennart Demes)", source=f"https://ambientcg.com/view?id={source}",
                             changes="occlusion, roughness and metal packed into one picture")
        entry["materials"] = {"surface": {role: file["path"] for role, file in files.items()}}
        entry["look"] = choice.get("look", {})
        entry["files"] = list(files.values())
        entries.append(entry)
    (ROOT / "Assets" / "manifest").mkdir(exist_ok=True)
    (ROOT / "Assets" / "manifest" / "surfaces.json").write_text(json.dumps(entries, indent=1) + "\n", encoding="utf-8", newline="\n")
    unique = {file["path"]: file["bytes"] for entry in entries for file in entry["files"] if "url" in file}
    print(f"{len(entries)} surfaces, {sum(unique.values()) / 1e6:.0f} MB to download")


if __name__ == "__main__":
    main(sys.argv[1])
