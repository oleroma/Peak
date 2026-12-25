"""From light to picture the way Unreal's post process does it: exposure, bloom, vignette, the grade of PeakSky.cpp, the
filmic curve and sRGB. Light is in cd/m2, linear, with the primaries of sRGB."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SRGB_TO_AP1 = np.array([[0.6130973, 0.3395229, 0.0473793], [0.0701942, 0.9163556, 0.0134526], [0.0206156, 0.1095698, 0.8698151]])
AP1_TO_SRGB = np.linalg.inv(SRGB_TO_AP1)
AP1_TO_AP0 = np.array([[0.6954522414, 0.1406786965, 0.1638690622], [0.0447945634, 0.8596711185, 0.0955343182], [-0.0055258826, 0.0040252103, 1.0015006723]])
AP0_TO_AP1 = np.linalg.inv(AP1_TO_AP0)
LUMA = np.array([0.2722287168, 0.6740817658, 0.0536895174])  # of AP1
BLUE = np.array([[0.9404372683, -0.0183068787, 0.0778696104], [0.0083786969, 0.8286599939, 0.1629613092], [0.0005471261, -0.0008833746, 1.0003362486]])
BLUE_AP1 = AP0_TO_AP1 @ BLUE @ AP1_TO_AP0
WIDE_TO_XYZ = np.array([[0.5441691, 0.2395926, 0.1666943], [0.2394656, 0.7021530, 0.0583814], [-0.0023439, 0.0361834, 1.0552183]])
XYZ_TO_AP1 = np.array([[1.6410233797, -0.3248032942, -0.2364246952], [-0.6636628587, 1.6153315917, 0.0167563477], [0.0117218943, -0.0082844420, 0.9883948585]])
EXPAND = XYZ_TO_AP1 @ WIDE_TO_XYZ @ AP1_TO_SRGB
SLOPE, TOE, BLACK, WHITE = 0.88, 0.55, 0.0, 0.04


def turn(colour, matrix):
    return colour @ matrix.T


def smoothstep(low, high, value):
    t = np.clip((value - low) / (high - low), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def tone(ap1, shoulder_height):
    """FilmToneMap in TonemapCommon.ush."""
    ap0 = turn(ap1, AP1_TO_AP0)
    most, least = ap0.max(-1), ap0.min(-1)
    saturation = (np.maximum(most, 1e-10) - np.maximum(least, 1e-10)) / np.maximum(most, 1e-2)
    r, g, b = ap0[..., 0], ap0[..., 1], ap0[..., 2]
    chroma = np.sqrt(np.maximum(b * (b - g) + g * (g - r) + r * (r - b), 0.0))
    yc = (b + g + r + 1.75 * chroma) / 3.0
    x = (saturation - 0.4) / 0.2
    t = np.maximum(1.0 - np.abs(x / 2.0), 0.0)
    s = (1.0 + np.sign(x) * (1.0 - t * t)) / 2.0
    gain, middle = 0.05 * s, 0.08
    glow = np.where(yc <= 2.0 / 3.0 * middle, gain, np.where(yc >= 2.0 * middle, 0.0, gain * (middle / np.maximum(yc, 1e-10) - 0.5)))
    ap0 = ap0 * (1.0 + glow)[..., None]
    r, g, b = ap0[..., 0], ap0[..., 1], ap0[..., 2]
    hue = np.degrees(np.arctan2(np.sqrt(3.0) * (g - b), 2.0 * r - g - b))
    hue = np.where((r == g) & (g == b), 0.0, hue)
    weight = smoothstep(0.0, 1.0, 1.0 - np.abs(2.0 * hue / 135.0)) ** 2
    ap0 = np.stack([r + weight * saturation * (0.03 - r) * (1.0 - 0.82), g, b], -1)
    work = np.maximum(turn(ap0, AP0_TO_AP1), 0.0)
    grey = (work @ LUMA)[..., None]
    work = grey + (work - grey) * 0.96
    toe_scale, shoulder_scale = 1.0 + BLACK - TOE, 1.0 + WHITE - shoulder_height
    bt = (0.18 + BLACK) / toe_scale - 1.0
    toe_match = np.log10(0.18) - 0.5 * np.log((1.0 + bt) / (1.0 - bt)) * (toe_scale / SLOPE)
    straight_match = (1.0 - TOE) / SLOPE - toe_match
    shoulder_match = shoulder_height / SLOPE - straight_match
    log = np.log10(np.maximum(work, 1e-10))
    straight = SLOPE * (log + straight_match)
    toe = -BLACK + 2.0 * toe_scale / (1.0 + np.exp((-2.0 * SLOPE / toe_scale) * (log - toe_match)))
    shoulder = 1.0 + WHITE - 2.0 * shoulder_scale / (1.0 + np.exp((2.0 * SLOPE / shoulder_scale) * (log - shoulder_match)))
    toe = np.where(log < toe_match, toe, straight)
    shoulder = np.where(log > shoulder_match, shoulder, straight)
    t = np.clip((log - toe_match) / (shoulder_match - toe_match), 0.0, 1.0)
    t = 1.0 - t if shoulder_match < toe_match else t
    t = (3.0 - 2.0 * t) * t * t
    shown = toe + (shoulder - toe) * t
    grey = (shown @ LUMA)[..., None]
    return np.maximum(grey + (shown - grey) * 0.93, 0.0)


def grade(ap1, contrast):
    """The numbers of PeakSky.cpp: a little less colour, more contrast, cold shadows, warm lights."""
    luma = (ap1 @ LUMA)[..., None]

    def corrected(gain):
        work = np.maximum(luma + (ap1 - luma) * 0.93, 0.0)
        return (work / 0.18) ** contrast * 0.18 * np.array(gain)
    shadows, lights = 1.0 - smoothstep(0.0, 0.09, luma), smoothstep(0.5, 1.0, luma)
    return corrected((0.93, 1.0, 1.06)) * shadows + corrected((1.0, 1.0, 1.0)) * (1.0 - shadows - lights) + corrected((1.04, 1.0, 0.95)) * lights


def bloom(light, strength):
    """Six soft copies of the picture, from a few pixels to the whole of it wide, as the engine's usual bloom adds them."""
    height, width = light.shape[:2]
    pad = width // 4
    whole = np.pad(light, ((pad, pad), (pad, pad), (0, 0)), mode="edge")
    fy, fx = np.fft.fftfreq(whole.shape[0])[:, None], np.fft.rfftfreq(whole.shape[1])[None]
    response = np.zeros((whole.shape[0], fx.shape[1]))
    for size, share in ((0.3, 0.3465), (1.0, 0.138), (2.0, 0.1176), (10.0, 0.066), (30.0, 0.066), (64.0, 0.061)):
        sigma = width * size * 4.0 * 0.01 * 0.5 * 0.173
        response += share * np.exp(-2.0 * (np.pi * sigma) ** 2 * (fx * fx + fy * fy))
    soft = np.stack([np.fft.irfft2(np.fft.rfft2(whole[..., n]) * response, s=whole.shape[:2]) for n in range(3)], -1)
    return light + strength * np.maximum(soft[pad:-pad, pad:-pad], 0.0)


