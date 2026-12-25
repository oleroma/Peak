"""Runs the shader code of Content/Python/peak_shine.py and peak_stuff.py without Unreal: on arrays of numbers through hlsl.h, and, to find
mistakes, through DXC, the compiler that Unreal uses (python shaders.py path/to/dxc)."""
import ctypes
import functools
import hashlib
import pathlib
import re
import subprocess
import sys
import tempfile
import types

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
TYPES = {1: "float", 2: "float2", 3: "float3", 4: "float4"}


def module():
    """The module that only Unreal can really import. It knows the shaders of both."""
    sys.modules.setdefault("unreal", types.ModuleType("unreal"))
    folder = str(HERE.parents[1] / "Content" / "Python")
    if folder not in sys.path:
        sys.path.insert(0, folder)
    sys.dont_write_bytecode = True
    import importlib
    return importlib.import_module("peak_shine")


def shaders():
    return module().SHADERS


def cpp(name):
    code, inputs, outputs = shaders()[name]
    code = re.sub(r"\[(branch|loop|flatten|unroll)[^\]]*\]", "", code)
    lines = ['#include "hlsl.h"', "namespace hlsl {", "static void run(" + ", ".join(
        [f"const {TYPES[n]}& {key}" if n else f"const Texture2D& {key}, const SamplerState& {key}Sampler" for key, n in inputs.items()]
        + [f"{TYPES[n]}& {key}" for key, n in outputs.items()]) + ")\n{", code, "}", "}", 'extern "C" void shade(long count, const float** in, const int* step, const hlsl::Texture2D* pictures, float** out)\n{',
        "using namespace hlsl;\nstatic const SamplerState plain;\n#pragma omp parallel for schedule(dynamic, 4096) num_threads(2)\nfor (long i = 0; i < count; ++i)\n{"]
    words, slot, picture = [], 0, 0
    for key, n in inputs.items():
        if n:
            parts = ", ".join(f"in[{slot}][i * step[{slot}] + {c}]" for c in range(n))
            words.append(f"{TYPES[n]}({parts})" if n > 1 else parts)
            slot += 1
        else:
            words.append(f"pictures[{picture}], plain")
            picture += 1
    for at, (key, n) in enumerate(outputs.items()):
        lines.append(f"{TYPES[n]} o{at}{{}};" if n > 1 else f"float o{at} = 0;")
        words.append(f"o{at}")
    lines.append(f"run({', '.join(words)});")
    for at, n in enumerate(outputs.values()):
        lines += [f"out[{at}][i * {n} + {c}] = o{at}{'.' + 'xyzw'[c] if n > 1 else ''};" for c in range(n)]
    return "\n".join(lines + ["}", "}"])


class Picture(ctypes.Structure):
    _fields_ = [("data", ctypes.c_void_p), ("wide", ctypes.c_int), ("high", ctypes.c_int), ("levels", ctypes.c_int), ("wrap", ctypes.c_bool)]


@functools.lru_cache(None)
def picture(name):
    """A picture with its smaller levels, linear."""
    from PIL import Image
    path, _, role, _ = module().description(name)
    data = np.asarray(Image.open(path).convert("RGBA"), np.float32) / 255
    if role == "normal":  # ours are in the OpenGL form, and Unreal turns them round
        data[..., 1] = 1.0 - data[..., 1]
    if role == "color":
        rgb = data[..., :3]
        data = np.concatenate([np.where(rgb <= .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4), data[..., 3:]], -1)
    levels = [data]
    while min(levels[-1].shape[:2]) > 1:
        d = levels[-1]
        levels.append((d[0::2, 0::2] + d[1::2, 0::2] + d[0::2, 1::2] + d[1::2, 1::2]) / 4)
    store = np.concatenate([level.reshape(-1) for level in levels]).astype(np.float32)
    result = Picture(store.ctypes.data, data.shape[1], data.shape[0], len(levels), name not in ("Rooms", "Screens"))
    result.store = store
    return result


