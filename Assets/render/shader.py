"""Runs a material of Content/Python on the processor, without Unreal: the very graph and the very HLSL that the game gets.

    from shader import Loaded, Material
    wall = Material(Loaded("peak_surface"), "build", textures={"ColorMap": picture}, numbers={"TileCm": 200}, switches={"Cells": True})
    out = wall.run(points)       # arrays of base colour, roughness, normal and so on
    print(wall.reads, "texture samples")
    wall.hlsl()                  # the whole as one pixel shader, for a compiler that checks it: dxc -T ps_6_6 -E main

A stand-in for the module `unreal` records which nodes the Python makes and how it connects them. That is written out as C++, where clang's
vectors behave like those of HLSL, and compiled. Needs numpy, Pillow and clang++.
"""
import ctypes
import hashlib
import importlib
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import types
from concurrent.futures import ThreadPoolExecutor

import numpy
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUTPUTS = {"MP_BASE_COLOR": 3, "MP_NORMAL": 3, "MP_ROUGHNESS": 1, "MP_METALLIC": 1, "MP_SPECULAR": 1, "MP_AMBIENT_OCCLUSION": 1, "MP_EMISSIVE_COLOR": 3}
OTHERWISE = {"MP_SPECULAR": 0.5, "MP_AMBIENT_OCCLUSION": 1.0, "MP_ROUGHNESS": 0.5}
QUALITY = {"low": "Low", "medium": "Medium", "high": "High", "epic": "Epic"}
# What the vertex shader hands to each pixel, 21 numbers, and then what belongs to the whole block.
PIXEL = 11
BLOCK = 9 + 1 + 8

