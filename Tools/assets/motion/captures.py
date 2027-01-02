"""Writes captured movement of real people as a file that Core/Takes.h reads, in the same way as takes.py does with its takes.

Usage: python captures.py FOLDER KIMODO OUT.motion [LIST.json]. Needs numpy and scipy. FOLDER holds rest.npz and one NAME.npz for each
capture of captures.json, made by soma.py. KIMODO is a take with a rifle on the run, for how shoulders and arms hold it.

Legs, hips and back are the captured ones. Nobody in them has a rifle, so the swing of the arms is left out: the shoulders turn less
against the hips, and the gun hangs before the chest. A foot that stands does not move at all.
"""
import json
import pathlib
import struct
import sys

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial.transform import Rotation

import takes
from takes import AXES, FLIP, IN_GAME, JOINTS, KINDS, MODEL, PLACE, RATE, RESTS, SIDES, Model, carried, follow, legs_of_the_game, mended, reach, smooth, unit, upright

LEG = .938 * 87.0  # of the soldier, thigh and shin
CAPTURED, STEADY = 4096, 8192
BENDS = 50         # degrees, as far as the toes of a boot bend
SWINGS = .5        # so much is left of how the shoulders turn against the hips


def runs_of(flags):
    edges = np.flatnonzero(np.diff(np.r_[0, flags.astype(int), 0]))
    return list(zip(edges[::2], edges[1::2]))


def held(way, still):
    """What brings a way to a stand while it is still, and how that fades before and after."""
    shift, spans = np.zeros_like(way), runs_of(still)
    for a, b in spans:
        shift[a:b] = np.median(way[a:b], axis=0) - way[a:b]
    for (_, b), (a, _) in zip([(0, 0)] + spans, spans + [(len(way), 0)]):
        gap = a - b
        if gap > 0:
            t = np.arange(1, gap + 1)
            fade = lambda x: np.clip(1 - x / min(6, max(gap / 2, 1)), 0, 1)[:, None] ** 2
            shift[b:a] = (shift[b - 1] * fade(t) if b > 0 else 0) + (shift[a] * fade(gap + 1 - t) if a < len(way) else 0)
    return shift


def planted(balls, pace):
    """When each ball of a foot stands, and its way with every stand made exactly still."""
    stands, out = np.zeros(balls.shape[:2], bool), balls.copy()
    for side in range(2):
        ball = smooth(balls[:, side], .7)
        speed = np.linalg.norm(np.gradient(ball, axis=0), axis=1) * RATE
        low = ball[:, 2] - np.percentile(ball[:, 2], 4)
        on = mended((speed < np.maximum(48, .45 * pace)) & (low < 7))  # who runs rolls over the ball, and the capture shivers
        stands[:, side] = on
        out[:, side] = balls[:, side] + held(balls[:, side], on)
    return stands, out


def flattened(turns, stands):
    """The captures were laid on one skeleton, and the feet of some came out tilted. In every step there is a moment when the sole lies flat."""
    count = len(stands)
    for i, (side, _) in enumerate(SIDES):
        # He rolls over toes that stay on the ground. Most captures know no toes: there the whole boot tips over as if it was of wood.
        weight = np.maximum.reduce([np.zeros(count)] + [np.interp(np.arange(count), [a - 1, a, b, b + 4], [0, 1, 1, 0]) for a, b in runs_of(stands[:, i])])
        weight = smooth(weight, .8)
        for bone in (side + "_Foot", side + "_ToeBase"):
            if bone not in turns:
                continue
            turn = turns[bone]
            tilt = np.degrees(np.arcsin(np.clip(np.c_[smooth(turn[:, 2, 0], 1), smooth(turn[:, 2, 1], 1)], -1, 1)))
            when, off = [], []
            for a, b in runs_of(stands[:, i]):
                if b - a < 3:
                    continue
                near = np.hypot(tilt[a:b, 0], tilt[a:b, 1])
                flat = np.flatnonzero(near <= near.min() + 1.5)
                when += [a + flat[0], a + flat[-1] + .01]
                off += [tilt[a + flat[0]], tilt[a + flat[-1]]]
            if not when:
                continue
            less = np.array([np.interp(np.arange(count), when, np.array(off)[:, axis]) for axis in range(2)]).T
            less = np.clip(smooth(less, 1.5), -32, 32)
            down = np.clip(less[:, 0] - tilt[:, 0], 0, 90)  # so far the heel is up
            less[:, 0] -= weight * (down * np.exp(-down / 22) if bone.endswith("Foot") else np.minimum(down, BENDS))
            way = unit(turn[:, :, 0] * [1, 1, 0])
            across = np.cross([0, 0, 1], way)
            # A turn about the axis across lowers the toes, one about the way ahead raises the left edge.
            turns[bone] = (Rotation.from_rotvec(across * np.radians(less[:, :1])) * Rotation.from_rotvec(way * np.radians(-less[:, 1:]))).as_matrix() @ turn


