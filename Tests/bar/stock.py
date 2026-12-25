"""How far the butt of a guard's long gun is from what is drawn of his body behind it, in cm: positive is air, negative is inside.
Pressed into the shoulder is between -4 and 0.5 in the lower and the middle third. The head counts as body, so a cheek on the stock gives
large negative numbers, mostly when leaning: that is no fault. Another guard than Crew: give the name of the model.
Needs numpy, bpy and a C++ compiler."""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "Tools/assets/people"), str(ROOT / "Tools/assets")]
import numpy as np  # noqa: E402
import pictures  # noqa: E402
import rig  # noqa: E402
import weapon  # noqa: E402

POSES = {"aimed": dict(aim=1), "ready": dict(aim=0), "kneeling": dict(aim=1, crouch=1), "lean right": dict(aim=1, lean=24),
         "lean left": dict(aim=1, lean=-24), "walking": dict(aim=1, stride=.6, phase=2)}


def main():
    poser, crew, bad = rig.Rig(), pictures.Model(sys.argv[1] if len(sys.argv) > 1 else "Crew"), 0
    for name in ("M4A1", "AKM", "MP5A3", "M870"):
        try:
            parts, _, _ = weapon.load(name, ROOT / "Assets")
        except (OSError, StopIteration):
            print(f"{name:7}no model here")
            continue
        gun = np.concatenate([p for p, _, _ in parts])
        back = gun[:, 0].min()
        butt = gun[gun[:, 0] < back + 1.0]
        low, high = butt[:, 2].min(), butt[:, 2].max()
        for pose, numbers in POSES.items():
            bones, at = poser.pose(weapon=name, gait=1, **numbers)
            body = np.concatenate([p for p, _ in crew.posed(bones).values()])
            local = (body - at[:3, 3]) @ at[:3, :3]
            beside = np.abs(local[:, 1] - butt[:, 1].mean()) < 2.5
            gaps = []
            for third in range(3):
                a, b = low + (high - low) * third / 3, low + (high - low) * (third + 1) / 3
                behind = local[beside & (local[:, 2] > a - 1) & (local[:, 2] < b + 1) & (local[:, 0] < back + 12), 0]
                gaps.append(back - behind.max() if len(behind) else np.inf)
            good = all(-4.0 <= g <= 0.5 for g in gaps[:2])
            bad += not good
            print(f"{name:7}{pose:11}low {gaps[0]:5.1f}  middle {gaps[1]:5.1f}  top {gaps[2]:5.1f}  {'pressed' if good else 'NOT PRESSED'}")
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
