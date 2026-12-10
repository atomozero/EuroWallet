#!/usr/bin/env python3
# Copyright 2026, Andrea Bernardi.
# Copyright 2026, SkeiWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
"""Generates the icons of the main window's buttons into
src/haiku/ButtonIcons.rdef, as HVIF vector icons named after the buttons.

They are drawn for 16 pixels, where one pixel is 4 units: one line
weight, edges on whole pixels, one color. To look at them without Haiku,
build Haiku's src/tools/hvif2png for the host and render each resource.

Usage: make_button_icons.py OUTPUT.rdef
"""
import math
import sys

from hvif import encode_icon, point, rounded_rect, solid, write_rdef

# one color for every glyph, between the application icon's blues: dark
# enough on Haiku's light panels, still visible on dark ones
BLUE = solid(40, 96, 176)

LINE = 8  # 2 pixels at 16 x 16


def polyline(*points):
    return ("open", [point(x, y) for x, y in points])


def rotated(points, cx, cy, degrees):
    a = math.radians(degrees)
    c, s = math.cos(a), math.sin(a)

    def turn(x, y):
        return (cx + (x - cx) * c - (y - cy) * s,
                cy + (x - cx) * s + (y - cy) * c)

    out = []
    for p in points:
        out.append(turn(p[0], p[1]) + turn(p[2], p[3]) + turn(p[4], p[5]))
    return out


def stroked(*paths):
    return [BLUE], list(paths), [(0, list(range(len(paths))), LINE)]


# an open tray at the bottom, shared by sending and requesting
TRAY = polyline((8, 40), (8, 56), (56, 56), (56, 40))


def send_icon():
    # money leaves the wallet: an arrow up, out of the tray
    return stroked(TRAY,
        polyline((32, 44), (32, 8)),
        polyline((16, 24), (32, 8), (48, 24)))


def request_icon():
    # money comes in: an arrow down, into the tray
    return stroked(TRAY,
        polyline((32, 8), (32, 44)),
        polyline((16, 28), (32, 44), (48, 28)))


def bank_icon():
    paths = [
        [point(32, 2), point(62, 18), point(2, 18)],             # roof
        rounded_rect(2, 54, 62, 62, 1),                          # base
        polyline((12, 26), (12, 46)),                            # columns
        polyline((32, 26), (32, 46)),
        polyline((52, 26), (52, 46)),
    ]
    return [BLUE], paths, [(0, [0, 1]), (0, [2, 3, 4], LINE)]


def link_icon():
    # two chain links, crossed at 45 degrees
    def link(cx, cy):
        return rotated(rounded_rect(cx - 18, cy - 10, cx + 18, cy + 10, 10),
                       cx, cy, -45)
    return stroked(link(22, 42), link(42, 22))


# resource name (as MainWindow loads it) -> icon
ICONS = [
    ("send", send_icon),
    ("request", request_icon),
    ("deposit", bank_icon),
    ("open", link_icon),
]


if __name__ == "__main__":
    write_rdef(sys.argv[1], "make_button_icons.py", [
        ('resource(%d, "%s") #\'VICN\'' % (1001 + i, name),
         encode_icon(*make()))
        for i, (name, make) in enumerate(ICONS)])
