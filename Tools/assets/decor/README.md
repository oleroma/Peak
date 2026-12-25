# Decor: furniture and clutter by name

A room or a street names a model, `Interior/SofaGrey`, and says where it stands. Nothing in C++ has to know it: `CityLayout::Decor`
holds the places, `Source/Peak/Core/DecorModels.h` (written by `decor.py table`) the size and the boxes of each model, and
`APeakDecor` draws them. A model that is not imported yet is drawn as its boxes.

    pip install bpy pillow numpy
    python Tools/assets/decor/decor.py pin home polyhaven/sofa_03
    python Tools/assets/decor/decor.py build home SofaBrown
    python Tools/assets/decor/decor.py sheet home sofas.jpg SofaBrown --solid
    python Tools/assets/decor/decor.py table

## A set

`home.json` has `sources` (written by `pin`: address, sum, author and licence of every file) and `models`:

| Field | Meaning |
| --- | --- |
| `from` | a source, or `own` for a shape we made: then `shape` names the function in `home_shapes.py` |
| `file` | another file of the source than its main one |
| `pick`, `drop` | patterns for the objects in the file that are taken or left out |
| `yaw` | degrees, so that the front looks along +y: the green arrow of the sheet |
| `tilt` | `["x", 90]`: turns a scan that lies on its side, before `yaw` |
| `size` | `[wide, deep, high]` in cm. Without it the model keeps its own size; `scale` is one factor for all three |
| `anchor` | where the origin is: `middle` (centre of the foot), `back` (centre of the back edge at the floor, for what stands at a wall), `wall` (centre of the back, for what hangs on one), `ceiling` (centre of the top), `keep` |
| `tris` | the most triangles, 6000 if absent |
| `texture` | largest side of its pictures, 1024 if absent |
| `materials` | pattern to rule. `keep`: the pictures of the source, `flat`: one colour, `drop`, `Glass`, or numbers: `{"tint": [1, 0.9, 0.8], "roughness": 0.9}` changes a material, `{"slot": "Glow", "tint": [1, 0.8, 0.6], "glow": [6, 4, 2.4]}` replaces it |
| `solid` | the boxes that stop people and bullets: `[["Wood", [x0, y0, z0], [x1, y1, z1]], ...]`, or `"Wood"` for one box around everything. Without it the model is only looked at |
| `sight` | how far it is drawn in cm, from its size if absent |
| `shadow` | whether it throws one, from its size if absent |
| `light` | the light a lamp gives while there is power: `{"at": [0, 0, 148], "share": 1.0, "color": [1, 0.62, 0.32]}`. `at` is a point just outside the bulb, `share` the strength beside a normal table lamp (`ShadeCandela` in `Core/Lamps.h`), `reach` in cm follows from it if absent |
| `pictures` | for our own shapes: `{"oak": "polyhaven/oak_veneer_01"}` |
| `title` | for the credits |

Lengths are centimetres, x to the right for whoever looks at the thing, **y towards them**, z up.

`home_shapes.py`: a function gets the pictures and returns `(shape, looks, (width, height))`, as in `../props_shapes.py`, with the
tools of `../props_lib.py`. `shape.parts` other than the body, such as `Glow` and `Glass`, become slots of that name with the
numbers from `materials`; `shape.pictures = {"Glow": {"emissive": image}}` gives such a slot a picture. A shape with a method
`finish(name, looks, size, folder, materials)` bakes itself and returns `(object, materials)`: cloth with its folds, for example.

## Slots that the game treats specially

`Glass` becomes the clear glass of the game. `Glow` goes dark when the power fails. Everything else is an opaque material, or one with
holes when its picture has an alpha channel. Every slot is a draw call: join what can share pictures.

## Rules

- Only CC0-1.0 and CC-BY-4.0: the repository is public. No Epic, Fab or Megascans content and nothing derived from it.
- No brand names or logos that can be read.
- Real size. `solid` boxes follow what is drawn, within 2 cm where somebody can hide behind it.
- Pictures of a source that need no change keep their address and are downloaded; everything else is stored with Git LFS, so keep it small.
