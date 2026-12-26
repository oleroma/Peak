"""Writes Source/Peak/Core/BrickBody.h: how the body of NVIDIA's motion model MotionBricks stands to that of the soldier.

Usage: python bricks.py FOLDER ../../../Source/Peak/Core/BrickBody.h. FOLDER is the one of takes.py; one of its takes gives the arms.
The model knows arms and the soldier's takes don't, so the arms it is shown always hold a rifle in the same way.
"""
import pathlib
import sys

import numpy as np
from scipy.spatial.transform import Rotation

from takes import FLIP, JOINTS, MODEL, Model, SIZE

NAMES = """Hips Spine1 Spine2 Chest Neck1 Neck2 Head Jaw LeftEye RightEye LeftShoulder LeftArm LeftForeArm LeftHand LeftHandThumbEnd LeftHandMiddleEnd
RightShoulder RightArm RightForeArm RightHand RightHandThumbEnd RightHandMiddleEnd LeftLeg LeftShin LeftFoot LeftToeBase RightLeg RightShin RightFoot RightToeBase""".split()
HOLDS = ("m_aim_f180_2", 60)


def quat(turn):
    q = Rotation.from_matrix(turn).as_quat()
    return q * (1 if q[3] >= 0 else -1)


def main():
    folder, out = map(pathlib.Path, sys.argv[1:3])
    model, rest, take = Model(folder), np.load(folder / "rest.npz"), np.load(folder / f"{HOLDS[0]}.npz")
    names, parents = [str(name) for name in rest["names"]], rest["parent"]
    turns, places, held = rest["G"].reshape(-1, 3, 3).astype(float), rest["P"].reshape(-1, 3) / 100.0, take["G"][HOLDS[1]].astype(float)
    ours = {theirs: name for name, theirs in MODEL.items() if name in JOINTS}
    rows = []
    for name in NAMES:
        i = names.index(name)
        above = parents[i]
        while above >= 0 and names[above] not in NAMES:
            above = parents[above]
        soldier = JOINTS.index(ours[name]) if name in ours else -1
        arm = any(part in name for part in ("Arm", "Hand"))
        # A turn of the soldier is one of the model times this, and the arms are turned against the chest.
        extra = FLIP @ model.offsets.get(ours.get(name), np.eye(3)) @ FLIP if soldier >= 0 else np.eye(3)
        fixed = held[names.index("Chest")].T @ held[i] if arm else turns[above].T @ turns[i] if above >= 0 else np.eye(3)
        place = turns[above].T @ (places[i] - places[above]) if above >= 0 else np.zeros(3)
        numbers = lambda values: "{" + ", ".join(f"{value:.6g}" for value in np.round(values, 6) + 0.0) + "}"
        parent = NAMES.index("Chest") if arm else -1
        rows.append(f"\t{{{NAMES.index(names[above]) if above >= 0 else -1}, {soldier}, {parent}, {numbers(place)}, {numbers(quat(turns[i]))}, {numbers(quat(extra))}, {numbers(quat(fixed))}}}, // {name}")
    out.write_text(f"""// Written by Tools/assets/motion/bricks.py. The skeleton of NVIDIA's motion model MotionBricks beside the soldier's.
#pragma once

#include "Takes.h"

namespace PeakCore::BrickBody
{{
struct Joint
{{
	int Above;      // the joint it hangs on
	int Ours;       // of TakeJoints, -1 where the soldier's takes know nothing
	int Holds;      // if not -1, the joint that it is always turned against in the same way
	Vec3 Place;     // from the joint above, in m and in its axes
	Turning Rest;   // at rest, in the model's axes: x to the left, y up, z ahead
	Turning Extra;  // the soldier's turn is the model's times this
	Turning Fixed;  // against Holds, or against the joint above if the soldier has no such joint
}};
constexpr int Count = {len(NAMES)};
constexpr double CmPerM = {100 * SIZE:g}; // the soldier is smaller than the body of the model
constexpr Joint All[Count] = {{
{chr(10).join(rows)}
}};
enum {{ LeftLeg = {NAMES.index("LeftLeg")}, LeftToes = {NAMES.index("LeftToeBase")}, RightLeg = {NAMES.index("RightLeg")}, RightToes = {NAMES.index("RightToeBase")} }};
}}
""")


if __name__ == "__main__":
    main()
