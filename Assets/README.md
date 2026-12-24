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
| `title`, `author`, `licence`, `source`, `changes` | for the credits. `licence` is `CC0-1.0` or `CC-BY-4.0`, `source` the original page |
| `files` | each with `path`, `sha256`, `bytes`, and `url` (pinned to a commit). Without `url` it lies in `Built/` |
| `main` | the path of the `.glb` or `.gltf` |
| `parts` | node name in the file to part name: `{"mag": "Magazine"}` becomes `SM_M4A1_Magazine`, same origin as the whole |
| `materials` | material name in the file to `{"color", "normal", "orm"}` paths, plus optional `mask`, `emissive`. Normal maps are in the OpenGL form. `orm` is occlusion, roughness, metallic in red, green, blue. A `surface` has one, named `surface` |
| `place` | `scale`, `yaw_deg`, `offset_cm`, applied on import so that the origin and axes are the ones the game expects: x forward, z up. They act after Unreal's own conversion of glTF, (x, z, y) × 100: first scale, then yaw in Unreal's sense, then the offset |
| `lods` | share of triangles for each level of detail, such as `[1.0, 0.45, 0.15]` |
| `triangles`, `texture_size` | of the source, for information. `whole` is everything that is not one of the `parts` |
| `max_texture` | largest side in pixels on high settings |
| `tile_cm` | for a `surface`: how many centimetres one repeat covers |

Images inside the `.glb`: the material has `"embedded": true`, and its slots name images of the file. `"#1"` is the second image, for
files whose images have no names. `factors` are glTF's numbers, multiplied with the image, or the whole material when it has no image.
