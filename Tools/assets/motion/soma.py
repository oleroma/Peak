"""Brings captures on NVIDIA's SOMA skeleton into the form that takes.py and captures.py read.

Usage: python -I soma.py REST.npz OUTFOLDER FILE.npz... Needs numpy and scipy. Reads the files of the datasets 100STYLE-SOMA and
CMU-Mocap-SOMA on Hugging Face. Each becomes a NAME.npz: G turns of all joints in the world, P their places in cm, 30 frames a second.
"""
import pathlib
import sys

import numpy as np
from scipy.spatial.transform import Rotation


def main():
    rest, out = np.load(sys.argv[1]), pathlib.Path(sys.argv[2])
    names, parent = [str(name) for name in rest["names"]], rest["parent"]
    joint, count = names.index, len(names)
    for path in map(pathlib.Path, sys.argv[3:]):
        data = np.load(path)
        step = int(round(float(data["fps"]) / 30))
        poses, hips = data["poses"][::step], data["transl"][::step] * 100
        local = Rotation.from_rotvec(poses.reshape(-1, 3)).as_matrix().reshape(len(poses), count, 3, 3)
        body = data["rest_joints"] * 100 if "rest_joints" in data.files else rest["P"]
        bones = np.array([body[j] - body[max(parent[j], 0)] for j in range(count)])
        if "rest_joints" not in data.files:
            # How long the legs are. The skeleton at rest has those of the person in 100STYLE, 1.073 and 1.094 of the plain ones.
            scale = data["scale_params"][0]
            for k, side in enumerate(("Left", "Right")):
                bones[joint(side + "Shin")] *= scale[54 + k] / 1.073
                bones[joint(side + "Foot")] *= scale[56 + k] / 1.094
                bones[joint(side + "ToeBase")] *= scale[58 + k]
        turns, places = np.zeros_like(local), np.zeros((len(poses), count, 3))
        for j in range(count):
            p = parent[j]
            turns[:, j] = local[:, j] if j == 0 else turns[:, p] @ local[:, j]
            places[:, j] = hips if j == 0 else places[:, p] + turns[:, p] @ bones[j]
        np.savez_compressed(out / (path.stem + ".npz"), G=(turns @ rest["G"]).astype("f4"), P=places.astype("f4"), names=rest["names"])


if __name__ == "__main__":
    main()
