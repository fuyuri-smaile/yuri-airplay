"""Draws the setup wizard pictures (installer/*.bmp) from the logo.

Run:  python tools/make_installer_art.py
"""
from pathlib import Path

from PIL import Image, ImageDraw

import make_logo

OUT = Path(__file__).resolve().parent.parent / "installer"


def side_panel(scale):
    """Tall picture on the Welcome / Finished pages (164x314 at 100%)."""
    w, h = 164 * scale, 314 * scale
    img = Image.new("RGB", (w, h))
    px = img.load()
    top, bottom = make_logo.TOP_LEFT, make_logo.BOTTOM_RIGHT
    for y in range(h):
        for x in range(w):
            t = min(1.0, (y / h) * 0.85 + (x / w) * 0.15)
            px[x, y] = tuple(round(a + (b - a) * t) for a, b in zip(top, bottom))

    # soft light circles for depth
    glow = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(glow)
    d.ellipse((-60 * scale, -40 * scale, 150 * scale, 170 * scale), fill=38)
    d.ellipse((70 * scale, 200 * scale, 260 * scale, 390 * scale), fill=22)
    img.paste((255, 255, 255), (0, 0), glow)

    logo = make_logo.draw(96 * scale)
    img.paste(logo, ((w - logo.width) // 2, 92 * scale), logo)
    return img


def small(scale):
    """Corner picture on the inner pages (55x55 at 100%)."""
    size = 55 * scale
    img = Image.new("RGB", (size, size), (255, 255, 255))
    logo = make_logo.draw(size - 4 * scale)
    img.paste(logo, (2 * scale, 2 * scale), logo)
    return img


def main():
    OUT.mkdir(exist_ok=True)
    for scale in (1, 2):
        side_panel(scale).save(OUT / f"wizard-{scale}x.bmp")
        small(scale).save(OUT / f"wizard-small-{scale}x.bmp")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
