import json
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(REPO, "captures", "credits", "text")

with open(os.path.join(HERE, "credits.json")) as file:
    CONFIG = json.load(file)

FPS = CONFIG["fps"]
END = CONFIG["end"]
WIDTH = 1920
HEIGHT = 1080
SUPER = 4
STRIP = 1200
PIXELS_PER_UNIT = WIDTH / (30.0 * 36.0 / 85.0)
HALF_VIEW = HEIGHT / 2 / PIXELS_PER_UNIT
CLEAR = 0.1
SPACING = {"subtitle": 1.9}
FONTS = {"title": "bold", "subtitle": "light", "dim": "light", "thanks": "light"}
GROUPS = {"title": "title", "subtitle": "dim", "dim": "dim"}
SHADOW_BLUR = 4
SHADOW_ALPHA = 0.5
SHADOW_COLOR = (5, 5, 13)

CREAM = (1.0, 0.93, 0.80)
CREAM_DIM = tuple(c * 0.9 for c in (0.80, 0.74, 0.66))
SILVER = np.array([222.0, 230.0, 255.0])
GOLD = np.array([255.0, 212.0, 140.0])
MOON = (236, 240, 255)
SUN = (255, 205, 110)
MOON_GLOW = (190, 205, 255)
SUN_GLOW = (255, 170, 90)
ARC_DOT = (255, 245, 225)


def to_srgb(color):
    return np.array([255 * (12.92 * c if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055) for c in color])


def read_lines():
    lines = []
    for block in CONFIG["blocks"].values():
        for body, z, size, style in block["lines"]:
            lines.append((body, block["start"] + z, size, style))
    return lines


def compute_marks():
    blocks = CONFIG["blocks"]
    tops = {}
    bottoms = {}
    for name, block in blocks.items():
        tops[name] = max(block["start"] + z + 0.75 * size for _, z, size, _ in block["lines"])
        bottoms[name] = min(block["start"] + z - 0.3 * size for _, z, size, _ in block["lines"])
    return {
        "title": 0.0,
        "auroraIn": -bottoms["title"] + HALF_VIEW + CLEAR,
        "auroraOut": -tops["chris"] - HALF_VIEW - CLEAR,
        "chrisIn": -bottoms["aurora"] + HALF_VIEW + CLEAR,
        "chrisOut": -tops["thanks"] - HALF_VIEW - CLEAR,
        "final": 0.22 - blocks["thanks"]["start"],
    }


def glide_slopes(points):
    deltas = [(b[1] - a[1]) / (b[0] - a[0]) for a, b in zip(points, points[1:])]
    slopes = [0.0]
    for left, right in zip(deltas, deltas[1:]):
        slopes.append(0.0 if left * right <= 0 else 2.0 / (1.0 / left + 1.0 / right))
    slopes.append(0.0)
    return slopes


def glide(points, slopes, t):
    for i in range(len(points) - 1):
        (t0, y0), (t1, y1) = points[i], points[i + 1]
        if t <= t1 or i == len(points) - 2:
            h = t1 - t0
            u = min(max((t - t0) / h, 0.0), 1.0)
            return ((2 * u**3 - 3 * u**2 + 1) * y0 + (u**3 - 2 * u**2 + u) * h * slopes[i]
                    + (-2 * u**3 + 3 * u**2) * y1 + (u**3 - u**2) * h * slopes[i + 1])


def draw_line(body, size, style):
    path, index, *variation = CONFIG["font"][FONTS.get(style, "regular")]
    font = ImageFont.truetype(path, round(size * PIXELS_PER_UNIT * SUPER), index=index)
    if variation:
        font.set_variation_by_name(variation[0])
    spacing = SPACING.get(style, 1.0)
    advances = [font.getlength(c) * spacing for c in body]
    width = int(sum(advances) - advances[-1] + font.getlength(body[-1])) + 8 * SUPER
    ascent, descent = font.getmetrics()
    image = Image.new("L", (width, ascent + descent + 8 * SUPER), 0)
    draw = ImageDraw.Draw(image)
    x = 4 * SUPER
    for c, advance in zip(body, advances):
        draw.text((x, 4 * SUPER), c, font=font, fill=255)
        x += advance
    middle = 4 * SUPER + (ascent + descent) / 2
    return np.asarray(image, dtype=np.float32) / 255.0, middle