IN_CPP = """
#include <cmath>
#include <cstdint>
typedef float float2 __attribute__((ext_vector_type(2)));
typedef float float3 __attribute__((ext_vector_type(3)));
typedef float float4 __attribute__((ext_vector_type(4)));
typedef unsigned uint;
#define INLINE static inline __attribute__((always_inline))
INLINE float make1(float a) { return a; }
INLINE float2 make2(float a, float b) { return float2{a, b}; }
INLINE float2 make2(float2 a) { return a; }
INLINE float3 make3(float a, float b, float c) { return float3{a, b, c}; }
INLINE float3 make3(float2 a, float c) { return float3{a.x, a.y, c}; }
INLINE float3 make3(float a, float2 b) { return float3{a, b.x, b.y}; }
INLINE float3 make3(float3 a) { return a; }
INLINE float4 make4(float a, float b, float c, float d) { return float4{a, b, c, d}; }
INLINE float4 make4(float2 a, float c, float d) { return float4{a.x, a.y, c, d}; }
INLINE float4 make4(float2 a, float2 b) { return float4{a.x, a.y, b.x, b.y}; }
INLINE float4 make4(float a, float b, float2 c) { return float4{a, b, c.x, c.y}; }
INLINE float4 make4(float3 a, float d) { return float4{a.x, a.y, a.z, d}; }
INLINE float4 make4(float a, float3 b) { return float4{a, b.x, b.y, b.z}; }
INLINE float4 make4(float4 a) { return a; }
INLINE float floor(float a) { return floorf(a); }
INLINE float sin(float a) { return sinf(a); }
INLINE float cos(float a) { return cosf(a); }
INLINE float exp(float a) { return expf(a); }
INLINE float sqrt(float a) { return sqrtf(a); }
INLINE float round(float a) { return nearbyintf(a); }
INLINE float pow(float a, float b) { return powf(a, b); }
INLINE float fmod(float a, float b) { return fmodf(a, b); }
INLINE float abs(float a) { return fabsf(a); }
INLINE float sign(float a) { return a > 0 ? 1.f : a < 0 ? -1.f : 0.f; }
INLINE float min(float a, float b) { return a < b ? a : b; }
INLINE float max(float a, float b) { return a > b ? a : b; }
INLINE float step(float a, float b) { return b >= a ? 1.f : 0.f; }
INLINE float dot(float a, float b) { return a * b; }
#define EACH1(V, N, name) INLINE V name(V a) { V o; for (int i = 0; i < N; ++i) o[i] = name(a[i]); return o; }
#define EACH2(V, N, name) INLINE V name(V a, V b) { V o; for (int i = 0; i < N; ++i) o[i] = name(a[i], b[i]); return o; } INLINE V name(V a, float b) { return name(a, (V)b); } INLINE V name(float a, V b) { return name((V)a, b); }
#define VECTOR(V, N) EACH1(V, N, floor) EACH1(V, N, sin) EACH1(V, N, cos) EACH1(V, N, exp) EACH1(V, N, sqrt) EACH1(V, N, abs) EACH1(V, N, sign) EACH1(V, N, round) \\
    EACH2(V, N, min) EACH2(V, N, max) EACH2(V, N, step) EACH2(V, N, fmod) EACH2(V, N, pow) \\
    INLINE float dot(V a, V b) { float s = 0; for (int i = 0; i < N; ++i) s += a[i] * b[i]; return s; } INLINE float length(V a) { return sqrtf(dot(a, a)); } INLINE V normalize(V a) { return a / length(a); }
VECTOR(float2, 2) VECTOR(float3, 3) VECTOR(float4, 4)
template <class T> INLINE T frac(T a) { return a - floor(a); }
template <class T> INLINE T saturate(T a) { return min(max(a, 0.f), 1.f); }
template <class T, class A, class B> INLINE T clamp(T a, A low, B high) { return min(max(a, low), high); }
template <class T, class S> INLINE T lerp(T a, T b, S s) { return a + (b - a) * s; }
template <class T, class A, class B> INLINE T smoothstep(A low, B high, T x) { T t = saturate((x - low) / (high - low)); return t * t * (3.f - 2.f * t); }
INLINE float3 cross(float3 a, float3 b) { return a.yzx * b.zxy - a.zxy * b.yzx; }
struct SamplerState {};
struct Texture2D
{
    const uint8_t* data; const float* curve; int32_t width, height, levels, least;
    float4 texel(const uint8_t* at, int w, int h, int x, int y) const
    {
        const uint8_t* t = at + 4 * ((size_t)y * w + x);
        return float4{curve[t[0]], curve[t[1]], curve[t[2]], curve[256 + t[3]]};
    }
    float4 level(int which, float2 uv) const
    {
        const uint8_t* at = data; int w = width, h = height;
        for (int i = 0; i < which; ++i) { at += 4 * (size_t)w * h; w = w > 1 ? w / 2 : 1; h = h > 1 ? h / 2 : 1; }
        float x = (uv.x - floorf(uv.x)) * w - .5f, y = (uv.y - floorf(uv.y)) * h - .5f;
        float left = floorf(x), top = floorf(y), s = x - left, t = y - top;
        int x0 = ((int)left + w) % w, y0 = ((int)top + h) % h, x1 = (x0 + 1) % w, y1 = (y0 + 1) % h;
        return (texel(at, w, h, x0, y0) * (1 - s) + texel(at, w, h, x1, y0) * s) * (1 - t) + (texel(at, w, h, x0, y1) * (1 - s) + texel(at, w, h, x1, y1) * s) * t;
    }
    float4 smooth(float2 uv, float lod) const
    {
        lod = min(max(lod, 0.f), float(levels - 1));
        int low = (int)lod; float t = lod - low;
        float4 a = level(low, uv);
        return t > .01f && low + 1 < levels ? a * (1 - t) + level(low + 1, uv) * t : a;
    }
    // As a graphics card does it with 8 taps along the longer way across the pixel.
    float4 SampleGrad(SamplerState, float2 uv, float2 dx, float2 dy) const
    {
        float2 size = float2{(float)width, (float)height};
        float a = length(dx * size), b = length(dy * size), longer = max(max(a, b), 1e-6f), shorter = max(min(a, b), longer / 8.f);
        int taps = (int)min(8.f, ceilf(longer / shorter - .01f));
        float2 along = a > b ? dx : dy;
        float lod = log2f(shorter);
        float4 sum = float4{0, 0, 0, 0};
        for (int i = 0; i < taps; ++i) sum += smooth(uv + along * ((i + .5f) / taps - .5f), lod);
        return sum / (float)taps;
    }
};
#define float2(...) make2(__VA_ARGS__)
#define float3(...) make3(__VA_ARGS__)
#define float4(...) make4(__VA_ARGS__)
"""
UNPACK = "%s float4 UnpackNormalMap(float4 t) { float2 n = t.rg * 2.0f - 1.0f; return float4(n, sqrt(saturate(1.0f - dot(n, n))), 1.0f); }\n"
IN_HLSL = """
struct Given { float3 local : LOCAL; float3 normal : NORMAL; float3 eye : EYE; float depth : DEPTH; float random : RANDOM; float4 data0 : DATA0; float4 data1 : DATA1; nointerpolation float3 axis[3] : AXIS; };
"""


