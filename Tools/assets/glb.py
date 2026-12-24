"""Reads .glb and .gltf files and writes simple ones that Unreal can't get wrong.

Unreal's importer decides by itself what to merge, how to name it and where the origin is. So the file is taken apart
here instead: one new file per part, with one mesh, no node transforms, no pictures, and the `place` of the manifest
already applied. Pictures inside the file are handed out separately. It needs nothing but Python 3 and no Unreal,
so Tests/assets_test.py can check it.

glTF is in metres with y up. Unreal reads a point (x, y, z) of it as (x, z, y) times 100. `place` works on Unreal's
side of that: scale, then a turn by yaw_deg (positive turns x towards y), then a move by offset_cm. A model whose front
is glTF's +z faces Unreal's +y and needs a yaw of -90 to look along x.
"""
import array
import base64
import json
import math
import pathlib
import struct
import sys
import urllib.parse

SIZES = {5120: ("b", 1, 127.0), 5121: ("B", 1, 255.0), 5122: ("h", 2, 32767.0), 5123: ("H", 2, 65535.0),
         5125: ("I", 4, 1.0), 5126: ("f", 4, 1.0)}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
UNREADABLE = ("KHR_draco_mesh_compression", "EXT_meshopt_compression", "KHR_texture_basisu", "EXT_texture_webp")
IDENTITY = (1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0)  # column after column


class Model:
    """A glTF document with its buffers."""

    def __init__(self, path):
        self.path = pathlib.Path(path)
        data = self.path.read_bytes()
        chunk = None
        if data[:4] == b"glTF":
            version, length = struct.unpack_from("<II", data, 4)
            if version != 2:
                raise ValueError(f"glTF version {version} is not supported")
            at, text = 12, None
            while at + 8 <= min(length, len(data)):
                size, kind = struct.unpack_from("<II", data, at)
                body = data[at + 8:at + 8 + size]
                if kind == 0x4E4F534A:
                    text = body
                elif kind == 0x004E4942 and chunk is None:
                    chunk = body
                at += 8 + size
            if text is None:
                raise ValueError("the file has no JSON part")
        else:
            text = data
        self.json = json.loads(text.decode("utf-8"))
        needed = [name for name in self.json.get("extensionsRequired", []) if name in UNREADABLE]
        if needed:
            raise ValueError(f"needs {', '.join(needed)}, which is not supported")
        self.buffers = [chunk if "uri" not in buffer else self.outside(buffer["uri"]) for buffer in self.json.get("buffers", [])]

    def outside(self, uri):
        """The bytes behind an address in the file. Only data and files beside the model or below it."""
        if uri.startswith("data:"):
            return base64.b64decode(uri.split(",", 1)[1])
        path = (self.path.parent / urllib.parse.unquote(uri)).resolve()
        if not path.is_relative_to(self.path.parent.resolve()):
            raise ValueError(f"{uri} is outside the folder of the model")
        return path.read_bytes()

    def list(self, name):
        return self.json.get(name, [])

    def view(self, index):
        view = self.list("bufferViews")[index]
        start = view.get("byteOffset", 0)
        return self.buffers[view["buffer"]][start:start + view["byteLength"]], view.get("byteStride", 0)

    def accessor(self, index):
        """The numbers as one flat array, normalized ones as fractions."""
        info = self.list("accessors")[index]
        kind, size, most = SIZES[info["componentType"]]
        width, count = WIDTHS[info["type"]], info["count"]

        def numbers(view_index, offset, count, width, kind, size):
            data, stride = self.view(view_index)
            tight = width * size
            data = data[offset:]
            if stride and stride != tight:
                data = b"".join(data[at * stride:at * stride + tight] for at in range(count))
            values = array.array(kind)
            values.frombytes(data[:count * tight])
            if len(values) != count * width:
                raise ValueError(f"accessor {index} reaches past its buffer")
            if sys.byteorder == "big":
                values.byteswap()
            return values

        if "bufferView" in info:
            values = numbers(info["bufferView"], info.get("byteOffset", 0), count, width, kind, size)
        else:
            values = array.array(kind, bytes(count * width * size))
        if "sparse" in info:
            sparse = info["sparse"]
            key, key_size, _ = SIZES[sparse["indices"]["componentType"]]
            places = numbers(sparse["indices"]["bufferView"], sparse["indices"].get("byteOffset", 0), sparse["count"], 1, key, key_size)
            changed = numbers(sparse["values"]["bufferView"], sparse["values"].get("byteOffset", 0), sparse["count"], width, kind, size)
            for at, place in enumerate(places):
                values[place * width:place * width + width] = changed[at * width:at * width + width]
        if info.get("normalized") and kind != "f":
            return array.array("f", [max(value / most, -1.0) for value in values])
        return values

    def picture(self, texture_index):
        """(bytes, extension) of a texture."""
        source = self.list("textures")[texture_index].get("source")
        if source is None:
            raise ValueError("a texture has no plain picture")
        image = self.list("images")[source]
        data = self.view(image["bufferView"])[0] if "bufferView" in image else self.outside(image["uri"])
        return data, extension_of(data)