def clip(entry, model, folder, hold):
    theirs, places, _ = model.take(folder / f"{entry['take']}.npz", entry.get("from", 0), entry.get("to", 999), False)
    if entry.get("mirrored"):
        other = [model.at[n.replace("Left", "#").replace("Right", "Left").replace("#", "Right")] for n in model.names]
        places, theirs = places[:, other] * [1, -1, 1], FLIP @ theirs[:, other] @ FLIP
    # Captures shiver a little.
    q = Rotation.from_matrix(theirs.reshape(-1, 3, 3)).as_quat().reshape(len(theirs), -1, 4)
    for t in range(1, len(q)):
        q[t] *= np.where((q[t] * q[t - 1]).sum(-1, keepdims=True) < 0, -1, 1)
    theirs = Rotation.from_quat(smooth(q, .6).reshape(-1, 4)).as_matrix().reshape(theirs.shape)
    at = model.at
    leg = np.linalg.norm(places[0, at["LeftShin"]] - places[0, at["LeftLeg"]]) + np.linalg.norm(places[0, at["LeftFoot"]] - places[0, at["LeftShin"]])
    size = LEG / leg
    toes = [at["LeftToeBase"], at["RightToeBase"]]
    floor = np.percentile(places[:, toes, 2].min(1), 8)
    here = lambda p: (p - [0, 0, floor]) * size + [0, 0, 5.0]
    middle = here((places[:, at["LeftLeg"]] + places[:, at["RightLeg"]]) / 2)
    speed = np.linalg.norm(np.gradient(smooth(middle[:, :2], 3), axis=0), axis=1) * RATE
    stands, balls = planted(here(places[:, toes]), speed)
    balls[:, :, 2] = np.maximum(balls[:, :, 2], 4.6)

    yaw = lambda turn: np.unwrap(np.arctan2(turn[:, 1, 0], turn[:, 0, 0]))
    hip_yaw, chest_yaw = yaw(theirs[:, at["Hips"]]), yaw(theirs[:, at["Chest"]])
    trunk = smooth((hip_yaw + chest_yaw) / 2, 8)
    armed = entry.get("armed", False)  # he holds his hands as if there was a rifle in them
    for bone, share in () if armed else (("Spine1", .33), ("Spine2", .66), ("Chest", 1), ("Neck1", 1), ("Neck2", .6)):
        now = theirs[:, at[bone]]
        less = -(1 - SWINGS) * share * (chest_yaw - trunk)
        theirs[:, at[bone]] = Rotation.from_euler("z", less[:, None]).as_matrix() @ now
    chest = theirs[:, at["Chest"]]
    for side in () if armed else ("Left", "Right"):
        theirs[:, at[side + "Shoulder"]] = chest @ hold[side]
    turns = {name: theirs[:, at[joint]] @ model.offsets.get(name, np.eye(3)) for name, joint in MODEL.items()}
    flattened(turns, stands)
    hips = middle - carried(turns["Hip"], (PLACE["L_Thigh"] + PLACE["R_Thigh"]) / 2 - PLACE["Hip"])
    body = follow(turns, hips)
    for i, (side, _) in enumerate(SIDES):
        reach(turns, body, side, balls[:, i] - carried(turns[side + "_Foot"], PLACE[side + "_ToeBase"] - PLACE[side + "_Foot"]))
    body = follow(turns, hips)
    if armed:
        gun, origin = takes.rifle(turns, body, places, model, takes.HOLDS["rifle"])
    else:
        gun = turns["Spine02"] @ hold["turn"]
        origin = body["Spine02"] + carried(turns["Spine02"], hold["at"])

    velocity = np.gradient(smooth(hips[:, :2], 5), axis=0) * RATE
    way, moves = np.unwrap(np.arctan2(velocity[:, 1], velocity[:, 0])), np.linalg.norm(velocity, axis=1)
    face = trunk.copy()
    if armed:
        level = np.abs(np.degrees(np.arcsin(gun[:, 2, 0]))) < 25
        face = trunk + np.angle(np.exp(1j * (yaw(gun)[level] - trunk[level])).mean())
    elif (moves > 120).any():
        good = moves > 120
        off = np.angle(np.exp(1j * (way[good] - trunk[good])).mean())
        face = trunk + np.clip(off, -.4, .4)
    face = smooth(face, 3)
    root = hips * [1, 1, 0]
    root[:, :2] = smooth(root[:, :2], 2)
    back = upright(-face)
    steps, turned = np.einsum("tij,tj->ti", back[:-1], np.diff(root, axis=0)), np.diff(face)
    q = Rotation.from_matrix((FLIP @ np.stack([back @ turn for turn in (gun, *(turns[joint] for joint in JOINTS))], 1) @ FLIP).reshape(-1, 3, 3)).as_quat().reshape(len(face), -1, 4)
    for t in range(1, len(q)):
        q[t] *= np.where((q[t] * q[t - 1]).sum(-1, keepdims=True) < 0, -1, 1)
    game = np.array([1, -1, 1.0])
    out = {"name": (entry["take"] + ("m" if entry.get("mirrored") else ""))[:23], "turns": q, "stands": stands,
        "is": CAPTURED | sum(KINDS[use] for use in entry["for"].split(",")) | (RESTS if entry.get("rests") else 0),
        "steps": np.c_[np.vstack([steps, steps[-1:]]) * game, -np.degrees(np.append(turned, turned[-1]))],
        "gun": np.einsum("tij,tj->ti", back, origin - root) * game, "hips": np.einsum("tij,tj->ti", back, hips - root) * game}
    # The smoothing holds him back where a capture begins or ends in the middle of a run.
    first, last = (4 if moves[4] > 60 else 0), (-4 if moves[-5] > 60 else None)
    for key in ("turns", "stands", "steps", "gun", "hips"):
        out[key] = out[key][first:last]
    if entry.get("loop"):
        out = looped(out, entry["loop"])
        out["is"] |= STEADY
    out["hips"] = legs_of_the_game(out["hips"], out["turns"][:, 1:])
    return out