class Node:
    pins = ()

    def __init__(self):
        self.set, self.given = {}, {}

    def set_editor_property(self, name, value):
        self.set[name] = value


class Names:
    """An enumeration whose values are their own names."""
    def __getattr__(self, name):
        if name.startswith("__"):
            raise AttributeError(name)
        return name


PINS = {"QualitySwitch": ("Default", "Low", "High", "Medium", "Epic"), "StaticSwitchParameter": ("True", "False"), "AppendVector": ("A", "B"), "Multiply": ("A", "B"),
        "DDX": ("Value",), "DDY": ("Value",), "TextureSampleParameter2D": ("UVs",), "ComponentMask": ("Input",), "VertexInterpolator": ("VS",), "Transform": ("Input",)}


def stand_in():
    """The module `unreal`, as far as a material needs it."""
    unreal = types.ModuleType("unreal")
    outputs = {}

    def attribute(name):
        if name.startswith("__"):
            raise AttributeError(name)
        made = type(name, (Node,), {"kind": name[len("MaterialExpression"):]}) if name.startswith("MaterialExpression") or name == "CustomInput" else Names()
        setattr(unreal, name, made)
        return made

    def connect(source, output, target, name):
        pins = [pin.set["input_name"] for pin in target.set["inputs"]] if target.kind == "Custom" else PINS[target.kind]
        if name and name not in pins:
            return False
        target.given[name or pins[0]] = (source, output)
        return True
    unreal.__getattr__ = attribute
    unreal.is_editor = lambda: False
    unreal.LinearColor = lambda *values: values
    unreal.Paths = types.SimpleNamespace(project_dir=lambda: str(ROOT), convert_relative_path_to_full=lambda path: path)
    unreal.MaterialEditingLibrary = types.SimpleNamespace(
        create_material_expression=lambda material, kind, x, y: kind(), connect_material_expressions=connect,
        connect_material_property=lambda node, output, name: outputs.__setitem__(name, (node, output)) or True,
        get_material_expression_input_names=lambda node: list(PINS.get(node.kind, ())))
    unreal.PeakBake = types.SimpleNamespace(
        connect_coat=lambda node, output, rough: outputs.__setitem__("MP_CUSTOM_DATA1" if rough else "MP_CUSTOM_DATA0", (node, output)) or True)
    return unreal, outputs