def extension_of(data):
    if data[:8] == b"\x89PNG\r\n\x1a\n":
        return ".png"
    if data[:3] == b"\xff\xd8\xff":
        return ".jpg"
    raise ValueError("a picture is neither PNG nor JPEG")


def times(a, b):
    return tuple(sum(a[row + 4 * k] * b[k + 4 * column] for k in range(4)) for column in range(4) for row in range(4))


def matrix_of(node):
    if "matrix" in node:
        return tuple(node["matrix"])
    x, y, z, w = node.get("rotation", (0.0, 0.0, 0.0, 1.0))
    sx, sy, sz = node.get("scale", (1.0, 1.0, 1.0))
    tx, ty, tz = node.get("translation", (0.0, 0.0, 0.0))
    return ((1 - 2 * (y * y + z * z)) * sx, 2 * (x * y + z * w) * sx, 2 * (x * z - y * w) * sx, 0.0,
            2 * (x * y - z * w) * sy, (1 - 2 * (x * x + z * z)) * sy, 2 * (y * z + x * w) * sy, 0.0,
            2 * (x * z + y * w) * sz, 2 * (y * z - x * w) * sz, (1 - 2 * (x * x + y * y)) * sz, 0.0,
            tx, ty, tz, 1.0)


def place_matrix(place):
    """`place` as a matrix on the glTF side: Unreal's (x, y, z) in cm is glTF's (x, z, y) in m."""
    place = place or {}
    scale = float(place.get("scale", 1.0))
    yaw = math.radians(float(place.get("yaw_deg", 0.0)))
    move = place.get("offset_cm", (0.0, 0.0, 0.0))
    c, s = math.cos(yaw) * scale, math.sin(yaw) * scale
    return (c, 0.0, s, 0.0, 0.0, scale, 0.0, 0.0, -s, 0.0, c, 0.0, move[0] / 100.0, move[2] / 100.0, move[1] / 100.0, 1.0)


def determinant(m):
    return (m[0] * (m[5] * m[10] - m[6] * m[9]) - m[4] * (m[1] * m[10] - m[2] * m[9]) + m[8] * (m[1] * m[6] - m[2] * m[5]))


def roots(model):
    scenes = model.list("scenes")
    if scenes:
        return scenes[model.json.get("scene", 0)].get("nodes", [])
    children = {child for node in model.list("nodes") for child in node.get("children", [])}
    return [index for index in range(len(model.list("nodes"))) if index not in children]