def looped(c, seconds):
    """One double step that goes on into itself, again and again."""
    q, n = c["turns"], len(c["turns"])
    still = np.c_[c["hips"], c["steps"][:, :2]] / 4
    best = None
    for a in range(2, n - 19):
        for b in range(a + 17, min(a + 28, n - 2)):
            off = 0
            for d in (-2, 0, 2):
                off += (1 - np.abs((q[a + d] * q[b + d]).sum(-1))).sum() * 60 + ((still[a + d] - still[b + d]) ** 2).sum() * .3
            if best is None or off < best[0]:
                best = off, a, b
    _, a, b = best
    size = b - a
    share = (np.arange(size) / size)[:, None]
    out = dict(c)
    for key in ("steps", "hips", "gun"):
        gap = c[key][a] - c[key][b]
        out[key] = c[key][a:b] + gap * (share - .5)
    turns = np.empty_like(q[a:b])
    for j in range(q.shape[1]):
        gap = (Rotation.from_quat(q[a, j]) * Rotation.from_quat(q[b, j]).inv()).as_rotvec()
        turns[:, j] = (Rotation.from_rotvec(gap * (share - .5)) * Rotation.from_quat(q[a:b, j])).as_quat()
    out["steps"][:, 1] -= out["steps"][:, 1].mean()
    out["steps"][:, 3] -= out["steps"][:, 3].mean()
    times = int(np.ceil(seconds * RATE / size))
    for key in ("steps", "hips", "gun"):
        out[key] = np.tile(out[key], (times, 1))
    out["turns"] = np.tile(turns, (times, 1, 1))
    for t in range(1, len(out["turns"])):
        out["turns"][t] *= np.where((out["turns"][t] * out["turns"][t - 1]).sum(-1, keepdims=True) < 0, -1, 1)
    out["stands"] = np.tile(c["stands"][a:b], (times, 1))
    print(f"   {c['name']}: a double step of {size} frames, off by {best[0]:.2f}")
    return out