class Loaded:
    """A module of Content/Python together with the importer whose Graph it draws with. `folder` may hold another version of both."""

    def __init__(self, name, folder=None):
        names = dict.fromkeys(("unreal", "peak_assets", "peak_shine", name))  # peak_assets asks peak_shine to connect the outputs
        kept = {each: sys.modules.pop(each, None) for each in names}
        unreal, self.outputs = stand_in()
        sys.modules["unreal"] = unreal
        paths = ([str(folder)] if folder else []) + [str(ROOT / "Content" / "Python"), str(ROOT / "Tools" / "assets")]
        before = list(sys.path)
        sys.path[:0] = paths
        try:
            self.assets, self.module = importlib.import_module("peak_assets"), importlib.import_module(name)
            self.shine = importlib.import_module("peak_shine")
        finally:
            sys.path[:] = before
            for each, value in kept.items():
                sys.modules.pop(each, None)
                if value is not None:
                    sys.modules[each] = value
        self.assets.plain_texture = lambda role: role
        # The importer asks peak_shine.py for this, which would be loaded with another stand-in by now.
        self.assets.Graph.out = lambda graph, source, name: self.outputs.__setitem__(name, source if isinstance(source, tuple) else (source, ""))

    def graph(self, function):
        """{output: (node, name)}"""
        self.outputs.clear()
        kept, sys.modules["peak_shine"] = sys.modules.get("peak_shine"), self.shine
        try:
            getattr(self.module, function)(self.assets.Graph(Node()))
        finally:
            del sys.modules["peak_shine"]
            if kept is not None:
                sys.modules["peak_shine"] = kept
        return dict(self.outputs)


