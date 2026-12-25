"""MakeHuman's body, shaped by its CC0 targets and moved into the game's skeleton.

Two frames are used. MakeHuman's own: x left, y up, z forward, decimetres. The work frame, which is also Blender's:
x forward, y left, z up, centimetres. The game's is the work frame with y turned round, see flip().
"""
import gzip
import json
import pathlib

import numpy as np

SIDES = ("Left", "Right")
FINGERS = ("Thumb", "Index", "Middle", "Ring", "Pinky")


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def frame(origin, x, y, z):
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x, y, z, origin
    return m


def along(low, high, front, side):
    """z from the low joint to the high one, x as close to the front as that allows. y is the game's right for the game
    and so, in this right-handed frame, z cross x."""
    z = unit(np.subtract(high, low))
    y = unit(np.cross(z, front))
    return frame(low, np.cross(y, z), y, z)


def flip(m):
    """Between the work frame and the game's, for a transform."""
    s = np.diag([1.0, -1.0, 1.0, 1.0])
    return s @ m @ s


class Body:
    """All 19158 points of the base mesh with its helpers, because the clothes are attached to them."""

    def __init__(self, data):
        self.data = pathlib.Path(data)
        points, uvs, self.faces, self.face_uvs, self.groups, group = [], [], [], [], {}, None
        for line in open(self.data / "3dobjs" / "base.obj", encoding="utf-8"):
            word = line.split()
            if not word:
                continue
            if word[0] == "v":
                points.append([float(a) for a in word[1:4]])
            elif word[0] == "vt":
                uvs.append([float(a) for a in word[1:3]])
            elif word[0] == "g":
                group = word[1]
            elif word[0] == "f":
                corner = [a.split("/") for a in word[1:]]
                if group == "body":
                    self.faces.append([int(a[0]) - 1 for a in corner])
                    self.face_uvs.append([int(a[1]) - 1 for a in corner])
                self.groups.setdefault(group, set()).update(int(a[0]) - 1 for a in corner)
        self.points, self.uvs = np.array(points), np.array(uvs)
        rig = json.load(open(self.data / "rigs" / "standard" / "weights.game_engine.json", encoding="utf-8"))["weights"]
        self.names = [name for name in rig if rig[name]]
        self.weights = np.zeros((len(points), len(self.names)))
        for b, name in enumerate(self.names):
            for vertex, weight in rig[name]:
                self.weights[vertex, b] = weight
        self.weights /= np.maximum(self.weights.sum(1, keepdims=True), 1e-9)

    def shape(self, targets):
        """Adds targets: {path below data/targets: amount}."""
        for name, amount in targets.items():
            for line in gzip.open(self.data / "targets" / (name + ".target.gz"), "rt", encoding="utf-8"):
                word = line.split()
                if word and word[0][0] != "#":
                    self.points[int(word[0])] += amount * np.array([float(a) for a in word[1:4]])

    def joint(self, name):
        return self.points[sorted(self.groups["joint-" + name])].mean(0)

    def fit(self, mhclo):
        """Puts a MakeHuman garment on this body. Returns its points and the weights they inherit."""
        scale, rows, reading, removed = np.ones(3), [], False, []
        for line in open(mhclo, encoding="utf-8", errors="replace"):
            word = line.split()
            if not word:
                continue
            if word[0] in ("x_scale", "y_scale", "z_scale"):
                axis = "xyz".index(word[0][0])
                a, b = int(word[1]), int(word[2])
                scale[axis] = abs(self.points[a, axis] - self.points[b, axis]) / float(word[3])
            elif word[0] == "verts":
                reading = True
            elif reading and (word[0].lstrip("-").isdigit()) and len(word) in (1, 6, 9):
                rows.append([float(a) for a in word] if len(word) > 1 else [float(word[0])] * 3 + [1, 0, 0, 0, 0, 0])
            elif reading and rows:
                reading = False
        rows = np.array([row + [0.0] * (9 - len(row)) for row in rows])
        near, share, offset = rows[:, :3].astype(int), rows[:, 3:6], rows[:, 6:9]
        points = np.einsum("nk,nkd->nd", share, self.points[near]) + offset * scale
        share = np.clip(share, 0, None) + 1e-6
        weights = np.einsum("nk,nkb->nb", share / share.sum(1, keepdims=True), self.weights[near])
        return points, weights


