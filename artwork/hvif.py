# Copyright 2026, Andrea Bernardi.
# Copyright 2026, SkeiWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
"""Shapes and HVIF encoding shared by the icon generators.

Coordinates are in HVIF's 64 x 64 space. An icon is a list of styles, a
list of paths (lists of Bezier points: x, y, in x, in y, out x, out y)
and a list of shapes: (style index, [path indexes]), optionally followed
by a stroke width (whole units) to stroke the paths instead of filling
them.
"""
import math
import struct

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


# --- HVIF encoding -------------------------------------------------------
# See src/libs/icon/flat_icon/ in the Haiku sources.

STYLE_TYPE_SOLID_COLOR = 1
STYLE_TYPE_GRADIENT = 2
GRADIENT_TYPE_LINEAR = 0
GRADIENT_FLAG_TRANSFORM = 1 << 1
PATH_FLAG_CLOSED = 1 << 1
SHAPE_TYPE_PATH_SOURCE = 10
SHAPE_FLAG_HAS_TRANSFORMERS = 1 << 4
TRANSFORMER_TYPE_STROKE = 23
# agg::line_join_e and agg::line_cap_e
JOIN_ROUND = 2
CAP_ROUND = 2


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


def encode_path(points, closed=True):
    data = bytes([PATH_FLAG_CLOSED if closed else 0, len(points)])
    for p in points:
        data += b"".join(coord(v) for v in p)
    return data


def encode_shape(style, paths, stroke=None):
    data = bytes([SHAPE_TYPE_PATH_SOURCE, style, len(paths)]) + bytes(paths)
    if stroke is None:
        return data + bytes([0])
    # see _ReadTransformer() in FlatIconImporter.cpp
    return data + bytes([SHAPE_FLAG_HAS_TRANSFORMERS, 1,
                         TRANSFORMER_TYPE_STROKE, int(stroke) + 128,
                         JOIN_ROUND | CAP_ROUND << 4, 4])


def encode_icon(styles, paths, shapes):
    """paths: lists of points, closed; or ("open", points)"""
    data = b"ncif"
    data += bytes([len(styles)]) + b"".join(encode_style(s) for s in styles)
    data += bytes([len(paths)]) + b"".join(
        encode_path(p[1], False) if p[0] == "open" else encode_path(p)
        for p in paths)
    data += bytes([len(shapes)]) + b"".join(
        encode_shape(*shape) for shape in shapes)
    return data


def write_rdef(path, generator, resources):
    """resources: (declaration, data), e.g. ("resource vector_icon", ...)"""
    with open(path, "w") as f:
        f.write("/*\n"
                " * Copyright 2026, Andrea Bernardi.\n"
                " * Copyright 2026, SkeiWallet contributors. "
                "All rights reserved.\n"
                " * Distributed under the terms of the MIT License.\n"
                " *\n"
                " * Generated by artwork/%s: edit that, not this.\n"
                " */\n" % generator)
        for declaration, data in resources:
            hexdata = data.hex().upper()
            f.write("\n%s array {\n" % declaration)
            for i in range(0, len(hexdata), 64):
                f.write('\t$"%s"\n' % hexdata[i:i + 64])
            f.write("};\n")
