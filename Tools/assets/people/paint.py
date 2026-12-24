"""Pictures for the skin of a mesh, made of arrays: float, first row at the top, colours linear unless a name says otherwise."""
import numpy as np
from PIL import Image
from scipy import ndimage

Image.MAX_IMAGE_PIXELS = None


def to_linear(c):
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


def to_srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)


def load(path, size=None, linear=False, mode="RGB"):
    image = Image.open(path).convert(mode)
    if size:
        image = image.resize((size, size) if np.isscalar(size) else size, Image.LANCZOS)
    a = np.asarray(image, np.float32) / 255
    return a if linear else to_linear(a).astype(np.float32)


def save(path, a, srgb=False, quality=93):
    path.parent.mkdir(parents=True, exist_ok=True)
    a = to_srgb(a) if srgb else np.clip(a, 0, 1)
    image = Image.fromarray((a * 255 + .5).astype(np.uint8))
    image.save(path, quality=quality, subsampling=0) if path.suffix == ".jpg" else image.save(path)


def luminance(c):
    return c @ np.array([.2126, .7152, .0722], np.float32)


def tile(image, size, step):
    """A picture repeated over the whole of size (width, height). step is how many texels one repeat takes."""
    step = max(int(round(step)), 4)
    small = np.stack([np.asarray(Image.fromarray(image[..., k]).resize((step, step), Image.LANCZOS)) for k in range(image.shape[2])], -1)
    return np.tile(small, (-(-size[1] // step), -(-size[0] // step), 1))[:size[1], :size[0]]


def raster(uv, tris, values, size):
    """Fills each triangle of the texture with what its corners say. uv is per corner index, v upwards. Returns map and mask."""
    size = np.array([size, size] if np.isscalar(size) else size)
    out = np.zeros((size[1], size[0], values.shape[1]), np.float32)
    mask = np.zeros((size[1], size[0]), bool)
    p = np.stack([uv[:, 0] * size[0] - .5, (1 - uv[:, 1]) * size[1] - .5], 1)
    for t in tris:
        a, b, c = p[t]
        lo = np.maximum(np.floor(np.min([a, b, c], 0)).astype(int), 0)
        hi = np.minimum(np.ceil(np.max([a, b, c], 0)).astype(int) + 1, size)
        if (hi <= lo).any():
            continue
        x, y = np.meshgrid(np.arange(lo[0], hi[0]), np.arange(lo[1], hi[1]))
        area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(area) < 1e-9:
            continue
        w1 = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / area
        w2 = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / area
        w0 = 1 - w1 - w2
        inside = (w0 >= -.02) & (w1 >= -.02) & (w2 >= -.02)
        if inside.any():
            v = w0[inside, None] * values[t[0]] + w1[inside, None] * values[t[1]] + w2[inside, None] * values[t[2]]
            out[y[inside], x[inside]] = v
            mask[y[inside], x[inside]] = True
    return out, mask


def spread(image, mask):
    """Carries the colours at the edge of each island outwards, so that small versions of the picture show no seams."""
    index = ndimage.distance_transform_edt(~mask, return_distances=False, return_indices=True)
    return image[index[0], index[1]]


def noise(p, scale, seed=0):
    """Smooth noise in space, 0 to 1. scale is the size of a blotch in the units of p."""
    lattice = np.random.default_rng(seed).random((64, 64, 64), np.float32)
    q = (p.reshape(-1, 3) / scale).T
    return ndimage.map_coordinates(lattice, q, order=1, mode="grid-wrap").reshape(p.shape[:-1])


def clouds(p, scale, seed=0, octaves=4):
    total, out = 0.0, 0.0
    for i in range(octaves):
        out = out + noise(p, scale / 2 ** i, seed + i) * .5 ** i
        total += .5 ** i
    return out / total


def normal_from(height, texels_per_cm):
    """height in cm. OpenGL form: green is up."""
    dy, dx = np.gradient(height)
    n = np.stack([-dx * texels_per_cm, dy * texels_per_cm, np.ones_like(dx)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def blend_normals(a, b, amount=1.0):
    """Both as vectors, z outwards: adds the slopes of b to a."""
    slope = b[..., :2] * amount
    n = np.stack([a[..., 0] + slope[..., 0], a[..., 1] + slope[..., 1], a[..., 2] * b[..., 2]], -1)
    return n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)


def unpack(image):
    n = image[..., :3] * 2 - 1
    return n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)


def pack(n):
    return n * .5 + .5


def sample(image, uv):
    """Reads a picture at uv, v upwards, smoothly."""
    h, w = image.shape[:2]
    at = [(1 - uv[..., 1]) * h - .5, uv[..., 0] * w - .5]
    return np.stack([ndimage.map_coordinates(image[..., k], at, order=1, mode="nearest") for k in range(image.shape[2])], -1)