class Writer:
    """Writes the part of a graph that one quality and one set of switches needs, as a list of lines."""

    def __init__(self, outputs, quality, switches, cpp):
        self.quality, self.switches, self.cpp = QUALITY[quality], switches, cpp
        self.functions, self.lines, self.done, self.numbers, self.textures = [], [], {}, {}, []
        self.reads = self.in_loops = 0
        self.results = {name: self.value(source, 0) for name, source in outputs.items() if name in OUTPUTS}

    def literal(self, value):
        return f"{float(value)!r}f"

    def value(self, source, at):
        """The name and the number of components of what a node gives. `at`: 0 this pixel, 1 the next to the right, 2 the one below."""
        node, output = source
        key = (id(node), output, at)
        if key not in self.done:
            text, size = getattr(self, node.kind)(node, output, at)
            if size and not re.fullmatch(r"\w+", text):
                name = f"v{len(self.done)}"
                self.lines.append(f"float{size if size > 1 else ''} {name} = {text};")
                text = name
            self.done[key] = (text, size)
        return self.done[key]

    def input(self, node, name, at):
        return self.value(node.given[name], at)

    def of(self, name, at):
        return f"px[{at}].{name}" if self.cpp else f"px.{name}"

    LocalPosition = lambda self, node, output, at: (self.of("local", at), 3)  # noqa: E731
    VertexNormalWS = lambda self, node, output, at: (self.of("normal", at), 3)  # noqa: E731
    CameraVectorWS = lambda self, node, output, at: (self.of("eye", at), 3)  # noqa: E731
    PixelDepth = lambda self, node, output, at: (self.of("depth", at), 1)  # noqa: E731
    PerInstanceRandom = lambda self, node, output, at: (self.of("random", at), 1)  # noqa: E731
    VertexInterpolator = lambda self, node, output, at: self.input(node, "VS", at)  # noqa: E731
    Constant = lambda self, node, output, at: (self.literal(node.set["r"]), 1)  # noqa: E731

    def Constant3Vector(self, node, output, at):
        return "float3(%s, %s, %s)" % tuple(map(self.literal, node.set["constant"][:3])), 3

    def Transform(self, node, output, at):
        axis = next(iter(node.given.values()))[0].set["constant"][:3].index(1.0)
        return self.of(f"axis[{axis}]", at), 3

    def data(self, index, at):
        return self.of(f"data{index // 4}.{'xyzw'[index % 4]}", at)

    def PerInstanceCustomData3Vector(self, node, output, at):
        return "float3(%s)" % ", ".join(self.data(node.set["data_index"] + i, at) for i in range(3)), 3

    def PerInstanceCustomData(self, node, output, at):
        return self.data(node.set["data_index"], at), 1

    def ScalarParameter(self, node, output, at):
        name = node.set["parameter_name"]
        self.numbers[name] = [node.set["default_value"]]
        return f"P_{name}", 1

    def VectorParameter(self, node, output, at):
        name = node.set["parameter_name"]
        self.numbers[name] = list(node.set["default_value"])
        return f"P_{name}", 4

    def Multiply(self, node, output, at):
        a, size = self.input(node, "A", at)
        b = self.input(node, "B", at)[0] if "B" in node.given else self.literal(node.set["const_b"])
        return f"{a} * {b}", size

    def AppendVector(self, node, output, at):
        (a, m), (b, n) = self.input(node, "A", at), self.input(node, "B", at)
        return f"float{m + n}({a}, {b})", m + n

    def ComponentMask(self, node, output, at):
        text, size = self.input(node, "Input", at)
        wanted = "".join(channel for channel in "rgba" if node.set.get(channel))
        assert max("rgba".index(channel) for channel in wanted) < size, f"a mask wants {wanted} of {size}"
        return (text if size == 1 else f"{text}.{wanted}"), len(wanted)

    def DDX(self, node, output, at):
        assert at == 0, "a derivative of a derivative"
        here, size = self.input(node, "Value", 0)
        return (f"{self.input(node, 'Value', 1)[0]} - {here}" if self.cpp else f"ddx({here})"), size

    def DDY(self, node, output, at):
        assert at == 0, "a derivative of a derivative"
        here, size = self.input(node, "Value", 0)
        return (f"{self.input(node, 'Value', 2)[0]} - {here}" if self.cpp else f"ddy({here})"), size

    def QualitySwitch(self, node, output, at):
        return self.input(node, self.quality if self.quality in node.given else "Default", at)

    def StaticSwitchParameter(self, node, output, at):
        return self.input(node, "True" if self.switches.get(node.set["parameter_name"], node.set["default_value"]) else "False", at)

    def map(self, node):
        name = node.set["parameter_name"]
        if name not in self.textures:
            self.textures.append(name)
        return name

    def TextureObjectParameter(self, node, output, at):
        return self.map(node), 0

    def TextureSampleParameter2D(self, node, output, at):
        name = self.map(node)
        uv = self.input(node, "UVs", at)[0]
        if self.cpp:
            step = f"{self.input(node, 'UVs', 1)[0]} - {self.input(node, 'UVs', 0)[0]}, {self.input(node, 'UVs', 2)[0]} - {self.input(node, 'UVs', 0)[0]}"
        else:
            step = f"ddx({uv}), ddy({uv})"
        self.reads += at == 0
        text = f"{name}.SampleGrad({name}Sampler, {uv}, {step})"
        if node.set["sampler_type"].endswith("NORMAL"):
            text = f"UnpackNormalMap({text})"
        channels = {"": "rgb", "RGB": "rgb", "RGBA": "rgba"}.get(output, output.lower())
        return f"{text}.{channels}", len(channels)

    def Custom(self, node, output, at):
        size = int(node.set["output_type"][-1])
        names = [pin.set["input_name"] for pin in node.set["inputs"]]
        values = [self.input(node, name, at) for name in names]
        parameters, arguments = [], []
        for name, (text, n) in zip(names, values):
            if n:
                parameters.append(f"float{n if n > 1 else ''} {name}")
                arguments.append(text)
            else:
                parameters += [f"Texture2D {name}", f"SamplerState {name}Sampler"]
                arguments += [text, f"{text}Sampler"]
        code = node.set["code"]
        code = re.sub(r"(?<![\w.])(\d+\.\d*(?:[eE][-+]?\d+)?|\.\d+)(?![\w.])", r"\1f", code) if self.cpp else code
        body = f"float{size if size > 1 else ''} NAME({', '.join(parameters)})\n{{\n{code}\n}}\n"
        if body not in self.functions:
            self.functions.append(body)
        if at == 0:
            loop = re.search(r"for \(int i = 1; i <= (\d+);.*", code, re.S)
            self.in_loops += int(loop.group(1)) * loop.group(0).count("SampleGrad(") if loop else 0
            self.reads += (code[:loop.start()] if loop else code).count("SampleGrad(")
        return f"n{self.functions.index(body)}({', '.join(arguments)})", size

    def bodies(self, before):
        return "".join(f"{before}{body.replace('NAME(', f'n{index}(', 1)}" for index, body in enumerate(self.functions))