class Piece:
    """All triangles of one part, sorted by material."""

    def __init__(self):
        self.by_material = {}  # material index or None: [positions, normals, uvs, indices]

    def add(self, model, mesh, matrix):
        # Normals need the inverse transpose, which is the matrix of cofactors up to its length.
        m = matrix
        n = (m[5] * m[10] - m[6] * m[9], m[6] * m[8] - m[4] * m[10], m[4] * m[9] - m[5] * m[8],
             m[2] * m[9] - m[1] * m[10], m[0] * m[10] - m[2] * m[8], m[1] * m[8] - m[0] * m[9],
             m[1] * m[6] - m[2] * m[5], m[2] * m[4] - m[0] * m[6], m[0] * m[5] - m[1] * m[4])
        mirrored = determinant(m) < 0.0
        if mirrored:  # the cofactors point inwards then
            n = tuple(-value for value in n)
        for primitive in mesh["primitives"]:
            if primitive.get("mode", 4) != 4:
                raise ValueError("a mesh is not made of plain triangles")
            if "KHR_draco_mesh_compression" in primitive.get("extensions", {}):
                raise ValueError("a mesh is compressed with Draco")
            names = primitive["attributes"]
            points = model.accessor(names["POSITION"])
            count = len(points) // 3
            normals = model.accessor(names["NORMAL"]) if "NORMAL" in names else None
            uvs = model.accessor(names["TEXCOORD_0"]) if "TEXCOORD_0" in names else array.array("f", bytes(count * 8))
            indices = model.accessor(primitive["indices"]) if "indices" in primitive else range(count)
            indices = list(indices)
            if indices and max(indices) >= count:
                raise ValueError("a triangle uses a vertex that does not exist")
            if normals is None:
                points, normals, uvs, indices = flat(points, uvs, indices)
                count = len(points) // 3
            out = self.by_material.setdefault(primitive.get("material"), [array.array("f"), array.array("f"), array.array("f"), array.array("I")])
            first = len(out[0]) // 3
            for at in range(0, count * 3, 3):
                x, y, z = points[at], points[at + 1], points[at + 2]
                out[0].extend((m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13], m[2] * x + m[6] * y + m[10] * z + m[14]))
                x, y, z = normals[at], normals[at + 1], normals[at + 2]
                a = n[0] * x + n[3] * y + n[6] * z
                b = n[1] * x + n[4] * y + n[7] * z
                c = n[2] * x + n[5] * y + n[8] * z
                length = math.sqrt(a * a + b * b + c * c) or 1.0
                out[1].extend((a / length, b / length, c / length))
            out[2].extend(uvs)
            if mirrored:
                indices = [indices[at + turn] for at in range(0, len(indices) - 2, 3) for turn in (0, 2, 1)]
            out[3].extend(index + first for index in indices)

    @property
    def triangles(self):
        return sum(len(out[3]) // 3 for out in self.by_material.values())

    def bounds_cm(self):
        """Lowest and highest corner where Unreal should end up with them."""
        points = [out[0] for out in self.by_material.values() if len(out[0])]
        low = [min(min(part[axis::3]) for part in points) * 100.0 for axis in (0, 2, 1)]
        high = [max(max(part[axis::3]) for part in points) * 100.0 for axis in (0, 2, 1)]
        return low, high


def flat(points, uvs, indices):
    """Every triangle with its own corners and one normal, as glTF asks for meshes that bring no normals."""
    new_points, new_normals, new_uvs = array.array("f"), array.array("f"), array.array("f")
    for at in range(0, len(indices) - 2, 3):
        corners = [indices[at + turn] for turn in range(3)]
        a, b, c = (points[corner * 3:corner * 3 + 3] for corner in corners)
        u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
        normal = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        length = math.sqrt(sum(value * value for value in normal)) or 1.0
        for corner in corners:
            new_points.extend(points[corner * 3:corner * 3 + 3])
            new_normals.extend(value / length for value in normal)
            new_uvs.extend(uvs[corner * 2:corner * 2 + 2])
    return new_points, new_normals, new_uvs, list(range(len(new_points) // 3))


def material_name(model, index):
    if index is None:
        return "None"
    return model.list("materials")[index].get("name") or f"Material_{index}"


def split(model, parts=None, place=None):
    """{part name: Piece}. The empty name is everything that belongs to no part. A part takes its node and all below it."""
    parts = parts or {}
    names = {node.get("name") for node in model.list("nodes")}
    absent = [name for name in parts if name not in names]
    if absent:
        raise ValueError(f"no node is called {', '.join(absent)}")
    pieces = {}

    def visit(index, above, part, depth):
        if depth > 200:
            raise ValueError("the nodes contain each other")
        node = model.list("nodes")[index]
        matrix = times(above, matrix_of(node))
        part = parts.get(node.get("name"), part)
        if "mesh" in node:
            pieces.setdefault(part, Piece()).add(model, model.list("meshes")[node["mesh"]], matrix)
        for child in node.get("children", []):
            visit(child, matrix, part, depth + 1)

    for root in roots(model):
        visit(root, place_matrix(place), "", 0)
    empty = [name for name in parts.values() if name not in pieces]
    if empty:
        raise ValueError(f"no triangles in part {', '.join(empty)}")
    return {name: piece for name, piece in pieces.items() if piece.triangles}


def write_glb(path, document, binary):
    text = json.dumps(document, separators=(",", ":")).encode("utf-8")
    text += b" " * (-len(text) % 4)
    binary = bytes(binary) + b"\0" * (-len(binary) % 4)
    pathlib.Path(path).write_bytes(
        struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + 8 + len(binary)) + struct.pack("<II", len(text), 0x4E4F534A) + text
        + struct.pack("<II", len(binary), 0x004E4942) + binary)


def write_piece(path, name, model, piece):
    """One mesh called name, one node at the origin, and materials that are nothing but names."""
    binary, views, accessors, primitives, materials = bytearray(), [], [], [], []

    def store(values, width, target):
        views.append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(values) * 4, "target": target})
        accessor = {"bufferView": len(views) - 1, "componentType": 5125 if width == 1 else 5126, "count": len(values) // width,
                    "type": {1: "SCALAR", 2: "VEC2", 3: "VEC3"}[width]}
        if width == 3:
            accessor["min"] = [min(values[axis::3]) for axis in range(3)]
            accessor["max"] = [max(values[axis::3]) for axis in range(3)]
        accessors.append(accessor)
        if sys.byteorder == "big":
            values = array.array(values.typecode, values)
            values.byteswap()
        binary.extend(values.tobytes())
        return len(accessors) - 1

    for index, (points, normals, uvs, indices) in piece.by_material.items():
        if not len(indices):
            continue
        materials.append({"name": material_name(model, index)})
        primitives.append({"attributes": {"POSITION": store(points, 3, 34962), "NORMAL": store(normals, 3, 34962), "TEXCOORD_0": store(uvs, 2, 34962)},
                           "indices": store(indices, 1, 34963), "material": len(materials) - 1})
    write_glb(path, {"asset": {"version": "2.0", "generator": "Peak"}, "scene": 0, "scenes": [{"nodes": [0]}],
                     "nodes": [{"name": name, "mesh": 0}], "meshes": [{"name": name, "primitives": primitives}], "materials": materials,
                     "buffers": [{"byteLength": len(binary) + (-len(binary) % 4)}], "bufferViews": views, "accessors": accessors}, binary)