def read_obj(path):
    points, uvs, faces, face_uvs = [], [], [], []
    for line in open(path, encoding="utf-8", errors="replace"):
        word = line.split()
        if not word:
            continue
        if word[0] == "v":
            points.append([float(a) for a in word[1:4]])
        elif word[0] == "vt":
            uvs.append([float(a) for a in word[1:3]])
        elif word[0] == "f":
            corner = [a.split("/") for a in word[1:]]
            faces.append([int(a[0]) - 1 for a in corner])
            face_uvs.append([int(a[1]) - 1 for a in corner])
    return np.array(points), np.array(uvs), faces, face_uvs


# ---------------------------------------------------------------- the skeleton

# Bones that came later, where they turn in the bind pose; their axes are those of the body. As in Core/PersonRig.h.
EXTRA = {"Belly": (0, 0, 105), "LeftClavicle": (1, 3, 143), "RightClavicle": (1, -3, 143), "LeftToes": (11, 11, 3), "RightToes": (11, -11, 3),
         "Spine1": (-3, 0, 104), "Spine2": (-3.5, 0, 118), "Spine3": (-4, 0, 132)}


def bone_names():
    names = ["Root", "Hips", "Torso", "Neck", "Head"]
    for side in SIDES:
        names += [side + part for part in ("UpperArm", "UpperArmTwist", "Elbow", "Forearm", "ForearmTwist", "Hand")]
        names += [f"{side}{finger}{i}" for finger in FINGERS for i in (1, 2, 3)]
        names += [side + part for part in ("Thigh", "Knee", "Shin", "Foot")]
    return names + list(EXTRA)


BONES = bone_names()
INDEX = {name: i for i, name in enumerate(BONES)}


# Where the game has the joints of somebody standing: BodyPose::LegPoint and BodyZones, right side, in the work frame.
HIP, KNEE, ANKLE, TOES = np.array([0, -9, 92.0]), np.array([2, -10, 50.0]), np.array([-2, -10, 8.0]), np.array([13, -11, 4.0])
SHOULDER = np.array([0, -20, 142.0])
UPPER_ARM, FOREARM = 26.0, 26.0
FOOT_SLOPE = .2606


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


