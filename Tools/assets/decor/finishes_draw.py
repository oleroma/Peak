"""Draws the surfaces that finishes.json lists under `pictures`: each function below the line fills one sheet.

Lengths are centimetres, x to the right, y down, and whatever leaves a sheet at one edge comes in at the opposite one, so it repeats without a
seam. The lower edge of the picture stands on the floor. Colours are linear, or written as '#a0b0c0'. A sheet collects colour, height, roughness
and metal. The normals follow from the height, to which the slopes of photographed materials are added, and so does the shade in the joints.
"""
import math

import numpy
from PIL import Image, ImageDraw

numpy.seterr(all="ignore")


def linear(c):
    c = numpy.asarray(c, "f4") / 255
    return numpy.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype("f4")


def shown(c):
    c = numpy.clip(c, 0, 1)
    return (numpy.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055) * 255 + 0.5).astype("uint8")


def rgb(colour):
    if isinstance(colour, str):
        return linear([int(colour[i : i + 2], 16) for i in (1, 3, 5)])
    return numpy.asarray(colour, "f4")


def ramp(a, low, high):
    """0 below `low`, 1 above `high`, smooth between. Turned round when low is the larger one."""
    t = numpy.clip((a - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    t = numpy.asarray(t)
    return a + (b - a) * (t[..., None] if t.ndim == 2 and (numpy.ndim(a) == 3 or numpy.ndim(b) in (1, 3)) else t)


def within(u, v, a, b, radius=0.0):
    """How far inside a rectangle of half size a, b with round corners a point is; negative outside."""
    p, q = numpy.abs(u) - a + radius, numpy.abs(v) - b + radius
    return radius - numpy.hypot(numpy.maximum(p, 0), numpy.maximum(q, 0)) - numpy.minimum(numpy.maximum(p, q), 0)


class Photo:
    """A photographed material: its pictures, resampled to the density of the sheet that takes pieces of it."""

    def __init__(self, paths):
        self.paths, self.known = paths, {}

    def at(self, size, turn):
        if (size, turn) not in self.known:
            def read(role, mode="RGB"):
                picture = Image.open(self.paths[role]).convert(mode).resize((size, size), Image.LANCZOS)
                return picture.transpose(Image.Transpose.TRANSPOSE) if turn else picture

            n = numpy.asarray(read("normal"), "f4") / 127.5 - 1
            steep = numpy.stack([-n[..., 0], n[..., 1]], -1) / numpy.maximum(n[..., 2:], 0.2)
            if "orm" in self.paths:
                orm = numpy.asarray(read("orm"), "f4") / 255
            else:
                rough = numpy.asarray(read("rough", "L"), "f4") / 255
                orm = numpy.stack([numpy.ones_like(rough), rough, numpy.zeros_like(rough)], -1)
            height = numpy.asarray(read("height", "L"), "f4") / 255 if "height" in self.paths else None
            self.known[size, turn] = linear(numpy.asarray(read("color"))), steep[..., ::-1] if turn else steep, orm, height
        return self.known[size, turn]


class Pieces:
    """Which tile, board or brick every point belongs to, and where in it: u, v from its middle, `inside` from its edge."""

    def __init__(self, number, u, v, a, b, inside, count):
        self.number, self.u, self.v, self.a, self.b, self.inside, self.count = number, u, v, a, b, inside, count


class Sheet:
    def __init__(self, size, cm, seed=1, photos=None):
        self.n, self.cm, self.density, self.photos = size, float(cm), size / cm, photos or {}
        at = ((numpy.arange(size) + 0.5) * cm / size).astype("f4")
        self.x, self.y = numpy.meshgrid(at, at)
        self.random = numpy.random.default_rng(seed)
        self.colour = numpy.full((size, size, 3), 0.5, "f4")
        self.height, self.metal = numpy.zeros((size, size), "f4"), numpy.zeros((size, size), "f4")
        self.steep = numpy.zeros((size, size, 2), "f4")
        self.rough, self.shade = numpy.full((size, size), 0.8, "f4"), numpy.ones((size, size), "f4")
        self.bake = 0.25  # how much of the shade is in the colour too, as in any photo of a wall

    # -------------------------------------------------------- chance

    def waves(self, long, short, slope=1.0, stretch=(1.0, 1.0), loose=False):
        """Chance waves from `long` down to `short` centimetres: mean 0, spread 1. A larger `slope` leaves less of the short ones, `stretch` draws
        them out along x or y. `loose` ones do not meet at the left and right edge, like two lengths of a natural material."""
        wide = self.n + (self.n // 7 if loose else 0)
        fx = numpy.fft.rfftfreq(wide, self.cm / self.n).astype("f4") * stretch[0]
        fy = numpy.fft.fftfreq(self.n, self.cm / self.n).astype("f4") * stretch[1]
        r = numpy.hypot(fx[None], fy[:, None])
        r[0, 0] = 1
        gain = r**-slope * numpy.exp(-((r * short) ** 2)) * (1 - numpy.exp(-((r * long) ** 2)))
        gain[0, 0] = 0
        field = numpy.fft.irfft2(numpy.fft.rfft2(self.random.standard_normal((self.n, wide), "f4")) * gain, (self.n, wide))[:, : self.n]
        return ((field - field.mean()) / field.std()).astype("f4")

    def blur(self, field, cm):
        fx, fy = numpy.fft.rfftfreq(self.n, self.cm / self.n), numpy.fft.fftfreq(self.n, self.cm / self.n)
        gain = numpy.exp(-2 * (math.pi * cm) ** 2 * (fx[None] ** 2 + fy[:, None] ** 2)).astype("f4")
        return numpy.fft.irfft2(numpy.fft.rfft2(field) * gain, field.shape).astype("f4")

    def each(self, pieces, low=-1.0, high=1.0):
        """One number by chance for every piece, spread over its points."""
        return self.random.uniform(low, high, pieces.count).astype("f4")[pieces.number]

    # -------------------------------------------------------- pieces

    def tiles(self, wide, high, joint=0.0, shift=0.0, radius=0.0, x=None, y=None, uneven=0.0):
        """Rows of rectangles on a raster of `wide` x `high`, joint included. Each row is moved by `shift` widths against the one below it."""
        x, y = self.x if x is None else x, self.y if y is None else y
        across, down = round(self.cm / wide), round(self.cm / high)
        row = numpy.floor(y / high)
        at = x / wide - (down - 1 - row) * shift
        column = numpy.floor(at)
        u, v = (at - column - 0.5) * wide, (y / high - row - 0.5) * high
        number = ((row % down) * across + column % across).astype("i4")
        pieces = Pieces(number, u, v, wide / 2 - joint / 2, high / 2 - joint / 2, None, across * down)
        if uneven:  # made by hand: each a little smaller, moved and turned
            pieces.u = u + uneven * self.each(pieces) + v * self.each(pieces) * uneven / wide
            pieces.v = v + uneven * self.each(pieces) + u * self.each(pieces) * uneven / wide
        pieces.inside = within(pieces.u, pieces.v, pieces.a, pieces.b, radius)
        return pieces

    def boards(self, wide, shortest, longest, joint=0.0):
        """Rows of boards along x, each row cut where chance has it, no cut close to one in the row above."""
        rows = round(self.cm / wide)
        row = numpy.floor(self.y / wide).astype("i4") % rows
        x = self.x[0]
        number, u, a, count, before = numpy.zeros((rows, self.n), "i4"), numpy.zeros((rows, self.n), "f4"), numpy.zeros((rows, self.n), "f4"), 0, []
        first = None
        for r in range(rows):
            for _ in range(400):
                pieces = max(1, round(self.cm / self.random.uniform(shortest, longest)))
                cuts = numpy.sort(self.random.uniform(0, self.cm, pieces))
                gaps = numpy.diff(numpy.append(cuts, cuts[0] + self.cm))
                near = [abs((c - o + self.cm / 2) % self.cm - self.cm / 2) for c in cuts for o in before + (first if r == rows - 1 and first else [])]
                if gaps.min() >= shortest * 0.8 and gaps.max() <= max(longest, self.cm / pieces) * 1.25 and (not near or min(near) > 12):
                    break
            before = list(cuts)
            first = first or before
            which = numpy.searchsorted(cuts, x) - 1  # -1 is the last one, that comes in from the left
            start = numpy.where(which < 0, cuts[-1] - self.cm, cuts[which])
            long = gaps[which]
            number[r], u[r], a[r] = count + which % pieces, x - start - long / 2, long / 2
            count += pieces
        v = self.y - (numpy.floor(self.y / wide) + 0.5) * wide
        out = Pieces(number[row, numpy.arange(self.n)[None]], u[row, numpy.arange(self.n)[None]], v, a[row, numpy.arange(self.n)[None]] - joint / 2, wide / 2 - joint / 2, None, count)
        out.inside = within(out.u, out.v, out.a, out.b)
        return out

    def cut(self, word, pieces=None, turn=False, flip=True, spots=None):
        """A cut-out of a photographed material for every piece, each from another place, some turned by 180 degrees: colour, slopes, (occlusion,
        roughness, metal), height. `turn` lays the grain across. `spots` are places in centimetres to begin at, else anywhere."""
        photo, cm = self.photos[word]
        size = max(8, round(cm * self.density))
        pictures = photo.at(size, turn)
        row, column = numpy.arange(self.n)[:, None], numpy.arange(self.n)[None]
        if pieces is None:
            row, column = row % size, column % size
            return tuple(None if p is None else p[row, column] for p in pictures)
        if spots is None:
            place = self.random.integers(0, size, (pieces.count, 2))
        else:
            middle = numpy.round(numpy.asarray(spots)[self.random.integers(0, len(spots), pieces.count)] * self.density).astype(int)
            place = middle[:, ::-1]
            row, column = numpy.round(pieces.v * self.density).astype(int), numpy.round(pieces.u * self.density).astype(int)
        way = numpy.where(self.random.random(pieces.count) < 0.5, -1, 1) if flip else numpy.ones(pieces.count, int)
        sign = way[pieces.number]
        row, column = (sign * row + place[pieces.number, 0]) % size, (sign * column + place[pieces.number, 1]) % size
        colour, steep, orm, height = (None if p is None else p[row, column] for p in pictures)
        return colour, steep * sign[..., None], orm, height

    def shuffled(self, pieces, *fields):
        """The same fields, but every piece shows another part of them, some turned by 180 degrees."""
        place = self.random.integers(0, self.n, (pieces.count, 2))
        sign = numpy.where(self.random.random(pieces.count) < 0.5, -1, 1)[pieces.number]
        row = (sign * numpy.arange(self.n)[:, None] + place[pieces.number, 0]) % self.n
        column = (sign * numpy.arange(self.n)[None] + place[pieces.number, 1]) % self.n
        return [field[row, column] for field in fields]

    def cells(self, size, jitter=0.95, stretch=1.0):
        """Broken into bits of about `size` centimetres: a number for each bit, how many there are, and how far a point is from the next bit."""
        across, down = max(3, round(self.cm / size / stretch)), max(3, round(self.cm / size))
        px, py = (0.5 + jitter * (self.random.random((2, down, across)) - 0.5)).astype("f4")
        gx, gy = self.x / self.cm * across, self.y / self.cm * down
        i, j = numpy.floor(gx).astype(int), numpy.floor(gy).astype(int)
        first, second, number = numpy.full(gx.shape, 9.0, "f4"), numpy.full(gx.shape, 9.0, "f4"), numpy.zeros(gx.shape, "i4")
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                row, column = (j + b) % down, (i + a) % across
                far = numpy.hypot(i + a + px[row, column] - gx, j + b + py[row, column] - gy)
                closer = far < first
                second = numpy.where(closer, first, numpy.minimum(second, far))
                number = numpy.where(closer, row * across + column, number)
                first = numpy.where(closer, far, first)
        return number, across * down, (second - first) * size * 0.6

    # -------------------------------------------------------- outlines

    def drawn(self, shapes, fine=3, ground=0):
        """Filled outlines [(points in cm, value 0 to 1 or three of them)], the later ones on top, with soft edges."""
        n, k = self.n * fine, self.n * fine / self.cm
        many = any(isinstance(value, (tuple, list)) for _, value in shapes)
        level = lambda v: tuple(round(255 * c) for c in v) if many else round(255 * v)  # noqa: E731
        picture = Image.new("RGB" if many else "L", (n, n), level(ground if not many or isinstance(ground, (tuple, list)) else (ground,) * 3))
        pen = ImageDraw.Draw(picture)
        for points, value in shapes:
            p = numpy.asarray(points, float)
            low, high = p.min(0), p.max(0)
            for dx in range(-math.floor(high[0] / self.cm), math.ceil(-low[0] / self.cm) + 1):
                for dy in range(-math.floor(high[1] / self.cm), math.ceil(-low[1] / self.cm) + 1):
                    pen.polygon([((a + dx * self.cm) * k, (b + dy * self.cm) * k) for a, b in p], fill=level(value))
        return numpy.asarray(picture.resize((self.n, self.n), Image.BOX), "f4") / 255

    # -------------------------------------------------------- the result

    def joints_shade(self, cm=0.6, much=0.8):
        """What lies lower than its surroundings gets less light."""
        deep = self.blur(self.height, cm) - self.height
        self.shade = self.shade * numpy.clip(1 - much * numpy.clip(deep / max(cm, 0.05) * 1.6, 0, 1), 0.15, 1)

    def pictures(self):
        k = self.density / 2
        dx = (numpy.roll(self.height, -1, 1) - numpy.roll(self.height, 1, 1)) * k + self.steep[..., 0]
        dy = (numpy.roll(self.height, -1, 0) - numpy.roll(self.height, 1, 0)) * k + self.steep[..., 1]
        much = numpy.hypot(dx, dy)
        tame = numpy.where(much > 1.2, (1.2 + numpy.tanh((much - 1.2) / 1.5) * 0.8) / numpy.maximum(much, 1e-6), 1)  # a picture holds no cliffs
        normal = numpy.stack([-dx * tame, dy * tame, numpy.ones_like(dx)], -1)  # OpenGL: green points up in the picture
        normal /= numpy.linalg.norm(normal, axis=-1, keepdims=True)
        orm = numpy.stack([self.shade, self.rough, self.metal], -1)
        whole = lambda a: Image.fromarray((numpy.clip(a, 0, 1) * 255 + 0.5).astype("uint8"))  # noqa: E731
        return {"color": Image.fromarray(shown(self.colour * (1 - self.bake * (1 - self.shade))[..., None])), "normal": whole(normal * 0.5 + 0.5), "orm": whole(orm)}


# ---------------------------------------------------------------- walls at home


def paint(s, rough=0.86, grain=0.0042, uneven=0.03, clouds=0.008):
    """Wall paint put on with a roller: a fine orange peel, and under it the broad shallow waves of the plaster."""
    peel = s.waves(0.7, 0.2, 0.6)
    s.height = grain * peel + uneven * s.waves(60, 13, 2)
    s.colour[:] = 0.8 * (1 + clouds * s.waves(60, 6) + 0.006 * peel)[..., None]
    lap = s.waves(40, 9, 1, (0.45, 3))  # where one pass of the roller overlaps the next it shines a little more
    s.rough[:] = rough + 0.018 * lap + 0.012 * s.waves(12, 1) - 0.01 * peel


def paper_ground(s, colour, thread=0.0032, rough=0.82, mottle=0.012):
    """Wallpaper pressed with a fine linen."""
    warp, weft = s.waves(0.6, 0.18, 0.4, (1, 14)), s.waves(0.6, 0.18, 0.4, (14, 1))
    linen = warp + weft
    s.height = thread * linen + 0.012 * s.waves(50, 14, 2)
    s.colour[:] = rgb(colour) * (1 + 0.022 * linen + mottle * s.waves(40, 3))[..., None]
    s.rough[:] = rough + 0.02 * linen
    return linen


def ink(s, mask, colour, rough, raised=0.012, linen=None):
    """A print on wallpaper: another colour, another shine, a trace of thickness."""
    if linen is not None:
        mask = mask * numpy.clip(1.0 + 0.10 * numpy.minimum(linen + 0.6, 0), 0, 1)  # the deepest threads stay bare
    s.colour = mix(s.colour, (s.colour.mean((0, 1)) * 0 + rgb(colour)) * (s.colour / s.colour.mean((0, 1))), mask)
    s.rough = mix(s.rough, rough, mask)
    s.height = s.height + raised * mask


def diamonds(s, ground="#b9a68c", line="#dacbb0", across=4, down=2, wide=0.75):
    linen = paper_ground(s, ground)
    a, b = across / s.cm, down / s.cm
    reach = 1 / math.hypot(a, b)
    mask = 0
    for t in (s.x * a + s.y * b, s.x * a - s.y * b):
        mask = numpy.maximum(mask, ramp(numpy.abs(t - numpy.round(t)) * reach, wide / 2 + 0.05, wide / 2 - 0.05))
    ink(s, mask, line, 0.5, 0.014, linen)


def stripes(s, ground="#d8cfbd", broad="#c3b69d", fine="#a8926c", pitch=26.5):
    """Regency stripes: a satin band on a matt ground, with a thin line on either side."""
    linen = paper_ground(s, ground)
    x = numpy.abs((s.x / pitch % 1 - 0.5) * pitch)
    edge = lambda at, half: ramp(numpy.abs(x - at), half + 0.05, half - 0.05)  # noqa: E731
    ink(s, edge(0, pitch * 0.235), broad, 0.56, 0.01, linen)
    ink(s, edge(pitch * 0.29, 0.16), fine, 0.45, 0.012, linen)
    ink(s, edge(pitch * 0.315, 0.07), fine, 0.45, 0.012, linen)


def leaf(x, y, angle, long, wide, bend=0.0, blunt=0.55, steps=16):
    """The outline of a leaf that begins at x, y and points along `angle` (0 is up, turning clockwise), and its spine."""
    t = numpy.linspace(0, 1, steps)
    way = math.radians(angle) + math.radians(bend) * t
    sx, sy = numpy.sin(way), -numpy.cos(way)
    px = x + long * numpy.concatenate([[0], numpy.cumsum((sx[1:] + sx[:-1]) / 2)]) / (steps - 1)
    py = y + long * numpy.concatenate([[0], numpy.cumsum((sy[1:] + sy[:-1]) / 2)]) / (steps - 1)
    half = wide / 2 * numpy.sin(math.pi * t**blunt) ** 0.9
    left, right = numpy.stack([px + sy * half, py - sx * half], -1), numpy.stack([px - sy * half, py + sx * half], -1)
    return left, right, numpy.stack([px, py], -1)


def whole(parts):
    left, right, _ = parts
    return numpy.concatenate([left, right[::-1]])


def damask(s, ground="#cdbf9f", print_="#a98f5f", cell=53.0):
    """Mirrored palmettes in a half-drop, framed by garlands: drawn once, laid four times into every cell."""
    shapes = []

    def both(cx, cy, points, value):
        points = numpy.asarray(points)
        shapes.append((points + (cx, cy), value))
        if numpy.abs(points[:, 0]).max() > 0.01:
            shapes.append((points * (-1, 1) + (cx, cy), value))

    def curl(cx, cy, x, y, r, turns, start, way, thick, value):
        t = numpy.linspace(0, 1, 40)
        a = math.radians(start) + way * t * turns * 2 * math.pi
        k = r * (1 - 0.86 * t)
        mx, my = x + r * math.sin(math.radians(start)) * -1, y + r * math.cos(math.radians(start))
        px, py = mx + k * numpy.sin(a), my - k * numpy.cos(a)
        w = thick * (0.35 + 0.65 * numpy.sin(math.pi * numpy.clip(t * 1.15, 0, 1)) ** 0.7)
        nx, ny = numpy.sin(a), -numpy.cos(a)
        both(cx, cy, numpy.concatenate([numpy.stack([px + nx * w / 2, py + ny * w / 2], -1), numpy.stack([px - nx * w / 2, py - ny * w / 2], -1)[::-1]]), value)
        end = numpy.linspace(0, 2 * math.pi, 14)
        both(cx, cy, numpy.stack([px[-1] + thick * 0.62 * numpy.cos(end), py[-1] + thick * 0.62 * numpy.sin(end)], -1), value)

    def motif(cx, cy):
        for angle, long, wide, bend, y in ((62, 17.5, 5.4, 46, 5.5), (40, 18.5, 5.8, 34, 3.5), (20, 18.5, 5.4, 22, 1.5)):  # the fan behind the bud
            both(cx, cy, whole(leaf(0.6, y, angle, long, wide, bend)), 1)
            both(cx, cy, whole(leaf(1.4, y - 0.8, angle, long * 0.72, wide * 0.32, bend)), 0)
        both(cx, cy, whole(leaf(0, 6.5, 0, 22.5, 11.0, 0, 0.62)), 0)
        both(cx, cy, whole(leaf(0, 6, 0, 20.5, 8.8, 0, 0.62)), 1)
        both(cx, cy, whole(leaf(0, 4.2, 0, 15.2, 5.6, 0, 0.62)), 0)
        both(cx, cy, whole(leaf(0, 3.2, 0, 11.6, 3.2, 0, 0.62)), 1)
        for angle, long in ((26, 6.0), (-0.01, 7.2)):  # the crown
            both(cx, cy, whole(leaf(0.2, -14.8, angle, long, 2.4, angle * 1.2)), 1)
        for angle, long, wide, bend, y in ((112, 13, 4.4, -58, 7.2), (140, 10.5, 3.8, -64, 8.6), (165, 9, 3.0, -40, 9.6)):  # the calyx below
            both(cx, cy, whole(leaf(0.5, y, angle, long, wide, bend)), 1)
            both(cx, cy, whole(leaf(1.2, y + 0.3, angle, long * 0.65, wide * 0.3, bend)), 0)
        both(cx, cy, whole(leaf(0, 9, 180, 11.5, 2.6, 0)), 1)
        curl(cx, cy, 3.2, 13.4, 3.0, 1.15, 200, -1, 0.95, 1)
        curl(cx, cy, 14.6, -3.4, 2.5, 1.1, 20, 1, 0.8, 1)

    def garland(cx, cy):
        t = numpy.linspace(0, 1, 90)
        px = 23.6 * numpy.sin(math.pi * t) ** 0.82 * (0.93 + 0.07 * numpy.cos(2 * math.pi * t))
        py = 25.6 - 51.2 * t
        d = numpy.stack([numpy.gradient(px), numpy.gradient(py)], -1)
        d /= numpy.linalg.norm(d, axis=-1, keepdims=True)
        w = 0.30 + 0.12 * numpy.sin(math.pi * t)
        side = numpy.stack([d[:, 1], -d[:, 0]], -1)
        both(cx, cy, numpy.concatenate([numpy.stack([px, py], -1) + side * w[:, None], (numpy.stack([px, py], -1) - side * w[:, None])[::-1]]), 1)
        for k in range(5, 86, 5):
            angle = math.degrees(math.atan2(d[k, 0], -d[k, 1]))
            size = 0.65 + 0.35 * math.sin(math.pi * t[k])
            for way in (-1, 1):
                both(cx, cy, whole(leaf(px[k], py[k], angle + way * 34, 4.6 * size, 1.75 * size, way * 22)), 1)

    for i in range(round(s.cm / cell)):
        for j in range(round(s.cm / cell)):
            for half in (0, 0.5):
                motif((i + 0.5 + half) * cell, (j + 0.5 + half) * cell)
                garland((i + 0.5 + half) * cell, (j + 0.5 + half) * cell)
    linen = paper_ground(s, ground, 0.0025)
    ink(s, s.drawn(shapes, 4), print_, 0.5, 0.016, linen)


def leaves(s, ground="#e4dfd0", greens=("#5f7355", "#7d8d68", "#94a184"), ghost="#cfd0bd", stem="#7a7358"):
    """A botanical print: long sprigs with leaves on both sides, and paler ones behind them."""
    back, front = [], []

    def sprig(x, y, angle, long, bend, size, out, ghostly):
        steps = 26
        t = numpy.linspace(0, 1, steps)
        way = numpy.radians(angle + bend * t)
        px = x + long * numpy.cumsum(numpy.sin(way)) / steps
        py = y - long * numpy.cumsum(numpy.cos(way)) / steps
        half = (0.17 - 0.11 * t) * (1.0 if ghostly else 1.15)
        nx, ny = numpy.cos(way), numpy.sin(way)
        out.append((numpy.concatenate([numpy.stack([px + nx * half, py + ny * half], -1), numpy.stack([px - nx * half, py - ny * half], -1)[::-1]]), (1, 0.02, 0.5)))
        for i in range(2, steps - 1):
            side = 1 if i % 2 else -1
            grown = size * (0.62 + 0.5 * math.sin(math.pi * min(1, 0.18 + t[i] * 0.86))) * s.random.uniform(0.86, 1.12)
            turn = math.degrees(way[i]) + side * s.random.uniform(38, 58) * (1 - 0.35 * t[i])
            parts = leaf(px[i], py[i], turn, grown, grown * s.random.uniform(0.27, 0.34), -side * s.random.uniform(8, 30), 0.72)
            tone = s.random.uniform(0.25, 0.95)
            left, right, spine = parts
            light = 0.5 + 0.10 * side
            out.append((numpy.concatenate([left, spine[::-1]]), (1, tone, light + 0.09)))
            out.append((numpy.concatenate([right, spine[::-1]]), (1, tone, light - 0.09)))
            rib = 0.045 if not ghostly else 0.0
            if rib:
                off = numpy.array([math.cos(math.radians(turn)), math.sin(math.radians(turn))]) * rib
                out.append((numpy.concatenate([spine[:-3] + off, (spine[:-3] - off)[::-1]]), (1, tone, 0.80)))
        tip = leaf(px[-1], py[-1], math.degrees(way[-1]), size * 0.7, size * 0.2)
        out.append((whole(tip), (1, 0.6, 0.5)))

    k = s.cm / 106.0
    for x, y, angle, long, bend, size in ((8, 104, 12, 66, -30, 9.5), (62, 96, -16, 70, 34, 9.5), (34, 52, 20, 62, -44, 9), (92, 48, -10, 64, 30, 9)):
        sprig(x * k, y * k, angle, long * k, bend, size * k, back, True)
    for x, y, angle, long, bend, size in ((26, 100, -8, 60, 30, 8.6), (80, 106, 10, 58, -36, 8.8), (52, 58, -22, 56, 46, 8.4), (104, 62, 14, 60, -30, 8.6), (10, 46, 28, 44, -40, 7.8), (70, 30, -30, 40, 44, 7.6)):
        sprig(x * k, y * k, angle, long * k, bend, size * k, front, False)
    paper_ground(s, ground, 0.0022, 0.84, 0.01)
    wash = s.waves(9, 0.5)  # ink dries unevenly
    behind = s.drawn(back, 3)
    mask = behind[..., 0]
    tint = mix(rgb(ghost)[None, None] * numpy.ones_like(s.colour), rgb(ghost) * 0.86, behind[..., 1])
    s.colour = mix(s.colour, tint * (1 + 0.03 * wash)[..., None], mask * 0.92)
    s.rough = mix(s.rough, 0.74, mask)
    ahead = s.drawn(front, 4)
    mask, tone, light = ahead[..., 0], ahead[..., 1] / numpy.maximum(ahead[..., 0], 0.05), ahead[..., 2] / numpy.maximum(ahead[..., 0], 0.05)
    a, b, c = (rgb(g) for g in greens)
    green = mix(mix(a[None, None] * numpy.ones_like(s.colour), b, ramp(tone, 0.2, 0.55)), c, ramp(tone, 0.6, 0.95))
    green = mix(green, rgb(stem), ramp(tone, 0.1, 0.04))
    green = green * (1 + (light - 0.5) * 1.5 + 0.07 * wash)[..., None]
    s.colour = mix(s.colour, green, mask)
    s.rough = mix(s.rough, 0.62, mask)
    s.height = s.height + 0.01 * mask


def grasscloth(s, colour="#b39f7a", dark="#7f6a48", light="#d3c29c"):
    """Reeds woven with thin cotton. One length of it covers the sheet, and at its edges the reeds do not meet, as on any such wall."""
    fine, thick = s.waves(0.7, 0.17, 0.3, (45, 1), True), s.waves(2.6, 0.5, 0.8, (16, 1), True)
    slow = s.waves(40, 8, 1.2, (2.0, 1), True)
    tone = 0.62 * fine + 0.55 * thick
    s.colour[:] = mix(mix(rgb(colour)[None, None] * numpy.ones_like(s.colour), rgb(light), ramp(tone, 0.3, 2.0) * 0.85), rgb(dark), ramp(tone, -0.4, -2.0) * 0.85)
    knot = ramp(s.waves(1.4, 0.35, 0.6, (3.2, 1), True), 2.1, 2.9)  # where a reed was tied to the next one
    s.colour = mix(s.colour, rgb(dark) * 0.8, knot * 0.6)
    s.colour *= (1 + 0.045 * slow)[..., None]
    thread = ramp(numpy.abs((s.x / 1.0588 + 0.02 * s.waves(20, 4)) % 1 - 0.5), 0.44, 0.5)
    s.colour = mix(s.colour, rgb(light) * 0.95, thread * 0.22)
    s.height = 0.028 * fine + 0.05 * thick + 0.05 * knot - 0.03 * thread
    seam = ramp(numpy.minimum(s.x, s.cm - s.x), 0.12, 0.02)
    s.colour *= (1 - 0.35 * seam)[..., None]
    s.height -= 0.05 * seam
    s.rough[:] = 0.78 + 0.05 * fine
    s.joints_shade(0.3, 0.5)


# ---------------------------------------------------------------- restaurant and bar


def brick(s, faces=("#9a5d47", "#a2664d", "#8d5341", "#a97158", "#7d4a3d"), mortar="#a39a8c", coat=None, joint=1.2, deep=0.75, spots=None, shade=0.9):
    """A wall of common bricks, 24 x 7.2 with the joints raked out. With `coat` the faces have been painted and the joints have not."""
    warp = s.waves(9, 1.5)
    p = s.tiles(25, 25 / 3, joint, 0.5, 0.6, s.x + 0.09 * warp, s.y + 0.09 * s.waves(9, 1.5), 0.17)
    chips = s.waves(3, 0.55, 0.9)
    inside = p.inside + 0.075 * chips - 0.45 * ramp(s.waves(5, 1.4), 1.8, 2.7)
    face = ramp(inside, -0.12, 0.40)
    sand, pits = s.waves(0.8, 0.22, 0.4), ramp(s.waves(1.8, 0.4, 0.5), 1.6, 2.6)
    lean = (p.u * s.each(p) + p.v * 2 * s.each(p)) * 0.007 + 0.12 * s.each(p)  # no two lie quite in one plane
    crease = s.waves(7, 0.6, 1.0, (4, 1))
    s.height = face * (deep + lean + 0.045 * crease - 0.10 * pits) + 0.012 * sand * (1.6 - face) + 0.09 * (1 - face) * s.waves(3, 0.5)
    share, tone = s.each(p, 0, len(faces) - 1e-3), s.each(p)
    palette = numpy.stack([rgb(c) for c in faces])
    clay = palette[share.astype(int)] * (1 + 0.09 * tone + 0.05 * s.waves(6, 0.8) + 0.04 * sand)[..., None]
    if "clay" in s.photos:
        real, _, _, _ = s.cut("clay", p, spots=spots)
        clay = clay * numpy.clip(real / real.reshape(-1, 3).mean(0), 0.3, 2) ** 2.2
    burnt = ramp(s.waves(12, 2.5) + 0.5 * tone, 0.8, 2.0) * ramp(s.each(p), 0.1, 0.9)
    clay = mix(clay, clay * rgb((0.42, 0.42, 0.48)), burnt * 0.75)
    clay = mix(clay, rgb("#c9b7a0") * 0.75, ramp(s.waves(4, 0.5), 2.0, 3.2) * 0.45)
    clay = clay * (1 - 0.30 * ramp(inside, 0.5, 0.0))[..., None]
    lime = rgb(mortar) * (1 + 0.07 * s.waves(5, 0.5) + 0.06 * sand)[..., None]
    s.colour = mix(lime, clay, ramp(inside, -0.10, 0.10))
    s.rough[:] = mix(numpy.full_like(face, 0.95), 0.88 + 0.03 * sand, face)
    if coat:
        # The roller reached the faces, their edges and here and there the joint.
        wet = ramp(inside + 0.06 * chips + 0.6 * ramp(s.waves(14, 2.5), 1.1, 2.4), -0.06, 0.10)
        thin = ramp(s.waves(3, 0.5) + 0.7 * s.waves(1.2, 0.3), 2.3, 3.4)
        white = rgb(coat) * (1 + 0.05 * s.each(p) + 0.03 * s.waves(12, 1.5) - 0.12 * pits - 0.12 * ramp(inside, 0.45, 0.0))[..., None]
        s.colour = mix(s.colour * 0.75, white, wet * (1 - 0.75 * thin))
        s.rough = mix(s.rough, 0.62 + 0.05 * s.waves(5, 0.6), wet)
        s.height += 0.02 * wet
    s.joints_shade(shade, 0.8)
    s.bake = 0.45


def slats(s, pitch=4.0, face=2.7, felt=(0.012, 0.012, 0.012), tone=0.07):
    """Upright oak slats on black felt."""
    p = s.tiles(pitch, s.cm)
    p.inside = face / 2 - numpy.abs(p.u)
    colour, steep, orm, _ = s.cut("wood", p)
    slat = ramp(p.inside, 0.0, 0.11)
    s.colour = mix(rgb(felt) * (1 + 0.25 * s.waves(0.5, 0.2, 0.4))[..., None], colour * (1 + tone * s.each(p))[..., None], slat)
    s.height = 0.55 * ramp(p.inside, -0.02, 0.24)
    s.steep = steep * slat[..., None]
    s.rough = mix(numpy.full_like(slat, 0.97), orm[..., 1], slat)
    # Beside a slat the felt lies in its shadow, whatever the light does.
    s.shade = mix(0.30 + 0.25 * ramp(-p.inside, 0, 0.65), 1.0, slat)
    s.colour *= (1 - 0.45 * ramp(p.inside, 0.16, 0.0) * slat)[..., None]


def veneer(s, wide=120.0, high=240.0, leaf_cm=30.0, joint=0.5, tone=0.05):
    """Large veneered panels. The leaves of one panel come from one trunk, turned over in turn like the pages of a book."""
    p = s.tiles(wide, high, joint, 0, 0.1)
    photo, cm = s.photos["wood"]
    size = round(cm * s.density)
    colour, steep, orm, _ = photo.at(size, False)
    page = numpy.floor((p.u + wide / 2) / leaf_cm)
    at = (p.u + wide / 2) - page * leaf_cm
    odd = page % 2 > 0.5
    at = numpy.where(odd, leaf_cm - at, at)
    place = s.random.integers(0, size, (p.count, 2))
    column = (numpy.round(at * s.density).astype(int) + place[p.number, 1]) % size
    row = (numpy.arange(s.n)[:, None] + place[p.number, 0]) % size
    wood = ramp(p.inside, 0.0, 0.06)
    s.colour = mix(rgb((0.015, 0.012, 0.010)), colour[row, column] * (1 + tone * s.each(p) + 0.012 * numpy.where(odd, 1, -1))[..., None], wood)
    s.steep = steep[row, column] * numpy.stack([numpy.where(odd, -1, 1), numpy.ones_like(odd, int)], -1) * wood[..., None]
    s.height = 0.35 * ramp(p.inside, -0.04, 0.14) + 0.02 * s.waves(90, 40, 2)
    s.rough = mix(numpy.full_like(wood, 0.9), numpy.clip(orm[row, column, 1] * 0.8, 0.3, 0.6), wood)
    s.joints_shade(0.5, 0.8)


def clay_tiles(s, side=30.0, joint=0.9, colour=(0.40, 0.135, 0.055), grout="#4d4037", rough=0.40, spots=None, much=0.9):
    """Fired clay, sealed and mopped for years: every tile another shade, none quite level."""
    warp = 0.06 * s.waves(12, 1.5)
    p = s.tiles(side, side, joint, 0, 0.7, s.x + warp, s.y - warp, 0.10)
    inside = p.inside + 0.03 * s.waves(4, 0.8) - 0.25 * ramp(s.waves(4, 1), 2.0, 3.0)
    photo_colour, steep, _, _ = s.cut("clay", p, spots=spots)
    tile = ramp(inside, -0.02, 0.10)
    middle = photo_colour.reshape(-1, 3).mean(0)
    shade = numpy.clip(photo_colour / middle, 0.4, 1.8) ** much
    tone = 1 + 0.16 * s.each(p) + 0.08 * s.waves(26, 6)
    body = rgb(colour) * shade * tone[..., None]
    body = mix(body, body * rgb((0.78, 0.60, 0.55)), ramp(s.each(p), 0.35, 1.0) * 0.8)  # some came out of the kiln darker
    body = mix(body, body * rgb((1.12, 1.25, 1.3)), ramp(s.each(p), 0.5, 1.0) * 0.6)
    dirt = ramp(inside, 1.6, 0.0) * ramp(s.waves(10, 1.5), -0.8, 1.6)
    body = body * (1 - 0.35 * dirt)[..., None]
    s.colour = mix(rgb(grout) * (1 + 0.12 * s.waves(4, 0.4))[..., None], body, tile)
    s.height = 0.22 * ramp(inside, -0.05, 0.55) + 0.02 * s.waves(14, 3, 1.5) + tile * (p.u * s.each(p) + p.v * s.each(p)) * 0.0035
    s.steep = steep * 0.5 * tile[..., None]
    s.rough = mix(numpy.full_like(tile, 0.92), rough + 0.05 * s.waves(20, 1.5) + 0.12 * dirt + 0.05 * s.each(p), tile)
    s.joints_shade(0.6, 0.6)


# ---------------------------------------------------------------- floors


def pile(s, colour="#b5a48c", dark=0.62, tuft=0.42, shade=0.022):
    """A cut pile: every tuft catches the light in its own way, and feet and the vacuum cleaner have laid it over in patches."""
    tufts, twist = s.waves(tuft * 1.6, tuft * 0.5, 0.2), s.waves(tuft * 0.8, 0.12, 0.0)
    gaps = ramp(tufts, -0.5, -1.9)
    patches = ramp(s.waves(70, 16, 1.8), -1.3, 1.3)
    s.height = 0.045 * tufts + 0.012 * twist
    s.steep[..., 0] += 0.10 * (patches - 0.5)
    s.colour[:] = rgb(colour) * (1 + 0.09 * tufts + 0.07 * twist + 2 * shade * (patches - 0.5) + 0.02 * s.waves(90, 25))[..., None]
    s.colour = mix(s.colour, s.colour * dark, gaps)
    s.rough[:] = 0.97
    s.shade = 1 - 0.5 * gaps


def tufted(s, yarn, colours, across=0.33, along=0.38):
    """Lays a pattern in tufts: `yarn` gives the number of a colour for any x and y, and each tuft has one colour."""
    columns, rows = round(s.cm / across), round(s.cm / along)
    column, row = numpy.floor(s.x / s.cm * columns), numpy.floor(s.y / s.cm * rows)
    x, y = (column + 0.5) * s.cm / columns, (row + 0.5) * s.cm / rows
    number = (row * columns + column).astype("i4")
    p = Pieces(number, s.x - x, s.y - y, across / 2, along / 2, None, rows * columns)
    palette = numpy.stack([rgb(c) for c in colours])
    which = numpy.clip(numpy.round(yarn(x, y)), 0, len(colours) - 1).astype(int)
    dome = numpy.clip(1 - (p.u / across * 1.9) ** 2, 0, 1) * numpy.clip(1 - (p.v / along * 1.9) ** 2, 0, 1)
    lean = s.waves(60, 9, 1.4)
    s.height = 0.06 * numpy.sqrt(dome) * (1 + 0.35 * s.each(p)) + 0.02 * s.waves(0.5, 0.15, 0.2)
    s.colour = palette[which] * ((0.80 + 0.27 * dome) * (1 + 0.10 * s.each(p) + 0.04 * numpy.clip(lean, -2, 2)))[..., None]
    s.rough[:] = 0.96
    s.shade = 0.7 + 0.3 * dome


def rosette(x, y, cx, cy, cell, petals, r, deep=0.22, turn=0.0):
    """How far inside a flower with so many petals a point is, 0 to 1; negative outside. One flower in every cell."""
    u, v = (x - cx + cell / 2) % cell - cell / 2, (y - cy + cell / 2) % cell - cell / 2
    edge = r * (1 - deep + deep * numpy.cos(petals * (numpy.arctan2(v, u) + turn)))
    return 1 - numpy.hypot(u, v) / edge


def carpet_hotel(s, colours=("#141d33", "#1f2d4a", "#a98a55", "#d2bb8a", "#5b2a26"), cell=60.0):
    """Medallions and small flowers in a trellis, as woven for hotels since a hundred years and still."""
    def yarn(x, y):
        out = numpy.zeros_like(x)
        k = 2 * math.pi / cell
        out[numpy.cos(k * 4 * x) * numpy.cos(k * 4 * y) > 0.82] = 1  # a fine pin dot in the ground
        lattice = numpy.cos(k * x) + numpy.cos(k * y)
        steep = k * numpy.hypot(numpy.sin(k * x), numpy.sin(k * y)) + 0.02
        far = numpy.abs(lattice) / steep  # centimetres from the line
        wave = 0.35 * numpy.cos(8 * numpy.arctan2(numpy.sin(k * y), numpy.sin(k * x)) + k * 6 * (x + y))
        out[far < 1.9 + wave] = 1
        out[far < 0.95] = 2
        out[far < 0.30] = 3
        for cx, cy, petals, r, rings in ((0, 0, 8, 14.5, ((0.0, 2), (0.10, 0), (0.17, 1), (0.38, 3), (0.46, 0), (0.55, 4), (0.76, 2), (0.88, 3))),
                                         (cell / 2, cell / 2, 8, 14.5, ((0.0, 2), (0.10, 0), (0.17, 4), (0.38, 2), (0.46, 0), (0.55, 1), (0.76, 3), (0.88, 2))),
                                         (cell / 2, 0, 4, 5.2, ((0.0, 3), (0.28, 0), (0.42, 4), (0.75, 3))), (0, cell / 2, 4, 5.2, ((0.0, 3), (0.28, 0), (0.42, 4), (0.75, 3)))):
            flower = rosette(x, y, cx, cy, cell, petals, r, 0.2 if petals == 8 else 0.3)
            for ring, colour in rings:
                out[flower > ring] = colour
        for cx, cy in ((0, 0), (cell / 2, cell / 2)):  # buds between the petals
            u, v = (x - cx + cell / 2) % cell - cell / 2, (y - cy + cell / 2) % cell - cell / 2
            a, r = numpy.arctan2(v, u), numpy.hypot(u, v)
            near = numpy.hypot((numpy.abs((a / (math.pi / 4)) % 1 - 0.5)) * math.pi / 4 * r, (r - 16.2) * 0.62)
            out[near < 1.0] = 2
            out[near < 0.45] = 3
        return out

    tufted(s, yarn, colours)


def carpet_corridor(s, colours=("#33302f", "#3d3937", "#4a4440", "#7f6b49"), lines=2.4):
    """Long bands that wander like the grain of a stone: three greys close to each other and a thread of dull gold."""
    field = s.waves(90, 30, 2.4, (0.6, 1.5)) * lines / 2
    other = s.waves(60, 20, 2.0)
    steep = numpy.hypot(numpy.gradient(field, axis=1), numpy.gradient(field, axis=0)) * s.density + 0.004

    def yarn(x, y):
        i, j = (y * s.density).astype(int) % s.n, (x * s.density).astype(int) % s.n
        at, slope = field[i, j], steep[i, j]
        band = at % 1
        out = numpy.where(band < 0.40, 0, numpy.where(band < 0.72, 1, 2)).astype("f4")
        for level, half, colour in ((0.40, 0.30, 2), (0.72, 0.42, 3), (0.20, 0.22, 1)):
            out[(numpy.abs(band - level) / slope < half) & (other[i, j] > (-0.9 if colour == 3 else -0.2))] = colour
        return out

    tufted(s, yarn, colours)


def carpet_tiles(s, side=50.0, colour="#5d656e", accents=("#545c66", "#687079", "#4b535d"), pitch=0.42):
    """Loop pile in tiles, each laid across the one beside it, so that the same yarn looks lighter here and darker there."""
    p = s.tiles(side, side, 0.06)
    column, row = p.number % round(s.cm / side), p.number // round(s.cm / side)
    turned = (column + row + (s.each(p) > 0.75)) % 2 > 0.5
    along, across = numpy.where(turned, s.y, s.x), numpy.where(turned, s.x, s.y)
    count, bits = round(s.cm / pitch), round(s.cm / 0.62)
    line = numpy.floor(across / s.cm * count).astype(int)
    bit = numpy.floor((along / s.cm * bits + 0.5 * (line % 2))).astype(int) % bits
    ply = s.random.random((2, count + 1, 9)).astype("f4")
    loops = s.random.random((count + 1, bits)).astype("f4")
    u, v = (across / s.cm * count) % 1 - 0.5, (along / s.cm * bits + 0.5 * (line % 2)) % 1 - 0.5
    dome = numpy.clip(1 - (u * 1.9) ** 2, 0, 1) * numpy.clip(1 - (v * 1.7) ** 2, 0, 1)
    pick = ply[0, line, p.number % 9]
    shades = numpy.stack([rgb(c) for c in (colour, *accents)])
    base = shades[numpy.where(pick < 0.55, 0, numpy.where(pick < 0.75, 1, numpy.where(pick < 0.9, 2, 3)))]
    s.colour = base * ((0.74 + 0.34 * dome) * (1 + 0.16 * (loops[line, bit] - 0.5) + 0.05 * s.each(p) + numpy.where(turned, 0.045, -0.045)))[..., None]
    seam = ramp(p.inside, 0.16, 0.0)
    s.colour *= (1 - 0.45 * seam)[..., None]
    s.height = 0.055 * numpy.sqrt(dome) * (0.8 + 0.4 * loops[line, bit]) - 0.05 * seam
    s.rough[:] = 0.96
    s.shade = (0.68 + 0.32 * dome) * (1 - 0.4 * seam)


def vinyl(s, colour="#aaa69c", flecks=("#b8b4a9", "#99958b", "#a19d93", "#8b867c"), sheet=200.0):
    """Sheet flooring of schools and hospitals: flecks drawn out along the roll, welded where two rolls meet, polished by feet."""
    s.colour[:] = rgb(colour)
    for i, fleck in enumerate(flecks):
        s.colour = mix(s.colour, rgb(fleck), ramp(s.waves(3.2, 0.55, 0.9, (1, 3.4)), 0.95 + 0.1 * i, 1.25 + 0.1 * i) * 0.85)
    s.colour *= (1 + 0.03 * s.waves(1.2, 0.3, 0.3, (1, 3)) + 0.012 * s.waves(80, 12))[..., None]
    x = numpy.abs((s.x + sheet / 2) % sheet - sheet / 2)
    weld = ramp(x, 0.26, 0.18)
    s.colour = mix(s.colour, rgb(colour) * 0.72, weld)
    s.height = 0.0022 * s.waves(0.9, 0.25, 0.5) + 0.02 * s.waves(70, 18, 2) - 0.03 * ramp(x, 0.32, 0.24) + 0.03 * weld
    marks = scuffs(s, 26, 3, 14, 0.12)
    s.colour *= (1 - 0.22 * marks)[..., None]
    s.rough[:] = 0.42 + 0.05 * s.waves(50, 5) + 0.12 * marks + 0.03 * s.waves(2, 0.4)


def scuffs(s, count, shortest, longest, thick):
    """Marks of heels and chair legs: short arcs, thick in the middle."""
    shapes = []
    for _ in range(count):
        t = numpy.linspace(0, 1, 12)
        x, y, angle, long, bend = *s.random.uniform(0, s.cm, 2), s.random.uniform(0, 2 * math.pi), s.random.uniform(shortest, longest), s.random.uniform(-1.4, 1.4)
        way = angle + bend * t
        px, py = x + long * numpy.cumsum(numpy.cos(way)) / 12, y + long * numpy.cumsum(numpy.sin(way)) / 12
        half = thick * s.random.uniform(0.4, 1) * numpy.sin(math.pi * t) ** 0.6
        nx, ny = -numpy.sin(way) * half, numpy.cos(way) * half
        shapes.append((numpy.concatenate([numpy.stack([px + nx, py + ny], -1), numpy.stack([px - nx, py - ny], -1)[::-1]]), s.random.uniform(0.35, 1)))
    return s.drawn(shapes, 3) * ramp(s.waves(1.5, 0.25, 0.5), -1.2, 0.6)


def terrazzo(s, side=40.0, joint=0.22, cement="#b9b3a7", chips=("#e2dccf", "#989184", "#6b655d", "#c4b295", "#a69e90", "#d6d0c4", "#aaa396"), rough=0.30):
    """Ground cement with chips of marble, in slabs."""
    ground = rgb(cement) * (1 + 0.03 * s.waves(6, 0.4) + 0.03 * s.waves(0.8, 0.2, 0.3))[..., None]
    palette = numpy.stack([rgb(c) for c in chips])
    for size, share, gap in ((0.75, 0.55, 0.05), (1.5, 0.42, 0.10), (2.5, 0.22, 0.20)):
        number, count, edge = s.cells(size)
        there, which, tone = s.random.random(count) < share, s.random.integers(0, len(chips), count), s.random.uniform(0.88, 1.1, count).astype("f4")
        chip = ramp(edge, gap, gap + 0.10) * there[number]
        ground = mix(ground, palette[which[number]] * (tone[number] * (1 + 0.04 * s.waves(1.5, 0.3)))[..., None], chip)
    p = s.tiles(side, side, joint)
    r, g, b = s.shuffled(p, ground[..., 0], ground[..., 1], ground[..., 2])
    slab = ramp(p.inside, 0.0, 0.10)
    walked = s.waves(70, 14, 1.4)
    s.colour = mix(rgb(cement) * 0.45, numpy.stack([r, g, b], -1) * (1 + 0.035 * s.each(p) + 0.015 * walked)[..., None], slab)
    s.height = 0.05 * ramp(p.inside, -0.02, 0.14) + 0.006 * s.waves(40, 10, 2) + slab * (p.u * s.each(p) + p.v * s.each(p)) * 0.0006
    s.rough = mix(numpy.full_like(slab, 0.85), rough + 0.04 * walked + 0.02 * s.waves(3, 0.4), slab)


def slabs(s, wide=80.0, high=80.0, joint=0.22, shift=0.0, grout="#a8a49c", rough=0.14, tilt=0.0012, tone=0.05, gentle=1.0, bevel=0.08, shade=None):
    """Polished stone in large slabs, each from another part of the block."""
    p = s.tiles(wide, high, joint, shift)
    colour, steep, orm, _ = s.cut("stone", p)
    middle = colour.reshape(-1, 3).mean(0)
    colour = middle * (colour / middle) ** gentle if gentle != 1 else colour
    if shade:
        colour = colour * rgb(shade) / middle
    slab = ramp(p.inside, 0.0, 0.07)
    s.colour = mix(rgb(grout) * (1 + 0.05 * s.waves(3, 0.4))[..., None], colour * (1 + tone * s.each(p))[..., None], slab)
    s.height = 0.10 * ramp(p.inside, -0.02, bevel + 0.02) + slab * (p.u * s.each(p) + p.v * s.each(p)) * tilt
    s.rough = mix(numpy.full_like(slab, 0.8), rough + 0.02 * s.waves(60, 8) + 0.012 * s.waves(4, 0.5), slab)


def hexagons(s, wide, joint):
    """Six-sided tiles with a corner upwards, `wide` from side to side, squashed by a hair so that whole rows fit."""
    across, down = round(s.cm / wide), 2 * round(s.cm / wide / (math.sqrt(3) / 2) / 2)
    pitch = s.cm / down
    best, number, bu, bv = numpy.full(s.x.shape, 1e9, "f4"), numpy.zeros(s.x.shape, "i4"), 0, 0
    row = numpy.floor(s.y / pitch)
    for step in (-1, 0, 1):
        r = row + step
        c = numpy.floor(s.x / wide - 0.5 * (r % 2))
        u, v = s.x - (c + 0.5 + 0.5 * (r % 2)) * wide, (s.y - (r + 0.5) * pitch) * (wide * math.sqrt(3) / 2 / pitch)
        far = numpy.hypot(u, v)
        closer = far < best
        best, number = numpy.where(closer, far, best), numpy.where(closer, ((r % down) * across + c % across).astype("i4"), number)
        bu, bv = numpy.where(closer, u, bu), numpy.where(closer, v, bv)
    side = numpy.maximum(numpy.abs(bu), numpy.abs(bu) / 2 + numpy.abs(bv) * math.sqrt(3) / 2)
    return Pieces(number, bu, bv, wide / 2, wide / 2, wide / 2 - joint / 2 - side, across * down)


def tiled(s, wide=15.0, high=7.5, joint=0.25, shift=0.0, colours=("#f0eee8",), grout="#9b9790", rough=0.14, tone=0.02, wavy=0.0, tilt=0.004, bevel=0.35,
          deep=0.16, uneven=0.0, corner=0.12, speck=0.0, clouds=0.0, pool=0.0, body=0.02, shape=None, dirt=0.25, grain=0.0):
    """Fired tiles. `wavy` is an uneven glaze, `pool` the glaze that ran together at the rim, `clouds` a stone look, `body` cloudiness of the colour."""
    p = hexagons(s, wide, joint) if shape == "hexagon" else s.tiles(wide, high, joint, shift, corner, uneven=uneven)
    inside = p.inside + (uneven * 0.35 * s.waves(4, 0.9) if uneven else 0)
    tile = ramp(inside, 0.0, 0.07)
    palette = numpy.stack([rgb(c) for c in colours])
    which = s.random.integers(0, len(colours), p.count)[p.number]
    colour = palette[which] * (1 + tone * s.each(p) + body * s.waves(wide, wide / 8))[..., None]
    if clouds:
        (soft,) = s.shuffled(p, s.waves(45, 1.5, 1.5, (1.6, 1)))
        colour = colour * (1 + clouds * soft)[..., None]
    if speck:
        colour = colour * (1 + speck * s.waves(0.6, 0.2, 0.1) - 2.2 * speck * ramp(s.waves(0.9, 0.25, 0.2), 1.9, 2.7))[..., None]
    if pool:
        colour = colour * (1 + pool * (ramp(inside, 1.5, 0.3) - 1.4 * ramp(inside, 0.35, 0.0)) + 0.32 * pool * s.waves(9, 2.4, 1.4))[..., None]
    cement = rgb(grout) * (1 + 0.05 * s.waves(12, 1) + 0.05 * s.waves(1, 0.25, 0.3))[..., None]
    cement = cement * (1 - dirt * ramp(s.waves(25, 4), 0.2, 1.8))[..., None]
    s.colour = mix(cement, colour, tile)
    s.height = deep * ramp(inside, -0.03, bevel) + tile * (p.u * s.each(p) + p.v * s.each(p)) * tilt
    if wavy:
        s.height += wavy * s.waves(9, 1.8, 1.6) * tile
    if grain:
        s.height += grain * s.waves(0.7, 0.2, 0.3) * tile
    s.rough = mix(numpy.full_like(tile, 0.9), rough + 0.02 * s.waves(20, 2) + 0.02 * s.each(p) + (0.03 * s.waves(2, 0.4) if rough > 0.3 else 0), tile)
    s.joints_shade(0.35, 0.6)


def raised_floor(s, side=60.0, colour="#b4b6b5"):
    """Panels of a raised floor: antistatic laminate with grey flecks, a thin dark rim on each, a hair of air between."""
    p = s.tiles(side, side, 0.10)
    s.colour[:] = rgb(colour) * (1 + 0.03 * s.each(p))[..., None]
    for size, tone, amount in ((0.7, 0.72, 0.55), (0.9, 1.22, 0.5), (0.5, 0.5, 0.3)):
        s.colour = mix(s.colour, s.colour * tone, ramp(s.waves(size * 1.6, size * 0.45, 0.4), 1.0, 1.6) * amount)
    rim = ramp(p.inside, 0.46, 0.38)
    s.colour = mix(s.colour, rgb("#3a3d3f"), rim)
    steel = ramp(p.inside, 0.12, 0.06)
    s.colour = mix(s.colour, rgb("#8d9092"), steel)
    gap = ramp(p.inside, 0.02, -0.03)
    s.colour = mix(s.colour, rgb("#101112"), gap)
    s.metal = steel * (1 - gap) * 0.9
    s.height = -0.12 * gap - 0.015 * rim + (p.u * s.each(p) + p.v * s.each(p)) * 0.0008 + 0.0012 * s.waves(0.8, 0.25, 0.4)
    marks = scuffs(s, 14, 4, 18, 0.10)
    s.colour *= (1 - 0.18 * marks)[..., None]
    s.rough = mix(0.40 + 0.03 * s.waves(30, 4) + 0.1 * marks, 0.35, steel)
    s.shade = 1 - 0.6 * gap


def epoxy(s, colour="#959592", bare="#8a857c"):
    """Concrete with two coats of paint: as good as smooth, shiny, with scratches and a few places worn through."""
    peel, broad = s.waves(1.4, 0.4, 0.8), s.waves(90, 14, 1.8)
    s.colour[:] = rgb(colour) * (1 + 0.025 * broad + 0.02 * s.waves(10, 1.5) + 0.008 * peel)[..., None]
    s.height = 0.0045 * peel + 0.035 * s.waves(80, 20, 2)
    marks = scuffs(s, 60, 4, 30, 0.13)
    s.colour *= (1 - 0.20 * marks)[..., None]
    worn = ramp(s.waves(26, 1.6, 1.2) + 0.45 * s.waves(3, 0.4), 2.35, 2.65)
    s.colour = mix(s.colour, rgb(bare) * (1 + 0.10 * s.waves(1.5, 0.25, 0.4))[..., None], worn)
    s.height -= 0.03 * worn
    s.rough[:] = 0.34 + 0.05 * broad + 0.03 * s.waves(6, 0.8) + 0.14 * marks
    s.rough = mix(s.rough, 0.88, worn)


# ---------------------------------------------------------------- walls at work


def travertine(s, wide=120.0, high=60.0, joint=0.3, shift=0.5, light="#d8ccb6", mid="#c9b99e", dark="#ab9576", rough=0.30):
    """Travertine sawn across its layers, filled and honed. No slab carries on where the one beside it ends."""
    p = s.tiles(wide, high, joint, shift)
    bend = s.waves(120, 40, 2.4) + 0.12 * s.waves(14, 4, 1.6, (2, 1))
    row = (s.y * s.density + bend * 0.7 * s.density).astype(int) % s.n  # the layers rise and fall together
    column = numpy.arange(s.n)[None]
    beds = s.waves(34, 5, 1.3, (9, 1))  # thick layers, each of one colour
    bands = s.waves(5, 0.8, 1.0, (40, 1))
    fine = s.waves(1.2, 0.25, 0.4, (14, 1))
    porous = ramp(beds + 0.6 * bands, 0.2, 1.8)
    voids = ramp(s.waves(1.3, 0.28, 0.5, (2.4, 1)) + 0.9 * porous, 2.35, 2.75)
    beds, bands, fine, voids = beds[row, column], bands[row, column], fine[row, column], voids[row, column]
    cloud = s.waves(26, 3, 1.3, (1.8, 1))
    beds, bands, fine, voids, cloud = s.shuffled(p, beds, bands, fine, voids, cloud)
    stone = mix(rgb(light)[None, None] * numpy.ones_like(s.colour), rgb(mid), ramp(beds + 0.35 * bands + 0.25 * cloud, -1.4, 1.5))
    stone = mix(stone, rgb(dark), ramp(0.5 * beds + bands, 1.0, 3.0) * 0.55)
    stone = stone * (1 + 0.016 * fine + 0.030 * cloud + 0.040 * s.each(p))[..., None]
    open_ = voids * ramp(s.waves(6, 1), 0.2, 1.1)
    stone = mix(mix(stone, rgb(light) * 0.86, voids * 0.7), rgb(dark) * 0.5, open_ * 0.85)
    slab = ramp(p.inside, 0.0, 0.08)
    s.colour = mix(rgb("#8f836f"), stone, slab)
    s.height = 0.14 * ramp(p.inside, -0.03, 0.14) - 0.07 * open_ * slab + slab * (p.u * s.each(p) + p.v * s.each(p)) * 0.0009
    s.rough = mix(numpy.full_like(slab, 0.85), rough + 0.02 * cloud + 0.05 * voids + 0.02 * s.waves(50, 8) + 0.4 * open_, slab)
    s.joints_shade(0.4, 0.7)


def fair_concrete(s, wide=180.0, high=90.0, colour="#a9a7a2", holes=((-60, -22.5), (0, -22.5), (60, -22.5), (-60, 22.5), (0, 22.5), (60, 22.5))):
    """Concrete that was meant to be seen: the sheets of the formwork, the cones of the ties, fine bubbles, soft clouds."""
    p = s.tiles(wide, high, 0.0)
    cloud, soft, vein, pores, tiny = s.waves(80, 12, 1.7, (1, 1.3)), s.waves(16, 2, 1.2), s.waves(40, 3, 1.5, (1, 3)), s.waves(1.6, 0.35, 0.3), s.waves(0.9, 0.22, 0.2)
    cloud, soft, vein, pores, tiny = s.shuffled(p, cloud, soft, vein, pores, tiny)
    bubble = ramp(pores + 0.35 * cloud, 2.7, 3.2)
    tone = 1 + 0.07 * cloud + 0.03 * soft + 0.03 * vein + 0.016 * tiny + 0.06 * s.each(p)
    s.colour[:] = rgb(colour) * tone[..., None]
    line = ramp(p.inside, 0.30, 0.08)
    halo = ramp(p.inside, 5.0, 0.0) * ramp(s.waves(25, 3), -0.6, 1.4)
    s.colour *= (1 - 0.40 * line - 0.09 * halo - 0.45 * bubble)[..., None]
    s.height = 0.0035 * soft + 0.0016 * tiny + 0.05 * s.waves(120, 35, 2) - 0.12 * line - 0.12 * bubble + 0.05 * s.each(p)
    cone = numpy.zeros_like(s.x)
    rim = numpy.zeros_like(s.x)
    for hx, hy in holes:
        far = numpy.hypot(p.u - hx, p.v - hy) + 0.05 * s.waves(2, 0.5)
        cone = numpy.maximum(cone, ramp(far, 1.55, 1.25))
        rim = numpy.maximum(rim, ramp(far, 4.2, 1.5))
    s.colour = mix(s.colour * (1 - 0.10 * rim)[..., None], rgb(colour) * 0.42, cone)
    s.height -= 0.7 * cone
    s.rough[:] = 0.62 + 0.05 * cloud + 0.03 * soft + 0.2 * cone
    s.shade = s.shade * (1 - 0.55 * cone) * (1 - 0.35 * line)


def fabric_panels(s, wide=60.0, high=120.0, colour="#8b8d8e", gap=0.9, tone=0.05):
    """Boards of mineral wool in cloth: soft edges, a dark gap between."""
    p = s.tiles(wide, high, gap, 0, 0.8)
    warp, weft = s.waves(0.75, 0.22, 0.1, (1, 5)), s.waves(0.75, 0.22, 0.1, (5, 1))
    weave = (warp + weft) * 0.7
    board = ramp(p.inside, 0.0, 0.14)
    s.colour = mix(rgb("#17181a"), rgb(colour) * (1 + 0.10 * weave + tone * s.each(p) + 0.02 * s.waves(30, 5))[..., None], board)
    s.colour *= (1 - 0.35 * ramp(p.inside, 0.7, 0.0) * board)[..., None]
    s.height = 0.9 * numpy.sqrt(numpy.clip(p.inside / 1.2, 0, 1)) * board + 0.012 * weave * board + 0.05 * s.waves(45, 14, 2) * board
    s.rough[:] = 0.95
    s.joints_shade(0.8, 0.8)


def steel(s, wide=60.0, high=120.0, joint=0.25, colour=(0.58, 0.585, 0.575), rough=0.30):
    """Brushed stainless steel in sheets, with the grease of fingers on it."""
    p = s.tiles(wide, high, joint, 0, 0.15)
    fine, hair = s.waves(0.5, 0.12, 0.2, (1, 90)), s.waves(2.5, 0.3, 0.6, (1, 60))
    fine, hair = s.shuffled(p, fine, hair)
    sheet = ramp(p.inside, 0.0, 0.10)
    touch = ramp(s.waves(16, 2.5, 1.2), 0.6, 2.2)
    s.colour = mix(rgb((0.03, 0.03, 0.03)), rgb(colour) * (1 + 0.035 * fine + 0.03 * hair + 0.02 * s.each(p) - 0.04 * touch)[..., None], sheet)
    s.metal = sheet.astype("f4")
    s.height = 0.0011 * fine + 0.12 * ramp(p.inside, -0.02, 0.22) + 0.028 * s.waves(55, 18, 2) * sheet
    s.rough = mix(numpy.full_like(sheet, 0.8), rough + 0.035 * fine + 0.02 * hair + 0.10 * touch, sheet)
    s.joints_shade(0.4, 0.7)


def paint_used(s, **more):
    """Paint in an office some years after the painters left: grazed by chairs and bags, touched up here and there."""
    paint(s, **more)
    marks, light = scuffs(s, 34, 2, 16, 0.10), scuffs(s, 26, 3, 22, 0.35)
    s.colour *= (1 - 0.16 * marks - 0.035 * light)[..., None]
    patch = ramp(s.waves(34, 7, 1.6), 1.55, 1.75)
    s.colour *= (1 + 0.016 * patch)[..., None]
    s.rough += 0.05 * patch - 0.10 * light - 0.05 * marks
    dents = ramp(s.waves(1.6, 0.4, 0.4), 3.6, 4.2)
    s.height -= 0.06 * dents
    s.colour *= (1 - 0.18 * dents)[..., None]


# ---------------------------------------------------------------- ceilings


def panel_ceiling(s, side=60.0, bar=2.4, stains=0, seed_white="#e6e4dd"):
    """Mineral panels in a grid of white bars. The panels hang a little below the bars, with a shadow line around."""
    p = s.tiles(side, side, bar)
    board = ramp(p.inside, 0.0, 0.10)
    pins = ramp(s.waves(0.75, 0.22, 0.1), 1.45, 2.3)
    worms = ramp(s.waves(3.0, 0.42, 0.7, (1, 1.5)), 1.75, 2.35)
    grain = s.waves(1.0, 0.22, 0.4)
    pins, worms, grain = s.shuffled(p, pins, worms, grain)
    holes = numpy.clip(pins * 0.7 + worms, 0, 1) * ramp(p.inside, 0.25, 0.7)
    white = rgb(seed_white) * (1 + 0.012 * grain + 0.018 * s.each(p) + 0.008 * s.waves(50, 10))[..., None]
    white = white * (1 - 0.42 * holes)[..., None]
    if stains:
        # Water came through: a brown rim where it dried, paler inside, several times over the same place.
        reach = numpy.full_like(s.x, -9)
        for _ in range(stains):
            x, y, r = *s.random.uniform(0, s.cm, 2), s.random.uniform(7, 24)
            dx, dy = (s.x - x + s.cm / 2) % s.cm - s.cm / 2, (s.y - y + s.cm / 2) % s.cm - s.cm / 2
            reach = numpy.maximum(reach, 1 - numpy.hypot(dx * s.random.uniform(0.75, 1.2), dy) / r)
        edge = reach + 0.16 * s.waves(18, 2.5, 1.3)
        inside = ramp(edge, 0.0, 0.09)
        rim = numpy.exp(-(((edge - 0.05) / 0.045) ** 2)) + 0.6 * numpy.exp(-(((edge - 0.30) / 0.05) ** 2))
        white = white * (1 - inside[..., None] * numpy.array([0.10, 0.17, 0.30], "f4"))
        white = white * (1 - (rim * (0.7 + 0.3 * s.waves(8, 1)))[..., None] * numpy.array([0.24, 0.38, 0.55], "f4"))
    steel_bar = rgb("#ecebe6") * (1 + 0.006 * s.waves(20, 3))[..., None]
    s.colour = mix(steel_bar, numpy.clip(white, 0.02, 1), board)
    rise = ramp(p.inside, -0.05, 0.35)
    line = numpy.exp(-(((p.inside + 0.02) / 0.10) ** 2))
    s.colour *= (1 - 0.42 * line)[..., None]
    s.height = 0.35 * rise - 0.09 * holes + 0.006 * grain * board
    s.rough = mix(numpy.full_like(board, 0.45), 0.95, board)
    s.shade = (1 - 0.5 * holes) * (1 - 0.55 * line)


def metal_ceiling(s, side=60.0, pitch=0.625, hole=0.30, colour="#dfe0de"):
    """Steel cassettes, enamelled white, punched with small holes inside a plain rim."""
    p = s.tiles(side, side, 0.30, 0, 0.1)
    count = round(side / pitch)
    u, v = ((s.x / side * count) % 1 - 0.5) * pitch, ((s.y / side * count) % 1 - 0.5) * pitch
    field = numpy.floor(p.inside / pitch) >= 3
    punched = ramp(numpy.hypot(u, v), hole / 2 + 0.03, hole / 2 - 0.03) * field
    sheet = ramp(p.inside, 0.0, 0.06)
    s.colour = mix(rgb((0.03, 0.03, 0.032)), rgb(colour) * (1 + 0.004 * s.waves(30, 6))[..., None], sheet * (1 - 0.92 * punched))
    s.height = 0.35 * ramp(p.inside, -0.02, 0.32) - 0.03 * punched + 0.02 * s.waves(40, 15, 2)
    s.rough = mix(numpy.full_like(sheet, 0.9), 0.42, sheet * (1 - punched))
    s.shade = (1 - 0.6 * punched) * (0.35 + 0.65 * sheet)


def board_concrete(s, wide=12.5, colour="#a29d94"):
    """The underside of a slab, cast on rough boards: their grain, their joints, and the skin of cement that ran between them."""
    p = s.boards(wide, 90, 200)
    grain = s.waves(3.2, 0.28, 0.8, (26, 1))
    rings = s.waves(7, 1.2, 1.4, (9, 1))
    knots = ramp(s.waves(3.6, 1.2, 1.2, (1.7, 1)), 2.5, 3.1)
    cloud, soft = s.waves(70, 9, 1.6, (1.8, 1)), s.waves(9, 1.2, 1.2)
    grain, rings, knots, soft = s.shuffled(p, grain, rings, knots, soft)
    pores = ramp(s.waves(1.7, 0.4, 0.3), 2.5, 3.0)
    tone = 1 + 0.045 * grain + 0.05 * rings + 0.07 * cloud + 0.035 * soft + 0.09 * s.each(p) - 0.10 * knots
    s.colour[:] = rgb(colour) * tone[..., None]
    fin = ramp(p.inside, 0.26, 0.03)
    rough_fin = fin * ramp(s.waves(9, 0.7), -0.9, 0.5)
    s.colour *= (1 - 0.30 * fin * (1 - 0.5 * rough_fin) - 0.42 * pores)[..., None]
    s.colour = mix(s.colour, rgb("#c9c4b8"), ramp(s.waves(34, 4, 1.6), 1.6, 2.8) * 0.35)  # lime that sweated out
    s.height = 0.022 * grain + 0.03 * rings + 0.09 * s.each(p) + (p.v * s.each(p)) * 0.02 + 0.16 * rough_fin - 0.10 * fin - 0.12 * pores
    s.rough[:] = 0.88 + 0.03 * soft
    s.joints_shade(0.7, 0.6)


# ---------------------------------------------------------------- broken


def cracks(s, starts, long, thick, fork=0.02):
    """Cracks as outlines. They run in short straight pieces with a sharp turn between, fork now and then, and end as a hair. `starts` are
    (x, y, angle), or a number of them by chance."""
    if isinstance(starts, int):
        starts = [(*s.random.uniform(0, s.cm, 2), s.random.uniform(0, 360)) for _ in range(starts)]
    shapes, todo = [], [(x, y, math.radians(a), long * s.random.uniform(0.75, 1.15), thick, 0) for x, y, a in starts]
    ends = []
    while todo:
        x, y, way, left, wide, level = todo.pop()
        step, line, widths, heading, run, all_ = 0.35, [], [], way, 0.0, left
        while left > 0:
            if run <= 0:
                run = s.random.exponential(3.2) + 0.5
                heading = way + math.radians(s.random.normal(0, 34))
                gape = s.random.uniform(0.45, 1.25)
            line.append((x, y))
            widths.append(wide * gape * min(1, 0.15 + left / (0.7 * all_)))
            jag = heading + s.random.normal(0, 0.45)
            x, y, left, run = x + step * math.cos(jag), y + step * math.sin(jag), left - step, run - step
            if level < 2 and left > 12 and s.random.random() < fork * step * (1.0 if level else 1.6):
                todo.append((x, y, way + math.radians(s.random.choice((-1, 1)) * s.random.uniform(35, 80)), left * s.random.uniform(0.2, 0.6), wide * 0.55, level + 1))
                ends.append((x, y))
        if len(line) > 3:
            at = numpy.array(line)
            d = numpy.gradient(at, axis=0)
            n = numpy.stack([-d[:, 1], d[:, 0]], -1) / numpy.maximum(numpy.linalg.norm(d, axis=1, keepdims=True), 1e-6)
            half = numpy.maximum(numpy.array(widths), 0.05)[:, None] / 2
            shapes.append((numpy.concatenate([at + n * half, (at - n * half)[::-1]]), 1))
    return shapes, ends


def broken_edge(s, field, size, much):
    """A field whose outlines follow angular bits of about `size` centimetres, as plaster breaks, instead of flowing."""
    number, count, _ = s.cells(size)
    bits = s.random.uniform(-1, 1, count).astype("f4")[number]
    number, count, _ = s.cells(size * 0.38)
    return field + much * bits + 0.5 * much * s.random.uniform(-1, 1, count).astype("f4")[number]


def plaster_cracked(s, starts=None, long=170.0, thick=0.30):
    """Paint and plaster over a wall that moved: a few long cracks, hair cracks beside them, and where they fork the plaster has come off."""
    paint(s)
    s.colour *= 0.97
    starts = starts or [(0.08, 0.95, -52), (0.55, 0.02, 128), (0.93, 0.42, 164)]
    shapes, forks = cracks(s, [(x * s.cm, y * s.cm, a) for x, y, a in starts], long, thick)
    fine, _ = cracks(s, 7, 45, 0.09, 0.03)
    line, hair = s.drawn(shapes, 4), s.drawn(fine, 4)
    reach = numpy.full_like(s.x, -9)
    for x, y in [forks[i] for i in s.random.permutation(len(forks))[:5]]:
        dx, dy = (s.x - x + s.cm / 2) % s.cm - s.cm / 2, (s.y - y + s.cm / 2) % s.cm - s.cm / 2
        reach = numpy.maximum(reach, 1 - numpy.hypot(dx * s.random.uniform(0.7, 1.3), dy) / s.random.uniform(3.5, 12))
    near = s.blur(line, 0.8)
    reach = broken_edge(s, numpy.maximum(reach, near / near.max() * 0.62 - 0.42), 3.4, 0.24) + 0.03 * s.waves(1.5, 0.3)
    gone, rim = ramp(reach, 0.0, 0.03), ramp(reach, -0.16, -0.12) * ramp(near + 2 * s.blur(ramp(reach, 0.0, 0.03), 1.0), 0.0, 0.05)
    under = rgb("#b9b0a0") * (1 + 0.08 * s.waves(1.0, 0.22, 0.3) + 0.06 * s.waves(6, 1))[..., None]
    s.colour = mix(s.colour * (1 - 0.035 * rim)[..., None], under, gone)
    dark = numpy.clip(line * 0.95 + hair * 0.55, 0, 1)
    s.colour = mix(s.colour, rgb("#37312b"), dark * (1 - 0.5 * gone))
    s.height += -0.45 * gone + 0.03 * gone * s.waves(1.0, 0.22, 0.4) + 0.05 * gone * s.waves(6, 1) - 0.40 * line - 0.12 * hair + 0.05 * rim
    s.rough = mix(s.rough, 0.95, numpy.clip(gone + line, 0, 1))
    s.joints_shade(0.6, 0.9)
    s.bake = 0.55


def plaster_peeling(s, coat="#e2dccd", contrast=1.0):
    """The scan of a red wall whose paint comes off, given another paint."""
    colour, steep, orm, _ = s.cut("wall")
    red = colour[..., 0] / numpy.maximum(colour.mean(-1), 1e-4)
    level = ramp(red, 1.18, 1.42)
    grey = colour @ numpy.array([0.35, 0.45, 0.2], "f4")
    middle = float((grey * level).sum() / level.sum())
    new = rgb(coat) * (numpy.clip(grey / middle, 0.2, 1.5) ** contrast)[..., None]
    s.colour = mix(colour * rgb((1.25, 1.22, 1.15)), new, level)
    s.steep, s.rough, s.shade = steep * 1.15, orm[..., 1].copy(), orm[..., 0].copy()
    s.bake = 0.0


def blockwork(s, block="#a5a199", mortar="#b7b1a4", coat="#c2bbad", plaster=0.13):
    """Hollow blocks 40 x 20 where the plaster has come down. What is left of it hangs on in islands with broken edges."""
    warp = 0.12 * s.waves(10, 2)
    p = s.tiles(40, 20, 1.2, 0.5, 0.3, s.x + warp, s.y - warp, 0.12)
    inside = p.inside + 0.10 * s.waves(4, 0.8)
    face = ramp(inside, -0.10, 0.22)
    grit, pores, coarse = s.waves(0.8, 0.22, 0.2), ramp(s.waves(1.5, 0.4, 0.3), 1.6, 2.5), s.waves(9, 1.5)
    body = rgb(block) * (1 + 0.13 * s.each(p) + 0.06 * grit + 0.05 * coarse - 0.38 * pores)[..., None]
    lime = rgb(mortar) * (1 + 0.05 * grit + 0.05 * coarse)[..., None]
    s.colour = mix(lime, body, face)
    smear = ramp(s.waves(16, 2.5, 1.4) - 0.16 * inside, 1.0, 1.6)  # mortar that squeezed out of the joints
    s.colour = mix(s.colour, rgb(mortar) * (1 + 0.05 * grit)[..., None], smear * 0.8)
    s.height = 0.25 * face * (1 - smear) + 0.025 * grit - 0.14 * pores * (1 - smear) + 0.16 * smear + 0.04 * coarse
    s.rough[:] = 0.95
    field = broken_edge(s, s.waves(80, 20, 2.2), 6.5, 0.34) + 0.02 * s.waves(1.5, 0.3)
    level = float(numpy.quantile(field, 1 - plaster))
    left, scratch = ramp(field, level, level + 0.03), ramp(broken_edge(s, field, 3.0, 0.10), level - 0.34, level - 0.31)
    under = rgb("#a99e8c") * (1 + 0.06 * grit + 0.05 * coarse)[..., None]  # the grey undercoat shows around what is left
    s.colour = mix(mix(s.colour, under, scratch), rgb(coat) * (1 + 0.012 * s.waves(40, 5) + 0.006 * grit)[..., None], left)
    s.height = mix(mix(s.height, 0.62 + 0.02 * grit + 0.05 * coarse, scratch), 1.35 + 0.02 * s.waves(50, 12, 2), left)
    s.rough = mix(s.rough, 0.86, left)
    s.joints_shade(0.9, 0.9)
    s.bake = 0.55


def crumbs(s, light="#e6e2d8", dark="#c2bbad", rise=0.5, bake=0.6, stones=0.0, stone_colours=("#8d8375", "#a4998a", "#75706a", "#b59f80"), paper=0.0, dust=0.3):
    """A fresh break. Steps and hollows of all sizes, and with `stones` the gravel that sat in it, or the holes it left."""
    big, mid, small = s.waves(26, 4, 1.7), s.waves(6, 0.9, 1.3), s.waves(1.3, 0.25, 0.6)
    number, count, edge = s.cells(5.2)
    step = s.random.uniform(-1, 1, count).astype("f4")[number]
    facet = ramp(edge, 0, 0.5) * step
    ground = big * 0.55 + mid * 0.42 + 0.30 * facet
    s.height = rise * (ground + 0.11 * small)
    tone = ramp(ground + 0.25 * small, -1.9, 1.3)
    s.colour = mix(rgb(dark)[None, None] * numpy.ones_like(s.colour), rgb(light), tone) * (1 + 0.05 * small + 0.03 * mid)[..., None]
    if stones:
        for size, share in ((1.4, 0.20), (2.6, 0.30), (4.2, 0.20)):
            number, count, edge = s.cells(size, 0.9)
            chance = s.random.random(count)
            there, torn = chance < share * stones, (chance > 1 - 0.10 * stones)
            pebble = ramp(edge + 0.06 * small, 0.10 * size, 0.24 * size)
            palette = numpy.stack([rgb(c) for c in stone_colours])[s.random.integers(0, len(stone_colours), count)] * s.random.uniform(0.75, 1.2, (count, 1)).astype("f4")
            mask = pebble * there[number]
            s.colour = mix(s.colour, palette[number] * (1 + 0.07 * small + 0.05 * mid)[..., None], mask)
            s.height = mix(s.height, s.height * 0.55 + 0.20 * size * numpy.sqrt(numpy.clip(edge / size * 1.6, 0, 1)) + 0.10, mask)
            hole = pebble * torn[number]
            s.height -= 0.16 * size * hole
            s.colour *= (1 - 0.22 * hole)[..., None]
    if paper:
        left = ramp(s.waves(22, 1.6, 1.4) + 0.2 * s.waves(2, 0.4), 1.05, 1.15) * paper
        s.colour = mix(s.colour, rgb("#c9bda6") * (1 + 0.03 * s.waves(1, 0.2, 0.3, (1, 5)))[..., None], left)
        s.height = mix(s.height, rise * 1.5, left)
    s.rough[:] = 0.95
    s.joints_shade(1.0, 0.9)
    s.colour = mix(s.colour, rgb(light) * 1.0, dust * ramp(s.waves(12, 2), 0.2, 2.2) * 0.5)
    s.bake = bake


def sooty(s, soot=(0.060, 0.054, 0.048), much=0.84, low=0.05):
    """Light paint after a fire in the next room. The smoke stood under the ceiling: darkest there, almost clean at the floor."""
    paint(s, clouds=0.012)
    up = 1 - s.y / s.cm  # 0 at the floor, 1 where the picture ends
    billow = 0.075 * s.waves(110, 22, 1.9, (1.6, 1)) + 0.018 * s.waves(16, 2, 1.4)
    # It clears again towards the very top, so that the picture can repeat. No room in the towers is that high.
    level = ramp(up + billow * ramp(up, 0.85, 0.6), 0.12, 0.80) * ramp(up + 0.25 * billow, 1.03, 0.90)
    run = 0.016 * s.waves(30, 6, 1.4) + 0.006 * s.waves(6, 1.0, 1.0, (1, 5)) * level
    dark = numpy.clip(low + (much - low) * level + run + 0.012 * s.waves(2.5, 0.35), 0, 0.97)
    s.colour = s.colour * (1 - dark)[..., None] + rgb(soot) * dark[..., None]
    s.colour *= mix(numpy.ones(3, "f4"), rgb((1.0, 0.94, 0.85)), ramp(dark, 0.05, 0.4) * ramp(dark, 0.9, 0.5))
    s.rough = mix(s.rough, 0.97, dark)


# ---------------------------------------------------------------- building sites


def taped_boards(s, wide=125.0, high=250.0, card="#c9c4b7", filler="#e9e7e1", rise=0.045):
    """Plasterboard as the painters find it: grey card, the joints and the heads of the screws filled and rubbed down."""
    p = s.tiles(wide, high)
    fibre, cloud, soft = s.waves(0.9, 0.22, 0.4), s.waves(120, 24, 1.8), s.waves(9, 1.2, 1.1)
    s.colour[:] = rgb(card) * (1 + 0.022 * fibre + 0.020 * cloud + 0.012 * soft + 0.028 * s.each(p))[..., None]
    s.height = 0.0022 * fibre + 0.02 * s.waves(110, 40, 2)
    s.rough[:] = 0.90 + 0.015 * soft

    # How thickly the filler lies, at most 1: a broad band over each joint, drawn along it with a wide blade, and a dab on each screw.
    away = numpy.minimum(numpy.abs(p.u + wide / 2), numpy.abs(p.u - wide / 2))
    seam = ramp(away + 0.75 * s.waves(70, 14, 2.0, (6, 1)) + 0.16 * s.waves(6, 0.7, 1.0, (1, 5)), 11.2, 8.6)
    # No two screws sit alike: one a little off the line, one deep under its filler, the next rubbed down to the card. Some lie under a smear.
    dabs, shown = numpy.zeros_like(s.x), numpy.zeros_like(s.x)
    step = 25.0
    row = numpy.floor(s.y / step)
    for at in (-wide / 6, wide / 6):  # those at the edges are under the bands
        lucky = s.random.uniform(-1, 1, (6, round(s.cm / step), round(s.cm / wide)))
        r, c = row.astype(int) % lucky.shape[1], (p.number % lucky.shape[2]).astype(int)
        one = lambda n: lucky[n, r, c]
        u, v = p.u - at - 1.5 * one(0), s.y - (row + 0.5) * step - 5.5 * one(1)
        turn = 0.9 * one(2)
        across, along = u * numpy.cos(turn) - v * numpy.sin(turn), v * numpy.cos(turn) + u * numpy.sin(turn)
        size = 1.0 + 0.38 * one(3)
        dab = ramp(numpy.hypot(across / (1.55 * size), along / (2.5 * size * (1.0 + 0.3 * one(5)))) + 0.16 * soft, 1.15, 0.55)
        dabs = numpy.maximum(dabs, dab)
        shown = numpy.maximum(shown, dab * numpy.clip(0.44 + 0.42 * one(4), 0.08, 0.86))
    laid = numpy.maximum(seam, dabs * 0.6)
    strokes = s.waves(16, 0.35, 0.5, (1, 14)) * seam + s.waves(9, 0.35, 0.5, (1, 6)) * dabs * (1 - seam)
    thin = ramp(strokes + 0.8 * soft, 0.9, 2.4)  # rubbed through to the card here and there
    cover = numpy.maximum(seam, shown) * (1 - 0.45 * thin)
    s.colour = mix(s.colour, rgb(filler) * (1 + 0.012 * strokes + 0.018 * cloud)[..., None], cover)
    s.height += rise * laid * (1 + 0.05 * strokes)
    s.rough = mix(s.rough, 0.80 + 0.02 * strokes, cover)

    # What people leave on it: a pencil line at the height of the sockets, smears of dusty hands and the grey of boards that were carried.
    pencil = ramp(numpy.abs(s.y - (s.cm - 112.0) - 0.05 * s.waves(40, 8)), 0.10, 0.03) * ramp(s.waves(60, 14, 1.5) + 0.4 * s.waves(2, 0.4), 0.0, 0.5)
    s.colour *= (1 - 0.34 * pencil - 0.05 * ramp(s.waves(36, 5, 1.6, (1.6, 1)), 0.9, 2.2) - 0.16 * scuffs(s, 34, 3, 20, 0.16))[..., None]


def screed(s, colour="#97938b", dust="#bdb7ab"):
    """The floor of a storey before any covering: cement drawn smooth in wide arcs, hair cracks, splashes of filler, dust trodden into it."""
    broad, soft, fine = s.waves(140, 22, 1.7), s.waves(18, 2, 1.2), s.waves(1.2, 0.25, 0.3)
    arcs = numpy.zeros_like(s.x)
    for _ in range(46):
        cx, cy = s.random.uniform(0, s.cm, 2)
        x, y = (s.x - cx + s.cm / 2) % s.cm - s.cm / 2, (s.y - cy + s.cm / 2) % s.cm - s.cm / 2
        far, way = numpy.hypot(x, y), numpy.arctan2(y, x) - s.random.uniform(-3.1, 3.1)
        r = s.random.uniform(38, 78)
        way = (way + 3 * math.pi) % (2 * math.pi) - math.pi
        swept = ramp(numpy.abs(far - r + 14), 15, 9) * ramp(numpy.abs(way), 1.25, 0.7)
        ridges = numpy.sin((far - r) * 1.9 + 2.0 * numpy.sin(far * 0.37 + cx)) * 0.6 + numpy.sin(far * 4.3 + cy)
        arcs = arcs * (1 - swept) + swept * ridges
    s.colour[:] = rgb(colour) * (1 + 0.060 * broad + 0.045 * soft + 0.020 * fine + 0.022 * arcs)[..., None]
    pores = ramp(s.waves(1.5, 0.35, 0.3) + 0.3 * soft, 2.9, 3.4)
    s.colour *= (1 - 0.35 * pores)[..., None]
    lying = ramp(1.0 * s.waves(80, 16, 1.9) + 0.30 * soft + 0.22 * fine, -0.6, 3.4)
    s.colour = mix(s.colour, rgb(dust) * (1 + 0.03 * fine)[..., None], 0.55 * lying)
    splash = ramp(s.waves(7, 0.8, 1.0) + 0.7 * s.waves(70, 14, 1.6), 3.45, 3.7)
    s.colour = mix(s.colour, rgb("#d9d5cb") * (1 + 0.03 * soft)[..., None], 0.85 * splash)
    s.height = 0.030 * s.waves(90, 25, 2) + 0.0035 * arcs + 0.002 * fine - 0.08 * pores + 0.03 * splash
    s.rough[:] = 0.74 - 0.06 * broad + 0.05 * soft + 0.02 * arcs + 0.16 * lying
    s.rough = numpy.clip(s.rough, 0.45, 0.97)
