#!/usr/bin/env python3
# Copyright 2026, Andrea Bernardi.
# Copyright 2026, SkeiWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
"""Generates the SkeiWallet application icon: a wallet with a coin
stamped with a leaf.

The icon is described here as shapes (paths, styles) and encoded as HVIF,
Haiku's vector icon format, into src/haiku/Icon.rdef. A PNG preview is
rendered as well, from the same shapes, to check the drawing without Haiku.

Usage: make_icon.py OUTPUT.rdef [PREVIEW.png]
"""
import math
import struct
import sys

# --- drawing -------------------------------------------------------------

KAPPA = 0.5523  # control distance of a cubic Bezier quarter circle


def point(x, y):
    # a corner: both control points on the point itself
    return (x, y, x, y, x, y)


def ellipse(cx, cy, rx, ry):
    kx, ky = KAPPA * rx, KAPPA * ry
    return [
        (cx, cy - ry, cx - kx, cy - ry, cx + kx, cy - ry),
        (cx + rx, cy, cx + rx, cy - ky, cx + rx, cy + ky),
        (cx, cy + ry, cx + kx, cy + ry, cx - kx, cy + ry),
        (cx - rx, cy, cx - rx, cy + ky, cx - rx, cy - ky),
    ]


def rounded_rect(left, top, right, bottom, r):
    k = KAPPA * r
    return [
        (left + r, top, left + r - k, top, left + r, top),
        (right - r, top, right - r, top, right - r + k, top),
        (right, top + r, right, top + r - k, right, top + r),
        (right, bottom - r, right, bottom - r, right, bottom - r + k),
        (right - r, bottom, right - r + k, bottom, right - r, bottom),
        (left + r, bottom, left + r, bottom, left + r - k, bottom),
        (left, bottom - r, left, bottom - r + k, left, bottom - r),
        (left, top + r, left, top + r, left, top + r - k),
    ]


def leaf(base, tip, width):
    # a pointed leaf from base to tip, bulging width on either side
    bx, by = base
    tx, ty = tip
    length = math.hypot(tx - bx, ty - by)
    dx, dy = (tx - bx) / length, (ty - by) / length
    nx, ny = -dy * width, dx * width
    third = length / 3.0
    return [
        (tx, ty, tx - dx * third + nx, ty - dy * third + ny,
            tx - dx * third - nx, ty - dy * third - ny),
        (bx, by, bx + dx * third - nx, by + dy * third - ny,
            bx + dx * third + nx, by + dy * third + ny),
    ]


def strip(start, end, width):
    # a straight band from start to end, width wide
    sx, sy = start
    ex, ey = end
    length = math.hypot(ex - sx, ey - sy)
    nx, ny = -(ey - sy) / length * width / 2, (ex - sx) / length * width / 2
    return [point(sx + nx, sy + ny), point(ex + nx, ey + ny),
            point(ex - nx, ey - ny), point(sx - nx, sy - ny)]


def solid(r, g, b, a=255):
    return ("solid", (r, g, b, a))


def vertical(top, bottom, stops):
    # linear gradient from y = top to y = bottom; stops: (offset 0-255, RGBA)
    return ("linear", top, bottom, stops)


NAVY_DARK = (11, 31, 61, 255)
GOLD_DARK = (122, 78, 0, 255)

COIN_X, COIN_Y = 33.0, 15.0

STYLES = [
    solid(0, 0, 0, 70),                                          # 0 shadow
    solid(*NAVY_DARK),                                           # 1 outline
    vertical(24, 61, [(0, (112, 166, 232, 255)),
                      (255, (34, 82, 152, 255))]),               # 2 body
    solid(200, 225, 255, 170),                                   # 3 highlight
    vertical(34, 52, [(0, (82, 132, 202, 255)),
                      (255, (26, 66, 128, 255))]),               # 4 strap
    solid(*GOLD_DARK),                                           # 5 gold edge
    vertical(1, 29, [(0, (255, 236, 150, 255)),
                     (255, (214, 150, 30, 255))]),               # 6 coin
    vertical(6, 26, [(0, (224, 162, 40, 255)),
                     (255, (255, 226, 120, 255))]),              # 7 coin face
    vertical(38, 48, [(0, (255, 230, 130, 255)),
                      (255, (200, 140, 20, 255))]),              # 8 button
]

