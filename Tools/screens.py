"""Paints the screens of Core/Screens.h without the engine, over pictures of the game.

python Tools/screens.py <peak_screen_tests> <folder with Roboto as Regular.ttf, Light.ttf, Bold.ttf> <out> [name=picture ...]
"""
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

program, fonts, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
behind = dict(pair.split("=", 1) for pair in sys.argv[4:])
out.mkdir(parents=True, exist_ok=True)
FACES = ["Regular", "Light", "Bold"]
cache = {}


def font(face, pixels):
    """The engine measures a line of Roboto as about 1.17 times its size, and Size is the height of a line."""
    key = (face, round(pixels / 1.172, 1))
    if key not in cache:
        cache[key] = ImageFont.truetype(str(fonts / f"{FACES[face]}.ttf"), key[1])
    return cache[key]


def srgb(v):
    v = max(0.0, min(1.0, v))
    return round(255 * (12.92 * v if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055))


for high, wide in ((720, 1280), (1080, 1920)):
    data, widths = out / "screens.json", out / "widths.txt"
    widths.write_text("")
    for _ in range(2):  # the first round only asks how wide the words are, the second may ask for wrapped lines
        subprocess.run([program, "--draw", str(data), str(1080 * wide / high), str(widths)], check=True)
        lines = [line.split("\t", 1)[1] for line in widths.read_text().splitlines()]
        widths.write_text("".join(f"{font(int(k[0]), 100).getlength(k[1:]) / 100}\t{k}\n" for k in lines))
    subprocess.run([program, "--draw", str(data), str(1080 * wide / high), str(widths)], check=True)
    unit = high / 1080
    for name, marks in json.loads(data.read_text()).items():
        picture = behind.get(name.rsplit("_", 1)[0])
        base = Image.open(picture).convert("RGB").resize((wide, high)) if picture else Image.new("RGB", (wide, high), (60, 58, 54))
        base = base.convert("RGBA")
        for x, y, w, h, r, g, b, a, words, size, face, turn in marks:
            ink = (srgb(r), srgb(g), srgb(b), round(255 * min(a, 1.0)))
            if words:
                left, top = round(x * unit), round(y * unit)
                layer = Image.new("RGBA", (int(w * unit) + 12, int(size * unit * 1.4) + 8), (*ink[:3], 0))
                pen = ImageDraw.Draw(layer)
                pen.text((3, 1), words, font=font(face, size * unit), fill=(0, 0, 0, round(ink[3] * 0.6)))
                shadow = layer
                layer = Image.new("RGBA", shadow.size, (*ink[:3], 0))
                ImageDraw.Draw(layer).text((2, 0), words, font=font(face, size * unit), fill=ink)
                for part in (shadow, layer):
                    if turn:
                        whole = Image.new("RGBA", base.size, (*ink[:3], 0))
                        whole.paste(part, (max(left - 2, 0), max(top, 0)))
                        middle = ((x + w / 2) * unit, (y + size / 2) * unit)
                        base.alpha_composite(whole.rotate(-turn, Image.Resampling.BICUBIC, center=middle))
                    else:
                        base.alpha_composite(part, (max(left - 2, 0), max(top, 0)))
            else:
                x0, y0 = round(x * unit), round(y * unit)
                x1, y1 = max(x0 + 1, round((x + w) * unit)), max(y0 + 1, round((y + h) * unit))
                x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, wide), min(y1, high)
                if x1 > x0 and y1 > y0:
                    base.alpha_composite(Image.new("RGBA", (x1 - x0, y1 - y0), ink), (x0, y0))
        base.convert("RGB").save(out / f"{name}_{high}.jpg", quality=90)
    data.unlink()
    widths.unlink()