def paste(canvas, mask, left, top):
    h, w = mask.shape
    y0, y1 = max(top, 0), min(top + h, canvas.shape[0])
    x0, x1 = max(left, 0), min(left + w, canvas.shape[1])
    if y0 >= y1 or x0 >= x1:
        return
    region = canvas[y0:y1, x0:x1]
    np.maximum(region, mask[y0 - top:y1 - top, x0 - left:x1 - left], out=region)


def shrink(canvas):
    h, w = canvas.shape
    return canvas.reshape(h // SUPER, SUPER, w // SUPER, SUPER).mean(axis=(1, 3))


def prepare():
    marks = compute_marks()
    points = [(t, marks[mark]) for t, mark in CONFIG["beats"]]
    lines = []
    for body, z, size, style in read_lines():
        mask, middle = draw_line(body, size, style)
        lines.append((mask, middle, z, size, GROUPS.get(style, "cream")))
    return points, glide_slopes(points), lines


def ease(u):
    u = min(max(u, 0.0), 1.0)
    return u * u * (3 - 2 * u)


def swap_progress(t):
    title = CONFIG["title"]
    return ease((t - title["swapStart"]) / (title["swapEnd"] - title["swapStart"]))


def above_horizon(angle):
    return min(max(math.sin(math.radians(angle)) * 4 + 0.2, 0.0), 1.0)


def draw_shape(image, x, y, radius, paint):
    left, top = int(x - radius), int(y - radius)
    size = int(radius * 2) + 2
    if left + size <= 0 or top + size <= 0 or left >= WIDTH or top >= HEIGHT:
        return
    patch = Image.new("RGBA", (size * SUPER, size * SUPER), (0, 0, 0, 0))
    paint(ImageDraw.Draw(patch), (x - left) * SUPER, (y - top) * SUPER, SUPER)
    image.alpha_composite(patch.resize((size, size), Image.LANCZOS), (max(left, 0), max(top, 0)),
                          (max(-left, 0), max(-top, 0)))


def paint_moon(alpha):
    def paint(draw, x, y, s):
        r = 40 * s
        draw.ellipse([x - r, y - r, x + r, y + r], fill=(*MOON, int(255 * alpha)))
        draw.ellipse([x - 0.55 * r, y - 1.25 * r, x + 1.45 * r, y + 0.75 * r], fill=(0, 0, 0, 0))
    return paint


def paint_sun(alpha, spin):
    def paint(draw, x, y, s):
        r = 34 * s
        color = (*SUN, int(255 * alpha))
        for k in range(10):
            a = math.radians(spin + k * 36)
            ends = [(x + math.cos(a) * d, y + math.sin(a) * d) for d in (r + 14 * s, r + 32 * s)]
            draw.line(ends, fill=color, width=7 * s)
            for ex, ey in ends:
                draw.ellipse([ex - 3.5 * s, ey - 3.5 * s, ex + 3.5 * s, ey + 3.5 * s], fill=color)
        draw.ellipse([x - r, y - r, x + r, y + r], fill=color)
    return paint


def paint_dot(alpha):
    def paint(draw, x, y, s):
        draw.ellipse([x - 2.2 * s, y - 2.2 * s, x + 2.2 * s, y + 2.2 * s], fill=(*ARC_DOT, int(90 * alpha)))
    return paint


def add_glow(image, color, x, y, radius, strength):
    if strength <= 0.01:
        return
    small = Image.new("RGBA", (WIDTH // 4, HEIGHT // 4), (0, 0, 0, 0))
    r = radius / 4
    ImageDraw.Draw(small).ellipse([x / 4 - r, y / 4 - r, x / 4 + r, y / 4 + r], fill=(*color, int(255 * strength)))
    image.alpha_composite(small.filter(ImageFilter.GaussianBlur(r * 0.6)).resize((WIDTH, HEIGHT), Image.BICUBIC))


def draw_sky_clock(image, t, offset):
    title = CONFIG["title"]
    cx = WIDTH / 2
    cy = HEIGHT / 2 - (title["arcCenter"] + offset) * PIXELS_PER_UNIT
    radius = title["arcRadius"] * PIXELS_PER_UNIT
    if cy + 80 < 0:
        return
    p = swap_progress(t)
    def on_arc(angle):
        a = math.radians(angle)
        return cx + radius * math.cos(a), cy - radius * math.sin(a)
    moon_angle = 90 - 110 * p
    sun_angle = 200 - 110 * p
    mx, my = on_arc(moon_angle)
    sx, sy = on_arc(sun_angle)
    add_glow(image, SUN_GLOW, sx, sy, 260, 0.35 * p * above_horizon(sun_angle))
    add_glow(image, MOON_GLOW, mx, my, 140, 0.35 * above_horizon(moon_angle))
    for angle in range(0, 181, 4):
        x, y = on_arc(angle)
        draw_shape(image, x, y, 4, paint_dot(1.0))
    if above_horizon(moon_angle) > 0:
        draw_shape(image, mx, my, 44, paint_moon(above_horizon(moon_angle)))
    if above_horizon(sun_angle) > 0:
        draw_shape(image, sx, sy, 70, paint_sun(above_horizon(sun_angle), t * 20))


def draw_frame(frame, points, slopes, lines):
    t = (frame - 1) / FPS
    p = swap_progress(t)
    colors = {"cream": to_srgb(CREAM), "dim": to_srgb(CREAM_DIM), "title": SILVER * (1 - p) + GOLD * p}
    offset = glide(points, slopes, t)
    canvases = {key: np.zeros((HEIGHT * SUPER, STRIP * SUPER), np.float32) for key in colors}
    for mask, middle, z, size, key in lines:
        center = (HEIGHT / 2 - (z + offset) * PIXELS_PER_UNIT) * SUPER
        if abs(center / SUPER - HEIGHT / 2) > HEIGHT / 2 + size * PIXELS_PER_UNIT * 2:
            continue
        left = (STRIP * SUPER - mask.shape[1]) // 2
        paste(canvases[key], mask, left, round(center - middle))
    alphas = {key: shrink(canvas) for key, canvas in canvases.items()}
    total = sum(alphas.values())
    text_alpha = np.minimum(total, 1.0)
    weighted = sum(colors[key] * alphas[key][..., None] for key in colors)
    text_rgb = np.divide(weighted, total[..., None], out=np.zeros_like(weighted), where=total[..., None] > 0)
    blurred = Image.fromarray((text_alpha * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(SHADOW_BLUR))
    shadow_alpha = np.asarray(blurred, np.float32) / 255.0 * SHADOW_ALPHA
    alpha = text_alpha + shadow_alpha * (1 - text_alpha)
    rgb = text_rgb * text_alpha[..., None] + np.array(SHADOW_COLOR) * (shadow_alpha * (1 - text_alpha))[..., None]
    rgb = np.divide(rgb, alpha[..., None], out=np.zeros_like(rgb), where=alpha[..., None] > 0)
    strip = np.dstack([rgb, alpha * 255]).clip(0, 255).astype(np.uint8)
    image = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    draw_sky_clock(image, t, offset)
    text = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    text.paste(Image.fromarray(strip, "RGBA"), ((WIDTH - STRIP) // 2, 0))
    image.alpha_composite(text)
    return image


def main():
    if os.path.isdir(OUT):
        for name in os.listdir(OUT):
            os.remove(os.path.join(OUT, name))
    os.makedirs(OUT, exist_ok=True)
    points, slopes, lines = prepare()
    for frame in range(1, round(END * FPS) + 2):
        draw_frame(frame, points, slopes, lines).save(os.path.join(OUT, "%04d.png" % frame))


if __name__ == "__main__":
    main()
