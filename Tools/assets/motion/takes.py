"""Writes whole takes of movement as Content/Motion/Invaders.motion, which Core/Takes.h reads.

Usage: python takes.py FOLDER ../../../Content/Motion/Invaders.motion. Needs numpy and scipy.
FOLDER holds rest.npz (the model's skeleton at rest) and one NAME.npz for each take of takes.json: G turns of all joints in the
world, P their places in cm, contacts, 30 frames a second. The takes are not in the repository. takes.json has the prompts they
were made from with NVIDIA's motion model Kimodo-SOMA-RP-v1.2, the list of those that are used and for what, and the measures of
the soldier (see Tools/assets/build_soldier.py) and of how his hands lie on a rifle.

The soldier's joints turn away from his rest pose as those of the take do from theirs. Which hand has the trigger is up to the
model, so takes with the left one are mirrored. The gun lies between the hands of the take, and closer where his arms are shorter.
"""
import json
import pathlib
import struct
import sys

import numpy as np
from scipy.interpolate import CubicSpline
from scipy.ndimage import gaussian_filter1d
from scipy.spatial.transform import Rotation

RATE = 30
SIZE = .938  # of the soldier against the body of the model
ARM = 46 / 57
KINDS = {"aim": 1, "carry": 2, "crouch": 4, "wary": 8, "run": 10, "both": 11, "alert": 9, "limp left": 32, "limp right": 64, "vault": 128,
    "climb": 256, "climb aimed": 512, "descend": 1024, "descend aimed": 2048}
RESTS = 16
SIDES = (("L", "Left"), ("R", "Right"))
JOINTS = ["Hip", "Waist", "Spine01", "Spine02", "NeckTwist01", "NeckTwist02", "Head"] + [
    f"{side}_{bone}" for side in "LR" for bone in ("Clavicle", "Thigh", "Calf", "Foot", "ToeBase")]
MODEL = {"Hip": "Hips", "Waist": "Spine1", "Spine01": "Spine2", "Spine02": "Chest", "NeckTwist01": "Neck1", "NeckTwist02": "Neck2", "Head": "Head"}
for short, long in SIDES:
    MODEL |= {f"{short}_{ours}": long + theirs for ours, theirs in (("Clavicle", "Shoulder"), ("Upperarm", "Arm"), ("Forearm", "ForeArm"), ("Hand", "Hand"),
        ("Thigh", "Leg"), ("Calf", "Shin"), ("Foot", "Foot"), ("ToeBase", "ToeBase"))}
# The model has x to the left, y up and z ahead. Here x is ahead, y to the left and z up, and the game has y to the right.
AXES = np.array([[0, 0, 1], [1, 0, 0], [0, 1, 0.0]])
FLIP = np.diag([1, -1, 1.0])

SETUP = json.loads((pathlib.Path(__file__).parent / "takes.json").read_text())
NAMES = list(SETUP["soldier"])
PARENT = {name: bone["parent"] for name, bone in SETUP["soldier"].items()}
PLACE = {name: np.array(bone["at"]) for name, bone in SETUP["soldier"].items()}
IN_GAME = np.array([SETUP["in game"][joint] for joint in JOINTS], float)
HOLDS = {name: {key: np.array(value) for key, value in hold.items()} for name, hold in SETUP["holds"].items()}


def smooth(values, sigma):
    return gaussian_filter1d(values, sigma, axis=0, mode="nearest")


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def between(a, b):
    """The shortest turn from one direction to the other."""
    a, b = unit(np.asarray(a, float)), unit(np.asarray(b, float))
    axis = np.cross(a, b)
    size = np.linalg.norm(axis)
    return np.eye(3) if size < 1e-9 else Rotation.from_rotvec(axis / size * np.arctan2(size, a @ b)).as_matrix()


def carried(turns, v):
    return np.einsum("tij,j->ti", turns, v)


def frame(along, across):
    x = unit(along)
    y = unit(across - x * (x @ across))
    return np.stack([x, y, np.cross(x, y)], 1)


