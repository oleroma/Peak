"""Pictures of the far city and the night sky without Unreal.

    python3 Tools/preview/skyline/view.py out.jpg --eye 3690 0 10605 --yaw 0            from the top floor of Birch
    python3 Tools/preview/skyline/view.py --ambient                                    how bright the sky is that the sky light sees
    python3 Tools/preview/skyline/view.py --light sky.npy --size 4096 2048             the light of everything around the eye, in cd/m2

It cuts the shader code out of Content/Python/peak_skyline.py and compiles it for the processor (hlsl.h), so the picture follows
from the formulas of the game. Needs clang++, numpy and pillow.
"""
import argparse
import pathlib
import re
import subprocess
import sys
import types

import numpy as np
from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]


class Anything(types.ModuleType):
    def __getattr__(self, name):
        if name.startswith("__"):
            raise AttributeError(name)
        return Anything(name)

    def __call__(self, *_, **__):
        return Anything("answer")


def shader_module():
    unreal = Anything("unreal")
    unreal.is_editor = lambda: False
    sys.modules["unreal"] = unreal
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(ROOT / "Content" / "Python"))
    import peak_skyline
    return peak_skyline


def write_if_new(path, text):
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def floats(code):
    """Numbers are float in HLSL and double here."""
    return re.sub(r"(?<![\w.])(\d+\.\d*(?:[eE][-+]?\d+)?)(?![\w.])", r"\1f", code)


def shaders(module):
    """The functions of the materials, with the inputs that the material nodes give them."""
    common = "    const float4 Air = AirNumbers;\n"
    groups = "".join(f"    const float4 {name}{n} = {name}[{n}];\n" for name in ("GlowX", "GlowY", "GlowK", "GlowS", "FireX", "FireY", "FireS") for n in range(3))
    numbers = "".join(f"    const float {name} = {value};\n" for name, value in module.SKY_NUMBERS.items())
    return (floats(
        f"namespace air\n{{\n{module.AIR}\n}}\n"
            "float3 City(PixelParameters Parameters, float3 Inside, float3 AxisX, float3 AxisY, float3 AxisZ, float3 Facing, float3 Place, float3 Dx, float3 Dy, "
            f"float4 Data, float4 Data1, float Clock)\n{{\n{common}    const float Rooms = Option(\"rooms\", 1);\n{module.CITY}\n}}\n"
            "float3 M_NightSky(PixelParameters Parameters, float EyeHeight, float3 Dx, float3 Dy, float Clock)\n"
            f"{{\n{common}{groups}{numbers}    const float3 Burst = float3(1.0, 0.0, Option(\"flash\", 0));\n    const float Fogged = 1.0;\n{module.SKY}\n}}\n"
            "float4 M_Column(PixelParameters Parameters, float2 Card, float Clock, float Heat, float Seed, float Lean, float Tall)\n"
            f"{{\n    const float Flash = float(Option(\"flash\", 0));\n{module.COLUMN}\n}}\n"))


def prepare(build):
    build.mkdir(parents=True, exist_ok=True)
    module = shader_module()
    write_if_new(build / "shaders.inc", shaders(module))
    for name, (_, srgb) in module.TEXTURES.items():
        source, target = module.PICTURES / f"{name}.png", build / f"{name}.bin"
        if not target.exists() or target.stat().st_mtime < source.stat().st_mtime:
            picture = np.asarray(Image.open(source).convert("RGBA"))
            target.write_bytes(np.array([picture.shape[1], picture.shape[0], int(srgb)], np.int32).tobytes() + picture.tobytes())
    program = build / "skyline_view"
    sources = [HERE / "skyline_view.cpp", HERE / "hlsl.h", build / "shaders.inc", *(ROOT / "Source/Peak/Core").glob("*.h")]
    if not program.exists() or program.stat().st_mtime < max(source.stat().st_mtime for source in sources):
        subprocess.run(["clang++", "-std=c++20", "-O2", "-march=native", "-ffast-math", "-fno-finite-math-only", "-w", f"-I{build}", f"-I{HERE}", f"-I{ROOT / 'Source/Peak/Core'}",
                        str(HERE / "skyline_view.cpp"), "-o", str(program), "-pthread"], check=True)
    return program


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", nargs="?")
    parser.add_argument("--eye", nargs=3, type=float, default=(3690, 0, 10605))
    parser.add_argument("--yaw", type=float, default=0)
    parser.add_argument("--pitch", type=float, default=0)
    parser.add_argument("--fov", type=float, default=90)
    parser.add_argument("--size", nargs=2, type=int, default=(640, 360))
    parser.add_argument("--samples", type=int, default=4)
    parser.add_argument("--time", type=float, default=30)
    parser.add_argument("--ambient", action="store_true")
    parser.add_argument("--light", type=pathlib.Path, help="write what lies around the plan as light instead, laid out as Blender wants a sky")
    parser.add_argument("--build", type=pathlib.Path, default=pathlib.Path("/tmp/peak_skyline"))
    parser.add_argument("options", nargs="*", help="name=value: hour=0..1, ev, arena=0, corner=1 for the ground plan to come, after=0, mains=0, flash=1")
    given = parser.parse_args()
    if given.out and "=" in given.out:
        given.options.insert(0, given.out)
        given.out = None
    program = prepare(given.build)
    raw = given.light.with_suffix(".raw") if given.light else given.build / f"picture_{given.out and pathlib.Path(given.out).stem}.raw"
    options = [*given.options, *(["ambient_only=1", "arena=0"] if given.ambient else []), *(["around=1", "arena=0"] if given.light else [])]
    subprocess.run(["nice", "-n", "10", str(program), str(given.build), str(raw), str(given.size[0]), str(given.size[1]), str(given.samples), str(given.time), str(given.fov),
                    *(str(v) for v in given.eye), str(given.yaw), str(given.pitch), *options], check=True)
    if given.ambient:
        return
    picture = np.fromfile(raw, np.float32).reshape(given.size[1], given.size[0], 3)
    raw.unlink()
    if given.light:
        np.save(given.light, picture)
        return
    Image.fromarray((np.clip(picture, 0, 1) * 255 + 0.5).astype(np.uint8)).save(given.out, quality=93)


if __name__ == "__main__":
    main()