class Fitted:
    """A shaped body moved into the bind pose of the game: standing, arms hanging away from the body."""

    def __init__(self, body, hand_scale=1.0):
        self.body = body
        joint = {name[6:]: self.to_work(body.joint(name[6:])) for name in body.groups if name.startswith("joint-")}
        self.ground = min(self.to_work(body.points[sorted(body.groups["body"])])[:, 2])
        for p in joint.values():
            p[2] -= self.ground
        self.joint = joint
        self.bind = {"Root": np.eye(4)} | {name: frame(at, [1, 0, 0], [0, 1, 0], [0, 0, 1]) for name, at in EXTRA.items()}
        for name in ("Torso", "Neck", "Head"):
            self.bind[name] = np.eye(4)
        self.bind["Hips"] = frame([0, 0, HIP[2]], [1, 0, 0], [0, 1, 0], [0, 0, 1])
        self.bind["Neck"] = frame([-1, 0, 150], [1, 0, 0], [0, 1, 0], [0, 0, 1])
        self.moves = {}  # MakeHuman's bones to the transform that carries their skin into the bind pose
        self.torso_map(joint)
        for side, letter, sign in (("Left", "l", 1), ("Right", "r", -1)):
            self.limbs(joint, side, letter, sign, hand_scale)

    @staticmethod
    def to_work(points):
        p = np.asarray(points, float)
        return np.stack([p[..., 2], p[..., 0], p[..., 1]], -1) * 10.0

    def torso_map(self, joint):
        crown = self.to_work(self.body.points[sorted(self.body.groups["body"])])[:, 2].max() - self.ground
        here = [0, joint["r-upper-leg"][2], joint["r-shoulder"][2], joint["r-eye"][2], crown]
        self.heights = (np.array(here), np.array([0, HIP[2], SHOULDER[2], 166.0, 178.2]))
        self.widen = SHOULDER[1] / joint["r-shoulder"][1]
        # The game's torso stands on one axis, where MakeHuman's has a deep curve and its head far forward.
        k = crown / 174.8
        self.back = (np.array([0, 85, 97, 112, 127, 139, 150, 163, 180]) * k, np.array([-1.0, -1.2, -3.6, -4.2, -3.6, -3.0, -4.6, -5.6, -5.6]))

    def torso(self, p):
        z = p[:, 2]
        head = smooth((z - self.heights[0][2]) / (self.heights[0][3] - self.heights[0][2]) * 1.6)
        wide = 1 + (self.widen - 1) * (1 - head)
        out = np.stack([p[:, 0] + np.interp(z, *self.back), p[:, 1] * wide, np.interp(z, *self.heights)], -1)
        return out

    def limbs(self, joint, side, letter, sign, hand_scale):
        mirror = np.array([1, -sign, 1.0])
        at = lambda name: joint[f"{letter}-{name}"]
        front = np.array([1.0, 0, 0])

        def carry(name, low, high, new_low, new_high, hint_old, hint_new, thick=1.0):
            old, new = along(low, high, hint_old, sign), along(new_low, new_high, hint_new, sign)
            stretch = np.linalg.norm(np.subtract(new_high, new_low)) / np.linalg.norm(np.subtract(high, low))
            self.moves[name] = new @ np.diag([thick, thick, stretch, 1]) @ np.linalg.inv(old)
            return new

        # Arms keep the direction MakeHuman gives them.
        shoulder, elbow, wrist = at("shoulder"), at("elbow"), at("hand")
        new_shoulder = SHOULDER * mirror
        new_elbow = new_shoulder + unit(elbow - shoulder) * UPPER_ARM
        new_wrist = new_elbow + unit(wrist - elbow) * FOREARM
        # Both halves of the arm look where the elbow bends to, so that bending it is a turn around y alone.
        bend_upper, bend_lower = wrist - elbow, shoulder - elbow
        upper = carry("upperarm_" + letter, elbow, shoulder, new_elbow, new_shoulder, bend_upper, bend_upper)
        lower = carry("lowerarm_" + letter, wrist, elbow, new_wrist, new_elbow, bend_lower, bend_lower)
        self.bind[side + "UpperArm"] = self.bind[side + "UpperArmTwist"] = upper
        self.bind[side + "Forearm"] = self.bind[side + "ForearmTwist"] = lower

        half = unit(upper[:3, 2] + lower[:3, 2])
        yy = unit(np.cross(half, upper[:3, 0] + lower[:3, 0]))
        self.bind[side + "Elbow"] = frame(new_elbow, np.cross(yy, half), yy, half)

        # The hand: -z towards the fingers, x towards the thumb.
        knuckle = [at(f"finger-{f}-1") for f in (2, 3, 4, 5)]
        up = unit(wrist - np.mean(knuckle, 0))
        thumb = unit(knuckle[0] - knuckle[3])
        y = unit(np.cross(up, thumb))
        old = frame(wrist, np.cross(y, up), y, up)
        grown = np.diag([hand_scale] * 3 + [1])
        turn = frame(new_wrist, old[:3, 0], old[:3, 1], old[:3, 2])
        self.moves["hand_" + letter] = move = turn @ grown @ np.linalg.inv(old)
        self.bind[side + "Hand"] = turn
        carried = lambda p: (move @ np.append(p, 1))[:3]
        back = y * (1 if side == "Left" else 1)
        for f, finger in enumerate(FINGERS, 1):
            points = [carried(at(f"finger-{f}-{i}")) for i in (1, 2, 3, 4)]
            if finger == "Thumb":
                # It bends across the palm: its joints lie in one plane, and that plane decides.
                hinge = unit(np.cross(points[1] - points[0], points[3] - points[1]))
            for i in range(3):
                z = unit(points[i] - points[i + 1])
                if finger == "Thumb":
                    yy = unit(np.cross(z, hinge))
                    if yy @ y < 0:
                        yy = -yy
                else:
                    yy = unit(y - z * (y @ z))
                self.bind[f"{side}{finger}{i + 1}"] = frame(points[i], np.cross(yy, z), yy, z)
                self.moves[f"{finger.lower()}_0{i + 1}_{letter}"] = move

        # Legs come together from MakeHuman's wide stance.
        hip, knee, ankle = at("upper-leg"), at("knee"), at("ankle")
        self.bind[side + "Thigh"] = carry("thigh_" + letter, knee, hip, KNEE * mirror, HIP * mirror, front, front)
        shin = carry("calf_" + letter, ankle, knee, ANKLE * mirror, KNEE * mirror, front, front)
        self.bind[side + "Shin"] = shin
        half = unit(self.bind[side + "Thigh"][:3, 2] + shin[:3, 2])
        yy = unit(np.cross(half, front))
        self.bind[side + "Knee"] = frame(KNEE * mirror, np.cross(yy, half), yy, half)
        forward = unit((TOES - ANKLE) * mirror)
        right = unit(np.array([0, -1.0, 0]) - forward * -forward[1])
        c, s = np.cos(FOOT_SLOPE), np.sin(FOOT_SLOPE)
        flat = forward * c + np.cross(right, forward) * s
        if flat[2] < forward[2]:
            flat = forward * c - np.cross(right, forward) * s
        upward = unit(np.array([0, 0, 1.0]) - flat * flat[2])
        foot = frame(ANKLE * mirror, flat, np.cross(upward, flat), upward)
        self.bind[side + "Foot"] = foot
        heading = unit((at("foot-1") - ankle) * [1, 1, 0])
        old = frame(ankle, heading, np.cross([0, 0, 1.0], heading), [0, 0, 1])
        flat_size = np.diag([1.0, 1.0, ANKLE[2] / ankle[2], 1])
        self.moves["foot_" + letter] = self.moves["ball_" + letter] = foot @ flat_size @ np.linalg.inv(old)

    def place(self, points, weights):
        """MakeHuman points with their weights, carried into the bind pose. Returns points in the work frame."""
        p = self.to_work(points)
        p[:, 2] -= self.ground
        out, sum_ = np.zeros_like(p), np.zeros(len(p))
        torso = self.torso(p)
        for b, name in enumerate(self.body.names):
            w = weights[:, b]
            m = self.moves.get(name)
            moved = torso if m is None else p @ m[:3, :3].T + m[:3, 3]
            out += moved * w[:, None]
            sum_ += w
        return out / sum_[:, None]

    def skin(self, points, weights):
        """The weights for our bones, from MakeHuman's and from where along the limb a point is (in the bind pose)."""
        out = np.zeros((len(points), len(BONES)))
        name_at = {name: b for b, name in enumerate(self.body.names)}
        w = lambda name: weights[:, name_at[name]]
        z = points[:, 2]
        # Between hips and torso the seam is the game's pivot, 100 cm up.
        trunk = w("pelvis") + w("spine_01") + w("spine_02") + w("spine_03") + w("clavicle_l") + w("clavicle_r")
        low, high = 1 - smooth((z - 93) / 12), smooth((z - 105) / 12)
        blade = {side: w("clavicle_" + letter) * smooth((z - 128) / 10) for side, letter in (("Left", "l"), ("Right", "r"))}
        trunk = trunk - blade["Left"] - blade["Right"]
        out[:, INDEX["Hips"]] += trunk * low
        out[:, INDEX["Belly"]] += trunk * (1 - low) * (1 - high)
        out[:, INDEX["Torso"]] += trunk * high
        out[:, INDEX["Neck"]] += w("neck_01")
        out[:, INDEX["Head"]] += w("head")
        for side, letter in (("Left", "l"), ("Right", "r")):
            def split(source, first, second, start, end):
                local = (points - self.bind[side + first][:3, 3]) @ self.bind[side + first][:3, 2]
                length = {"UpperArm": UPPER_ARM, "Forearm": FOREARM}[first]
                t = smooth((1 - local / length - start) / (end - start))  # 0 at the body's end, 1 at the hand's
                out[:, INDEX[side + first]] += w(source) * (1 - t)
                out[:, INDEX[side + second]] += w(source) * t
            split("upperarm_" + letter, "UpperArm", "UpperArmTwist", .05, .6)
            split("lowerarm_" + letter, "Forearm", "ForearmTwist", .25, .95)
            arm = w("upperarm_" + letter) + w("lowerarm_" + letter)
            bent = .8 * np.exp(-(((points - self.bind[side + "Elbow"][:3, 3]) @ self.bind[side + "Elbow"][:3, 2]) / 4.0) ** 2)
            for part in ("UpperArm", "UpperArmTwist", "Forearm", "ForearmTwist"):
                out[:, INDEX[side + part]] *= 1 - bent
            out[:, INDEX[side + "Elbow"]] += arm * bent
            out[:, INDEX[side + "Hand"]] += w("hand_" + letter)
            for finger in FINGERS:
                for i in (1, 2, 3):
                    out[:, INDEX[f"{side}{finger}{i}"]] += w(f"{finger.lower()}_0{i}_{letter}")
            near = np.exp(-((z - KNEE[2]) / 5.0) ** 2)
            leg = w("thigh_" + letter) + w("calf_" + letter)
            out[:, INDEX[side + "Knee"]] += leg * near * .8
            out[:, INDEX[side + "Thigh"]] += w("thigh_" + letter) * (1 - near * .8)
            out[:, INDEX[side + "Shin"]] += w("calf_" + letter) * (1 - near * .8)
            foot = w("foot_" + letter) + w("ball_" + letter)
            bend = smooth((points[:, 0] - 9.5) / 3)
            out[:, INDEX[side + "Foot"]] += foot * (1 - bend)
            out[:, INDEX[side + "Toes"]] += foot * bend
            out[:, INDEX[side + "Clavicle"]] += blade[side]
        return four(out)


