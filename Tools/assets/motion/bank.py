"""Turns the movement of whole people into the bank that Core/MotionBank.h plays: Assets/Built/Motion/Guard.motion.

Usage: python bank.py CLIPS.json OUT.motion. Needs numpy. The takes themselves are not in the repository: they are .npz files
with turns G [frames, joints, 3, 3] and places P in cm (y up, facing z) of the SOMA skeleton at 30 frames a second, as
NVIDIA's Kimodo writes them, a model that learned from motion capture. CLIPS.json lists what to take, see Clip.

Everything is stored seen from the root: a point on the floor 8 cm behind the eyes that follows the way without the sway of
the steps, and turns with the gun or with the way. How somebody holds themselves is up to the game: the trunk, the eyes and
the hips are only stored as what they do besides standing still, and the feet as seen from hips that stand still.
"""
import json
import pathlib
import struct
import sys

import numpy as np

FPS = 30
TO_GAME = np.array([[0, 0, 1], [-1, 0, 0], [0, 1, 0]], float)  # to x forward, y right, z up
MIRROR = np.diag([1.0, -1.0, 1.0])
LEG = 84.3      # from hip to ankle in Core/Gait.h
SOLE = 1.0      # a boot is this much thicker than the foot of the recording, cm
ANKLE, BALL, HEEL = 8.0, 15.0, -5.0  # as in Gait::SoleAt
TOES = 7.5      # of a boot in front of the ball
UNDER = -0.5    # the middle between the ankles of somebody who stands, ahead of the hips: Gait::StandingAt
FIELDS = 58     # floats in a frame, see frame()


class Skeleton:
    def __init__(self, path):
        rest = np.load(path, allow_pickle=True)
        turns, places = rest["G"].astype(float), rest["P"].astype(float)
        self.turns = turns[0] if turns.ndim == 4 else turns
        places = places[0] if places.ndim == 3 else places
        self.names = [str(n) for n in rest["names"]]
        self.at = {n: i for i, n in enumerate(self.names)}
        a = self.at
        bones = [places[a["LeftLeg"]] - places[a["LeftShin"]], places[a["LeftShin"]] - places[a["LeftFoot"]]]
        self.scale = LEG / sum(np.linalg.norm(b) for b in bones)
        self.other = [a[n.replace("Left", "#").replace("Right", "Left").replace("#", "Right")] for n in self.names]

    def load(self, path, mirrored):
        take = np.load(path, allow_pickle=True)
        assert [str(n) for n in take["names"]] == self.names
        turns, places = take["G"].astype(float), take["P"].astype(float)
        turns = np.einsum("ij,tnjk,nkl,lm->tnim", TO_GAME, turns, self.turns.transpose(0, 2, 1), TO_GAME.T)
        places = np.einsum("ij,tnj->tni", TO_GAME, places) * self.scale
        if mirrored:
            turns = np.einsum("ij,tnjk,kl->tnil", MIRROR, turns[:, self.other], MIRROR)
            places = places[:, self.other] @ MIRROR
        return turns, places


def smooth(values, seconds):
    """A Gaussian over time, whose ends keep their speed."""
    sigma = seconds * FPS
    if sigma <= 0:
        return values
    reach = int(np.ceil(3 * sigma))
    weights = np.exp(-0.5 * (np.arange(-reach, reach + 1) / sigma) ** 2)
    weights /= weights.sum()
    flat = values.reshape(len(values), -1)
    before = 2 * flat[0] - flat[1:reach + 1][::-1] if len(flat) > reach else np.repeat(flat[:1], reach, 0)
    after = 2 * flat[-1] - flat[-reach - 1:-1][::-1] if len(flat) > reach else np.repeat(flat[-1:], reach, 0)
    long = np.concatenate([before, flat, after])
    out = np.stack([np.convolve(long[:, i], weights, "valid") for i in range(long.shape[1])], 1)
    return out.reshape(values.shape)


def about_up(degrees):
    c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
    out = np.zeros(np.shape(degrees) + (3, 3))
    out[..., 0, 0], out[..., 0, 1], out[..., 1, 0], out[..., 1, 1], out[..., 2, 2] = c, -s, s, c, 1
    return out


