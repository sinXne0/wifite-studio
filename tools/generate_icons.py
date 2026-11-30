#!/usr/bin/env python3
"""Generate the original Wifite Studio icon set and Store launcher icon.

The generated PNGs are committed so builds do not need Pillow. Run this script
only when the artwork itself changes.
"""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
ICON_DIR = ROOT / "assets" / "images"
PACKAGE_DIR = ROOT / "packaging"

MINT = (99, 226, 183, 255)
GREEN = (24, 160, 88, 255)
BLUE = (112, 192, 232, 255)
AMBER = (242, 201, 125, 255)
RED = (232, 128, 128, 255)
LIGHT = (230, 230, 230, 255)
DARK = (16, 16, 20, 255)


def canvas(size: int = 32) -> tuple[Image.Image, ImageDraw.ImageDraw]:
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    return image, ImageDraw.Draw(image)


def save_icon(name: str, image: Image.Image) -> None:
    ICON_DIR.mkdir(parents=True, exist_ok=True)
    image.save(ICON_DIR / name)


def shield() -> Image.Image:
    image, draw = canvas()
    draw.polygon([(16, 2), (28, 7), (27, 19), (22, 27), (16, 30), (10, 27), (5, 19), (4, 7)], fill=MINT)
    draw.line([(10, 16), (14, 20), (22, 11)], fill=DARK, width=3, joint="curve")
    return image


def radar() -> Image.Image:
    image, draw = canvas()
    draw.ellipse((4, 4, 27, 27), outline=MINT, width=2)
    draw.ellipse((9, 9, 22, 22), outline=MINT, width=2)
    draw.line([(16, 16), (26, 6)], fill=GREEN, width=3)
    draw.ellipse((13, 13, 19, 19), fill=AMBER)
    return image


def target() -> Image.Image:
    image, draw = canvas()
    draw.ellipse((5, 5, 26, 26), outline=MINT, width=2)
    draw.ellipse((10, 10, 21, 21), outline=BLUE, width=2)
    draw.ellipse((14, 14, 18, 18), fill=AMBER)
    draw.line([(16, 1), (16, 7)], fill=MINT, width=2)
    draw.line([(16, 25), (16, 31)], fill=MINT, width=2)
    draw.line([(1, 16), (7, 16)], fill=MINT, width=2)
    draw.line([(25, 16), (31, 16)], fill=MINT, width=2)
    return image


def play() -> Image.Image:
    image, draw = canvas()
    draw.polygon([(9, 5), (27, 16), (9, 27)], fill=GREEN)
    return image


def stop() -> Image.Image:
    image, draw = canvas()
    draw.rounded_rectangle((7, 7, 25, 25), radius=3, fill=RED)
    return image


def folder() -> Image.Image:
    image, draw = canvas()
    draw.polygon([(3, 8), (13, 8), (16, 11), (29, 11), (29, 26), (3, 26)], fill=AMBER)
    draw.polygon([(3, 8), (13, 8), (16, 11), (3, 11)], fill=BLUE)
    return image


def wifi() -> Image.Image:
    image, draw = canvas()
    draw.arc((3, 6, 29, 27), 205, 335, fill=MINT, width=3)
    draw.arc((8, 12, 24, 26), 205, 335, fill=BLUE, width=3)
    draw.ellipse((14, 23, 18, 27), fill=MINT)
    return image


def gear() -> Image.Image:
    image, draw = canvas()
    draw.ellipse((8, 8, 24, 24), fill=MINT)
    for angle in range(0, 360, 45):
        import math

        radius = 14
        x1 = 16 + radius * math.cos(math.radians(angle))
        y1 = 16 + radius * math.sin(math.radians(angle))
        x2 = 16 + (radius + 4) * math.cos(math.radians(angle))
        y2 = 16 + (radius + 4) * math.sin(math.radians(angle))
        draw.line([(x1, y1), (x2, y2)], fill=MINT, width=3)
    draw.ellipse((13, 13, 19, 19), fill=DARK)
    return image


def bolt() -> Image.Image:
    image, draw = canvas()
    draw.polygon([(19, 2), (8, 18), (15, 18), (12, 30), (25, 13), (18, 13)], fill=AMBER)
    return image


def check() -> Image.Image:
    image, draw = canvas()
    draw.ellipse((3, 3, 29, 29), outline=GREEN, width=3)
    draw.line([(9, 17), (14, 22), (23, 11)], fill=GREEN, width=3, joint="curve")
    return image


def launcher_icon() -> Image.Image:
    size = 256
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle((4, 4, 251, 251), radius=48, fill=DARK)
    draw.rounded_rectangle((4, 4, 251, 251), radius=48, outline=GREEN, width=5)

    # Radio waves sweeping out of a central point.
    for inset, color, width in ((40, MINT, 13), (66, BLUE, 11), (92, GREEN, 9)):
        draw.arc((inset, inset + 26, size - inset, size - inset + 26),
                 204, 336, fill=color, width=width)
    draw.ellipse((113, 150, 143, 180), fill=AMBER)
    draw.line([(128, 176), (128, 203)], fill=AMBER, width=11)

    # Small packet/waveform motif across the lower third.
    draw.line([(30, 211), (54, 211), (65, 193), (78, 225), (92, 205), (108, 211),
               (128, 211), (148, 211), (160, 195), (174, 225), (188, 207), (226, 207)],
              fill=MINT, width=6, joint="curve")

    font_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
    try:
        font = ImageFont.truetype(font_path, 42)
        draw.text((128, 63), "W2", font=font, fill=LIGHT, anchor="mm")
    except OSError:
        pass
    return image


def main() -> None:
    for name, maker in {
        "shield.png": shield,
        "radar.png": radar,
        "target.png": target,
        "play.png": play,
        "stop.png": stop,
        "folder.png": folder,
        "wifi.png": wifi,
        "gear.png": gear,
        "bolt.png": bolt,
        "check.png": check,
    }.items():
        save_icon(name, maker())

    PACKAGE_DIR.mkdir(parents=True, exist_ok=True)
    launcher_icon().save(PACKAGE_DIR / "icon.png")
    print("generated icons in", ICON_DIR, "and", PACKAGE_DIR / "icon.png")


if __name__ == "__main__":
    main()
