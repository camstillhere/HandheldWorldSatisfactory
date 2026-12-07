"""Draws the inventory icon (a snow globe) as a PNG with no dependencies. Usage: python make_icon.py out.png"""
import math
import struct
import sys
import zlib

SIZE = 256
SS = 2  # supersampling


def clamp(v):
    return 0.0 if v < 0 else 1.0 if v > 1 else v


def mix(a, b, t):
    return tuple(a[i] * (1 - t) + b[i] * t for i in range(3))


def shade_raw(x, y):
    """Colour and alpha at a point in 0..1 icon space, without the outline."""
    cx, cy, r = 0.5, 0.43, 0.36
    dx, dy = x - cx, y - cy
    d = math.hypot(dx, dy)
    # base: gold rim, red body
    if 0.78 <= y <= 0.95:
        half = 0.30 + (y - 0.78) * 0.45
        if abs(x - 0.5) <= half:
            t = (y - 0.78) / 0.17
            if t < 0.22:
                return mix((1.0, 0.82, 0.3), (0.85, 0.6, 0.15), t / 0.22), 1.0
            if t > 0.86:
                return (0.9, 0.7, 0.2), 1.0
            side = abs(x - 0.5) / half
            return mix((0.78, 0.1, 0.1), (0.42, 0.04, 0.05), side ** 2), 1.0
    if d <= r:
        # glass sphere with a wintry night sky and snow
        t = clamp(dy / r * 0.5 + 0.5)
        col = mix((0.12, 0.2, 0.45), (0.55, 0.75, 0.95), t ** 1.6)
        # snow ground
        ground = cy + r * 0.45 + 0.03 * math.sin(x * 14)
        if y > ground:
            col = mix((0.82, 0.88, 0.96), (1.0, 1.0, 1.0), clamp((y - ground) * 6))
        # little tree
        tx = 0.5
        for i in range(3):
            top = 0.30 + i * 0.07
            hw = 0.04 + i * 0.035
            if top <= y <= top + 0.09 and abs(x - tx) <= hw * (y - top) / 0.09:
                col = (0.05, 0.4 + 0.1 * i, 0.15)
        if 0.285 <= y <= 0.31 and abs(x - tx) <= 0.012:
            col = (1.0, 0.85, 0.2)
        # flakes
        for k in range(26):
            fx = (math.sin(k * 12.9898) * 43758.5453) % 1.0
            fy = (math.sin(k * 78.233) * 43758.5453) % 1.0
            px, py = cx + (fx - 0.5) * 1.5 * r, cy + (fy - 0.5) * 1.5 * r
            if math.hypot(px - cx, py - cy) < r * 0.95 and math.hypot(x - px, y - py) < 0.011:
                col = (1.0, 1.0, 1.0)
        # rim light and highlight
        rim = clamp((d / r - 0.82) / 0.18)
        col = mix(col, (0.85, 0.95, 1.0), rim * 0.55)
        hx, hy = cx - 0.13, cy - 0.15
        hl = clamp(1.0 - math.hypot((x - hx) / 0.09, (y - hy) / 0.05))
        col = mix(col, (1.0, 1.0, 1.0), hl * 0.8)
        edge = clamp((r - d) * SIZE * SS * 0.5)
        return col, edge
    return (0, 0, 0), 0.0


OUTLINE = (0.05, 0.09, 0.2)


def shade(x, y):
    col, a = shade_raw(x, y)
    if a > 0.99:
        return col, a
    # dark outline so the icon reads on light inventory backgrounds
    for k in range(12):
        ang = k * math.pi / 6
        _, na = shade_raw(x + math.cos(ang) * 0.014, y + math.sin(ang) * 0.014)
        if na > 0.5:
            return mix(col, OUTLINE, 1.0) if a == 0 else mix(col, OUTLINE, 1.0 - a), 1.0
    return col, a


def render(path):
    rows = []
    for py in range(SIZE):
        row = bytearray([0])
        for px in range(SIZE):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in range(SS):
                for sx in range(SS):
                    col, a = shade((px + (sx + 0.5) / SS) / SIZE, (py + (sy + 0.5) / SS) / SIZE)
                    for i in range(3):
                        acc[i] += col[i] * a
                    acc[3] += a
            n = SS * SS
            a = acc[3] / n
            for i in range(3):
                row.append(int(clamp(acc[i] / acc[3] if acc[3] > 0 else 0) * 255))
            row.append(int(clamp(a) * 255))
        rows.append(bytes(row))
    raw = b"".join(rows)

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)) \
        + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


if __name__ == "__main__":
    render(sys.argv[1])
