"""Burns five fires and writes them as flipbooks to Assets/Built/Fire, with their entry in Assets/manifest/fire.json.

    python Tools/assets/build_fire.py burn   <work folder> [names] [--cell 1.0]   simulate, one file per picture
    python Tools/assets/build_fire.py sheets <work folder> [names]                project, loop, pack
    python Tools/assets/build_fire.py manifest <work folder>                      list them, and write Core/FireBeats.h

`burn` needs Blender as a Python module (pip install bpy), scipy and about 5 minutes per fire on two cores; the others
only numpy, scipy and Pillow. The seeds are fixed, so the same version of Blender gives the same pictures.

The gas is moved by Mantaflow, the solver inside Blender, through its Python module. What burns is worked out here instead of
by Blender's own fire, whose flame is a soft blob: fuel and air are one number, the mixture, and flames are where the mixture is
right. That is a thin, folded sheet, as in a real fire.

    mixture  1 where there is just enough air for the fuel, more inside the flame, less outside
    heat     1 for fresh flames. They cool by their own glow, so the tips are redder than the foot
    soot     what the flames leave behind: the black smoke

A sheet has 8 x 8 pictures. It holds no colours, only what the shader needs for them. All but the heat are square roots, 0 to 255:

    Flames   red how hot the glow is, from COLDEST to HOTTEST, green how much of it there is, blue how much black smoke
    Smoke    red how dense, green how much light from the fire below arrives there, blue how much from above
    Motion   red and green: where things move until the next picture, 128 for not at all, in shares of `motion` in the manifest
"""
import argparse
import ctypes
import gc
import hashlib
import json
import math
import pathlib
import sys
import time

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
BUILT = ROOT / "Assets" / "Built" / "Fire"
MANIFEST = ROOT / "Assets" / "manifest" / "fire.json"
PICTURES = 64
BLEND = 12      # pictures over which the end turns into the start
GRAVITY = 9.81

# size: of the simulated air in metres, x along the picture, y into it, z up. cell: metres. rate: pictures a second.
# seats: how many places burn, within `width` to both sides of the middle, each as wide as `seat`. push: gas they give off, m/s.
# fuel: how rich it is, times what the air can burn. warm: seconds that it burns before the first picture.
# view: what part of the air a picture shows, as (width, height, foot), in metres. shape: of one picture, in pixels.
FIRES = {
    # Debris on a floor: several small seats of fire whose flames join.
    "GroundFire": dict(kind="flame", size=(2.40, 1.44, 2.40), cell=0.016, rate=30, seats=17, width=(0.66, 0.30), seat=(0.06, 0.15), fuel=5.0, push=0.5,
                       swirl=0.10, soot=0.5, glow=3.6, view=(2.2, 2.2, 0.0), shape=(256, 256), warm=1.3, seed=3),
    # A car: one broad, hot fire that feeds itself.
    "StrongFire": dict(kind="flame", size=(4.20, 2.30, 4.48), cell=0.028, rate=30, seats=16, width=(1.05, 0.48), seat=(0.13, 0.31), fuel=6.4, push=0.6,
                       swirl=0.12, soot=1.0, glow=3.4, view=(4.2, 4.2, 0.0), shape=(256, 256), warm=1.8, seed=8),
    # Along a wall or out of a window.
    "WideFire": dict(kind="flame", size=(4.80, 1.15, 2.64), cell=0.024, rate=30, seats=22, width=(1.75, 0.16), seat=(0.08, 0.20), fuel=5.6, push=0.5,
                     swirl=0.12, soot=0.8, glow=4.2, view=(4.6, 2.3, 0.0), shape=(256, 128), warm=1.5, seed=21),
    # Black smoke over a fire in the open.
    "SmokeColumn": dict(kind="smoke", size=(5.4, 4.4, 10.0), cell=0.066, rate=15, seats=5, width=(0.42, 0.28), seat=(0.24, 0.42), fuel=1.0, push=1.6,
                        swirl=0.05, lift=2.2, cool=0.10, dense=42.0, puff=(0.9, 0.55), view=(5.0, 10.0, 0.0), shape=(128, 256), warm=8.0, seed=5,
                        reach=2.2, fade=(0.72, 0.45), foot=0.08),
    # Smoke that rises under a ceiling and spreads along it.
    "RoomSmoke": dict(kind="smoke", size=(6.0, 3.0, 3.0), cell=0.040, rate=15, seats=5, width=(0.35, 0.25), seat=(0.12, 0.24), fuel=1.0, push=0.9,
                      swirl=0.05, lift=1.6, cool=0.25, dense=16.0, puff=(1.4, 0.4), view=(5.6, 2.8, 0.2), shape=(256, 128), warm=8.0, seed=13, ceiling=True,
                      reach=1.6, fade=(0.55, 0.985), foot=0.12),
}


