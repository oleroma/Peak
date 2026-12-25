"""The game's skeleton for Python: writes Core/PersonData.h, compiles rig.cpp against it and calls it."""
import ctypes
import pathlib
import subprocess
import tempfile

import numpy as np

from human import BONES, flip

ROOT = pathlib.Path(__file__).resolve().parents[3]
CORE = ROOT / "Source" / "Peak" / "Core"
SHAPES = ("Relaxed", "RifleGrip", "PistolGrip", "Cradle", "PistolSupport", "StockGrip", "Magazine", "Shell")
WEAPONS = ("M4A1", "AKM", "MP5A3", "Glock17", "M870")


def number(v, digits=4):
    text = f"{v:.{digits}f}".rstrip("0").rstrip(".")
    return "0" if text in ("-0", "") else text


def frame_text(m):
    """A matrix of the work frame as a ShapeFrame of the game."""
    m = flip(m)
    return "{" + ", ".join("{" + ", ".join(number(v, 4 if c == 3 else 8) for v in m[:3, c]) + "}" for c in (3, 0, 1, 2)) + "}"


def write_data(bind, hands, path=CORE / "PersonData.h"):
    """bind: a matrix for each bone in the work frame. hands: shape to (matrix in the game's frame, 5x5 degrees)."""
    lines = ["// Written by Tools/assets/build_people.py. The bind pose is the one of the meshes in Assets/Built/People, so do not",
             "// change it by hand. The fingers may be: they are plain degrees.", "#pragma once", "",
             "namespace PeakCore", "{", "namespace PersonData", "{",
             "/** Where each bone is while the skin has the shape it was modelled in: origin, x, y, z. */",
             "inline const std::array<ShapeFrame, PersonBones::Count>& Bind()", "{",
             "\tstatic const std::array<ShapeFrame, PersonBones::Count> Bones = {{"]
    lines += [f"\t\t{frame_text(m)}, // {name}" for name, m in zip(BONES, bind)]
    lines += ["\t}};", "\treturn Bones;", "}", "",
              "/** The wrist in the frame of the hold, then spread, three bends and twist from the thumb to the little finger. */",
              "inline const HandPose& Hand(int kind)", "{", "\tstatic const HandPose Hands[PersonHands::Count] = {"]
    for shape in SHAPES:
        wrist, fingers = hands[shape]
        rows = ", ".join("{" + ", ".join(number(round(v, 1)) for v in row) + "}" for row in fingers)
        lines.append(f"\t\t{{{frame_text(flip(wrist))}, {{{rows}}}}}, // {shape}")
    lines += ["\t};", "\treturn Hands[kind];", "}", "inline const HandPose& Hand(HandShape shape) { return Hand(static_cast<int>(shape)); }", "}", "}", ""]
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")


class Rig:
    def __init__(self):
        out = pathlib.Path(tempfile.mkdtemp()) / "rig.so"
        subprocess.run(["g++", "-std=c++20", "-O2", "-shared", "-fPIC", "-I", str(CORE), str(pathlib.Path(__file__).with_name("rig.cpp")), "-o", str(out)], check=True)
        self.lib = ctypes.CDLL(str(out))
        self.lib.peak_pose.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_double, ctypes.c_void_p, ctypes.c_void_p]
        self.lib.peak_fall.argtypes, self.lib.peak_fall.restype = [ctypes.c_int, ctypes.c_double, ctypes.c_void_p], ctypes.c_double
        self.lib.peak_bone_name.restype = ctypes.c_char_p
        # Bones that Core has and the meshes do not know yet stand behind all others.
        self.count = self.lib.peak_bones()
        assert [self.lib.peak_bone_name(i).decode() for i in range(self.count)][:len(BONES)] == BONES

    @staticmethod
    def numbers(lean=0, crouch=0, down=0, fall=0, room=1, pitch=0, phase=0, stride=0, aim=1, view=0, gait=0):
        return np.array([lean, crouch, down, fall, room, pitch, phase, stride, aim, view, gait], float)

    def pose(self, weapon="M4A1", firmness=1.0, gun=None, **pose):
        """Matrices of all bones and of the gun, in the work frame."""
        bones, place = np.zeros((self.count, 4, 4)), np.zeros((4, 4))
        given = None if gun is None else np.ascontiguousarray(flip(gun)).ctypes.data
        n = self.numbers(**pose)
        self.lib.peak_pose(n.ctypes.data, given, WEAPONS.index(weapon), firmness, bones.ctypes.data, place.ctypes.data)
        return [flip(m) for m in bones[:len(BONES)]], flip(place)

    def fall(self, which, seconds=7.0):
        """Matrices of all bones of somebody shot, in the work frame, and how much the pelvis faces up."""
        bones = np.zeros((self.count, 4, 4))
        up = self.lib.peak_fall(which, seconds, bones.ctypes.data)
        return [flip(m) for m in bones[:len(BONES)]], up

    def zones(self, weapon="M4A1", firmness=1.0, **pose):
        out = np.zeros((32, 8))
        n = self.numbers(**pose)
        count = self.lib.peak_zones(ctypes.c_void_p(n.ctypes.data), WEAPONS.index(weapon), ctypes.c_double(firmness), ctypes.c_void_p(out.ctypes.data))
        out = out[:count]
        out[:, [1, 4]] *= -1
        return out

    def fingers(self, side, hand, angles):
        """Everything in the game's frame."""
        out = np.zeros((15, 4, 4))
        hand, angles = np.ascontiguousarray(hand, float), np.ascontiguousarray(angles, float)
        self.lib.peak_fingers(side, ctypes.c_void_p(hand.ctypes.data), ctypes.c_void_p(angles.ctypes.data), ctypes.c_void_p(out.ctypes.data))
        return out

    def hold(self, weapon, left):
        out = np.zeros((4, 4))
        shape = self.lib.peak_hold(WEAPONS.index(weapon), int(left), ctypes.c_void_p(out.ctypes.data))
        return out, SHAPES[shape]