def four(weights):
    """At most four bones for each point, adding up to one."""
    order = np.argsort(weights, 1)[:, :-4]
    out = weights.copy()
    np.put_along_axis(out, order, 0, 1)
    out[out < .01] = 0
    return out / out.sum(1, keepdims=True)


def deform(points, weights, now, bind):
    """Linear blend skinning. now and bind are lists of 4x4 in the order of BONES."""
    out = np.zeros_like(points)
    for b in np.nonzero(weights.any(0))[0]:
        m = now[b] @ np.linalg.inv(bind[b])
        out += (points @ m[:3, :3].T + m[:3, 3]) * weights[:, b:b + 1]
    return out


class Human(Fitted):
    """A person ready to be dressed: shaped, moved into the bind pose, with weights for our bones."""

    def __init__(self, data, targets, wider=1.0, bind=None, hand_scale=1.0):
        body = Body(data)
        body.shape(targets)
        super().__init__(body, hand_scale)
        self.wider = wider
        self.rest = self.place(body.points, body.weights)
        self.weights = self.skin(self.rest, body.weights)
        self.bones = [self.bind[name] for name in BONES]

    def torso(self, p):
        out = super().torso(p)
        # Broader between hips and shoulders, where the capsules are.
        z = out[:, 2]
        out[:, 1] *= 1 + (getattr(self, "wider", 1.0) - 1) * smooth((z - 84) / 10) * smooth((150 - z) / 12)
        return out
