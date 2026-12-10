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
import sys

from hvif import (ellipse, encode_icon, leaf, rounded_rect, solid, strip,
    vertical, write_rdef)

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
    write_rdef(sys.argv[1], "make_icon.py", [("resource vector_icon",
        encode_icon(STYLES, PATHS, SHAPES))])
    if len(sys.argv) > 2:
        render_preview(sys.argv[2])
