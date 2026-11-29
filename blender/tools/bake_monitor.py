import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_FOLDER = os.path.join(os.path.dirname(os.path.dirname(HERE)), "assets", "ui", "monitor")
DEFAULT_NAME = "windmill_hill.png"
FONT = "/System/Library/Fonts/SFNSRounded.ttf"

WIDTH, HEIGHT = 680, 404
SCALE = 2
WINDOW = (28, 36, 624, 352)
CANVAS = (70, 68, 586, 360)
TITLE = "windmill_hill.psd  —  Palette"
STATUS = "100%   1920 × 1080   Layer 1"

DESKTOP_TOP = (233, 200, 170)
DESKTOP_BOTTOM = (196, 150, 140)
MENU = (245, 238, 228)
TEXT = (90, 80, 70)
WINDOW_FILL = (238, 231, 220)
TITLE_BAR = (222, 212, 198)
SHADOW = (150, 110, 100)
LIGHTS = [(230, 110, 95), (240, 190, 90), (140, 190, 120)]
TOOL = (250, 245, 238)
TOOL_ACTIVE = (200, 170, 140)
TOOL_DOT = (140, 110, 95)
SWATCHES = [(200, 80, 70), (232, 150, 90), (240, 200, 100), (150, 190, 110), (90, 150, 120),
            (110, 160, 200), (80, 100, 170), (160, 120, 180), (245, 240, 230), (60, 55, 60)]


def s(*values):
    return [v * SCALE for v in values]


def font(size):
    return ImageFont.truetype(FONT, size * SCALE)


def draw_desktop(draw):
    for y in range(HEIGHT * SCALE):
        t = y / (HEIGHT * SCALE)
        color = tuple(int(a * (1 - t) + b * t) for a, b in zip(DESKTOP_TOP, DESKTOP_BOTTOM))
        draw.line([(0, y), (WIDTH * SCALE, y)], fill=color)
    draw.rectangle(s(0, 0, WIDTH, 22), fill=MENU)
    draw.text(s(10, 4), "  File   Edit   View", font=font(11), fill=TEXT)
    draw.text(s(WIDTH - 70, 4), "10:42 PM", font=font(11), fill=TEXT)


def draw_window(draw):
    x, y, w, h = WINDOW
    draw.rounded_rectangle(s(x + 4, y + 6, x + w + 4, y + h + 6), radius=10 * SCALE, fill=SHADOW)
    draw.rounded_rectangle(s(x, y, x + w, y + h), radius=10 * SCALE, fill=WINDOW_FILL)
    draw.rounded_rectangle(s(x, y, x + w, y + 24), radius=10 * SCALE, fill=TITLE_BAR)
    draw.rectangle(s(x, y + 14, x + w, y + 24), fill=TITLE_BAR)
    for i, color in enumerate(LIGHTS):
        draw.ellipse(s(x + 10 + i * 16, y + 7, x + 20 + i * 16, y + 17), fill=color)
    width = draw.textlength(TITLE, font=font(11))
    draw.text(((x + w / 2) * SCALE - width / 2, (y + 5) * SCALE), TITLE, font=font(11), fill=TEXT)

    for i in range(8):
        top = y + 36 + i * 30
        draw.rounded_rectangle(s(x + 8, top, x + 32, top + 24), radius=5 * SCALE, fill=TOOL_ACTIVE if i == 1 else TOOL)
        draw.ellipse(s(x + 16, top + 8, x + 24, top + 16), fill=TOOL_DOT)

    left = x + w - 58
    for i, color in enumerate(SWATCHES):
        sx = left + (i % 2) * 24
        sy = y + 36 + (i // 2) * 24
        draw.rounded_rectangle(s(sx, sy, sx + 20, sy + 20), radius=4 * SCALE, fill=color)
    draw.text(s(left, y + 164), "Brush 24", font=font(10), fill=TEXT)
    draw.rounded_rectangle(s(left, y + 180, left + 44, y + 186), radius=3 * SCALE, fill=TITLE_BAR)
    draw.ellipse(s(left + 20, y + 177, left + 32, y + 189), fill=TOOL_DOT)
    draw.text(s(x + 42, y + h - 22), STATUS, font=font(10), fill=TEXT)


def paste_canvas(image, draw, capture):
    x0, y0, x1, y1 = CANVAS
    draw.rectangle(s(x0 - 2, y0 - 2, x1 + 2, y1 + 2), fill=TITLE_BAR)
    width, height = (x1 - x0) * SCALE, (y1 - y0) * SCALE
    source = Image.open(capture).convert("RGB")
    scale = max(width / source.width, height / source.height)
    resized = source.resize((round(source.width * scale), round(source.height * scale)), Image.LANCZOS)
    left = (resized.width - width) // 2
    top = (resized.height - height) // 2
    image.paste(resized.crop((left, top, left + width, top + height)), (x0 * SCALE, y0 * SCALE))


def main():
    if len(sys.argv) not in (2, 3):
        print("usage: python3 blender/tools/bake_monitor.py <hill capture png> [output name]")
        sys.exit(1)
    out = os.path.join(OUT_FOLDER, sys.argv[2] if len(sys.argv) == 3 else DEFAULT_NAME)
    image = Image.new("RGB", (WIDTH * SCALE, HEIGHT * SCALE))
    draw = ImageDraw.Draw(image)
    draw_desktop(draw)
    draw_window(draw)
    paste_canvas(image, draw, sys.argv[1])
    image.save(out)
    x0, y0, x1, y1 = CANVAS
    print("monitor ->", out)
    print("canvas uv: %.4f %.4f %.4f %.4f" % (x0 / WIDTH, y0 / HEIGHT, x1 / WIDTH, y1 / HEIGHT))


main()
