"""Checks the parts of the importer that need no Unreal: python Tests/assets_test.py

Unreal itself is replaced by an object that accepts everything, so the material graphs at least run through once.
"""
import importlib
import json
import math
import pathlib
import re
import struct
import sys
import tempfile
import types
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "Tools" / "assets"), str(ROOT / "Content" / "Python")]
sys.dont_write_bytecode = True
import fetch  # noqa: E402
import glb  # noqa: E402


def box_file(path, nodes, extra=None):
    """A glTF with one triangle in the shape of an L: (0,0,0) (1,0,0) (0,2,0) in metres, normal +z."""
    points = struct.pack("<9f", 0, 0, 0, 1, 0, 0, 0, 2, 0)
    normals = struct.pack("<9f", *([0, 0, 1] * 3))
    uvs = struct.pack("<6f", 0, 0, 1, 0, 0, 1)
    indices = struct.pack("<3H", 0, 1, 2)
    picture = b"\x89PNG\r\n\x1a\n" + b"rest"
    binary = points + normals + uvs + indices + b"\0\0" + picture
    views = [(0, 36), (36, 36), (72, 24), (96, 6), (104, len(picture))]
    document = {"asset": {"version": "2.0"}, "scenes": [{"nodes": [0]}], "nodes": nodes,
                "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
                "materials": [{"name": "Gun metal", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.5}}],
                "textures": [{"source": 0}], "images": [{"bufferView": 4, "mimeType": "image/png"}],
                "buffers": [{"byteLength": len(binary)}],
                "bufferViews": [{"buffer": 0, "byteOffset": at, "byteLength": size} for at, size in views],
                "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
                              {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC3"},
                              {"bufferView": 2, "componentType": 5126, "count": 3, "type": "VEC2"},
                              {"bufferView": 3, "componentType": 5123, "count": 3, "type": "SCALAR"}], **(extra or {})}
    glb.write_glb(path, document, binary)
    return glb.Model(path)