class Model:
    """The skeleton of the motion model at rest."""

    def __init__(self, folder):
        rest = np.load(folder / "rest.npz")
        self.names = [str(name) for name in rest["names"]]
        self.at = {name: i for i, name in enumerate(self.names)}
        self.places = rest["P"].reshape(-1, 3) @ AXES.T
        self.turns = rest["G"].reshape(-1, 3, 3)
        self.offsets = self.limbs()

    def place(self, name):
        return self.places[self.at[name]]

    def limbs(self):
        """What brings the soldier's straight limbs of the rest pose into the directions of the model's."""
        out = {}
        for short, long in SIDES:
            for chain in (("Upperarm", "Forearm", "Hand"), ("Thigh", "Calf", "Foot")):
                turn = np.eye(3)
                for a, b in zip(chain[:-1], chain[1:]):
                    a, b = f"{short}_{a}", f"{short}_{b}"
                    turn = between(turn @ (PLACE[b] - PLACE[a]), self.place(MODEL[b]) - self.place(MODEL[a])) @ turn
                    out[a] = turn
            theirs = frame(self.place(long + "HandMiddle1") - self.place(long + "Hand"), self.place(long + "HandPinky1") - self.place(long + "HandIndex1"))
            ours = frame(PLACE[short + "_Mid1"] - PLACE[short + "_Hand"], PLACE[short + "_Pinky1"] - PLACE[short + "_Index1"])
            out[short + "_Hand"] = theirs @ ours.T
        return out

    def take(self, path, start, end, other_hand=None):
        """Turns away from rest, and places, from a second to another. Mirrored if the other hand has the gun, which it finds out itself."""
        data = np.load(path)
        first, last = int(np.ceil(start * RATE - 1e-6)), min(int(np.ceil(end * RATE)), len(data["G"]) - 1)
        turns = AXES @ (data["G"].astype(float) @ self.turns.transpose(0, 2, 1)[None]) @ AXES.T
        places = data["P"].astype(float) @ AXES.T
        across = places[:, self.at["LeftArm"]] - places[:, self.at["RightArm"]]
        ahead = unit(np.cross(across, [0, 0, 1.0]))
        if other_hand is None:
            other_hand = np.median(((places[:, self.at["LeftHand"]] - places[:, self.at["RightHand"]]) * ahead).sum(1)) < 0
        if other_hand:
            other = [self.at[name.replace("Left", "#").replace("Right", "Left").replace("#", "Right")] for name in self.names]
            places, turns = places[:, other] * [1, -1, 1], FLIP @ turns[:, other] @ FLIP
        return turns[first:last], places[first:last], other_hand


def follow(turns, hips):
    """All joints along the skeleton."""
    out, full = {}, {}
    for name in NAMES:
        parent = PARENT[name]
        full[name] = turns[name] if name in turns else full[parent]
        out[name] = hips if name == "Hip" else out[parent] + carried(full[parent], PLACE[name] - PLACE[parent])
    return out


def reach(turns, at, side, goal):
    """Bends a leg until the ankle is where it should be."""
    hip, knee, ankle = (f"{side}_{bone}" for bone in ("Thigh", "Calf", "Foot"))
    thigh, shin = PLACE[knee] - PLACE[hip], PLACE[ankle] - PLACE[knee]
    a, b = np.linalg.norm(thigh), np.linalg.norm(shin)
    way = goal - at[hip]
    far, most = np.linalg.norm(way, axis=1), (a + b) * .999
    soft = most * .965
    far = np.where(far > soft, soft + (most - soft) * (1 - np.exp(-(far - soft) / (most - soft))), far)
    x, bent = unit(way), at[knee] - at[hip]
    y = unit(bent - x * (x * bent).sum(-1, keepdims=True))
    share = np.clip((a * a + far * far - b * b) / (2 * a * far), -1, 1)[:, None]
    middle = x * (a * share) + y * (a * np.sqrt(1 - share * share))
    end = x * far[:, None]
    for name, bone, to in ((hip, thigh, middle), (knee, shin, end - middle)):
        turns[name] = np.array([between(p, q) for p, q in zip(carried(turns[name], bone), to)]) @ turns[name]