class Picture:
    """A texture with its smaller copies, as the graphics card has it."""

    def __init__(self, image, role):
        image = image if isinstance(image, Image.Image) else Image.open(image)
        flat = numpy.asarray(image.convert("RGBA" if image.mode in ("RGBA", "LA", "P") else "RGB"))
        if flat.shape[2] == 3:
            flat = numpy.dstack([flat, numpy.full(flat.shape[:2], 255, "uint8")])
        flat = flat.copy()
        if role == "normal":  # Unreal wants green to point down, the files have it pointing up
            flat[..., 1] = 255 - flat[..., 1]
        steps = numpy.arange(256) / 255.0
        self.curve = numpy.concatenate([numpy.where(steps <= 0.04045, steps / 12.92, ((steps + 0.055) / 1.055) ** 2.4) if role == "color" else steps, steps]).astype("float32")
        self.height, self.width = flat.shape[:2]
        levels, now = [flat], self.curve[flat[..., :3]] if role == "color" else flat[..., :3] / 255.0
        now = numpy.dstack([now, flat[..., 3] / 255.0]).astype("float32")
        while min(now.shape[:2]) > 1:
            h, w = now.shape[0] // 2, now.shape[1] // 2
            now = now[:h * 2, :w * 2].reshape(h, 2, w, 2, 4).mean((1, 3))
            shown = now.copy()
            if role == "color":
                shown[..., :3] = numpy.where(now[..., :3] <= 0.0031308, now[..., :3] * 12.92, 1.055 * numpy.maximum(now[..., :3], 1e-9) ** (1 / 2.4) - 0.055)
            levels.append((numpy.clip(shown, 0, 1) * 255 + 0.5).astype("uint8"))
        self.levels = len(levels)
        self.data = numpy.concatenate([level.reshape(-1) for level in levels])
        self.mean = [float(value) for value in now.reshape(-1, 4).mean(0)]


def stored(file, role):
    """Picture(file, role), which takes a fifth of a second, out of a folder that all previews share. A change of the file makes a new one."""
    file = pathlib.Path(file).resolve()
    about = file.stat()
    name = hashlib.sha256(f"{file} {role} {about.st_size} {about.st_mtime_ns}".encode()).hexdigest()[:24]
    kept = pathlib.Path(os.environ.get("PEAK_PREVIEW_CACHE") or pathlib.Path(tempfile.gettempdir()) / "peak_preview") / "pictures" / f"{name}.npz"
    if not kept.exists():
        made = Picture(file, role)
        kept.parent.mkdir(parents=True, exist_ok=True)
        partial = kept.with_name(f"{name}_{os.getpid()}.npz")
        numpy.savez(partial, data=made.data, curve=made.curve, size=[made.height, made.width, made.levels], mean=made.mean)
        partial.replace(kept)
        return made
    made = Picture.__new__(Picture)
    with numpy.load(kept) as found:
        made.data, made.curve = found["data"], found["curve"]
        made.height, made.width, made.levels = (int(value) for value in found["size"])
        made.mean = [float(value) for value in found["mean"]]
    return made


class CTexture(ctypes.Structure):
    _fields_ = [("data", ctypes.c_void_p), ("curve", ctypes.c_void_p), ("width", ctypes.c_int32), ("height", ctypes.c_int32), ("levels", ctypes.c_int32), ("least", ctypes.c_int32)]


