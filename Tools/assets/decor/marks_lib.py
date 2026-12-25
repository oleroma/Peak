"""Tools for the pictures of marks.py: a canvas that is measured in centimetres, noise, blur, flow, distance, strokes, light.

Needs numpy and Pillow, nothing else. x runs to the right, y down, both from the upper left corner, so a height map rises towards
the viewer and its normal map comes out in the OpenGL form.
"""
import math

import numpy as np
from PIL import Image, ImageDraw


def smooth(low, high, value):
    """0 below low, 1 above high, softly in between. low may be the larger one."""
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def to_linear(srgb):
    srgb = np.asarray(srgb, np.float32)
    return np.where(srgb <= 0.04045, srgb / 12.92, ((srgb + 0.055) / 1.055) ** 2.4).astype(np.float32)


def to_srgb(linear):
    linear = np.clip(linear, 0, 1)
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - 0.055).astype(np.float32)


def rgb(text):
    """'#c0ffee' as three linear numbers."""
    return to_linear(np.array([int(text[k:k + 2], 16) / 255 for k in (1, 3, 5)], np.float32))


class Canvas:
    def __init__(self, size_cm, pixels, seed=1, repeat=""):
        self.w, self.h = map(float, size_cm)
        self.pw, self.ph = map(int, pixels)
        self.sx, self.sy = self.pw / self.w, self.ph / self.h  # pixels per centimetre
        self.x = ((np.arange(self.pw) + 0.5) / self.sx).astype(np.float32)
        self.y = ((np.arange(self.ph) + 0.5) / self.sy).astype(np.float32)
        self.X, self.Y = np.meshgrid(self.x, self.y)
        self.repeat = repeat
        self.seed = seed
        self.rng = np.random.default_rng(seed)
        self.fx = np.fft.rfftfreq(self.pw, 1 / self.sx).astype(np.float32)[None, :]
        self.fy = np.fft.fftfreq(self.ph, 1 / self.sy).astype(np.float32)[:, None]

    def zeros(self):
        return np.zeros((self.ph, self.pw), np.float32)

    # ------------------------------------------------ fields

    def noise(self, coarse, fine=0.0, power=1.4, stretch=(1.0, 1.0), turn=0.0):
        """Noise with mean 0 and spread 1 out of waves between `fine` and `coarse` centimetres long. A higher power is smoother.
        stretch (1, 6) draws it out six times along y. It joins itself on all sides."""
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        fx, fy = (self.fx * c + self.fy * s) * stretch[0], (self.fy * c - self.fx * s) * stretch[1]
        f = np.hypot(fx, fy)
        f[0, 0] = 1
        low, high = 1 / coarse, 1 / max(fine, 1e-3)
        amount = np.where(f < low, 0, (f / low) ** -power) * np.exp(-(f / high) ** 4)
        amount += np.where((f < low) & (f > low * 0.45), 0.5, 0)
        amount[0, 0] = 0
        white = np.fft.rfft2(self.rng.standard_normal((self.ph, self.pw)).astype(np.float32))
        out = np.fft.irfft2(white * amount, s=(self.ph, self.pw)).astype(np.float32)
        return (out - out.mean()) / max(out.std(), 1e-9)

    def blur(self, a, sigma, sigma_y=None):
        """Gaussian, sigma in centimetres. What lies outside the picture counts as its edge, or as its other side if it repeats."""
        sigma_y = sigma if sigma_y is None else sigma_y
        px = 0 if self.repeat == "x" else 8 * math.ceil(sigma * self.sx * 3 / 8)
        py = 8 * math.ceil(sigma_y * self.sy * 3 / 8)
        if px or py:
            a = np.pad(a, ((py, py), (px, px)), mode="edge")
        fx, fy = np.fft.rfftfreq(a.shape[1], 1 / self.sx)[None, :], np.fft.fftfreq(a.shape[0], 1 / self.sy)[:, None]
        gauss = np.exp(-2 * math.pi ** 2 * ((fx * sigma) ** 2 + (fy * sigma_y) ** 2)).astype(np.float32)
        out = np.fft.irfft2(np.fft.rfft2(a) * gauss, s=a.shape).astype(np.float32)
        return out[py:out.shape[0] - py, px:out.shape[1] - px]

    def rounded(self, a, size):
        """Rounds the outline of a shape as the skin of a liquid does."""
        return smooth(0.42, 0.58, self.blur(a, size))

    def at(self, a, X, Y, wrap=False):
        """Values of picture `a` at places in centimetres."""
        return sample(a, X * self.sx - 0.5, Y * self.sy - 0.5, wrap or self.repeat == "x", wrap)

    def curl(self, coarse, fine, power=2.2, stretch=(1.0, 1.0)):
        """A swirling flow without sources: two components, spread about 1."""
        n = self.noise(coarse, fine, power, stretch)
        vx, vy = np.gradient(n, axis=0) * self.sy, -np.gradient(n, axis=1) * self.sx
        size = math.sqrt(float((vx ** 2 + vy ** 2).mean()))
        return vx / size, vy / size

    def along(self, a, vx, vy, length, steps=32, fade=True):
        """Smears `a` along a flow, backwards from every place: streaks and wisps."""
        size = np.maximum(np.hypot(vx, vy), 1e-4)
        ux, uy = vx / size, vy / size
        X, Y = self.X.copy(), self.Y.copy()
        out, total, step = np.zeros_like(a), 0.0, length / steps
        for i in range(steps):
            weight = 1 - i / steps if fade else 1.0
            out += weight * self.at(a, X, Y)
            total += weight
            dx, dy = self.at(ux, X, Y), self.at(uy, X, Y)
            X -= dx * step
            Y -= dy * step
        return out / total

    def distance(self, inside, reach=None):
        """Centimetres from every pixel to the nearest one that is set."""
        far = 1e6
        g = np.where(inside, 0.0, far).astype(np.float32)
        step = 1 / self.sy
        for row in range(1, self.ph):
            np.minimum(g[row], g[row - 1] + step, out=g[row])
        for row in range(self.ph - 2, -1, -1):
            np.minimum(g[row], g[row + 1] + step, out=g[row])
        g = g * g
        out = g.copy()
        count = self.pw if reach is None else min(self.pw, int(reach * self.sx) + 1)
        for k in range(1, count):
            add = (k / self.sx) ** 2
            if self.repeat == "x":
                np.minimum(out, np.roll(g, k, axis=1) + add, out=out)
                np.minimum(out, np.roll(g, -k, axis=1) + add, out=out)
                if k > self.pw // 2:
                    break
            else:
                np.minimum(out[:, k:], g[:, :-k] + add, out=out[:, k:])
                np.minimum(out[:, :-k], g[:, k:] + add, out=out[:, :-k])
        return np.sqrt(out)

    def edges(self, left=0.0, right=0.0, top=0.0, bottom=0.0, clear=0.02):
        """1 inside, 0 at the sides: each number is how far the fall reaches in, in centimetres. The outer `clear` of it is 0."""
        out = np.ones((self.ph, self.pw), np.float32)
        for reach, gap in ((left, self.X), (right, self.w - self.X), (top, self.Y), (bottom, self.h - self.Y)):
            if reach > 0:
                out *= smooth(reach * clear + 1.5 / min(self.sx, self.sy), reach, gap)
        return out

    # ------------------------------------------------ drawing

    def pen(self, fine=4):
        return Pen(self, fine)

    def stamp(self, picture, size, place, turn=0.0, flip=False, wrap=False):
        """A square grey picture (0 to 1) laid on the canvas: size in centimetres, its middle at place, turned clockwise."""
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        out = self.zeros()
        height = size * picture.shape[0] / picture.shape[1]
        for shift in ((-self.w, 0, self.w) if self.repeat == "x" else (0,)):
            dx, dy = self.X - place[0] - shift, self.Y - place[1]
            u, v = (dx * c + dy * s) / size + 0.5, (dy * c - dx * s) / height + 0.5
            if flip:
                u = 1 - u
            inside = (u > 0) & (u < 1) & (v > 0) & (v < 1) if not wrap else np.ones_like(u, bool)
            if inside.any():
                values = sample(picture, u * picture.shape[1] - 0.5, v * picture.shape[0] - 0.5, wrap, wrap)
                out = np.maximum(out, np.where(inside, values, 0))
        return out

    def spread(self, picture, size, offset=(0.0, 0.0), turn=0.0, flip=False):
        """A picture that joins itself, laid all over the canvas: size is the width of one repeat in centimetres."""
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        X, Y = self.X + offset[0], self.Y + offset[1]
        u, v = (X * c + Y * s) / size, (Y * c - X * s) / size * picture.shape[1] / picture.shape[0]
        if flip:
            u = -u
        # A picture much finer than the canvas is made smaller first, or it would sparkle.
        shrink = picture.shape[1] / size / min(self.sx, self.sy)
        while shrink >= 1.9 and min(picture.shape[:2]) >= 32:
            h, w = picture.shape[0] // 2 * 2, picture.shape[1] // 2 * 2
            picture = (picture[:h:2, :w:2] + picture[1:h:2, :w:2] + picture[:h:2, 1:w:2] + picture[1:h:2, 1:w:2]) / 4
            shrink /= 2
        return sample(picture, u * picture.shape[1] - 0.5, v * picture.shape[0] - 0.5, True, True)

    def normal(self, height, strength=1.0):
        """Normal map (0 to 1, OpenGL form) of a height in centimetres."""
        if self.repeat == "x":
            dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2 * self.sx
        else:
            dx = np.gradient(height, axis=1) * self.sx
        dy = np.gradient(height, axis=0) * self.sy
        n = np.stack([-dx * strength, dy * strength, np.ones_like(height)], -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        return n * 0.5 + 0.5


def sample(a, u, v, wrap_x=False, wrap_y=False):
    """Bilinear, u and v in pixels."""
    h, w = a.shape[:2]
    u0, v0 = np.floor(u), np.floor(v)
    fu, fv = (u - u0).astype(np.float32), (v - v0).astype(np.float32)
    u0, v0 = u0.astype(np.int64), v0.astype(np.int64)
    u1, v1 = u0 + 1, v0 + 1
    if wrap_x:
        u0, u1 = u0 % w, u1 % w
    else:
        u0, u1 = np.clip(u0, 0, w - 1), np.clip(u1, 0, w - 1)
    if wrap_y:
        v0, v1 = v0 % h, v1 % h
    else:
        v0, v1 = np.clip(v0, 0, h - 1), np.clip(v1, 0, h - 1)
    if a.ndim == 3:
        fu, fv = fu[..., None], fv[..., None]
    return (a[v0, u0] * (1 - fu) + a[v0, u1] * fu) * (1 - fv) + (a[v1, u0] * (1 - fu) + a[v1, u1] * fu) * fv


class Pen:
    """Draws lines and polygons in centimetres, several times finer than the canvas, and returns how much of each pixel they cover."""

    def __init__(self, canvas, fine=4):
        self.canvas, self.fine = canvas, fine
        self.kx, self.ky = canvas.sx * fine, canvas.sy * fine
        self.image = Image.new("L", (canvas.pw * fine, canvas.ph * fine), 0)
        self.draw = ImageDraw.Draw(self.image)

    def _shifts(self):
        return (-self.canvas.w, 0, self.canvas.w) if self.canvas.repeat == "x" else (0,)

    def polygon(self, points, ink=255):
        for shift in self._shifts():
            self.draw.polygon([((x + shift) * self.kx, y * self.ky) for x, y in points], fill=ink)

    def rift(self, rng, points, widths, ink=255):
        """A gap whose two sides are ragged, each in its own way."""
        points = np.asarray(points, float)
        widths = np.broadcast_to(np.asarray(widths, float), (len(points),))
        ahead = np.gradient(points, axis=0)
        ahead /= np.maximum(np.hypot(*ahead.T), 1e-6)[:, None]
        normal = np.stack([-ahead[:, 1], ahead[:, 0]], 1)
        def side():
            loose = np.convolve(np.pad(rng.lognormal(-0.80, 0.75, len(points)), 2, mode="edge"), (0.1, 0.25, 0.3, 0.25, 0.1), "valid")
            return (widths * np.clip(loose, 0.12, 1.4))[:, None]

        one, other = side(), side()
        a, b = points + normal * one, points - normal * other
        for k in range(len(points) - 1):
            self.polygon([a[k], a[k + 1], b[k + 1], b[k]], ink)

    def dot(self, x, y, r, ink=255):
        for shift in self._shifts():
            a, b = (x + shift) * self.kx, y * self.ky
            self.draw.ellipse([a - r * self.kx, b - r * self.ky, a + r * self.kx, b + r * self.ky], fill=ink)

    def line(self, points, widths, ink=255):
        """A line whose width (one number or one per point) changes on the way."""
        points = np.asarray(points, float)
        widths = np.broadcast_to(np.asarray(widths, float), (len(points),))
        for shift in self._shifts():
            for (x0, y0), (x1, y1), w0, w1 in zip(points, points[1:], widths, widths[1:]):
                dx, dy = x1 - x0, y1 - y0
                size = math.hypot(dx, dy) or 1
                nx, ny = -dy / size / 2, dx / size / 2
                corners = [(x0 + nx * w0, y0 + ny * w0), (x1 + nx * w1, y1 + ny * w1), (x1 - nx * w1, y1 - ny * w1), (x0 - nx * w0, y0 - ny * w0)]
                self.draw.polygon([((x + shift) * self.kx, y * self.ky) for x, y in corners], fill=ink)
                if w1 * self.kx > 2.5:
                    self.draw.ellipse([(x1 + shift - w1 / 2) * self.kx, (y1 - w1 / 2) * self.ky, (x1 + shift + w1 / 2) * self.kx, (y1 + w1 / 2) * self.ky], fill=ink)

    def done(self):
        small = self.image.resize((self.canvas.pw, self.canvas.ph), Image.Resampling.BOX)
        return np.asarray(small, np.float32) / 255


# ---------------------------------------------------------------- results


DARKEST = 0.035  # nothing painted is blacker than this, and a mask of 1 has to leave a trace of what is below


def stain(thickness, tint=(0.93, 1.0, 1.1)):
    """What a layer lets through, as the picture and mask the game multiplies: `thickness` 1 leaves about a third. The three numbers say how
    much of red, green and blue it swallows, so thin soot is brownish and thick soot black."""
    through = np.exp(-np.maximum(thickness, 0)[..., None] * np.asarray(tint, np.float32))
    return let_through(DARKEST + (1 - DARKEST) * through)


def let_through(light, present=None):
    """Splits the share of light that comes through (three channels) into a colour and a mask. Where the mark changes gloss or relief but
    not the colour, `present` keeps the mask up: the colour is white there."""
    light = np.clip(light, DARKEST, 1)
    least = light.min(-1)
    mask = (1 - least) / (1 - DARKEST)
    if present is not None:
        mask = np.maximum(mask, np.clip(present, 0, 1))
    seen = np.maximum(mask, 1e-3)[..., None]
    color = 1 - (1 - light) / seen
    # Where next to nothing is seen the colour is that of the thinnest part that can be seen, so that JPEG has nothing to draw there.
    faint = mask < 0.02
    if faint.any() and not faint.all():
        color[faint] = color[(mask >= 0.02) & (mask < 0.08)].mean(0) if ((mask >= 0.02) & (mask < 0.08)).any() else color[~faint].mean(0)
    return np.clip(color, 0, 1), np.where(mask < 0.004, 0, mask)


def over(under, color, mask):
    return under * (1 - mask[..., None]) + color * mask[..., None]


def fractal_line(rng, points, rough=0.18, finest=0.6):
    """Breaks a line of points into ever smaller pieces that jump aside: a crack, a torn edge."""
    points = [np.asarray(p, float) for p in points]
    while True:
        longest = max(np.hypot(*(b - a)) for a, b in zip(points, points[1:]))
        if longest <= finest:
            return np.array(points)
        out = [points[0]]
        for a, b in zip(points, points[1:]):
            size = np.hypot(*(b - a))
            if size > finest:
                along = rng.uniform(0.35, 0.65)
                aside = float(np.clip(rng.standard_t(2.5) * 0.62 * rough, -0.34, 0.34)) * size  # mostly straight, now and then a kink
                normal = np.array([-(b - a)[1], (b - a)[0]]) / size
                out.append(a + (b - a) * along + normal * aside)
            out.append(b)
        points = out


def curve(points, per=8, closed=False):
    """A smooth line through the points (Catmull-Rom)."""
    p = np.asarray(points, float)
    if len(p) < 3 and not closed:
        return p
    p = np.concatenate([p[-1:], p, p[:2]]) if closed else np.concatenate([[2 * p[0] - p[1]], p, [2 * p[-1] - p[-2]]])
    t = np.linspace(0, 1, per, endpoint=False)[:, None]
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    out = np.concatenate(out)
    return out if closed else np.concatenate([out, p[-2:-1]])
