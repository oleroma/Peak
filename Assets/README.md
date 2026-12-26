# Real models and materials

`manifest/*.json` lists every asset: where it comes from, who made it, its licence and the exact files. `Tools/assets/fetch.py`
downloads them to `Downloaded/` (ignored by git), `Content/Python/peak_assets.py` turns them into Unreal assets under
`/Game/Peak/Real` (ignored too), and `Source/Peak/PeakAssets.h` finds them. Whatever is missing falls back to the generated shape.
`Built/` holds what we made ourselves out of such sources and cannot be downloaded.

One entry:

| Field | Meaning |
| --- | --- |
| `id` | `Weapons/M4A1` becomes `/Game/Peak/Real/Weapons/M4A1/SM_M4A1` |
| `kind` | `static_mesh` (`SM_`), `skeletal_mesh` (`SK_`) or `surface` (`MI_`) |
| `title`, `author`, `licence`, `source`, `changes` | for the credits. `licence` is `CC0-1.0`, `CC-BY-4.0` or `MIT`, `source` the original page |
| `files` | each with `path`, `sha256`, `bytes`, and `url` (pinned to a commit). Without `url` it lies in `Built/` |
| `main` | the path of the `.glb` or `.gltf` |
| `parts` | node name in the file to part name: `{"mag": "Magazine"}` becomes `SM_M4A1_Magazine`, same origin as the whole |
| `materials` | material name in the file to `{"color", "normal", "orm"}` paths, plus optional `mask`, `emissive`. Paths are those in `files`. Normal maps are in the OpenGL form. `orm` is occlusion, roughness, metallic in red, green, blue. A `surface` has one, named `surface` |
| `place` | `scale`, `yaw_deg`, `offset_cm`, applied on import so that the origin and axes are the ones the game expects: x forward, z up. See below |
| `lods` | share of triangles for each level of detail, such as `[1.0, 0.45, 0.15]`. A skeletal mesh only takes their number, each has half the triangles of the one before |
| `keep_area` | true for leaves and other thin things, which Nanite would let vanish with the distance |
| `lod_sizes` | optional: share of the screen's height below which each level takes over, `[1.0, 0.25, 0.08, 0.03]` if absent |
| `collision` | optional: `box` or `convex`. Without it the mesh has none |
| `triangles`, `box_cm` | for props: the size of the whole model in triangles, and the box it fills (lowest and highest corner) |
| `max_texture` | largest side in pixels on high settings |
| `tile_cm` | for a `surface`: how many centimetres one repeat covers |
| `look` | optional, for a `surface`: wear, dirt, tint and more, by the names in `Content/Python/peak_surface.py` |

`Tools/assets/build_props.py` makes `Built/Props` and `manifest/props.json`, `props_sources.json` beside it lists what it downloads.
`Source/Peak/Core/PropRig.h` says which of these models stands in for which generated furniture, and how it is fitted.

`Built/People` comes from these scripts: `build_soldier.py` (the five invaders, one soldier with his own rig: his rest pose and his
hands are in `Source/Peak/Core/SoldierHands.h`), `build_men.py` and `build_guards.py` (the men before him), `build_player.py` (the player's arms and legs) and
`build_people.py` (the guests). Each names its sources with the address to download them from. What bullets hit is fitted to these
models: after a change of a shape or of a stance run `Tools/assets/outline/run.py`, or `OutlineTests` fails. Pictures alone need no fit.

## Materials of models

A material that the manifest does not name gets the pictures and factors from the model file, also when they are inside a `.glb`.
As soon as an entry of `materials` names one picture, only its own pictures count. Every material may also set `tint` (three
numbers), `roughness`, `metallic`, `occlusion`, `normal_strength` and `glow` (three numbers): factors on the picture, or
the value itself where there is no picture. `mask` is a picture whose red channel cuts holes, or `"alpha"` for the alpha channel
of `color`. Pictures must be PNG or JPEG. Without a name in the file a material is called `Material_0` and so on.

## Axes

glTF is in metres with y up. Unreal reads its point (x, y, z) as (x, z, y) times 100, and `place` comes after that: scale, turn by
`yaw_deg` (positive turns x towards y), move by `offset_cm`. In Blender's terms a point (x, y, z) ends up at (x, -y, z). So a model
that looks along glTF's +z (Blender's -y) needs `yaw_deg: -90`. A part takes its node with all nodes below it.

## Importing

    UnrealEditor-Cmd.exe C:\path\Peak\Peak.uproject -run=pythonscript -script="C:/path/Peak/Content/Python/peak_assets.py" -stdout -unattended

or `py peak_assets.py` in the Output Log of the open editor. `--only Weapons Props/Chair` takes a part of the list, `--again` ignores
what is there already. It downloads what is missing by itself. `python Tests/assets_test.py` checks what can be checked without Unreal. `python Tests/cover_check.py`
compares each model with the boxes that stop bullets: run it after changing a model that people can hide behind.