class Material:
    def __init__(self, loaded, function, textures=None, numbers=None, switches=None, quality="epic"):
        self.outputs = loaded.graph(function)
        self.quality, self.switches = quality, switches or {}
        writer = Writer(self.outputs, quality, self.switches, True)
        self.reads, self.in_loops, self.names, self.results = writer.reads, writer.in_loops, writer.textures, writer.results
        absent = [name for name in self.names if name not in (textures or {})]
        if absent:
            raise ValueError(f"no picture for {', '.join(absent)}")
        self.pictures = [textures[name] for name in self.names]
        values, at, declared = [], 0, []
        for name, default in writer.numbers.items():
            given = (numbers or {}).get(name, default)
            given = list(given) if isinstance(given, (list, tuple)) else [given]
            given = (given + [1.0] * 4)[:len(default)]
            declared.append(f"const float{len(given) if len(given) > 1 else ''} P_{name} = " + (f"float4(numbers[{at}], numbers[{at + 1}], numbers[{at + 2}], numbers[{at + 3}]);" if len(given) > 1 else f"numbers[{at}];"))
            values += given
            at += len(given)
        self.values = numpy.array(values or [0.0], "float32")
        declared += [f"const Texture2D& {name} = textures[{index}]; SamplerState {name}Sampler;" for index, name in enumerate(self.names)]
        out, results = 0, []
        for name, size in OUTPUTS.items():
            if name in self.results:
                text = self.results[name][0]
                results += [f"out[{out + i}] = {text}{'.' + 'xyz'[i] if size > 1 else ''};" for i in range(size)]
            else:
                results += [f"out[{out + i}] = {OTHERWISE.get(name, 0.0)}f;" for i in range(size)]
            out += size
        lines = "\n        ".join(writer.lines + results)
        text = IN_CPP + UNPACK % "INLINE" + writer.bodies("INLINE ") + f"""
struct Px {{ float3 local, normal, eye; float depth, random; float4 data0, data1; float3 axis[3]; }};
extern "C" void run(long count, const float* given, const float* block, long step, const float* numbers, const Texture2D* textures, float* out)
{{
    {chr(10).join(declared)}
    #define V(p) float3{{(p)[0], (p)[1], (p)[2]}}
    for (long i = 0; i < count; ++i, given += {3 * PIXEL}, block += step, out += {sum(OUTPUTS.values())})
    {{
        Px px[3];
        for (int k = 0; k < 3; ++k)
        {{
            const float* g = given + {PIXEL} * k;
            px[k].local = V(g); px[k].normal = V(g + 3); px[k].eye = V(g + 6); px[k].depth = g[9]; px[k].random = block[9];
            for (int j = 0; j < 4; ++j) {{ px[k].data0[j] = block[10 + j]; px[k].data1[j] = block[14 + j]; }}
            for (int j = 0; j < 3; ++j) px[k].axis[j] = V(block + 3 * j);
        }}
        {lines}
    }}
}}
"""
        place = pathlib.Path(tempfile.gettempdir()) / "peak_shader"
        place.mkdir(exist_ok=True)
        library = place / f"{hashlib.sha256(text.encode()).hexdigest()[:20]}.so"
        if not library.exists():
            source = library.with_suffix(".cpp")
            source.write_text(text)
            made = subprocess.run(["clang++", "-std=c++17", "-O2", "-march=native", "-ffast-math", "-fno-math-errno", "-fPIC", "-shared", "-w", "-o", str(library), str(source)],
                                  capture_output=True, text=True)
            if made.returncode:
                raise RuntimeError(made.stderr[:4000])
        self.library = ctypes.CDLL(str(library))
        self.library.run.argtypes = [ctypes.c_long, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_long] + [ctypes.c_void_p] * 3
        self.c_textures = (CTexture * max(len(self.pictures), 1))(*[
            CTexture(p.data.ctypes.data, p.curve.ctypes.data, p.width, p.height, p.levels, 0) for p in self.pictures])

    def run(self, local, normal, eye, depth, axes, random=0.5, data=(4095.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0), threads=2):
        """local, eye: (count, 3, 3) and depth: (count, 3) for the pixel and its neighbours to the right and below. normal, axes, random and data belong
        to the block. When axes has one more dimension, all four come with a row for each point, and normal as (count, 1, 3)."""
        count = len(local)
        given = numpy.empty((count, 3, PIXEL), "float32")
        given[..., 0:3], given[..., 3:6], given[..., 6:9], given[..., 9] = local, normal, eye, depth
        given[..., 10] = 0
        many = numpy.ndim(axes) == 3
        block = numpy.column_stack([numpy.reshape(axes, (count, 9)), random, data]).astype("float32") if many else numpy.array([*numpy.asarray(axes, float).reshape(-1), random, *data], "float32")
        out = numpy.empty((count, sum(OUTPUTS.values())), "float32")

        def part(first):
            last = min(first + 20000, count)
            self.library.run(last - first, given[first:].ctypes.data, (block[first:] if many else block).ctypes.data, BLOCK if many else 0, self.values.ctypes.data, ctypes.addressof(self.c_textures), out[first:].ctypes.data)
        with ThreadPoolExecutor(threads) as pool:
            list(pool.map(part, range(0, count, 20000)))
        answer, at = {}, 0
        for name, size in OUTPUTS.items():
            answer[name] = out[:, at:at + size]
            at += size
        return answer

    def hlsl(self):
        writer = Writer(self.outputs, self.quality, self.switches, False)
        lines = [f"float{len(value) if len(value) > 1 else ''} P_{name};" for name, value in writer.numbers.items()]
        text = IN_HLSL + "cbuffer Numbers { " + " ".join(lines) + " }\n"
        text += "".join(f"Texture2D {name}; SamplerState {name}Sampler;\n" for name in writer.textures) + UNPACK % "" + writer.bodies("")
        results = writer.results
        normal, colour = results.get("MP_NORMAL", ("float3(0, 0, 1)", 3))[0], results.get("MP_BASE_COLOR", ("float3(0, 0, 0)", 3))[0]
        rest = ", ".join(results.get(name, ("0.5", 1))[0] for name in ("MP_ROUGHNESS", "MP_METALLIC", "MP_AMBIENT_OCCLUSION", "MP_SPECULAR"))
        return text + "void main(Given px, out float4 a : SV_Target0, out float4 b : SV_Target1, out float4 c : SV_Target2)\n{\n    " + "\n    ".join(writer.lines) + \
            f"\n    a = float4({colour}, 1); b = float4({normal}, 1); c = float4({rest});\n}}\n"