class Models(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.path = pathlib.Path(self.folder.name) / "a.glb"
        self.addCleanup(self.folder.cleanup)

    def near(self, a, b):
        self.assertEqual(len(a), len(b))
        for x, y in zip(a, b):
            self.assertAlmostEqual(x, y, places=4)

    def test_parts_keep_the_origin_of_the_whole(self):
        model = box_file(self.path, [{"name": "all", "children": [1, 2]}, {"name": "body", "mesh": 0},
                                     {"name": "mag", "translation": [0, 0, 1], "children": [3]}, {"mesh": 0, "translation": [5, 0, 0]}])
        pieces = glb.split(model, {"mag": "Magazine"})
        self.assertEqual(set(pieces), {"", "Magazine"})
        low, high = pieces["Magazine"].bounds_cm()
        self.near(low, [500, 100, 0])  # glTF (5..6, 0..2, 1) m is Unreal (500..600, 100, 0..200) cm
        self.near(high, [600, 100, 200])

    def test_place_scales_turns_and_moves_in_unreal_terms(self):
        model = box_file(self.path, [{"mesh": 0}])
        low, high = glb.split(model, None, {"scale": 2, "yaw_deg": 90, "offset_cm": [10, 20, 30]})[""].bounds_cm()
        # Along x 0..200 turns to y 0..200; z 0..400.
        self.near(low, [10, 20, 30])
        self.near(high, [10, 220, 430])

    def test_mirrored_nodes_keep_their_front(self):
        model = box_file(self.path, [{"mesh": 0, "scale": [-1, 1, 1]}])
        points, normals, _, indices = glb.split(model)[""].by_material[0]
        a, b, c = (points[index * 3:index * 3 + 3] for index in indices)
        cross_z = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        self.assertGreater(cross_z * normals[2], 0)

    def test_what_is_written_reads_back_the_same(self):
        model = box_file(self.path, [{"mesh": 0, "rotation": [0, math.sin(0.3), 0, math.cos(0.3)]}])
        piece = glb.split(model)[""]
        out = self.path.with_name("out.glb")
        glb.write_piece(out, "SM_A", model, piece)
        again = glb.Model(out)
        self.assertEqual(again.json["materials"], [{"name": "Gun metal"}])
        self.assertNotIn("images", again.json)
        self.near(sum(glb.split(again)[""].bounds_cm(), []), sum(piece.bounds_cm(), []))

    def test_pictures_and_factors_come_from_the_file(self):
        look = glb.looks(box_file(self.path, [{"mesh": 0}]))["Gun metal"]
        self.assertEqual(look["pictures"]["color"][1], ".png")
        self.assertEqual((look["metallic"], look["occlusion"]), (0.5, 0.0))

    def test_a_skeleton_scales_without_scaled_bones(self):
        model = box_file(self.path, [{"mesh": 0, "skin": 0}, {"name": "root", "translation": [0, 1, 0], "children": [2]}, {"name": "tip", "translation": [0, 0.5, 0]}],
                         {"skins": [{"joints": [1, 2]}], "scenes": [{"nodes": [0, 1]}]})
        out = self.path.with_name("out.glb")
        glb.write_skinned(out, model, {"scale": 0.5, "yaw_deg": 90, "offset_cm": [0, 0, 10]})
        nodes = glb.Model(out).json["nodes"]
        self.near(nodes[1]["translation"], [0, 0.6, 0])
        self.near(nodes[2]["translation"], [0, 0.25, 0])
        self.near(nodes[1]["scale"], [1, 1, 1])
        self.near([max(glb.Model(out).accessor(0))], [1.0])

    def test_matrix_and_parts_of_it_agree(self):
        node = {"translation": [1, 2, 3], "rotation": [0.5, -0.5, 0.5, 0.5], "scale": [2, 3, 4]}
        move, turn, scale = glb.decompose(glb.matrix_of(node))
        self.near(glb.matrix_of({"translation": move, "rotation": turn, "scale": scale}), glb.matrix_of(node))

    def test_errors_name_the_problem(self):
        model = box_file(self.path, [{"mesh": 0}])
        with self.assertRaisesRegex(ValueError, "no node is called bolt"):
            glb.split(model, {"bolt": "Bolt"})
        with self.assertRaisesRegex(ValueError, "outside"):
            model.outside("../secret.bin")


class FakeNode:
    def __init__(self):
        self.set = {}

    def set_editor_property(self, name, value):
        self.set[name] = value


def closed_volumes(piece):
    """The volume inside each closed shell of a piece, negative for one that is inside out. Open shells are left out."""
    number, corners = {}, []
    for points, _, _, indices in piece.by_material.values():
        ids = [number.setdefault(tuple(round(v, 6) for v in points[at:at + 3]), len(number)) for at in range(0, len(points), 3)]
        corners += [tuple(ids[i] for i in indices[at:at + 3]) for at in range(0, len(indices), 3)]
    corners = [t for t in corners if len(set(t)) == 3]
    place, above = list(number), list(range(len(number)))

    def top(i):
        while above[i] != i:
            above[i] = above[above[i]]
            i = above[i]
        return i
    for a, b, c in corners:
        above[top(a)] = above[top(b)] = top(c)
    volume, edges, count = {}, {}, {}
    for a, b, c in corners:
        shell, (p, q, r) = top(a), (place[a], place[b], place[c])
        volume[shell] = volume.get(shell, 0.0) + (p[0] * (q[1] * r[2] - q[2] * r[1]) + p[1] * (q[2] * r[0] - q[0] * r[2]) + p[2] * (q[0] * r[1] - q[1] * r[0])) / 6.0
        count[shell] = count.get(shell, 0) + 1
        for edge in ((a, b), (b, c), (c, a)):
            edges[edge] = edges.get(edge, 0) + 1
    open_ones = {top(a) for (a, b), n in edges.items() if edges.get((b, a), 0) != n}
    return [(volume[shell] * 1e6, count[shell]) for shell in volume if shell not in open_ones]


def fake_unreal():
    """Enough of Unreal to run a graph and count what it holds."""
    class Anything(types.ModuleType):
        def __getattr__(self, name):
            if name.startswith("__"):
                raise AttributeError(name)
            made = type(name, (FakeNode,), {}) if name.startswith("MaterialExpression") or name == "CustomInput" else Anything(name)
            setattr(self, name, made)
            return made

        def __call__(self, *_, **__):
            return Anything("answer")
    unreal = Anything("unreal")
    unreal.is_editor = lambda: False
    unreal.Paths = types.SimpleNamespace(project_dir=lambda: str(ROOT), convert_relative_path_to_full=lambda path: path)
    unreal.LinearColor = lambda *values: values
    nodes = []

    def create(material, kind, x, y):
        nodes.append(kind())
        return nodes[-1]
    unreal.MaterialEditingLibrary = types.SimpleNamespace(
        create_material_expression=create, connect_material_property=lambda *_: True,
        connect_material_expressions=lambda source, output, target, name: "inputs" not in target.set or name in [pin.set["input_name"] for pin in target.set["inputs"]],
        get_material_expression_input_names=lambda node: [])
    return unreal, nodes


class Importer(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.unreal, cls.nodes = fake_unreal()
        sys.modules["unreal"] = cls.unreal
        cls.importer = importlib.import_module("peak_assets")
        cls.surface = importlib.import_module("peak_surface")
        cls.marks = importlib.import_module("peak_marks")
        cls.importer.plain_texture = lambda role: role

    def samples(self, build):
        self.nodes.clear()
        build(self.importer.Graph(FakeNode()))
        return sum(type(node).__name__ == "MaterialExpressionTextureSampleParameter2D" for node in self.nodes)

    def test_masters_build_and_stay_cheap(self):
        self.assertEqual(self.samples(self.importer.build_model), 6)  # the glow only counts where it is switched on, and the two of the rain where it fell
        # Assets/render/shader.py counts what is really sampled. Here it is only that a graphics card has 16 samplers, some of which Unreal needs.
        for build, wanted in ((self.importer.build_surface, 6), (self.importer.build_street, 9)):
            self.samples(build)
            self.assertEqual(len({node.set["parameter_name"] for node in self.nodes if type(node).__name__.startswith("MaterialExpressionTexture")}), wanted)

    def test_shader_code_is_given_all_it_uses(self):
        for build, numbers, colours in ((self.importer.build_surface, self.surface.NUMBERS, self.surface.COLOURS),
                                        (self.importer.build_street, self.surface.STREET_NUMBERS, self.surface.STREET_COLOURS)):
            self.samples(build)
            code = [node.set for node in self.nodes if "code" in node.set]
            known = set(numbers) | set(colours) | {pin.set["input_name"] for node in code for pin in node["inputs"]}
            for node in code:
                given = {pin.set["input_name"] for pin in node["inputs"]}
                used = known & set(re.findall(r"(?<![.\w])[A-Za-z]\w*", node["code"]))
                local = {word for word in used if re.search(rf"float\d? [^;]*\b{word}\b\s*[=,;]", node["code"])}
                self.assertEqual(used - local, given - local)
            made = {node.set["parameter_name"] for node in self.nodes if "parameter_name" in node.set}
            self.assertEqual((set(numbers) | set(colours)) - made, {"Mixed"} & set(numbers))

    def test_marks_are_given_all_they_use(self):
        for build, pictures in ((self.marks.build_stain, {"ColorMap", "MaskMap"}), (self.marks.build_cover, {"ColorMap", "MaskMap", "NormalMap"})):
            self.samples(build)
            self.assertEqual({node.set["parameter_name"] for node in self.nodes if type(node).__name__.startswith("MaterialExpressionTextureS")}, pictures)
            for code in [node.set for node in self.nodes if "code" in node.set]:
                for pin in code["inputs"]:
                    self.assertRegex(code["code"], rf"\b{pin.set['input_name']}\b")

    def test_nanite_draws_no_glass_and_no_guns(self):
        def mesh(*slots):
            named = [types.SimpleNamespace(get_editor_property=lambda key, slot=slot: slot) for slot in slots]
            return types.SimpleNamespace(get_editor_property=lambda field: named)

        def material(kind):
            return types.SimpleNamespace(get_base_material=lambda: types.SimpleNamespace(get_editor_property=lambda name: kind))
        blend = self.unreal.BlendMode
        materials = {"Metal": material(blend.BLEND_OPAQUE), "Leaves": material(blend.BLEND_MASKED), "Glass": material(blend.BLEND_OPAQUE),
                     "Shine": material(blend.BLEND_TRANSLUCENT)}
        takes = self.importer.takes_nanite
        self.assertTrue(takes({"id": "Props/Car"}, mesh("Metal", "Leaves"), materials))
        self.assertFalse(takes({"id": "Props/Car"}, mesh("Metal", "Glass"), materials))
        self.assertFalse(takes({"id": "Props/Car"}, mesh("Metal", "Shine"), materials))
        self.assertFalse(takes({"id": "Weapons/M4A1"}, mesh("Metal"), materials))

    def test_a_new_mesh_recipe_leaves_pictures_and_people_alone(self):
        importer, signatures = self.importer, []
        for version in (importer.MESH_VERSION, importer.MESH_VERSION + 1):
            before, importer.MESH_VERSION = importer.MESH_VERSION, version
            signatures.append([importer.signature_of({"id": "A/B", "kind": kind, "files": []}) for kind in ("static_mesh", "skeletal_mesh", "surface")])
            importer.MESH_VERSION = before
        self.assertEqual([a == b for a, b in zip(*signatures)], [False, True, True])

    def test_what_shines_is_given_all_it_uses(self):
        shine, stuff = importlib.import_module("peak_shine"), importlib.import_module("peak_stuff")
        shine.picture = lambda name: name
        for waiting in (False, True):  # before the pictures are imported the materials are built without them
            shine.missing = lambda material, waiting=waiting: waiting
            shine.tried.clear()
            for name, _, build in shine.materials() + tuple((name, 1, lambda material, name=name: shine.shader(material, name)) for name in stuff.SHADERS):
                _, inputs, outputs = shine.SHADERS[name]
                for tries in (1, len(outputs)):  # when Unreal refuses one node with many results, there is one for each
                    self.nodes.clear()
                    build(FakeNode())
                    codes = [node.set for node in self.nodes if node.set.get("description") == name]
                    self.assertEqual(len(codes), tries, name)
                    for code in codes:
                        self.assertEqual([pin.set["input_name"] for pin in code["inputs"]], [key for key, count in inputs.items() if count or not waiting])
                        self.assertNotRegex(code["code"], r"Texture2DSample" if waiting else r"chance\.none")
                        for word in outputs:
                            self.assertRegex(code["code"], rf"\b{word}\b", name)

    def test_what_is_photographed_stays_plain_on_low(self):
        shine, stuff = importlib.import_module("peak_shine"), importlib.import_module("peak_stuff")
        shine.picture = lambda name: name
        library = self.unreal.MaterialEditingLibrary
        kept, wired = library.connect_material_property, {}
        library.connect_material_property = lambda source, output, target: wired.setdefault(str(target.__name__), source) is not None
        try:
            for name in stuff.SHADERS:
                for waiting in (False, True):
                    shine.missing = lambda material, waiting=waiting: waiting
                    shine.tried.clear()
                    wired.clear()
                    plain = {key: FakeNode() for key in ("Base", "Rough", "Metal", "Bend")}
                    shine.over(name, lambda material, plain=plain: plain)(FakeNode())
                    if waiting:
                        self.assertEqual(set(map(id, wired.values())), set(map(id, plain.values())), name)
                    else:
                        self.assertEqual({type(node).__name__ for node in wired.values()}, {"MaterialExpressionQualitySwitch"}, name)
        finally:
            library.connect_material_property = kept

    def test_photographs_have_the_mean_colour_that_is_taken_off(self):
        stuff = importlib.import_module("peak_stuff")
        try:
            import numpy
            from PIL import Image
        except ImportError:
            self.skipTest("needs numpy and Pillow")
        for name, (_, _, mean, rough, _) in stuff.SETS.items():
            paths = {role: stuff.file_of(name + role)[0] for role in ("Color", "Orm")}
            if not all(path.is_file() and path.stat().st_size > 1000 for path in paths.values()):
                continue  # python Tools/assets/fetch.py brings them
            colour, orm = (numpy.asarray(Image.open(path).convert("RGB").reduce(2), float).reshape(-1, 3) / 255.0 for path in paths.values())
            colour = numpy.where(colour <= 0.04045, colour / 12.92, ((colour + 0.055) / 1.055) ** 2.4).mean(0)
            for found, wanted in zip((*colour, orm[:, 1].mean()), (*mean, rough)):
                self.assertAlmostEqual(found, wanted, delta=0.03 * wanted + 0.004, msg=name)

    def test_every_kind_runs_through(self):
        """Not what Unreal does with it, only that our side has no slip: names, files, materials, expected assets."""
        importer, made = self.importer, []
        with tempfile.TemporaryDirectory() as folder:
            path = pathlib.Path(folder) / "a.glb"
            box_file(path, [{"name": "all", "children": [1, 2]}, {"name": "body", "mesh": 0}, {"name": "mag", "mesh": 0}], {"skins": [{"joints": [1]}]})
            anything = self.unreal
            changes = {
                "STAGING": pathlib.Path(folder), "file_at": lambda entry, wanted: path, "assign": lambda *_: None, "check_bounds": lambda *_: None,
                "finish": lambda asset, signature: made.append(signature), "run_import": lambda staged, *_: made.append(staged.name) or [],
                "import_texture": lambda data, extension, name, role, *_: f"{name}_{role}{extension}", "master": lambda name: name,
                "named": lambda assets, kind, where, name: made.append(f"{where}/{name}") or types.SimpleNamespace(get_name=lambda: name, get_editor_property=lambda field: []),
                "make_instance": lambda path, parent, textures, scalars, vectors, switches=None: made.append((path, parent, textures)) or path,
                "ASSETS": types.SimpleNamespace(does_asset_exist=lambda path: True, load_asset=lambda path: path, save_loaded_asset=lambda *_: True)}
            before = {name: getattr(importer, name) for name in changes}
            for name, value in changes.items():
                setattr(importer, name, value)
            subsystem = types.SimpleNamespace(**{name: lambda *_: anything.Answer() for name in ("get_lod_build_settings", "set_lod_build_settings", "set_nanite_settings",
                "remove_collisions", "add_simple_collisions", "get_lod_count")}, get_nanite_settings=lambda mesh: FakeNode())
            anything.get_editor_subsystem = lambda kind: subsystem
            fake_pipeline = importer.mesh_options
            importer.mesh_options = lambda *_: None
            try:
                entry = {"id": "Weapons/Gun", "kind": "static_mesh", "main": "a.glb", "parts": {"mag": "Magazine"}, "collision": "box", "files": [], "lods": [1.0, 0.5]}
                importer.import_entry(entry)
                self.assertIn("/Game/Peak/Real/Weapons/Gun/SM_Gun_Magazine", made)
                self.assertIn(("/Game/Peak/Real/Weapons/Gun/MI_Gun_Gun_metal", "M_RealModel", {"ColorMap": "Weapons/Gun_Gun metal_color.png"}), made)
                importer.import_entry({**entry, "id": "People/Man", "kind": "skeletal_mesh", "parts": {}, "lods": [1.0]})
                self.assertIn("/Game/Peak/Real/People/Man/SK_Man", made)
                surfaces = {entry["id"]: entry for entry in fetch.entries() if entry["kind"] == "surface"}
                importer.import_entry(surfaces["Surfaces/Concrete"])
                self.assertEqual(made[-2][1], "M_RealSurface")
                importer.import_entry(surfaces["Surfaces/Street"])
                self.assertEqual(made[-2][1], "M_RealStreet")
                self.assertIn("StreetMap", made[-2][2])
                marks = {entry["id"]: entry for entry in fetch.entries() if entry["kind"] == "mark"}
                for mark, parent, pictures in (("Marks/SootFan", "M_RealMark", {"ColorMap", "MaskMap"}), ("Marks/DustSpread", "M_RealMarkCover", {"ColorMap", "MaskMap", "NormalMap"})):
                    made.clear()
                    importer.import_entry(marks[mark])
                    instance, master, given = next(one for one in made if isinstance(one, tuple))
                    self.assertEqual((instance, master, set(given)), (f"/Game/Peak/Real/{mark}/MI_{mark[6:]}", parent, pictures))
            finally:
                importer.mesh_options = fake_pipeline
                for name, value in before.items():
                    setattr(importer, name, value)

    def test_no_built_model_is_inside_out(self):
        closed = 0
        for path in sorted((ROOT / "Assets" / "Built").rglob("*.glb")):
            if path.stat().st_size < 1000:
                self.skipTest("the models are not here: git lfs pull")
            for name, piece in glb.split(glb.Model(path)).items():
                volumes = closed_volumes(piece)
                closed += len(volumes)
                self.assertGreaterEqual(sum(v for v, _ in volumes), 0.0, f"{path.name} {name}")
                wrong = with_normals = 0.0
                for points, normals, _, indices in piece.by_material.values():
                    for at in range(0, len(indices), 3):
                        a, b, c = (points[i * 3:i * 3 + 3] for i in indices[at:at + 3])
                        u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
                        face = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                        shown = sum(face[k] * sum(normals[i * 3 + k] for i in indices[at:at + 3]) for k in range(3))
                        with_normals += abs(shown)
                        wrong += max(-shown, 0.0)
                self.assertLess(wrong, .02 * with_normals, f"{path.name} {name}: faces and normals disagree")
        self.assertGreater(closed, 20)

    def test_the_signature_ignores_credits(self):
        entry = {"id": "A/B", "kind": "surface", "title": "x", "files": [{"path": "p", "sha256": "1", "bytes": 1}]}
        before = self.importer.signature_of(entry)
        self.assertEqual(before, self.importer.signature_of({**entry, "title": "y"}))
        self.assertNotEqual(before, self.importer.signature_of({**entry, "max_texture": 512}))

    def test_manifests_fit_the_importer(self):
        for entry in fetch.entries():
            if entry["kind"] in ("motion", "sound"):  # only for the credits, the importer passes it over
                self.assertEqual(entry["files"], [], entry["id"])
                continue
            self.assertIn(entry["kind"], self.importer.IMPORTERS, entry["id"])
            paths = {file["path"] for file in entry["files"]}
            for material in entry.get("materials", {}).values():
                for role in self.importer.ROLES:
                    if role in material and material[role] != "alpha":
                        self.assertIn(material[role], paths, entry["id"])
            if entry["kind"] == "surface":
                self.surface.parameters(entry)
                self.assertTrue(set(self.surface.switches(entry)) <= {"Cells", "Twice", "Detail", "Relief"})
                for role, path in entry["materials"]["surface"].items():
                    self.assertIn(role, self.surface.PICTURES, entry["id"])
                    self.assertIn(path, paths, entry["id"])
            elif entry["kind"] == "mark":
                self.marks.parameters(entry)
                self.assertGreater(min(entry["size_cm"]), 0, entry["id"])
                for role in ("color", "mask", "normal"):
                    if role in entry["materials"]["mark"]:
                        self.assertIn(entry["materials"]["mark"][role], paths, entry["id"])
            else:
                self.assertIn(entry["main"], paths, entry["id"])
            json.dumps(entry)


if __name__ == "__main__":
    unittest.main()