def exposure(light, darkest, brightest, bias=0.0):
    """The EV that the camera settles on: the engine brings the middle of what it sees to a grey of 18 percent, without the darkest
    and the brightest tenth, and stays between the two limits. What it settles on is then made brighter by the bias."""
    luma = np.sort((np.maximum(light[..., :3], 0.0) @ (0.2126, 0.7152, 0.0722)).ravel())
    middle = np.log2(np.maximum(luma[len(luma) // 10:len(luma) * 9 // 10], 2.0 ** -10)).mean()
    return float(np.clip(middle - np.log2(0.18 * 1.2), darkest, brightest)) - bias


def local_exposure(colour, highlights, shadows):
    """As the engine's local exposure does it: bright and dark parts of the picture, as broad patches, come nearer to its middle grey, and what is finer keeps its contrast."""
    log = np.log2(np.maximum(colour @ (0.2126, 0.7152, 0.0722), 2.0 ** -10))
    height, width = log.shape
    pad = width // 4
    whole = np.pad(log, pad, mode="edge")
    fy, fx = np.fft.fftfreq(whole.shape[0])[:, None], np.fft.rfftfreq(whole.shape[1])[None]

    def soft(values, sigma):
        return np.fft.irfft2(np.fft.rfft2(values) * np.exp(-2.0 * (np.pi * sigma) ** 2 * (fx * fx + fy * fy)), s=whole.shape)
    # A blur that stops at edges: one for each of a few levels of brightness, and between them the one that a point belongs to.
    levels, share, total = np.arange(np.floor(log.min()), np.ceil(log.max()) + 1.0), 0.0, 0.0
    for level in levels:
        near = np.maximum(1.0 - np.abs(whole - level), 0.0)
        own = np.maximum(1.0 - np.abs(log - level), 0.0)
        weight, value = (soft(each, width / 40.0)[pad:-pad, pad:-pad] for each in (near, near * whole))
        share, total = share + own * value / np.maximum(weight, 1e-4), total + own
    base = 0.4 * share / np.maximum(total, 1e-4) + 0.6 * soft(whole, width / 14.0)[pad:-pad, pad:-pad] - np.log2(0.18)
    return colour * np.exp2(base * (np.where(base > 0.0, highlights, shadows) - 1.0))[..., None]


def develop(light, ev=0.0, bloom_strength=0.34, vignette=0.5, graded=True, highlights=1.0, shadows=1.0, shoulder=0.26, contrast=1.05):
    """Numbers from 0 to 1, ready to be saved."""
    colour = np.maximum(light[..., :3], 0.0) / (1.2 * 2.0 ** ev)
    if highlights < 1.0 or shadows < 1.0:
        colour = local_exposure(colour, highlights, shadows)
    if bloom_strength > 0.0:
        colour = bloom(np.minimum(colour, 200.0), bloom_strength)
    height, width = colour.shape[:2]
    if vignette > 0.0:
        ratio = height / width
        x, y = np.meshgrid((np.arange(width) + 0.5) / width * 2.0 - 1.0, (np.arange(height) + 0.5) / height * 2.0 - 1.0)
        scale = np.sqrt(2.0 / (1.0 + ratio * ratio)) * vignette
        colour = colour * (1.0 / (1.0 + (x * scale) ** 2 + (y * ratio * scale) ** 2) ** 2)[..., None]
    ap1 = turn(colour, SRGB_TO_AP1)
    luma = np.maximum(ap1 @ LUMA, 1e-10)
    distance = (((ap1 / luma[..., None]) - 1.0) ** 2).sum(-1)
    amount = (1.0 - np.exp2(-4.0 * distance)) * (1.0 - np.exp2(-4.0 * luma * luma))
    ap1 = ap1 + (turn(ap1, EXPAND) - ap1) * amount[..., None]
    if graded:
        ap1 = grade(ap1, contrast)
    ap1 = ap1 + (turn(ap1, BLUE_AP1) - ap1) * 0.6
    ap1 = tone(ap1, shoulder)
    ap1 = ap1 + (turn(ap1, np.linalg.inv(BLUE_AP1)) - ap1) * 0.6
    shown = np.clip(turn(ap1, AP1_TO_SRGB), 0.0, 1.0)
    return np.where(shown <= 0.0031308, shown * 12.92, 1.055 * shown ** (1.0 / 2.4) - 0.055)


def save(shown, path):
    Image.fromarray((np.clip(shown, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)).save(path)


def beside(game, preview, path):
    """The game's own picture on the left, ours on the right, with their names."""
    pair = [Image.open(game).convert("RGB"), Image.open(preview).convert("RGB")]
    pair[0] = pair[0].resize(pair[1].size, Image.LANCZOS)
    width, height = pair[1].size
    sheet = Image.new("RGB", (width * 2 + 8, height + height // 14), (14, 14, 14))
    pen, font = ImageDraw.Draw(sheet), ImageFont.load_default(height // 24)
    for number, (picture, words) in enumerate(zip(pair, ("game today", "preview, bounced light"))):
        sheet.paste(picture, (number * (width + 8), height // 14))
        pen.text((number * (width + 8) + height // 40, height // 80), words, font=font, fill=(235, 235, 235))
    sheet.save(path, quality=92)