def tilt(turns):
    """Yaw to the right, bow forwards and roll to the right, as Gait::Tilt."""
    x, y = turns[..., :, 0], turns[..., :, 1]
    yaw = np.degrees(np.arctan2(x[..., 1], x[..., 0]))
    bow = -np.degrees(np.arcsin(np.clip(x[..., 2], -1, 1)))
    right = np.stack([-np.sin(np.radians(yaw)), np.cos(np.radians(yaw)), 0 * yaw], -1)
    roll = np.degrees(np.arctan2(-y[..., 2], np.sum(y * right, -1)))
    return np.stack([yaw, bow, roll], -1)


def yaw_of(v):
    return np.degrees(np.unwrap(np.arctan2(v[..., 1], v[..., 0]), axis=0))


class Clip:
    """One take: {"take": path, "name": ..., "set": "aim" | "carry" | "run" | "free", "from": s, "to": s, "tags": [...]}."""

    def __init__(self, skeleton, what, folder):
        self.what, self.set = what, what["set"]
        s = skeleton.at
        turns, places = skeleton.load(folder / what["take"], False)
        hands = places[:, s["LeftHand"]] - places[:, s["RightHand"]]
        left_handed = self.set == "aim" and np.median(np.sum(hands * turns[:, s["Chest"], :, 0], 1)) < 0
        self.mirrored = bool(what.get("mirror", False)) != bool(left_handed)
        if self.mirrored:
            turns, places = skeleton.load(folder / what["take"], True)
            hands = places[:, s["LeftHand"]] - places[:, s["RightHand"]]
        chest = yaw_of(turns[:, s["Chest"], :, 0])
        hips = (places[:, s["LeftLeg"]] + places[:, s["RightLeg"]]) / 2
        eyes = (places[:, s["LeftEye"]] + places[:, s["RightEye"]]) / 2
        if self.set == "aim":
            # The way they look. The line from hand to hand is some 30 degrees off, no real gun kept them on one line.
            off = np.angle(np.median(np.exp(1j * np.radians(chest - yaw_of(turns[:, s["Head"], :, 0])))), deg=True)
            facing = smooth(chest - off, 0.12)
        elif self.set == "run":
            speed = np.gradient(smooth(hips, 0.25), axis=0) * FPS
            facing = smooth(yaw_of(speed), 0.2)
        else:
            facing = smooth((chest + yaw_of(turns[:, s["Hips"], :, 0])) / 2, what.get("calm", 0.5))
        way = smooth(eyes[:, :2], what.get("calm", 0.3 if self.set == "aim" else 0.35))
        back = about_up(facing)[:, :2, 0] * 8.0
        root = np.concatenate([way - back, np.zeros((len(way), 1))], 1)
        into = about_up(-facing)

        def seen(at):
            return np.einsum("tij,tj->ti", into, at - root)

        def turned(joint):
            return np.einsum("tij,tjk->tik", into, turns[:, s[joint]])

        self.root, self.facing = root, facing
        self.neck = seen(eyes) - np.einsum("tij,j->ti", turned("Head"), [8.0, 0, 0]) + [0, 0, SOLE]  # what the head turns around
        self.hips = seen(hips) + [0, 0, SOLE]
        self.trunk = np.stack([tilt(turned("Chest")), tilt(turned("Hips")), tilt(turned("Head"))], 1)
        self.feet, self.knees, self.arms = [], [], []
        for side in ("Left", "Right"):
            foot, ankle = turned(side + "Foot"), seen(places[:, s[side + "Foot"]]) + [0, 0, SOLE]
            toes = tilt(turned(side + "ToeBase"))
            angles = tilt(foot)
            pitch = angles[:, 1]  # the heel up
            front = np.stack([np.cos(np.radians(angles[:, 0])), np.sin(np.radians(angles[:, 0])), 0 * pitch], 1)
            c, n = np.cos(np.radians(pitch))[:, None], np.sin(np.radians(pitch))[:, None]
            up = np.array([0, 0, 1.0])
            x, z = front * c - up * n, up * c + front * n
            pivot = np.where(pitch > 0, BALL, HEEL)[:, None]
            ground = ankle - (front * pivot - x * pivot + z * ANKLE)
            world = root + np.einsum("tij,tj->ti", about_up(facing), ground)
            self.feet.append(dict(raw=ground, ground=ground, world=world, yaw=np.degrees(np.unwrap(np.radians(angles[:, 0]))), pitch=pitch,
                                  bend=np.clip(pitch - toes[:, 1], -15, 55)))
            hip = seen(places[:, s[side + "Leg"]])
            knee, line = seen(places[:, s[side + "Shin"]]) - hip, ankle - hip
            line /= np.linalg.norm(line, axis=1, keepdims=True)
            out = knee - line * np.sum(knee * line, 1, keepdims=True)
            self.knees.append(smooth(out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-6), 0.06))
            chest_turn, chest_at = turned("Chest"), seen(places[:, s["Chest"]])
            inside = np.swapaxes(chest_turn, 1, 2)
            self.arms.append([np.einsum("tij,tj->ti", inside, seen(places[:, s[side + j]]) - chest_at) for j in ("ForeArm", "Hand")]
                             + [np.einsum("tij,tjk->tik", inside, turned(side + "Hand"))])
        self.calm = self.still()
        self.plant()
        a, b = what.get("from", 0.0), what.get("to", 1e9)
        self.keep = slice(int(round(a * FPS)), min(int(round(b * FPS)) + 1, len(root)))

    def stance(self, place, first, last):
        """Where somebody who holds himself as the guards of the game do would have put this foot: with the weight over the feet, and
        those not much wider apart than the hips. The recorded ones often stand with their legs wide open."""
        speed = np.linalg.norm(np.gradient(self.root[:, :2], axis=0), axis=1) * FPS + np.abs(np.gradient(self.facing)) * FPS
        when = first + int(np.argmin(speed[first:last + 1] + 0.01 * np.arange(last - first, -1, -1)))
        hips = self.calm[2]
        seen = about_up(-self.facing[when]) @ (place - self.root[when]) - [hips[0], hips[1], 0]
        wide = abs(seen[1])
        seen[0] += UNDER - self.ankles
        seen[1] = np.sign(seen[1]) * (min(wide, 13.0) + 0.3 * max(wide - 13.0, 0.0))
        return about_up(self.facing[when]) @ (seen + [hips[0], hips[1], 0]) + self.root[when]

    def plant(self):
        """Feet that stand do not move at all and lie on the floor."""
        quiet = self.quiet()
        self.ankles = float(np.mean([np.median(f["ground"][quiet, 0]) for f in self.feet]) - self.calm[2][0])
        for foot in self.feet:
            world, count = foot["world"], len(foot["world"])
            speed = np.linalg.norm(np.gradient(smooth(world[:, :2], 0.03), axis=0), axis=1) * FPS
            low = np.percentile(world[:, 2], 20)
            stands = (speed < 42) & (world[:, 2] < low + 2.6)
            for i in range(1, count - 1):  # one frame alone is noise
                stands[i] = stands[i - 1] if stands[i - 1] == stands[i + 1] else stands[i]
            foot["stands"] = stands
            shift = np.zeros((count, 3))
            i = 0
            spans = []
            while i < count:
                if not stands[i]:
                    i += 1
                    continue
                j = i
                while j + 1 < count and stands[j + 1]:
                    j += 1
                middle = np.median(world[i:j + 1], 0)
                middle = self.stance(np.append(middle[:2], 0.0), i, j)
                shift[i:j + 1] = np.append(middle[:2], 0.0) - world[i:j + 1]
                spans.append((i, j))
                i = j + 1
            # Between two stands the correction goes over from one to the other.
            for k in range(len(spans) + 1):
                a = spans[k - 1][1] if k else -1
                b = spans[k][0] if k < len(spans) else count
                for i in range(a + 1, b):
                    t = (i - a) / (b - a)
                    t = t * t * (3 - 2 * t)
                    before = shift[a] if a >= 0 else (shift[b] if b < count else np.zeros(3))
                    after = shift[b] if b < count else before
                    shift[i] = before * (1 - t) + after * t
            # The share of a step that is over, from leaving the ground to coming down.
            done = np.ones(count)
            for k in range(len(spans) + 1):
                a = spans[k - 1][1] if k else -1
                b = spans[k][0] if k < len(spans) else count
                done[a + 1:b] = (np.arange(a + 1, b) - a) / (b - a)
            foot["done"] = done
            # The boots are longer than a bare foot, and their toes straighten as Gait::Solve has it: they must not dip into the floor.
            bend = np.clip(foot["pitch"], 0, 52) * (1 - np.clip(done * 4, 0, 1) ** 2 * (3 - 2 * np.clip(done * 4, 0, 1)))
            clear = np.where(foot["pitch"] > 0, TOES * np.sin(np.radians(np.maximum(foot["pitch"] - bend, 0))), 4.0 * np.sin(np.radians(-foot["pitch"])))
            clear = np.where(stands, 0, clear)
            foot["moved"] = float(np.abs(shift).max())
            world = world + shift
            world[:, 2] = np.maximum(world[:, 2], clear)
            foot["world"] = world
            foot["ground"] = np.einsum("tij,tj->ti", about_up(-self.facing), world - self.root)

    def quiet(self):
        """The frames in which they stand and nothing happens, or all of them if they never do."""
        speed = np.linalg.norm(np.gradient(self.root[:, :2], axis=0), axis=1) * FPS
        turning = np.abs(np.gradient(self.facing)) * FPS
        quiet = (speed < 12) & (turning < 25)
        return quiet if quiet.sum() > 10 else np.ones(len(quiet), bool)

    def still(self):
        """How they stand then: the trunk, the neck and the hips."""
        quiet = self.quiet()
        return [np.median(v[quiet], 0) for v in (self.trunk, self.neck, self.hips)]

    def rows(self):
        """The floats of every frame."""
        trunk, neck, hips = self.calm
        count = len(self.root)
        out = np.zeros((count, FIELDS), np.float32)
        step = np.zeros((count, 3))
        ahead = np.diff(self.root[:, :2], axis=0)
        inside = about_up(-self.facing)[:, :2, :2]
        step[:-1, :2] = np.einsum("tij,tj->ti", inside[:-1], ahead)
        step[:-1, 2] = np.diff(self.facing)
        step[-1] = step[-2]
        out[:, 0:3] = step
        out[:, 3:6] = self.neck - neck
        out[:, 6:15] = (self.trunk - trunk).reshape(count, 9)
        out[:, 15:18] = self.hips - hips
        at = 18
        for i in range(2):
            foot = self.feet[i]
            out[:, at:at + 3] = foot["ground"] - [hips[0], hips[1], 0]
            out[:, at + 3], out[:, at + 4], out[:, at + 5], out[:, at + 6] = foot["yaw"], foot["pitch"], foot["done"], foot["stands"]
            out[:, at + 7:at + 10] = self.knees[i]
            at += 10
        for i in range(2):
            elbow, wrist, hand = self.arms[i]
            out[:, at:at + 3], out[:, at + 3:at + 6], out[:, at + 6:at + 9] = elbow, wrist, tilt(hand)
            at += 9
        assert at <= FIELDS
        return out[self.keep]


def main():
    listing = json.loads(pathlib.Path(sys.argv[1]).read_text())
    folder = pathlib.Path(listing["folder"])
    skeleton = Skeleton(listing["rest"])
    clips = [Clip(skeleton, what, folder) for what in listing["clips"]]
    table, frames, first = b"", [], 0
    for c in clips:
        rows = c.rows()
        name = c.what["name"].encode()[:31]
        sets = {"aim": 0, "carry": 1, "run": 2, "free": 3}
        table += struct.pack("<32siii", name, first, len(rows), sets[c.set])
        frames.append(rows)
        first += len(rows)
        print("%-16s %4d frames, %s%s" % (c.what["name"], len(rows), "mirrored, " if c.mirrored else "",
                                          "feet moved up to %.1f %.1f cm" % tuple(f["moved"] for f in c.feet)))
    frames = np.concatenate(frames)
    with open(sys.argv[2], "wb") as out:
        out.write(struct.pack("<4siiif", b"PKM1", len(clips), len(frames), FIELDS, FPS) + table)
        out.write(frames.astype("<f4").tobytes())
    print(len(frames), "frames,", pathlib.Path(sys.argv[2]).stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main()