def decompose(m):
    """Move, turn and scale of a matrix without shear."""
    scale = [math.sqrt(sum(m[4 * axis + k] ** 2 for k in range(3))) or 1.0 for axis in range(3)]
    if determinant(m) < 0.0:
        scale[0] = -scale[0]
    r = [[m[4 * column + row] / scale[column] for column in range(3)] for row in range(3)]
    trace = r[0][0] + r[1][1] + r[2][2]
    if trace > 0.0:
        s = math.sqrt(trace + 1.0) * 2.0
        turn = [(r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s, s / 4.0]
    else:
        i = max(range(3), key=lambda axis: r[axis][axis])
        j, k = (i + 1) % 3, (i + 2) % 3
        s = math.sqrt(1.0 + r[i][i] - r[j][j] - r[k][k]) * 2.0
        turn = [0.0, 0.0, 0.0, (r[k][j] - r[j][k]) / s]
        turn[i], turn[j], turn[k] = s / 4.0, (r[j][i] + r[i][j]) / s, (r[k][i] + r[i][k]) / s
    return list(m[12:15]), turn, scale


def write_skinned(path, model, place=None):
    """The whole file with bones, weights, shapes and animations, without pictures, and with `place` in the bones.

    The scale goes into the lengths of bones and the points of the skin, never into a bone's scale, which would reach
    everything that is attached to a hand. Turn and move go into the topmost nodes."""
    if not model.list("skins"):
        raise ValueError("the file has no skeleton")
    document = json.loads(json.dumps(model.json))
    scale = float((place or {}).get("scale", 1.0))
    binary = bytearray()
    starts = []
    for buffer in model.buffers:
        binary.extend(b"\0" * (-len(binary) % 4))
        starts.append(len(binary))
        binary.extend(buffer)
    for view in document.get("bufferViews", []):
        view["byteOffset"] = starts[view["buffer"]] + view.get("byteOffset", 0)
        view["buffer"] = 0
    if scale != 1.0:
        lengths, matrices = set(), set()
        for mesh in document.get("meshes", []):
            for primitive in mesh["primitives"]:
                for names in [primitive["attributes"], *primitive.get("targets", [])]:
                    if "POSITION" in names:
                        lengths.add(names["POSITION"])
        for animation in document.get("animations", []):
            lengths.update(animation["samplers"][channel["sampler"]]["output"] for channel in animation["channels"]
                           if channel["target"].get("path") == "translation")
        matrices.update(skin["inverseBindMatrices"] for skin in document["skins"] if "inverseBindMatrices" in skin)
        for index in lengths | matrices:
            values = array.array("f", model.accessor(index))
            if index in matrices:
                for at in range(0, len(values), 16):
                    for k in (12, 13, 14):
                        values[at + k] *= scale
            else:
                values = array.array("f", [value * scale for value in values])
            accessor = document["accessors"][index]
            binary.extend(b"\0" * (-len(binary) % 4))
            document["bufferViews"].append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(values) * 4})
            binary.extend(values.tobytes())
            for key in ("sparse", "normalized", "byteOffset"):
                accessor.pop(key, None)
            accessor.update(bufferView=len(document["bufferViews"]) - 1, componentType=5126)
            for key in ("min", "max"):
                if key in accessor and index in lengths:
                    accessor[key] = [value * scale for value in accessor[key]]
        for node in document["nodes"]:
            if "matrix" in node:
                node["matrix"][12:15] = [value * scale for value in node["matrix"][12:15]]
            elif "translation" in node:
                node["translation"] = [value * scale for value in node["translation"]]
    turn = place_matrix({**(place or {}), "scale": 1.0})
    if any(abs(a - b) > 1e-9 for a, b in zip(turn, IDENTITY)):
        tops = roots(model)
        moving = {channel["target"].get("node") for animation in document.get("animations", []) for channel in animation["channels"]}
        if moving & set(tops):
            raise ValueError("place cannot turn a skeleton whose topmost node is animated, turn it in Blender instead")
        for index in tops:
            node = document["nodes"][index]
            move, rotation, size = decompose(times(turn, matrix_of(node)))
            node.pop("matrix", None)
            node.update(translation=move, rotation=rotation, scale=size)
    for index, material in enumerate(document.get("materials", [])):
        document["materials"][index] = {"name": material_name(model, index)}
    for key in ("images", "textures", "samplers", "extensionsUsed", "extensionsRequired"):
        if key == "extensionsUsed" or key == "extensionsRequired":
            kept = [name for name in document.get(key, []) if name == "KHR_mesh_quantization"]
            document.pop(key, None)
            if kept:
                document[key] = kept
        else:
            document.pop(key, None)
    document["buffers"] = [{"byteLength": len(binary) + (-len(binary) % 4)}]
    write_glb(path, document, binary)