def rifle(turns, at, places, model, hold):
    """Where the gun is: turned as the hand at the trigger, then so that the other one is on it, and off the plate."""
    shoulders = (at["L_Upperarm"] + at["R_Upperarm"]) / 2
    theirs = (places[:, model.at["LeftArm"]] + places[:, model.at["RightArm"]]) / 2
    hands = {short: shoulders + (places[:, model.at[long + "Hand"]] - theirs) * ARM for short, long in SIDES}
    gun = np.einsum("tij,kj->tik", turns["R_Hand"], hold["R_Hand"])
    gun = np.array([between(a, b) @ q for a, b, q in zip(carried(gun, hold["L_at"] - hold["R_at"]), hands["L"] - hands["R"], gun)])
    q = Rotation.from_matrix(gun).as_quat()
    for t in range(1, len(q)):
        q[t] *= np.sign(q[t] @ q[t - 1]) or 1
    gun = Rotation.from_quat(smooth(q, .05 * RATE)).as_matrix()
    origin = (hands["L"] + hands["R"]) / 2 - carried(gun, (hold["L_at"] + hold["R_at"]) / 2)
    origin = shoulders + smooth(origin - shoulders, .03 * RATE)
    chest, need = turns["Spine02"], np.zeros(len(origin))
    for point in ((-22, 0, 0), (-10, 0, -3), (0, 0, 0), (12, 0, 0), (6, 0, -18)):
        inside = np.einsum("tji,tj->ti", chest, origin + carried(gun, np.array(point, float)) - at["Spine02"]) + PLACE["Spine02"]
        before = (np.abs(inside[:, 1]) < 17) & (inside[:, 2] > 104) & (inside[:, 2] < 146)
        need = np.maximum(need, np.where(before, np.where(inside[:, 2] < 128, 28.0, 22.0) - inside[:, 0], 0))
    origin = origin + chest[:, :, 0] * smooth(need, 3)[:, None]
    length = sum(np.linalg.norm(PLACE[b] - PLACE[a]) for a, b in (("L_Upperarm", "L_Forearm"), ("L_Forearm", "L_Hand")))
    for _ in range(3):
        pull = 0
        for side in "LR":
            way = origin + carried(gun, hold[side + "_at"]) - at[side + "_Upperarm"]
            far = np.linalg.norm(way, axis=1)
            pull = pull - way / far[:, None] * np.maximum(far - length * .93, 0)[:, None]
        origin = origin + smooth(pull, 3)
    return gun, origin


def upright(yaw):
    c, s, o = np.cos(yaw), np.sin(yaw), np.zeros_like(yaw)
    return np.stack([np.stack([c, -s, o], -1), np.stack([s, c, o], -1), np.stack([o, o, o + 1], -1)], -2)


def mended(stands):
    """Without gaps and blips of a frame or two."""
    x = stands.astype(int)
    for t in range(2, len(x) - 2):
        if not x[t] and x[t - 1] and (x[t + 1] or x[t + 2]):
            x[t] = 1
    for t in range(1, len(x) - 2):
        if x[t] and not x[t - 1] and not (x[t + 1] and x[t + 2]):
            x[t] = 0
    return x > 0