class Shader:
    built = {}

    def __init__(self, name):
        self.name = name
        _, self.inputs, self.outputs = shaders()[name]
        text = cpp(name)
        key = hashlib.sha256((text + (HERE / "hlsl.h").read_text()).encode()).hexdigest()[:16]
        library = pathlib.Path(tempfile.gettempdir()) / f"shine_{name}_{key}.so"
        if not library.exists():
            source = library.with_suffix(".cpp")
            source.write_text(text)
            subprocess.run(["g++", "-std=c++20", "-O2", "-fsingle-precision-constant", "-fopenmp", "-shared", "-fPIC", "-w", "-I", str(HERE), str(source), "-o", str(library)], check=True)
        self.call = ctypes.CDLL(str(library)).shade
        self.kept = [picture(key) for key, n in self.inputs.items() if not n]
        self.pictures = (Picture * max(len(self.kept), 1))(*self.kept)

    def __call__(self, count, **given):
        """Numbers that are the same for all points, or arrays with one row a point."""
        numbers = {key: n for key, n in self.inputs.items() if n}
        absent = set(numbers) - set(given)
        if absent:
            raise ValueError(f"{self.name} needs {sorted(absent)}")
        arrays, steps = [], []
        for key, n in numbers.items():
            value = np.ascontiguousarray(np.asarray(given[key], np.float32))
            one = value.size == n
            arrays.append(np.ascontiguousarray(value.reshape(-1) if one else value.reshape(count, n)))
            steps.append(0 if one else n)
        results = {key: np.zeros((count, n), np.float32) for key, n in self.outputs.items()}
        pointer = ctypes.POINTER(ctypes.c_float)
        self.call(ctypes.c_long(count), (pointer * len(arrays))(*[a.ctypes.data_as(pointer) for a in arrays]), (ctypes.c_int * len(steps))(*steps), self.pictures,
                  (pointer * len(results))(*[r.ctypes.data_as(pointer) for r in results.values()]))
        return results


def check(dxc):
    """Compiles every shader the way Unreal wraps a Custom node with several outputs."""
    failed = False
    for name, (code, inputs, outputs) in shaders().items():
        first, *others = outputs
        lines = ["#define Texture2DSampleLevel(T, S, UV, L) T.SampleLevel(S, UV, L)",
                 "float4 UnpackNormalMap(float4 t) { float2 n = t.xy * 2.0 - 1.0; return float4(n, sqrt(saturate(1.0 - dot(n, n))), 1.0); }"]
        lines += [f"Texture2D {key}; SamplerState {key}Sampler;" for key, n in inputs.items() if not n]
        lines += ["cbuffer Numbers { " + " ".join(f"{TYPES[n]} in_{key};" for key, n in inputs.items() if n) + " };"]
        lines += [f"{TYPES[outputs[first]]} Custom(" + ", ".join([f"{TYPES[n]} {key}" if n else f"Texture2D {key}, SamplerState {key}Sampler" for key, n in inputs.items()]
                  + [f"inout {TYPES[outputs[key]]} {key}" for key in others]) + ")\n{", f"{TYPES[outputs[first]]} {first};", code, f"return {first};\n}}"]
        lines += ["float4 main(float4 at : SV_Position) : SV_Target\n{"] + [f"{TYPES[outputs[key]]} {key} = ({TYPES[outputs[key]]})0;" for key in others]
        wave = " + frac(at.x * 0.01)"
        words = [f"in_{key}{wave}" if n else f"{key}, {key}Sampler" for key, n in inputs.items()]
        lines += [f"{TYPES[outputs[first]]} {first} = Custom({', '.join(words + others)});", "float4 all = 0;"]
        lines += [f"all.{'xyzw'[:n]} += {key};" for key, n in outputs.items()] + ["return all;\n}"]
        path = pathlib.Path(tempfile.gettempdir()) / f"{name}.hlsl"
        path.write_text("\n".join(lines))
        done = subprocess.run([dxc, "-T", "ps_6_6", "-E", "main", "-Fc", str(path.with_suffix(".txt")), str(path)], capture_output=True, text=True)
        failed = failed or done.returncode != 0
        count = re.search(r"; Pipeline|(\d+) instructions", path.with_suffix(".txt").read_text()) if done.returncode == 0 else None
        body = path.with_suffix(".txt").read_text() if done.returncode == 0 else ""
        amount = len(re.findall(r"^\s+(?:%\d+ = |call|store|br|ret)", body, re.M))
        print(f"{name}: {'compiles, ' + str(amount) + ' instructions of DXIL, ' + str(len(re.findall('sampleLevel|sampleGrad', body))) + ' reads of pictures in the code' if done.returncode == 0 else 'FAILS'}")
        warnings = [line for line in done.stderr.splitlines() if "error" in line or "warning" in line]
        print("\n".join(warnings[:12]))
    return failed


if __name__ == "__main__":
    sys.exit(check(sys.argv[1]) if len(sys.argv) > 1 else __doc__)
