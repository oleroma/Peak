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
        px = 23.6 * numpy.sin(math.pi * t) ** 0.82 * (0.93 + 0.07 * numpy.cos(2 * math.pi * t)) * numpy.where(t < 1, 1, 1)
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
            grown = size * (0.62 + 0.5 * math.sin(math.pi * min(1, 0.18 + t[i] * 0.86))) * self_random.uniform(0.86, 1.12)
            turn = math.degrees(way[i]) + side * self_random.uniform(38, 58) * (1 - 0.35 * t[i])
            parts = leaf(px[i], py[i], turn, grown, grown * self_random.uniform(0.27, 0.34), -side * self_random.uniform(8, 30), 0.72)
            tone = self_random.uniform(0.25, 0.95)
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

    self_random = s.random
    k = s.cm / 106.0
    for x, y, angle, long, bend, size in ((8, 104, 12, 66, -30, 9.5), (62, 96, -16, 70, 34, 9.5), (34, 52, 20, 62, -44, 9), (92, 48, -10, 64, 30, 9)):
        sprig(x * k, y * k, angle, long * k, bend, size * k, back, True)
    for x, y, angle, long, bend, size in ((26, 100, -8, 60, 30, 8.6), (80, 106, 10, 58, -36, 8.8), (52, 58, -22, 56, 46, 8.4), (104, 62, 14, 60, -30, 8.6), (10, 46, 28, 44, -40, 7.8), (70, 30, -30, 40, 44, 7.6)):
        sprig(x * k, y * k, angle, long * k, bend, size * k, front, False)
    linen = paper_ground(s, ground, 0.0022, 0.84, 0.01)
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
    assert linen is not None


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


def brick(s, faces=("#9a5d47", "#a2664d", "#8d5341", "#a97158", "#7d4a3d"), mortar="#a39a8c", coat=None, joint=1.2, deep=0.75, spots=None):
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
    s.joints_shade(0.9, 0.8)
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
