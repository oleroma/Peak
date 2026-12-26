"""Fits the capsules of Core/Outline.h to the people in Assets/Built/People again, after a model has changed: about ten
minutes, or less for some of them by name when the results of the others are still in the work folder. Needs numpy, CMake and a C++ compiler, and the models themselves (git lfs pull). Then run Tests/OutlineTests.cpp.
measure.cpp tells how well the outline fits.
"""
import os
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
WORK = pathlib.Path(os.environ.setdefault("PEAK_OUTLINE", str(HERE.parents[2] / "build" / "outline")))
ROUNDS = "200"
# lean, crouch, aim, speed, down, hold, gun
POSES = "s,0,0,0 s,0,0,1 s,32,0,1 s,-32,0,1 s,16,0,0 s,-16,0,1 s,0,1,1 s,0,1,0 s,32,1,1 s,-32,1,1 s,0,0.5,1 s,0,0,0,500 s,0,0,0,470 s,0,0,0,440 s,0,0,0,150 s,0,0,0,0,1 s,16,0,1,0,1 s,0,0,1,0,0,1,3 s,0,0,0,0,0,0 s,0,0,0,330,0,0 s,0,0,0,620 s,0,0,0,600 s,0,0,0,580 s,0,0,0,560 s,0,1,0,0,1 s,0,1,1,0,1 s,-16,1,0,0,1".split()


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, HERE / "meshes.py"], check=True)
    cmake = os.environ.get("CMAKE", "cmake")
    subprocess.run([cmake, "-S", HERE, "-B", WORK / "tools"], check=True)
    subprocess.run([cmake, "--build", WORK / "tools", "--config", "Release"], check=True)
    fit = next(p for p in (WORK / "tools" / "Release" / "fit.exe", WORK / "tools" / "fit") if p.exists())
    jobs = []
    for name in sys.argv[1:] or ("SoldierOlive", "SoldierGrey", "ManTan", "ManBlack", "ManGreen", "ManGrey", "ManCap", "Crew", "CrewDark", "CrewCamo", "CrewHeavy", "CrewBrown", "PlayerArms", "GuestMan", "GuestWoman"):
        out = open(WORK / f"fit_{name}.txt", "w")
        jobs.append(subprocess.Popen([fit, name, ROUNDS, *POSES], stdout=out))
    if any([job.wait() for job in jobs]):
        sys.exit("a fit failed")
    subprocess.run([sys.executable, HERE / "table.py"], check=True)
    subprocess.run([sys.executable, HERE / "small.py"], check=True)


if __name__ == "__main__":
    main()
