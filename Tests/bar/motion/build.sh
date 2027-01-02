#!/bin/sh
# build.sh ROOT MODEL.onnx ONNXRUNTIME OUT : builds the checks of review 15 against the code in ROOT.
# The model and onnxruntime 1.20.1 for linux-x64 are downloads, see docs/review-15.md. Needs git lfs pull of Content/Motion.
# Then: OUT/inv DELAY FPS SEEDS [part of a scene's name] [frames.csv]; OUT/wall; OUT/player; OUT/corner FPS; OUT/strip SCENE out.rgb FROM STEP COUNT
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$1" && pwd); mkdir -p "$4"
for name in inv wall player corner round pop strip runs aimpitch shock peekgun; do
	g++ -std=c++20 -O2 -march=native -DPEAK_ROOT="\"$root\"" -DPEAK_MODEL="\"$2\"" -I "$root/Source/Peak/Core" -I "$root/Tools/preview" -I "$root/Tests" -I "$here" -I "$3/include" \
		"$here/$name.cpp" -o "$4/$name" -L "$3/lib" -lonnxruntime -Wl,-rpath,"$3/lib" -pthread || exit 1
done
# The player's legs, where the branch has them: OUT/legs
if [ -f "$root/Tests/PlayerStage.h" ]; then
	g++ -std=c++20 -O2 -I "$root/Source/Peak/Core" -I "$root/Tests" "$here/legs.cpp" -o "$4/legs" || exit 1
fi