PATHS = [
    ellipse(32, 61, 30, 2.8),                                    # 0
    ellipse(COIN_X, COIN_Y, 14.5, 14.5),                         # 1
    ellipse(COIN_X, COIN_Y, 13, 13),                             # 2
    ellipse(COIN_X, COIN_Y, 10.5, 10.5),                         # 3
    leaf((COIN_X - 5.0, COIN_Y + 5.0), (COIN_X + 6.0, COIN_Y - 6.0),
        5.4),                                                    # 4
    strip((COIN_X - 4.2, COIN_Y + 4.2), (COIN_X + 3.8, COIN_Y - 3.8),
        0.8),                                                    # 5
    strip((COIN_X - 7.6, COIN_Y + 7.6), (COIN_X - 4.4, COIN_Y + 4.4),
        1.3),                                                    # 6
    rounded_rect(1, 22, 63, 61, 7),                              # 7
    rounded_rect(2.5, 23.5, 61.5, 59.5, 5.5),                    # 8
    rounded_rect(6.5, 25.8, 57.5, 27.6, 0.9),                    # 9
    rounded_rect(34, 33, 63, 52, 5),                             # 10
    rounded_rect(35.5, 34.5, 61.5, 50.5, 3.6),                   # 11
    ellipse(51, 42.5, 4.2, 4.2),                                 # 12
    ellipse(51, 42.5, 2.9, 2.9),                                 # 13
]

# (style, [paths]) drawn in order
SHAPES = [
    (0, [0]),          # shadow
    (5, [1]),          # coin edge
    (6, [2]),          # coin
    (7, [3]),          # coin face, embossed
    (5, [4, 6]),       # leaf and stalk
    (7, [5]),          # leaf vein
    (1, [7]),          # wallet outline
    (2, [8]),          # wallet body
    (3, [9]),          # top highlight
    (1, [10]),         # strap outline
    (4, [11]),         # strap
    (5, [12]),         # button edge
    (8, [13]),         # button
]

# --- HVIF encoding -------------------------------------------------------
# See src/libs/icon/flat_icon/ in the Haiku sources.

STYLE_TYPE_SOLID_COLOR = 1
STYLE_TYPE_GRADIENT = 2
GRADIENT_TYPE_LINEAR = 0
GRADIENT_FLAG_TRANSFORM = 1 << 1
PATH_FLAG_CLOSED = 1 << 1
SHAPE_TYPE_PATH_SOURCE = 10


def coord(value):
    if value == int(value) and -32 <= value <= 95:
        return bytes([int(value) + 32])
    encoded = int(round((value + 128.0) * 102.0))
    return bytes([0x80 | (encoded >> 8), encoded & 0xff])


def float24(value):
    if value == 0.0:
        return b"\0\0\0"
    bits = struct.unpack("<I", struct.pack("<f", value))[0]
    sign = bits >> 31
    exponent = ((bits >> 23) & 0xff) - 127
    mantissa = bits & 0x7fffff
    if not -32 <= exponent < 32:
        raise ValueError("float24 out of range: %r" % value)
    packed = (sign << 23) | ((exponent + 32) << 17) | (mantissa >> 6)
    return bytes([packed >> 16, (packed >> 8) & 0xff, packed & 0xff])