def looks(model):
    """What the file itself says about each material: pictures as (bytes, extension) and factors."""
    found = {}
    for index, material in enumerate(model.list("materials")):
        pbr = material.get("pbrMetallicRoughness", {})
        look = {"tint": list(pbr.get("baseColorFactor", (1.0, 1.0, 1.0, 1.0)))[:3], "pictures": {},
                "roughness": pbr.get("roughnessFactor", 1.0), "metallic": pbr.get("metallicFactor", 1.0),
                "emissive": list(material.get("emissiveFactor", (0.0, 0.0, 0.0))), "occlusion": 0.0,
                "cut_out": material.get("alphaMode", "OPAQUE") == "MASK", "two_sided": material.get("doubleSided", False)}
        packed, shade = pbr.get("metallicRoughnessTexture"), material.get("occlusionTexture")
        for role, texture in (("color", pbr.get("baseColorTexture")), ("normal", material.get("normalTexture")),
                              ("orm", packed), ("emissive", material.get("emissiveTexture"))):
            if texture is not None:
                look["pictures"][role] = model.picture(texture["index"])
        # The red channel is only occlusion when the file says that both are the same picture.
        if packed is not None and shade is not None:
            textures = model.list("textures")
            if textures[packed["index"]].get("source") == textures[shade["index"]].get("source"):
                look["occlusion"] = 1.0
        found[material_name(model, index)] = look
    return found