def clip(entry, model, folder):
    """One take on the soldier, seen from the floor under his hips, turned as he faces."""
    theirs, places, mirrored = model.take(folder / f"{entry['take']}.npz", entry.get("from", 0), entry.get("to", 99), entry.get("mirrored"))
    turns = {name: theirs[:, model.at[joint]] @ model.offsets.get(name, np.eye(3)) for name, joint in MODEL.items()}
    toes = [model.at[side + "ToeBase"] for side in ("Left", "Right")]
    floor = np.percentile(places[:, toes, 2].min(1), 8)
    here = lambda p: (p - [0, 0, floor]) * SIZE + [0, 0, 5.0]
    middle = here((places[:, model.at["LeftLeg"]] + places[:, model.at["RightLeg"]]) / 2)
    hips = middle - carried(turns["Hip"], (PLACE["L_Thigh"] + PLACE["R_Thigh"]) / 2 - PLACE["Hip"])
    at = follow(turns, hips)
    for (side, _), toe in zip(SIDES, toes):
        reach(turns, at, side, here(places[:, toe]) - carried(turns[side + "_Foot"], PLACE[side + "_ToeBase"] - PLACE[side + "_Foot"]))
    at = follow(turns, hips)
    if entry["for"] == "vault":  # his left hand is on the wall, and the right one has the gun before his chest
        gun = turns["Spine02"] @ Rotation.from_euler("zy", [38, 22], degrees=True).as_matrix()
        origin = at["Spine02"] + carried(turns["Spine02"], np.array([25, -9, -4.0]))
    else:
        gun, origin = rifle(turns, at, places, model, HOLDS["rifle"])

    yaw = lambda turn: np.unwrap(np.arctan2(turn[:, 1, 0], turn[:, 0, 0]))
    trunk = (yaw(turns["Hip"]) + yaw(turns["Spine02"])) / 2
    middling = lambda angles: np.angle(np.exp(1j * angles).mean())
    if entry["for"] in ("carry", "run", "wary", "climb", "descend") or entry.get("face") == "way":
        speed = np.gradient(smooth(hips[:, :2], 6), axis=0) * RATE
        moves = np.linalg.norm(speed, axis=1) > 70
        off = np.clip(middling(np.arctan2(speed[moves, 1], speed[moves, 0]) - trunk[moves]), -.45, .45) if moves.sum() > 15 else 0
    else:
        level = np.abs(np.degrees(np.arcsin(gun[:, 2, 0]))) < 18
        off = middling(yaw(gun)[level] - trunk[level]) if level.any() else 0
    face = smooth(trunk + off, 4)
    if entry["for"] == "vault":  # straight over it, however his trunk turns
        whole = hips[-1] - hips[0]
        face = np.full(len(hips), np.arctan2(whole[1], whole[0]))
    root = hips * [1, 1, 0]
    root[:, :2] = smooth(root[:, :2], 2)
    balls = np.stack([at["L_ToeBase"], at["R_ToeBase"]], 1)
    stands = (np.linalg.norm(np.gradient(balls, axis=0), axis=2) * RATE < 45) & (balls[:, :, 2] < 7.5)

    back = upright(-face)
    steps, turned = np.einsum("tij,tj->ti", back[:-1], np.diff(root, axis=0)), np.diff(face)
    q = Rotation.from_matrix((FLIP @ np.stack([back @ turn for turn in (gun, *(turns[joint] for joint in JOINTS))], 1) @ FLIP).reshape(-1, 3, 3)).as_quat().reshape(len(face), -1, 4)
    for t in range(1, len(q)):
        q[t] *= np.where((q[t] * q[t - 1]).sum(-1, keepdims=True) < 0, -1, 1)
    game = np.array([1, -1, 1.0])
    use = entry["for"]
    if mirrored and use.startswith("limp"):
        use = "limp right" if use == "limp left" else "limp left"
    out = {"name": entry["take"], "is": KINDS[use] | (RESTS if entry.get("rests") else 0), "turns": q, "stands": np.stack([mended(s) for s in stands.T], 1),
        "steps": np.c_[np.vstack([steps, steps[-1:]]) * game, -np.degrees(np.append(turned, turned[-1]))],
        "gun": np.einsum("tij,tj->ti", back, origin - root) * game}
    out["hips"] = legs_of_the_game(np.einsum("tij,tj->ti", back, hips - root) * game, q[:, 1:])
    return out


def legs_of_the_game(hips, turns):
    """His hips so high that the lower foot of his longer legs in the game is as high as in the take."""
    full = Rotation.from_quat(turns.reshape(-1, 4)).as_matrix().reshape(len(turns), -1, 3, 3)
    joint = JOINTS.index
    plain = np.array([PLACE[name] * [1, -1, 1] for name in JOINTS])

    def balls(places, start):
        out = []
        for side in "LR":
            chain = ["Hip"] + [f"{side}_{bone}" for bone in ("Thigh", "Calf", "Foot", "ToeBase")]
            out.append(start[:, 2] + sum((full[:, joint(a)] @ (places[joint(b)] - places[joint(a)]))[:, 2] for a, b in zip(chain[:-1], chain[1:])))
        return np.stack(out, 1)

    middle = hips + full[:, 0] @ ((plain[joint("L_Thigh")] + plain[joint("R_Thigh")]) / 2 - plain[0])
    was, now, row = balls(plain, hips), balls(IN_GAME, middle), np.arange(len(hips))
    lower = was.argmin(1)
    middle[:, 2] += smooth(was[row, lower] - now[row, lower], 2.5)
    return middle


def main():
    folder, out = map(pathlib.Path, sys.argv[1:3])
    model = Model(folder)
    clips = [clip(entry, model, folder) for entry in SETUP["used"]]
    with open(out, "wb") as f:
        f.write(b"PKT1" + struct.pack("<3i", len(clips), sum(len(c["turns"]) for c in clips), len(JOINTS)) + IN_GAME.astype("<f4").tobytes())
        first = 0
        for c in clips:
            f.write(c["name"].encode()[:23].ljust(24, b"\0") + struct.pack("<3i", first, len(c["turns"]), c["is"]))
            first += len(c["turns"])
        for c in clips:
            for t, turns in enumerate(c["turns"]):
                f.write(np.r_[c["steps"][t], c["hips"][t], c["gun"][t]].astype("<f4").tobytes() + np.round(turns * 32767).astype("<i2").tobytes() + c["stands"][t].astype("<i2").tobytes())
    print(f"{len(clips)} takes, {first / RATE:.0f} seconds")


if __name__ == "__main__":
    main()
