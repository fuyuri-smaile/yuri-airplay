"""Draws the Yuri AirPlay logo and writes src/app.ico + assets/logo-*.png.

Concept: a PC monitor receiving a wireless signal - waves rise from a dot
at the bottom of the screen - on a teal -> blue tile.
Run:  python tools/make_logo.py
"""
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
SS = 4  # supersampling factor

TOP_LEFT = (45, 212, 191)  # teal
BOTTOM_RIGHT = (37, 99, 235)  # blue
WHITE = (255, 255, 255, 255)


def gradient(size):
    """Diagonal two-stop gradient."""
    small = Image.new("RGB", (64, 64))
    px = small.load()
    for y in range(64):
        for x in range(64):
            t = (x + y) / 126
            px[x, y] = tuple(round(a + (b - a) * t) for a, b in zip(TOP_LEFT, BOTTOM_RIGHT))
    return small.resize((size, size), Image.BICUBIC)


def draw(size):
    """Render one icon size. Small sizes get a simplified drawing."""
    S = size * SS
    u = S / 100  # design on a 100x100 grid
    simple = size <= 24

    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

    # tile with rounded corners
    mask = Image.new("L", (S, S), 0)
    inset = 0 if simple else 4 * u
    ImageDraw.Draw(mask).rounded_rectangle(
        (inset, inset, S - inset, S - inset), radius=22 * u, fill=255)
    img.paste(gradient(S), (0, 0), mask)

    d = ImageDraw.Draw(img)

    # monitor bezel
    stroke = (9 if simple else 7) * u
    if simple:
        box = (16 * u, 20 * u, 84 * u, 72 * u)
    else:
        box = (20 * u, 22 * u, 80 * u, 66 * u)
    d.rounded_rectangle(box, radius=8 * u, outline=WHITE, width=round(stroke))

    # stand
    if not simple:
        d.rounded_rectangle((44 * u, 66 * u, 56 * u, 76 * u), radius=1 * u, fill=WHITE)
        d.rounded_rectangle((33 * u, 74 * u, 67 * u, 80.5 * u), radius=3.25 * u, fill=WHITE)

    # signal: a dot plus arcs rising from the bottom edge of the screen
    cx = (box[0] + box[2]) / 2
    cy = box[3] - stroke * 1.6
    dot = (5.5 if simple else 4.2) * u
    d.ellipse((cx - dot, cy - dot, cx + dot, cy + dot), fill=WHITE)
    radii = [20] if simple else [12, 21]
    arc_w = round((8 if simple else 5) * u)
    for r in radii:
        r *= u
        d.arc((cx - r, cy - r, cx + r, cy + r), start=215, end=325,
              fill=WHITE, width=arc_w)

    return img.resize((size, size), Image.LANCZOS)


def main():
    sizes = [16, 24, 32, 48, 64, 128, 256]
    frames = [draw(s) for s in sizes]
    ico = ROOT / "src" / "app.ico"
    frames[-1].save(ico, format="ICO", sizes=[(s, s) for s in sizes],
                    append_images=frames[:-1])

    assets = ROOT / "assets"
    assets.mkdir(exist_ok=True)
    draw(1024).save(assets / "logo-1024.png")
    draw(256).save(assets / "logo-256.png")

    # preview sheet of every size on light and dark backgrounds
    w = sum(sizes) + 20 * (len(sizes) + 1)
    sheet = Image.new("RGBA", (w, 2 * (256 + 40)), (245, 245, 247, 255))
    sheet.paste((32, 32, 36, 255), (0, 296, w, 592))
    x = 20
    for s, f in zip(sizes, frames):
        for row in (0, 296):
            sheet.alpha_composite(f, (x, row + 20 + (256 - s)))
        x += s + 20
    sheet.save(assets / "logo-preview.png")
    print("wrote", ico, "and", assets)


if __name__ == "__main__":
    main()