def holding(path, model):
    """How chest, shoulders and gun lie to each other in a take with a rifle, on average."""
    c = takes.clip({"take": path.stem, "for": "run"}, model, path.parent)
    q = [FLIP @ Rotation.from_quat(c["turns"][:, i]).as_matrix() @ FLIP for i in range(len(JOINTS) + 1)]
    chest = q[1 + JOINTS.index("Spine02")]
    back = chest.transpose(0, 2, 1)
    mean = lambda m: Rotation.from_matrix(m).mean().as_matrix()
    turns, _, _ = model.take(path, 0, 99)
    theirs = turns[:, model.at["Chest"]].transpose(0, 2, 1)
    joint = {name: q[1 + i] for i, name in enumerate(JOINTS)}
    hips = c["hips"] * [1, -1, 1]
    place = hips + carried(joint["Hip"], PLACE["Waist"] - PLACE["Hip"]) + carried(joint["Waist"], PLACE["Spine01"] - PLACE["Waist"]) + carried(joint["Spine01"], PLACE["Spine02"] - PLACE["Spine01"])
    return {"turn": mean(back @ q[0]), "at": np.median(np.einsum("tij,tj->ti", back, c["gun"] * [1, -1, 1] - place), 0),
        **{side: mean(theirs @ turns[:, model.at[side + "Shoulder"]]) for side in ("Left", "Right")}}


def main():
    folder, rifle, out = map(pathlib.Path, sys.argv[1:4])
    setup = json.loads(pathlib.Path(sys.argv[4] if len(sys.argv) > 4 else pathlib.Path(__file__).parent / "captures.json").read_text())
    model = Model(folder)
    hold = holding(rifle, model)
    clips = []
    for entry in setup["used"]:
        for mirrored in ((False, True) if setup.get("mirror") and not entry.get("armed") else (False,)):
            clips.append(clip(entry | {"mirrored": mirrored}, model, folder, hold))
    with open(out, "wb") as f:
        f.write(b"PKT1" + struct.pack("<3i", len(clips), sum(len(c["turns"]) for c in clips), len(JOINTS)) + IN_GAME.astype("<f4").tobytes())
        first = 0
        for c in clips:
            f.write(c["name"].encode()[:23].ljust(24, b"\0") + struct.pack("<3i", first, len(c["turns"]), c["is"]))
            first += len(c["turns"])
        for c in clips:
            for t, turns in enumerate(c["turns"]):
                f.write(np.r_[c["steps"][t], c["hips"][t], c["gun"][t]].astype("<f4").tobytes() + np.round(turns * 32767).astype("<i2").tobytes() + c["stands"][t].astype("<i2").tobytes())
    for c in clips:
        if not c["name"].endswith("m"):
            s = c["stands"]
            print(c["name"], len(s), "speed", " ".join(f"{np.linalg.norm(c['steps'][t:t + 8, :2], axis=1).mean() * 30:.0f}" for t in range(0, len(s), 8))[:90], "air %.2f stands %.2f s" % ((~s.any(1)).mean(), np.median([b - a for i in (0, 1) for a, b in runs_of(s[:, i])]) / RATE), "hips %.0f" % c["hips"][:, 2].mean())
    print(f"{len(clips)} captures, {first / RATE:.0f} seconds")


if __name__ == "__main__":
    main()
