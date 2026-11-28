"""Generates standalone/src/app.ico (an AirPlay-style glyph on a blue tile).

Pure standard library: shapes are rasterised with supersampling and stored
as PNG images inside the .ico container. Run: python make-icon.py
"""

import os
import struct
import zlib

SIZES = [16, 24, 32, 48, 64, 128, 256]
OUT = os.path.join(os.path.dirname(__file__), "..", "src", "app.ico")

TOP = (0x4D, 0xA3, 0xFF)
BOTTOM = (0x1F, 0x5F, 0xD6)


def rounded_rect(x, y, x0, y0, x1, y1, r):
    """True when (x, y) is inside the rounded rectangle."""
    cx = min(max(x, x0 + r), x1 - r)
    cy = min(max(y, y0 + r), y1 - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r and x0 <= x <= x1 and y0 <= y <= y1


def in_triangle(x, y):
    # apex at top centre, flat base at the bottom
    apex_y, base_y, half = 0.53, 0.80, 0.19
    if not apex_y <= y <= base_y:
        return False
    t = (y - apex_y) / (base_y - apex_y)
    return abs(x - 0.5) <= half * t


def glyph(x, y):
    """Coverage of the white AirPlay glyph (screen outline + triangle)."""
    if in_triangle(x, y):
        return True
    stroke = 0.065
    outer = rounded_rect(x, y, 0.20, 0.22, 0.80, 0.66, 0.07)
    inner = rounded_rect(x, y, 0.20 + stroke, 0.22 + stroke,
                         0.80 - stroke, 0.66 - stroke, 0.03)
    if outer and not inner:
        # gap in the bottom edge where the triangle enters the screen
        return not (abs(x - 0.5) < 0.23 and y > 0.5)
    return False


def render(size):
    ss = 4 if size > 32 else 6
    rows = []
    for py in range(size):
        row = bytearray([0])  # PNG filter: none
        for px in range(size):
            tile = white = 0
            for sy in range(ss):
                for sx in range(ss):
                    x = (px + (sx + 0.5) / ss) / size
                    y = (py + (sy + 0.5) / ss) / size
                    if rounded_rect(x, y, 0.02, 0.02, 0.98, 0.98, 0.22):
                        tile += 1
                        if glyph(x, y):
                            white += 1
            n = ss * ss
            a = tile / n
            w = white / tile if tile else 0
            t = py / max(size - 1, 1)
            bg = [TOP[i] + (BOTTOM[i] - TOP[i]) * t for i in range(3)]
            rgb = [round(bg[i] * (1 - w) + 255 * w) for i in range(3)]
            row += bytes(rgb + [round(a * 255)])
        rows.append(bytes(row))
    return png(size, b"".join(rows))


def png(size, raw):
    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    images = [render(s) for s in SIZES]
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = b""
    for size, data in zip(SIZES, images):
        dim = 0 if size >= 256 else size
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    with open(OUT, "wb") as f:
        f.write(header + entries + b"".join(images))
    print("wrote", os.path.abspath(OUT))


if __name__ == "__main__":
    main()