# --- Mantaflow -----------------------------------------------------------------------------------------------------

def start_mantaflow():
    """The solver inside Blender. As a module, Blender makes Mantaflow's types before it links them to their parents, so
    the methods they inherit are missing and are added here. The first fluid domain does the linking."""
    import bpy
    import tempfile
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.mesh.primitive_cube_add(size=1)
    bpy.ops.object.modifier_add(type="FLUID")
    domain = bpy.context.active_object.modifiers[-1]
    domain.fluid_type = "DOMAIN"
    domain.domain_settings.resolution_max = 6
    domain.domain_settings.cache_directory = tempfile.mkdtemp()
    import manta
    make = ctypes.pythonapi.PyDescr_NewMethod
    make.restype, make.argtypes = ctypes.py_object, [ctypes.py_object, ctypes.c_void_p]
    for child, parent in ((manta.LevelsetGrid, manta.RealGrid), (manta.FlagGrid, manta.IntGrid), (manta.MACGrid, manta.VecGrid)):
        own = gc.get_referents(child.__dict__)[0]
        for name, method in dict(parent.__dict__).items():
            if name not in own and type(method).__name__ == "method_descriptor":
                own[name] = make(child, ctypes.c_void_p.from_address(id(method) + 40).value)
        ctypes.pythonapi.PyType_Modified(ctypes.py_object(child))
    bpy.context.scene.frame_set(1)
    return manta


class Air:
    """A box of air. All speeds are in cells per step."""

    def __init__(self, manta, cells):
        self.manta, self.cells = manta, cells  # x, y, z
        self.solver = manta.Solver(name="fire", gridSize=manta.vec3(*cells), dim=3)
        self.solver.timestep = 1.0
        self.flags = self.solver.create(manta.FlagGrid)
        self.flags.initDomain(boundaryWidth=0)
        self.flags.fillGrid()
        self.speed = self.solver.create(manta.MACGrid)
        self.held = {}

    def grid(self, name):
        self.held[name] = self.solver.create(self.manta.RealGrid)
        return self.view(name)

    def view(self, name=None):
        """The numbers themselves, [z, y, x]. Moving a grid may exchange its memory, so ask again after every step."""
        grid = self.held[name] if name else self.speed
        x, y, z = self.cells
        whole = (ctypes.c_float * (x * y * z * (1 if name else 3))).from_address(int(grid.getDataPointer(), 16))
        return np.ctypeslib.as_array(whole).reshape((z, y, x) + (() if name else (3,)))

    def carry(self):
        for grid in self.held.values():
            self.manta.advectSemiLagrange(flags=self.flags, vel=self.speed, grid=grid, order=2)
        self.manta.advectSemiLagrange(flags=self.flags, vel=self.speed, grid=self.speed, order=2)

    def swirl(self, strength):
        self.manta.vorticityConfinement(vel=self.speed, flags=self.flags, strength=strength)

    def settle(self, gain, ceiling):
        """Takes out what would press the air together. Open at the sides and at the top, a floor below. `gain` is new gas."""
        from scipy import fft
        speed = self.view()
        speed[0, :, :, 2] = 0.0
        if ceiling:
            speed[-1, :, :, 2] = 0.0
        gap = (np.diff(speed[:-1, :-1, :, 0], axis=2) + np.diff(speed[:-1, :, :-1, 1], axis=1) + np.diff(speed[:, :-1, :-1, 2], axis=0)) - gain[:-1, :-1, :-1]
        up = 2 if ceiling else 4
        waves = []
        for axis, count in enumerate(gap.shape):
            shift = 1.0 if axis else 0.0 if ceiling else 0.5
            waves.append(-(2.0 * np.sin(math.pi * (np.arange(count, dtype=np.float32) + shift) / (2.0 * count))) ** 2)
        steep = waves[0][:, None, None] + waves[1][None, :, None] + waves[2][None, None, :]
        push = fft.dct(fft.dst(fft.dst(gap, type=2, axis=2, workers=2), type=2, axis=1, workers=2), type=up, axis=0, workers=2) / steep
        push = fft.idst(fft.idst(fft.idct(push, type=up, axis=0, workers=2), type=2, axis=1, workers=2), type=2, axis=2, workers=2)
        speed[:-1, :-1, 1:-1, 0] -= np.diff(push, axis=2)
        speed[:-1, :-1, 0, 0] -= 2.0 * push[:, :, 0]
        speed[:-1, :-1, -1, 0] += 2.0 * push[:, :, -1]
        speed[:-1, 1:-1, :-1, 1] -= np.diff(push, axis=1)
        speed[:-1, 0, :-1, 1] -= 2.0 * push[:, 0, :]
        speed[:-1, -1, :-1, 1] += 2.0 * push[:, -1, :]
        speed[1:-1, :-1, :-1, 2] -= np.diff(push, axis=0)
        if not ceiling:
            speed[-1, :-1, :-1, 2] += 2.0 * push[-1, :, :]


