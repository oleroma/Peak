"""Builds the framed pictures on the walls from paintings that the Metropolitan Museum of Art gives away (CC0).

    python Tools/assets/build_pictures.py [--out FOLDER] [names]

Needs what build_props.py needs. A picture is a frame with a print behind a mat, as large as the generated one that it
takes the place of (PictureFrame in PropModels.h). The photographs come from the museum's public store at Google and are
checked. Results go where those of build_props.py go, with their entries in Assets/manifest/props.json.
"""
import argparse
import hashlib
import json
import pathlib
import sys
import urllib.request

import bpy
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import build_props

ROOT = HERE.parents[1]
CACHE = build_props.CACHE / "met"
# Half the width and height, the strip and depth of its frame, the mat, in cm.
WIDE, TALL, SMALL = (35, 25, 2.2, 2.4, 4.0), (35, 50, 1.6, 2.6, 6.0), (15, 20, 1.3, 1.9, 2.6)
OAK, WALNUT, BLACK = "oak", "walnut", "black"
# Number at the museum, size, frame, how far the crop moves from the middle (-1 to 1), title, painter. The sums of the photographs are in pictures_sums.json.
PICTURES = {
    "PictureOxbow": (10497, WIDE, WALNUT, 0, "View from Mount Holyoke (The Oxbow)", "Thomas Cole"),
    "PictureNortheaster": (11130, WIDE, BLACK, 0, "Northeaster", "Winslow Homer"),
    "PictureVenice": (437853, WIDE, OAK, 0, "Venice, from the Porch of Madonna della Salute", "Joseph Mallord William Turner"),
    "PictureEjiri": (55735, WIDE, BLACK, 0, "Ejiri in Suruga Province", "Katsushika Hokusai"),
    "PictureMatterhorn": (10158, TALL, BLACK, 0, "Sunrise on the Matterhorn", "Albert Bierstadt"),
    "PictureRouen": (437124, TALL, OAK, 0, "Rouen Cathedral: The Portal (Sunlight)", "Claude Monet"),
    "PictureCypresses": (437980, TALL, BLACK, -.3, "Cypresses", "Vincent van Gogh"),
    "PictureSunflowers": (437112, TALL, WALNUT, 0, "Bouquet of Sunflowers", "Claude Monet"),
    "PictureWaterLilies": (437127, SMALL, BLACK, 0, "Bridge over a Pond of Water Lilies", "Claude Monet"),
    "PictureChrysanthemums": (438012, SMALL, WALNUT, 0, "Bouquet of Chrysanthemums", "Auguste Renoir"),
    "PictureIrises": (436528, SMALL, OAK, .1, "Irises", "Vincent van Gogh"),
    "PictureHarvesters": (435809, SMALL, BLACK, .6, "The Harvesters", "Pieter Bruegel the Elder"),
}
SUMS = json.loads((HERE / "pictures_sums.json").read_text(encoding="utf-8")) if (HERE / "pictures_sums.json").exists() else {}


def painting(number):
    path = CACHE / f"{number}.jpg"
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        with urllib.request.urlopen(f"https://storage.googleapis.com/gcs-public-data--met/{number}/0.jpg", timeout=60) as answer:
            path.write_bytes(answer.read())
    found = hashlib.sha256(path.read_bytes()).hexdigest()
    if SUMS.setdefault(str(number), found) != found:
        raise SystemExit(f"{path} is not the photograph we chose")
    return Image.open(path).convert("RGB")


