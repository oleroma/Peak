"""Shader nodes written like the shader code they repeat: `sheet.saturate(a * 2.0 - 1.0)` instead of three nodes and four links."""
import bpy


class Term:
    """The output of a node, which can be calculated with. Wide ones are three numbers: a colour, a place or a way."""

    def __init__(self, sheet, socket, wide=False):
        self.sheet, self.socket, self.wide = sheet, socket, wide

    def __add__(self, other):
        return self.sheet.calc("ADD", self, other)

    def __sub__(self, other):
        return self.sheet.calc("SUBTRACT", self, other)

    def __mul__(self, other):
        return self.sheet.calc("MULTIPLY", self, other)

    def __truediv__(self, other):
        return self.sheet.calc("DIVIDE", self, other)

    def __radd__(self, other):
        return self.sheet.calc("ADD", other, self)

    def __rsub__(self, other):
        return self.sheet.calc("SUBTRACT", other, self)

    def __rmul__(self, other):
        return self.sheet.calc("MULTIPLY", other, self)

    def __rtruediv__(self, other):
        return self.sheet.calc("DIVIDE", other, self)

    def __neg__(self):
        return self * -1.0

    def __getitem__(self, axis):
        return self.sheet.parts(self)[axis]


class Sheet:
    """The nodes of one material or of the world."""

    def __init__(self, owner):
        owner.use_nodes = True
        self.owner = owner
        self.tree = owner.node_tree
        self.tree.nodes.clear()
        self.known = {}  # nodes that every use can share

    def node(self, kind, inputs=None, **properties):
        node = self.tree.nodes.new(kind)
        for name, value in properties.items():
            setattr(node, name, value)
        for name, value in (inputs or {}).items():
            self.put(node.inputs[name], value)
        return node

    def put(self, socket, value):
        if isinstance(value, Term):
            self.tree.links.new(value.socket, socket)
        elif isinstance(value, bpy.types.NodeSocket):
            self.tree.links.new(value, socket)
        elif value is not None:
            many = hasattr(socket.default_value, "__len__")
            if many and not hasattr(value, "__len__"):
                value = (value,) * 3
            if many and len(socket.default_value) == 4 and len(value) == 3:
                value = (*value, 1.0)
            socket.default_value = value

    def out(self, node, name=0, wide=False):
        return Term(self, node.outputs[name], wide)

    def calc(self, operation, *values, clamp=False):
        wide = any(isinstance(value, Term) and value.wide or hasattr(value, "__len__") for value in values)
        if wide:
            return self.out(self.node("ShaderNodeVectorMath", dict(enumerate(values)), operation=operation), 0, True)
        node = self.node("ShaderNodeMath", dict(enumerate(values)), operation=operation)
        node.use_clamp = clamp
        return self.out(node)

    def parts(self, value):
        key = ("parts", value.socket.as_pointer())
        if key not in self.known:
            node = self.node("ShaderNodeSeparateXYZ", {0: value})
            self.known[key] = [self.out(node, axis) for axis in range(3)]
        return self.known[key]

    def join(self, x, y, z=0.0):
        return self.out(self.node("ShaderNodeCombineXYZ", {0: x, 1: y, 2: z}), 0, True)

    def saturate(self, value):
        return self.calc("ADD", value, 0.0, clamp=True)

    def least(self, first, *others):
        for other in others:
            first = self.calc("MINIMUM", first, other)
        return first

    def most(self, first, *others):
        for other in others:
            first = self.calc("MAXIMUM", first, other)
        return first

    def power(self, value, exponent):
        return self.calc("POWER", value, exponent)

    def exp(self, value):
        return self.calc("EXPONENT", value)

    def sin(self, value):
        return self.calc("SINE", value)

    def size(self, value):
        return self.calc("ABSOLUTE", value)

    def above(self, value, limit):
        """1 where it is, else 0."""
        return self.calc("GREATER_THAN", value, limit)

    def dot(self, a, b):
        node = self.node("ShaderNodeVectorMath", {0: a, 1: b}, operation="DOT_PRODUCT")
        return self.out(node, "Value")

    def normalize(self, value):
        return self.out(self.node("ShaderNodeVectorMath", {0: value}, operation="NORMALIZE"), 0, True)

    def lerp(self, a, b, amount):
        """From a at 0 to b at 1."""
        return a + (b - a) * amount if isinstance(a, Term) or isinstance(b, Term) or not hasattr(a, "__len__") else self.calc("ADD", a, self.calc("MULTIPLY", [q - p for p, q in zip(a, b)], amount))

    def smoothstep(self, low, high, value):
        node = self.node("ShaderNodeMapRange", {"Value": value, "From Min": low, "From Max": high}, interpolation_type="SMOOTHSTEP")
        return self.out(node)

    def shared(self, name, make):
        if name not in self.known:
            self.known[name] = make()
        return self.known[name]

    def attribute(self, name):
        """(three numbers, the fourth, the first alone) of a layer of the mesh."""
        def make():
            node = self.node("ShaderNodeAttribute", attribute_name=name)
            return self.out(node, "Vector", True), self.out(node, "Alpha"), self.out(node, "Fac")
        return self.shared(("attribute", name), make)

    def facing(self):
        """The normal of the face, in Blender's axes."""
        return self.shared("facing", lambda: self.out(self.node("ShaderNodeNewGeometry"), "True Normal", True))

    def scene(self, name):
        """A number that the scene holds, the same everywhere."""
        return self.shared(("scene", name), lambda: self.out(self.node("ShaderNodeAttribute", attribute_type="VIEW_LAYER", attribute_name=name), "Fac"))

    def place(self):
        """Where in the world, in the centimetres and axes of the game."""
        def make():
            return self.calc("MULTIPLY", self.out(self.node("ShaderNodeNewGeometry"), "Position", True), (100.0, -100.0, 100.0))
        return self.shared("place", make)

    def pixel(self):
        """The width of a pixel in centimetres, as the game's materials reckon it at 720p."""
        return self.shared("pixel", lambda: self.out(self.node("ShaderNodeCameraData"), "View Distance") * 0.2)

    def ray(self, name):
        return self.out(self.shared("ray", lambda: self.node("ShaderNodeLightPath")), name)

    def noise(self, place, scale, detail=0.0):
        """Between 0 and 1. Scale is per centimetre."""
        node = self.node("ShaderNodeTexNoise", {"Vector": place, "Scale": scale, "Detail": detail}, noise_dimensions="3D")
        return self.out(node, 0)

    def dice(self, value):
        """frac(sin(value) * 43758.5453), the random number of all shader code of the game."""
        return self.calc("FRACT", self.sin(value) * 43758.5453)

    def value(self, x, y):
        """air.value of the game's materials: a random number in every square, evened out between them."""
        cx, cy = self.calc("FLOOR", x), self.calc("FLOOR", y)
        fx, fy = x - cx, y - cy
        fx, fy = fx * fx * (3.0 - fx * 2.0), fy * fy * (3.0 - fy * 2.0)
        corner = [self.out(self.node("ShaderNodeTexWhiteNoise", {"Vector": self.join(cx + a, cy + b)}, noise_dimensions="2D"), "Value")
                  for a, b in ((0.0, 0.0), (1.0, 0.0), (0.0, 1.0), (1.0, 1.0))]
        return self.lerp(self.lerp(corner[0], corner[1], fx), self.lerp(corner[2], corner[3], fx), fy)

    def image(self, path, uv, colour=False, extension="REPEAT"):
        picture = bpy.data.images.load(str(path), check_existing=True)
        picture.colorspace_settings.name = "sRGB" if colour else "Non-Color"
        node = self.node("ShaderNodeTexImage", {"Vector": uv}, image=picture, extension=extension)
        return self.out(node, "Color", True), self.out(node, "Alpha")

    def texel(self, image, place):
        """The one point of a picture that lies there: three numbers and the fourth."""
        node = self.node("ShaderNodeTexImage", {"Vector": place}, image=image, extension="EXTEND", interpolation="Closest")
        return self.out(node, "Color", True), self.out(node, "Alpha")

    def principled(self, colour, roughness, metallic=0.0, normal=None, specular=0.5, alpha=None, glow=None, coat=None):
        node = self.node("ShaderNodeBsdfPrincipled", {"Base Color": colour, "Roughness": roughness, "Metallic": metallic, "Specular IOR Level": specular})
        if normal is not None:
            self.put(node.inputs["Normal"], normal)
        if alpha is not None:
            self.put(node.inputs["Alpha"], alpha)
        if glow is not None:
            self.put(node.inputs["Emission Color"], glow)
            node.inputs["Emission Strength"].default_value = 1.0
        if coat is not None:
            for name, value in zip(("Coat Weight", "Coat Roughness", "Coat Normal"), (*coat, normal)):
                self.put(node.inputs[name], value)
        return node.outputs[0]

    def emission(self, colour, strength=1.0):
        return self.node("ShaderNodeEmission", {"Color": colour, "Strength": strength}).outputs[0]

    def add(self, a, b):
        """The light of two finished surfaces together."""
        return self.node("ShaderNodeAddShader", {0: a, 1: b}).outputs[0]

    def clear(self):
        return self.node("ShaderNodeBsdfTransparent").outputs[0]

    def mix(self, a, b, amount):
        """Of two finished surfaces."""
        node = self.node("ShaderNodeMixShader")
        self.put(node.inputs[0], amount)
        self.put(node.inputs[1], a)
        self.put(node.inputs[2], b)
        return node.outputs[0]

    def finish(self, surface, kind="ShaderNodeOutputMaterial", target="Surface"):
        self.put(self.shared("output", lambda: self.node(kind)).inputs[target], surface)