def hot(mixture):
    """How hot the gas is, 0 to 1, from its mixture: hottest where fuel and air are just right, thin air and rich gas are cooler."""
    return np.where(mixture < 1.0, mixture, np.maximum(1.0 - 0.09 * (mixture - 1.0), 0.35))


def burn(name, work, scale):
    fire = FIRES[name]
    cell = fire["cell"] * scale
    manta = start_mantaflow()
    cells = tuple(int(math.ceil(length / cell / 2.0)) * 2 for length in fire["size"])
    air = Air(manta, cells)
    luck = np.random.default_rng(fire["seed"])
    folder = work / name
    folder.mkdir(parents=True, exist_ok=True)
    for name_of in ("mixture", "heat", "soot"):
        air.grid(name_of)[:] = 0.0
    air.view()[:] = 0.0

    x = (np.arange(cells[0], dtype=np.float32) + 0.5) * cell - 0.5 * cells[0] * cell
    y = (np.arange(cells[1], dtype=np.float32) + 0.5) * cell - 0.5 * cells[1] * cell
    z = (np.arange(cells[2], dtype=np.float32) + 0.5) * cell
    layers = max(int(0.35 / cell), 4)  # the seats lie in the lowest part

    # Where it burns. Each seat flares up and dies down at its own pace.
    seats = []
    for number in range(fire["seats"]):
        # Evenly spread along the picture, or there would be holes. The middle is deeper than the ends.
        out = 2.0 * (number + luck.uniform(0.1, 0.9)) / fire["seats"] - 1.0
        at = (out * fire["width"][0], luck.uniform(-1.0, 1.0) * fire["width"][1] * math.sqrt(1.0 - 0.8 * out * out))
        radius = luck.uniform(*fire["seat"])
        shape = np.exp(-(((x[None, None, :] - at[0]) / radius) ** 2 + ((y[None, :, None] - at[1]) / (radius * luck.uniform(0.7, 1.0))) ** 2) * 1.6
                       - ((z[:layers, None, None] - luck.uniform(0.0, 0.12)) / (0.35 * radius + cell)) ** 2)
        paces = [(luck.uniform(*band), luck.uniform(0.0, 6.28), part) for band, part in (((0.25, 0.6), 0.42), ((0.9, 1.7), 0.34), ((2.5, 4.5), 0.24))]
        seats.append((shape.astype(np.float32), luck.uniform(0.6, 1.25), paces))

    rate, steps = fire["rate"], fire.get("steps", 2)
    dt = 1.0 / (rate * steps)
    total = PICTURES + BLEND
    warm = int(fire["warm"] * rate)
    smoke = fire["kind"] == "smoke"
    lift = GRAVITY * fire.get("lift", 2.3) * dt * dt / cell  # cells per step, each step, for the hottest gas
    began, now = time.time(), 0.0
    for picture in range(-warm, total):
        for _ in range(steps):
            now += dt
            bed = np.zeros((layers, cells[1], cells[0]), np.float32)
            for shape, strength, paces in seats:
                level = strength * max(0.0, 0.55 + 0.75 * sum(part * math.sin(6.2832 * pace * now + start) for pace, start, part in paces))
                bed += level * shape
            pace, depth_of = fire.get("puff", (0.0, 0.0))  # a big fire breathes: its smoke comes in puffs
            bed = np.minimum(bed * (1.0 + depth_of * math.sin(6.2832 * pace * now)), 1.6)
            gain = np.zeros((cells[2], cells[1], cells[0]), np.float32)
            gain[:layers] = bed * fire["push"] * dt / (6.0 * cell)

            mixture, heat, soot = (air.view(kind) for kind in ("mixture", "heat", "soot"))
            low = slice(0, layers)
            if smoke:
                rate_in = np.minimum(bed * 6.0 * dt, 1.0)
                heat[low] += (np.minimum(bed, 1.0) - heat[low]) * rate_in
                soot[low] += (np.minimum(bed, 1.0) - soot[low]) * rate_in
                heat *= math.exp(-dt * fire["cool"])
                warmth = heat
            else:
                rate_in = np.minimum(bed * 9.0 * dt, 1.0)
                mixture[low] += np.maximum(fire["fuel"] * np.minimum(bed, 1.2) - mixture[low], 0.0) * rate_in
                heat[low] += (1.0 - heat[low]) * rate_in
                temperature = hot(mixture) * (0.35 + 0.65 * heat)
                glowing = np.clip((mixture - 0.8) * 3.0, 0.0, 1.0)
                heat -= heat * glowing * temperature ** 4 * (1.25 * dt)
                # Soot that leaves the flame is no longer burnt: what is just outside the right mixture and still warm.
                soot += (np.exp(-((mixture - 0.75) / 0.22) ** 2) * (1.2 - heat)) * (fire["soot"] * 1.6 * dt)
                gain += glowing * temperature * (0.30 * dt)  # burning gas swells
                warmth = temperature
            speed = air.view()
            speed[1:, :, :, 2] += 0.5 * lift * (warmth[1:] + warmth[:-1])
            # The air is never still: a gust that changes from cell to cell and from moment to moment, close to the fire.
            kick = (0.10 if not smoke else 0.04) * dt / cell
            coarse = luck.standard_normal((layers // 2 + 1, cells[1] // 4 + 1, cells[0] // 4 + 1, 3), np.float32)
            speed[low] += kick * np.repeat(np.repeat(np.repeat(coarse, 2, 0), 4, 1), 4, 2)[:layers, :cells[1], :cells[0]] * np.minimum(bed, 1.0)[..., None]
            if fire["swirl"]:
                air.swirl(fire["swirl"])
            air.settle(gain, fire.get("ceiling", False))
            air.carry()
            for kind in ("mixture", "heat", "soot"):
                np.clip(air.view(kind), 0.0, 40.0, out=air.view(kind))
        if picture >= 0:
            speed = air.view()
            kept = {kind: air.view(kind).astype(np.float16) for kind in (("heat", "soot") if smoke else ("mixture", "heat", "soot"))}
            np.savez(folder / f"{picture:03d}.npz", side=(speed[..., 0] * steps).astype(np.float16), rise=(speed[..., 2] * steps).astype(np.float16), cell=cell, **kept)
        if picture % 16 == 0 or picture == total - 1:
            speed = air.view()
            print(f"{name} {picture}/{total} at {time.time() - began:.0f} s: fastest {float(speed[..., 2].max()) * steps * cell * rate:.1f} m/s, "
                  f"{float(np.abs(speed).max()):.1f} cells a step", flush=True)


# --- From air to pictures --------------------------------------------------------------------------------------------

COLDEST, HOTTEST = 900.0, 1900.0  # kelvin, what the red channel of a flame spans
RED = 23024.0                     # kelvin: how steeply red light grows with heat, as in peak_fire.py


def cubic(count, start, step, size):
    """Weights that read `size` places out of a row of `count` numbers, from `start` on, `step` apart, along smooth curves."""
    at = start + step * np.arange(size) - 0.5
    left = np.floor(at).astype(int)
    part = at - left
    weights = np.zeros((size, count), np.float32)
    rows = np.arange(size)
    for offset, weight in ((-1, -0.5 * part + part ** 2 - 0.5 * part ** 3), (0, 1.0 - 2.5 * part ** 2 + 1.5 * part ** 3),
                           (1, 0.5 * part + 2.0 * part ** 2 - 1.5 * part ** 3), (2, -0.5 * part ** 2 + 0.5 * part ** 3)):
        np.add.at(weights, (rows, np.clip(left + offset, 0, count - 1)), weight)
    return weights


def lights(soot, cell, fire):
    """How much light arrives in every place, 0 to 1: from the fire at the foot, and from everything above. Light that is thrown
    from one bit of smoke to the next gets further than a straight ray, so less is swallowed on the way than when one looks through."""
    from scipy.ndimage import gaussian_filter, map_coordinates
    levels, deep, wide = soot.shape
    rows, columns = np.mgrid[0:deep, 0:wide].astype(np.float32)
    swallow = np.exp(-fire["dense"] * 0.35 * cell * soot)
    below, above = np.ones_like(soot), np.ones_like(soot)
    middle = ((deep - 1) * 0.5, (wide - 1) * 0.5)
    source = 0.5 / cell  # the light comes from a place this far under the floor, so that it is as wide as a fire
    for level in range(1, levels):
        nearer = (level - 1 + source) / (level + source)
        at = [middle[0] + (rows - middle[0]) * nearer, middle[1] + (columns - middle[1]) * nearer]
        below[level] = map_coordinates(below[level - 1], at, order=1, mode="nearest") * swallow[level - 1]
    for level in range(levels - 2, -1, -1):
        above[level] = gaussian_filter(above[level + 1], 0.8, mode="nearest") * swallow[level + 1]
    away = ((np.arange(levels, dtype=np.float32) + 0.5) * cell)[:, None, None] ** 2 + ((rows - middle[0]) ** 2 + (columns - middle[1]) ** 2)[None] * cell * cell
    reach = fire["reach"]
    return below / (1.0 + away / (reach * reach)), above


def shrink(picture, times):
    high, wide = picture.shape[0] // times, picture.shape[1] // times
    return picture[:high * times, :wide * times].reshape((high, times, wide, times) + picture.shape[2:]).mean((1, 3))


def look_through(fire, path, fine=2):
    """One moment of the simulation as seen from the front, row 0 at the top: the channels, how far everything moves until the
    next picture in shares of a picture, and how much each place counts."""
    data = np.load(path)
    cell = float(data["cell"])
    wide, high = fire["shape"]
    width, height, foot = fire["view"]
    grids = {kind: data[kind].astype(np.float32) for kind in data.files if kind != "cell"}
    depth, across = next(iter(grids.values())).shape[1:]
    level = next(iter(grids.values())).shape[0]
    step_x, step_z = width / (wide * fine) / cell, height / (high * fine) / cell
    along = cubic(across, 0.5 * across - 0.5 * width / cell + 0.5 * step_x, step_x, wide * fine).T
    upward = cubic(level, foot / cell + 0.5 * step_z, step_z, high * fine)[::-1]
    slices = 2 if fire["kind"] == "flame" else 1
    thick = cell / slices
    shape = (high * fine, wide * fine)
    through = np.ones(shape, np.float32)      # how much light still comes through what lies in front
    light = np.zeros(shape, np.float32)
    glowing = np.zeros(shape, np.float32)     # thickness of what glows, and of the black smoke
    black = np.zeros(shape, np.float32)
    moved = np.zeros(shape + (2,), np.float32)
    weight = np.full(shape, 1e-6, np.float32)

    # Just above what burns a flame is still clear, and it begins at another height everywhere.
    rows = foot + height * (1.0 - (np.arange(shape[0], dtype=np.float32) + 0.5) / shape[0])
    columns = width * ((np.arange(shape[1], dtype=np.float32) + 0.5) / shape[1] - 0.5)
    uneven = 0.5 + 0.28 * np.sin(columns * 11.0 / width * 2.0 + 1.0) + 0.22 * np.sin(columns * 31.0 / width * 2.0 + 2.0)
    foot_of = np.clip((rows[:, None] - height * 0.035 * uneven[None, :]) / (height * 0.05), 0.0, 1.0)
    foot_of = foot_of * foot_of * (3.0 - 2.0 * foot_of)

    def slab(kind, number):
        near = min(number // slices, depth - 1)
        row = grids[kind][:, near, :]
        if number % slices and near + 1 < depth:
            row = 0.5 * (row + grids[kind][:, near + 1, :])
        return upward @ row @ along

    if fire["kind"] == "smoke":
        below, above = lights(grids["soot"], cell, fire)
        grids.update(below=below, above=above)
    lit = np.zeros(shape + (2,), np.float32)
    for number in range(depth * slices):
        near = number // slices
        if fire["kind"] == "smoke":
            soot = np.maximum(slab("soot", number), 0.0)
            part = through * (1.0 - np.exp(-fire["dense"] * soot * smooth(0.0, 0.06, soot) * thick))
            lit[..., 0] += part * np.maximum(slab("below", number), 0.0)
            lit[..., 1] += part * np.maximum(slab("above", number), 0.0)
            through -= part
            weight += part
            moved[..., 0] += part * slab("side", number)
            moved[..., 1] += part * slab("rise", number)
            continue
        if fire["kind"] == "flame" and grids["mixture"][:, near:near + 2].max() < 0.5 and grids["soot"][:, near:near + 2].max() < 0.02:
            continue
        mixture, heat, soot = (np.maximum(slab(kind, number), 0.0) for kind in ("mixture", "heat", "soot"))
        # Glowing soot fills the inside of a flame, densest just behind its skin. The skin itself is where it burns away.
        dense = np.clip((mixture - 0.95) / 0.4, 0.0, 1.0)
        dense = dense * dense * (3.0 - 2.0 * dense) * np.exp(-np.maximum(mixture - 1.4, 0.0) / 2.2) * foot_of
        kelvin = 880.0 + 960.0 * hot(mixture) * (0.30 + 0.70 * heat)
        glow = fire.get("glow", 5.0) * dense * thick
        smoke = fire.get("smoke", 2.2) * soot * thick
        gone = np.exp(-(glow + smoke))
        shown = through * (1.0 - gone) * glow / np.maximum(glow + smoke, 1e-9) * np.exp(RED / 1600.0 - RED / kelvin)
        light += shown
        through *= gone
        glowing += glow
        black += smoke
        part = shown + 0.02 * through * (glow + smoke)
        weight += part
        moved[..., 0] += part * slab("side", number)
        moved[..., 1] += part * slab("rise", number)
    solid = 1.0 - np.exp(-glowing) if fire["kind"] == "flame" else 1.0 - through
    moved = moved / weight[..., None] * np.array([cell / width, -cell / height], np.float32)  # in shares of a picture, down is positive
    if fire["kind"] == "smoke":
        return np.dstack([solid, lit]), moved, weight
    return np.dstack([light, solid, 1.0 - np.exp(-black)]), moved, weight


def pull(picture, moved, share):
    """The picture as it was, or will be, `share` of the way to the next one."""
    from scipy.ndimage import map_coordinates
    high, wide = picture.shape[:2]
    rows, columns = np.mgrid[0:high, 0:wide].astype(np.float32)
    at = [rows - moved[..., 1] * high * share, columns - moved[..., 0] * wide * share]
    return np.dstack([map_coordinates(picture[..., channel], at, order=1, mode="constant") for channel in range(picture.shape[2])])


# --- From pictures to sheets ----------------------------------------------------------------------------------------

def smooth(start, end, value):
    part = np.clip((value - start) / max(end - start, 1e-6), 0.0, 1.0)
    return part * part * (3.0 - 2.0 * part)


def frame_of(fire):
    """Fades every picture to nothing before its borders."""
    wide, high = fire["shape"]
    x = np.abs((np.arange(wide, dtype=np.float32) + 0.5) / wide * 2.0 - 1.0)
    up = 1.0 - (np.arange(high, dtype=np.float32) + 0.5) / high
    sides, top = fire.get("fade", (0.86, 0.80))
    return ((1.0 - smooth(sides, 0.985, x))[None, :] * (1.0 - smooth(top, 0.985, up))[:, None] * smooth(0.004, fire.get("foot", 0.03), up)[:, None])[..., None]


def one_picture(job):
    name, path = job
    fire = FIRES[name]
    look, moved, weight = look_through(fire, path)
    # What a camera sees in a sixtieth of a second: everything drawn out a little along its way.
    blur = sum(pull(look, moved, share) for share in np.linspace(-0.25, 0.25, 5)) / 5.0 if fire["kind"] == "flame" else look
    small = np.dstack([shrink(moved * weight[..., None], 2), shrink(weight, 2)])
    return shrink(blur, 2), small


def spread(values, weight, size):
    """Carries values from where there is something out to where there is nothing."""
    from scipy.ndimage import gaussian_filter
    total = np.full(weight.shape, 1e-12, np.float64)
    sums = np.zeros(values.shape, np.float64)
    for step, share in ((0.7, 1.0), (size, 1e-3), (size * 4.0, 1e-6)):
        total += share * gaussian_filter(weight.astype(np.float64), step)
        sums += share * np.dstack([gaussian_filter((values[..., n] * weight).astype(np.float64), step) for n in range(values.shape[2])])
    return sums / total[..., None]


def tile(pictures):
    high, wide = pictures[0].shape[:2]
    sheet = np.zeros((high * 8, wide * 8, pictures[0].shape[2]), np.uint8)
    for number, picture in enumerate(pictures):
        row, column = divmod(number, 8)
        sheet[row * high:(row + 1) * high, column * wide:(column + 1) * wide] = picture
    return sheet


def sheets(name, work):
    from multiprocessing import Pool
    from PIL import Image
    fire = FIRES[name]
    with Pool(2) as pool:
        shots = pool.map(one_picture, [(name, work / name / f"{number:03d}.npz") for number in range(PICTURES + BLEND)], chunksize=2)
    looks, moves = [shot[0] for shot in shots], [shot[1] for shot in shots]
    for number in range(BLEND):  # the end runs into the start
        share = (number + 0.5) / BLEND
        looks[number] = share * looks[number] + (1.0 - share) * looks[PICTURES + number]
        moves[number] = share * moves[number] + (1.0 - share) * moves[PICTURES + number]
    mask = frame_of(fire)
    drawn, arrows = [], []
    for look, move in zip(looks[:PICTURES], moves[:PICTURES]):
        look = np.maximum(look, 0.0) * mask
        if fire["kind"] == "flame":
            solid = look[..., 1]
            kelvin = RED / (RED / 1600.0 - np.log(np.maximum(look[..., 0] / np.maximum(solid, 1e-5), 1e-9)))
            heat = spread(np.clip((kelvin - COLDEST) / (HOTTEST - COLDEST), 0.0, 1.0)[..., None], np.maximum(solid - 0.002, 0.0), 3.0)[..., 0]
            channels = [np.where(solid + look[..., 2] > 0.0015, heat, 0.0), np.sqrt(solid), np.sqrt(look[..., 2])]
        else:
            solid = look[..., 0]
            light = spread(look[..., 1:] / np.maximum(solid, 1e-5)[..., None], np.maximum(solid - 0.002, 0.0), 3.0)
            channels = [np.sqrt(solid), *(np.where(solid > 0.0015, np.sqrt(np.clip(light[..., n], 0.0, 1.0)), 0.0) for n in range(2))]
        drawn.append((np.clip(np.dstack(channels), 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8))
        times = fire["shape"][0] // 64
        arrows.append(spread(shrink(move[..., :2], times) / np.maximum(shrink(move[..., 2:], times), 1e-9), np.maximum(shrink(move[..., 2], times), 0.0), 1.5))
    most = float(np.percentile(np.abs(np.array(arrows)), 99.8))
    BUILT.mkdir(parents=True, exist_ok=True)
    Image.fromarray(tile(drawn)).save(BUILT / f"{name}_{'Flames' if fire['kind'] == 'flame' else 'Smoke'}.png", optimize=True)
    points = [np.dstack([np.clip(arrow / most * 127.0 + 128.0, 1.0, 255.0) + 0.5, np.zeros(arrow.shape[:2])]).astype(np.uint8) for arrow in arrows]
    Image.fromarray(tile(points)).save(BUILT / f"{name}_Motion.png", optimize=True)
    # How bright the whole flame is in every picture, and how high its light sits: the lamp that stands for it follows.
    facts = {"motion": round(most, 4), "size_cm": [round(100.0 * side) for side in fire["view"][:2]], "rate": fire["rate"]}
    if fire["kind"] == "flame":
        red = np.array([np.maximum(look[..., 0], 0.0) * mask[..., 0] for look in looks[:PICTURES]])
        up = 1.0 - (np.arange(red.shape[1]) + 0.5) / red.shape[1]
        power = red.sum((1, 2))
        facts["power"] = [round(float(value), 3) for value in power / power.mean()]
        facts["middle"] = [round(float(value), 3) for value in (red.sum(2) * up).sum(1) / np.maximum(power, 1e-9)]
    (work / f"{name}.json").write_text(json.dumps(facts))
    print(f"{name}: {facts}", flush=True)


TITLES = {"GroundFire": "Burning debris", "StrongFire": "Burning car", "WideFire": "Fire along a wall", "SmokeColumn": "Column of black smoke",
          "RoomSmoke": "Smoke under a ceiling"}
BEATS = ROOT / "Source" / "Peak" / "Core" / "FireBeats.h"


def manifest(work):
    """The entries for the importer, and what the game's own lamps need to flicker along with the flames."""
    entries, beats = [], []
    for name, fire in FIRES.items():
        facts = json.loads((work / f"{name}.json").read_text())
        kind = "flames" if fire["kind"] == "flame" else "smoke"
        paths = {"sheet": f"Fire/{name}_{kind.capitalize()}.png", "motion": f"Fire/{name}_Motion.png"}
        files = []
        for path in paths.values():
            data = (BUILT.parent / path).read_bytes()
            files.append({"path": path, "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)})
        entries.append({"id": f"Fire/{name}", "kind": "flipbook", "title": TITLES[name], "author": "Peak", "licence": "CC0-1.0",
                        "source": "Tools/assets/build_fire.py", "changes": "Made by us: gas simulated with Mantaflow, the solver inside Blender.", "files": files,
                        "main": paths["sheet"], "materials": {kind: paths}, "rate": facts["rate"], "motion": facts["motion"], "size_cm": facts["size_cm"]})
        if kind == "flames":
            usual = sum(facts["middle"]) / PICTURES
            rows = ["{%.3ff, %.3ff}" % (power, middle / usual) for power, middle in zip(facts["power"], facts["middle"])]
            beats.append("\t{\n" + "".join(f"\t\t{', '.join(rows[at:at + 8])},\n" for at in range(0, PICTURES, 8)) + "\t},\n")
    MANIFEST.write_text(json.dumps(entries, indent=1) + "\n", encoding="utf-8", newline="\n")
    BEATS.write_text("""// How bright the burnt flames are, picture by picture, and how high their light sits, both 1 on the average.
// Made by Tools/assets/build_fire.py. Do not edit by hand.
#pragma once

#include <cstdint>

namespace PeakCore
{
/** The flipbooks in Assets/manifest/fire.json. Flames come first. */
enum class FireSheet : uint8_t { Ground, Strong, Wide, Column, Room, Count };
constexpr int FirePictures = %d;

struct FireBeat
{
	float Power, Middle;
};

inline constexpr FireBeat FireBeats[%d][FirePictures] = {
%s};
}
""" % (PICTURES, len(beats), "".join(beats)), encoding="utf-8", newline="\n")
    print(f"{len(entries)} fires, {sum(file['bytes'] for entry in entries for file in entry['files']) / 1e6:.1f} MB")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=("burn", "sheets", "manifest"))
    parser.add_argument("work", type=pathlib.Path)
    parser.add_argument("names", nargs="*")
    parser.add_argument("--cell", type=float, default=1.0, help="coarser cells for a quick look, such as 2")
    options = parser.parse_args()
    for chosen in options.names or FIRES:
        if options.what == "burn":
            burn(chosen, options.work, options.cell)
        elif options.what == "sheets":
            sheets(chosen, options.work)
    if options.what == "manifest":
        manifest(options.work)
    sys.stdout.flush()
    if options.what == "burn":
        import os
        os._exit(0)  # Blender's own end trips over grids that are still in use