def encode_style(style):
    if style[0] == "solid":
        return bytes([STYLE_TYPE_SOLID_COLOR]) + bytes(style[1])
    _, top, bottom, stops = style
    # Gradient space runs from -64 to 64 along x; map it onto the
    # vertical axis: y = shy * gx + ty. The x axis gets any non-zero scale.
    shy = (bottom - top) / 128.0
    matrix = [0.0, shy, -shy, 0.0, 32.0, (top + bottom) / 2.0]
    data = bytes([STYLE_TYPE_GRADIENT, GRADIENT_TYPE_LINEAR,
                  GRADIENT_FLAG_TRANSFORM, len(stops)])
    data += b"".join(float24(v) for v in matrix)
    for offset, color in stops:
        data += bytes([offset]) + bytes(color)
    return data


def encode_path(points):
    data = bytes([PATH_FLAG_CLOSED, len(points)])
    for p in points:
        data += b"".join(coord(v) for v in p)
    return data


def encode_shape(style, paths):
    return (bytes([SHAPE_TYPE_PATH_SOURCE, style, len(paths)])
            + bytes(paths) + bytes([0]))


def encode_icon():
    data = b"ncif"
    data += bytes([len(STYLES)]) + b"".join(encode_style(s) for s in STYLES)
    data += bytes([len(PATHS)]) + b"".join(encode_path(p) for p in PATHS)
    data += bytes([len(SHAPES)]) + b"".join(
        encode_shape(s, p) for s, p in SHAPES)
    return data


def write_rdef(path, data):
    hexdata = data.hex().upper()
    lines = [hexdata[i:i + 64] for i in range(0, len(hexdata), 64)]
    with open(path, "w") as f:
        f.write("/*\n"
                " * Copyright 2026, Andrea Bernardi.\n"
                " * Copyright 2026, SkeiWallet contributors. "
                "All rights reserved.\n"
                " * Distributed under the terms of the MIT License.\n"
                " *\n"
                " * Generated by artwork/make_icon.py: edit that, not this.\n"
                " */\n\n"
                "resource vector_icon array {\n")
        for line in lines:
            f.write('\t$"%s"\n' % line)
        f.write("};\n")


# --- preview -------------------------------------------------------------

def flatten(points, steps=16):
    out = []
    n = len(points)
    for i in range(n):
        x0, y0, _, _, ox, oy = points[i]
        x1, y1, ix, iy, _, _ = points[(i + 1) % n]
        for s in range(steps):
            t = s / steps
            u = 1 - t
            out.append((u ** 3 * x0 + 3 * u * u * t * ox + 3 * u * t * t * ix
                        + t ** 3 * x1,
                        u ** 3 * y0 + 3 * u * u * t * oy + 3 * u * t * t * iy
                        + t ** 3 * y1))
    return out


def render_preview(path, size=256):
    from PIL import Image, ImageDraw
    scale = size / 64.0
    image = Image.new("RGBA", (size, size), (219, 219, 219, 255))
    for style_index, path_indexes in SHAPES:
        style = STYLES[style_index]
        mask = Image.new("L", (size, size), 0)
        draw = ImageDraw.Draw(mask)
        for p in path_indexes:
            draw.polygon([(x * scale, y * scale) for x, y in flatten(PATHS[p])],
                         fill=255)
        if style[0] == "solid":
            fill = Image.new("RGBA", (size, size), style[1])
        else:
            _, top, bottom, stops = style
            fill = Image.new("RGBA", (size, size))
            pixels = fill.load()
            for y in range(size):
                t = min(1.0, max(0.0, (y / scale - top) / (bottom - top)))
                (o0, c0), (o1, c1) = stops[0], stops[-1]
                color = tuple(int(c0[k] + (c1[k] - c0[k]) * t) for k in range(4))
                for x in range(size):
                    pixels[x, y] = color
        alpha = fill.split()[3]
        mask = Image.composite(alpha, Image.new("L", (size, size), 0), mask)
        fill.putalpha(mask)
        image = Image.alpha_composite(image, fill)
    image.save(path)


if __name__ == "__main__":
    write_rdef(sys.argv[1], encode_icon())
    if len(sys.argv) > 2:
        render_preview(sys.argv[2])