def sheet(number, size, wood, move, pixels):
    """The print with its mat in the upper part, wood for the frame in the lowest sixteenth."""
    w, h, strip, _, mat = size
    out = Image.new("RGB", (pixels, pixels))
    high = pixels * 15 // 16
    k = pixels / (2 * (w - strip)), high / (2 * (h - strip))  # dots per cm; not the same both ways
    paper = Image.new("RGB", (pixels, high), (226, 221, 209))
    hole = (2 * (w - strip - mat), 2 * (h - strip - mat))
    art = painting(number)
    border = round(min(art.size) * .025)  # the edge of the canvas
    art = art.crop((border, border, art.width - border, art.height - border))
    ratio = hole[0] / hole[1]
    if art.width / art.height > ratio:
        wide = art.height * ratio
        left = (art.width - wide) * (1 + move) / 2
        art = art.crop((round(left), 0, round(left + wide), art.height))
    else:
        tall = art.width / ratio
        top = (art.height - tall) * (1 + move) / 2
        art = art.crop((0, round(top), art.width, round(top + tall)))
    box = (round(mat * k[0]), round(mat * k[1]), round((mat + hole[0]) * k[0]), round((mat + hole[1]) * k[1]))
    edge = max(1, round(.35 * k[0]))
    ImageDraw.Draw(paper).rectangle((box[0] - edge, box[1] - edge, box[2] + edge, box[3] + edge), fill=(196, 190, 176))  # the cut of the mat
    paper.paste(art.resize((box[2] - box[0], box[3] - box[1]), Image.LANCZOS), box[:2])
    # The frame throws a shadow on what lies behind it.
    shade = Image.new("L", paper.size, 120)
    rim = round(1.1 * k[0])
    ImageDraw.Draw(shade).rectangle((rim, round(rim * 1.6), pixels - rim, high - rim // 2), fill=255)
    shade = shade.filter(ImageFilter.GaussianBlur(rim * .6))
    out.paste(Image.composite(paper, Image.new("RGB", paper.size, (60, 56, 50)), shade), (0, 0))
    grain = Image.open(next(build_props.source(build_props.WOODS["walnut" if wood == BLACK else wood]).rglob("*diff*"))).convert("RGB")
    grain = grain.rotate(90, expand=True)  # the grain runs along the strip
    grain = grain.resize((pixels, pixels)).crop((0, 0, pixels, pixels - high))
    if wood == BLACK:
        grain = grain.convert("L").point(lambda v: 12 + v // 9).convert("RGB")
    out.paste(grain, (0, high))
    rough = Image.new("RGB", (64, 64), (255, 150, 0))
    ImageDraw.Draw(rough).rectangle((0, 60, 64, 64), fill=(255, 95 if wood == BLACK else 120, 0))
    return out, rough


def frame(name, size):
    """Faces out of the wall along layout y, which is Blender's -y. The part that nobody sees behind it is left out."""
    w, h, strip, thick, _ = size
    points, faces, uv = [], [], []

    def face(corners, at):
        faces.append(tuple(range(len(points), len(points) + len(corners))))
        points.extend((x / 100, -y / 100, z / 100) for x, y, z in corners)
        uv.extend(at)

    iw, ih = w - strip, h - strip
    face([(-iw, .8, -ih), (iw, .8, -ih), (iw, .8, ih), (-iw, .8, ih)], [(0, 1 / 16), (1, 1 / 16), (1, 1), (0, 1)])
    # Across a strip: up the outside, a rounded edge, the flat, down to the print
    round_, step = .35, strip * .25
    profile = [(0, 0), (0, thick - round_), (round_, thick), (strip - step, thick), (strip - .2, thick - .7), (strip, .8)]
    corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    length = np.cumsum([0] + [np.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(profile, profile[1:])])
    for i, (a, b) in enumerate(zip(corners, corners[1:] + corners[:1])):
        run = 2 * (w if i % 2 == 0 else h) / 110
        for (d0, y0), (d1, y1), l0, l1 in zip(profile, profile[1:], length, length[1:]):
            at = lambda c, d, y: (c[0] * (w - d), y, c[1] * (h - d))
            v0, v1 = (.004 + .054 * l / length[-1] for l in (l0, l1))
            shift = .07 * i
            face([at(a, d0, y0), at(b, d0, y0), at(b, d1, y1), at(a, d1, y1)], [(shift, v0), (shift + run, v0), (shift + run, v1), (shift, v1)])
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    layer = mesh.uv_layers.new(name="UVMap")
    for loop in mesh.loops:
        layer.data[loop.index].uv = uv[loop.vertex_index]
    ob = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(ob)
    mesh.materials.append(bpy.data.materials.new(name))
    return ob


def build(name, folder):
    number, size, wood, move, title, painter = PICTURES[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ob = frame(name, size)
    ob.data.validate()
    pixels = 512 if size is SMALL else 1024
    colour, rough = sheet(number, size, wood, move, pixels)
    folder.mkdir(parents=True, exist_ok=True)
    colour.save(folder / "color.jpg", quality=88)
    rough.save(folder / "orm.jpg", quality=90)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(folder / f"{name}.glb"), export_format="GLB", use_selection=True, export_image_format="NONE", export_yup=True,
                              export_animations=False, export_normals=True, export_tangents=False, export_skins=False, export_morph=False)
    files = [folder / f"{name}.glb", folder / "color.jpg", folder / "orm.jpg"]
    at = lambda f: f"Props/{name}/{f.name}"
    w, h, _, thick, _ = size
    ob.data.calc_loop_triangles()
    return {"id": f"Props/{name}", "kind": "static_mesh", "title": title, "author": f"{painter}, photograph by the Metropolitan Museum of Art", "licence": "CC0-1.0",
            "source": f"https://www.metmuseum.org/art/collection/search/{number}", "changes": "Cropped, made smaller, put into a frame and mat of ours with a CC0 wood texture from polyhaven.com.",
            "files": [{"path": at(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in files], "main": at(files[0]),
            "materials": {name: {"color": at(files[1]), "orm": at(files[2])}}, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0, 0, 0]},
            "lods": [1.0], "max_texture": pixels, "triangles": len(ob.data.loop_triangles), "box_cm": [[-w, 0, -h], [w, thick, h]]}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("names", nargs="*")
    parser.add_argument("--out", type=pathlib.Path, default=None, help="a trial: writes no manifest")
    options = parser.parse_args()
    entries = {f"Props/{n}": build(n, (options.out or ROOT / "Assets" / "Built" / "Props") / n) for n in options.names or PICTURES}
    (HERE / "pictures_sums.json").write_text(json.dumps(SUMS, indent=1, sort_keys=True) + "\n", encoding="utf-8")
    if not options.out:
        known = {e["id"]: e for e in json.loads(build_props.MANIFEST.read_text(encoding="utf-8"))}
        build_props.MANIFEST.write_text(json.dumps(list({**known, **entries}.values()), indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