KEPT = {}


def surface(entry, loaded, quality="epic", numbers=None):
    """The material that the importer makes of an entry of surfaces.json."""
    module, given = loaded.module, entry["materials"]["surface"]
    files = {file["path"]: ROOT / "Assets" / ("Downloaded" if "url" in file else "Built") / file["path"] for file in entry["files"]}
    named = getattr(module, "PICTURES", {"color": ("ColorMap", "color"), "normal": ("NormalMap", "normal"), "orm": ("OrmMap", "orm")})
    textures = {}
    for role, (name, kind) in named.items():
        key = str(files[given[role]]) if role in given else kind
        if (key, kind) not in KEPT:
            grey = {"color": (255, 255, 255), "normal": (128, 128, 255), "orm": (255, 255, 255), "mask": (255, 255, 255)}[kind]
            KEPT[key, kind] = stored(key, kind) if role in given else Picture(Image.new("RGB", (4, 4), grey), kind)
        textures[name] = KEPT[key, kind]
    if "wear" not in KEPT:
        KEPT["wear"] = Picture(ROOT / "Assets" / "Built" / "Surfaces" / "Wear.png", "mask")
    textures["WearMap"] = KEPT["wear"]
    scalars, vectors = module.parameters(entry)
    street = "street" in given
    return Material(loaded, "build_street" if street else "build", textures, {**scalars, **vectors, **(numbers or {})},
                    module.switches(entry) if hasattr(module, "switches") else {}, quality)
