"""Parts that buildings are put together from: walls, roofs, doors, windows and everyday objects.

All sizes are in metres. Parts that sit on a wall are drawn on the plane z = 0
facing +Z; place them with model.at(..., turn=...).
"""
import math

import numpy as np

from world_kit import UP, WHITE, unit

PALE = (1.0, 0.97, 0.92)
OLD = (0.80, 0.76, 0.72)
DARK = (0.62, 0.58, 0.55)
MUD = (0.80, 0.68, 0.54)
CREAM = (1.0, 0.98, 0.94)


# --- Walls -------------------------------------------------------------------

def frame(m, w, h, posts, braces=True, rail=0.52, size=0.17, tint=WHITE, sill=True):
    """Timber framing laid on a wall of width w. posts are x positions; braces go in the outer bays."""
    out = 0.035
    xs = [-w / 2 + size / 2, *posts, w / 2 - size / 2]
    for x in xs:
        m.beam((x, 0, out), (x, h, out), size, 0.12, tint=tint, ends=False)
    for y in ([size / 2] if sill else []) + [h - size / 2]:
        m.beam((-w / 2, y, out + 0.012), (w / 2, y, out + 0.012), 0.12, size, tint=tint, ends=False)
    if rail:
        for a, b in zip(xs, xs[1:]):
            m.beam((a, h * rail, out - 0.01), (b, h * rail, out - 0.01), 0.1, size * 0.8, tint=tint, ends=False)
    if braces and len(xs) > 2:
        for a, b in ((xs[0], xs[1]), (xs[-1], xs[-2])):
            m.beam((a, size, out - 0.018), (b, h * (rail or 1) - size * 0.4, out - 0.018), 0.09, size * 0.8, tint=tint, ends=False)


def around(m, w, d):
    """Go to the four walls of a block: front, right, back, left. Yields each wall's width."""
    for turn, width, depth in ((0, w, d), (90, d, w), (180, w, d), (270, d, w)):
        a = math.radians(turn)
        with m.at(math.sin(a) * depth / 2, 0, math.cos(a) * depth / 2, turn=turn):
            yield turn, width


def quoins(m, w, d, h, size=0.34, mat="ashlar", y=0):
    """Dressed corner stones."""
    for sx in (-1, 1):
        for sz in (-1, 1):
            count = max(2, round(h / 0.36))
            for k in range(count):
                a, b = (size, size * 0.62) if k % 2 else (size * 0.62, size)
                m.box(sx * (w / 2 - a / 2 + 0.045), y + k * h / count, sz * (d / 2 - b / 2 + 0.045), a, h / count - 0.015, b,
                      mat, skip="ud", tint=PALE)


def battlements(m, w, d, y, mat="ashlar", merlon=0.55, gap=0.42, height=0.62, thick=0.3, sides="fblr"):
    """A parapet with gaps along the edge of a platform."""
    for key, turn, length, depth in (("f", 0, w, d), ("r", 90, d, w), ("b", 180, w, d), ("l", 270, d, w)):
        if key not in sides:
            continue
        a = math.radians(turn)
        with m.at(math.sin(a) * (depth / 2 - thick / 2), y, math.cos(a) * (depth / 2 - thick / 2), turn=turn):
            m.box(0, 0, 0, length, 0.42, thick, mat)
            count = max(2, round((length + gap) / (merlon + gap)))
            pitch = (length - merlon) / (count - 1)
            for k in range(count):
                m.box(-length / 2 + merlon / 2 + k * pitch, 0.42, 0, merlon, height, thick, mat)


def corbels(m, w, y, count, mat="ashlar", size=0.2, out=0.28):
    for k in range(count):
        x = -w / 2 + (k + 0.5) * w / count
        m.poly([(x - size / 2, y - 0.3, 0), (x + size / 2, y - 0.3, 0), (x + size / 2, y, out), (x - size / 2, y, out)], mat)
        m.poly([(x + size / 2, y - 0.3, 0), (x + size / 2, y, 0), (x + size / 2, y, out)], mat)
        m.poly([(x - size / 2, y - 0.3, 0), (x - size / 2, y, out), (x - size / 2, y, 0)], mat)


# --- Roofs -------------------------------------------------------------------

def gable_roof(m, w, d, y, rise, mat, over=0.35, side=0.3, thick=0.12, tint=WHITE, boards=True):
    """Ridge along X. w and d are the walls below; the walls end at height y."""
    slope = rise / (d / 2)
    ridge, eave_y, eave_z = y + rise + thick, y - over * slope + thick, d / 2 + over
    x0, x1 = -w / 2 - side, w / 2 + side
    edge = mat if mat == "thatch" else "timber"
    for sign in (1, -1):
        a, b = (x0, x1) if sign > 0 else (x1, x0)
        z = eave_z * sign
        m.poly([(a, eave_y, z), (b, eave_y, z), (b, ridge, 0), (a, ridge, 0)], mat, tint=tint)
        drop = thick * 1.25
        m.poly([(b, eave_y - drop, z), (a, eave_y - drop, z), (a, ridge - drop, 0), (b, ridge - drop, 0)], "planks", tint=DARK)
        m.poly([(a, eave_y - drop, z), (b, eave_y - drop, z), (b, eave_y, z), (a, eave_y, z)], edge, tint=OLD)
        for x, face in ((x1, 1), (x0, -1)):  # the end boards
            strip = [(x, eave_y - drop, z), (x, ridge - drop, 0), (x, ridge, 0), (x, eave_y, z)]
            if sign * face > 0:
                pass
            else:
                strip.reverse()
            m.poly(strip, edge, along=(0, ridge - eave_y, -z), tint=OLD)
        if boards and mat != "thatch":
            for x in (x0 - 0.02, x1 + 0.02):
                m.beam((x, eave_y - 0.05, z * 1.02), (x, ridge - 0.02, 0), 0.07, 0.2, ends=False)
    if mat == "thatch":
        m.tube((x0 - 0.04, ridge - 0.05, 0), (x1 + 0.04, ridge - 0.05, 0), 0.17, sides=7, mat="hay", caps="ab", tint=OLD)
    elif mat == "tiles":
        m.tube((x0, ridge - 0.02, 0), (x1, ridge - 0.02, 0), 0.1, sides=6, mat="tiles", caps="ab", tint=OLD)
    else:
        m.beam((x0, ridge, 0), (x1, ridge, 0), 0.2, 0.09, tint=OLD)


def gable_wall(m, w, d, y, rise, mat, tint=WHITE, along=None):
    """The triangles that close a gable roof."""
    for x, s in ((w / 2, 1), (-w / 2, -1)):
        m.poly([(x, y, d / 2 * s), (x, y, -d / 2 * s), (x, y + rise, 0)], mat, along, tint)


def hip_roof(m, w, d, y, rise, mat, over=0.35, tint=WHITE, thick=0.12, ridge=None):
    """Four slopes. The ridge runs along X; equal sides give a pyramid."""
    a, b = w / 2 + over, d / 2 + over
    half = max(0.0, (w - d) / 2) if ridge is None else ridge / 2
    low, high = y - over * rise / (d / 2) + thick, y + rise + thick
    front = [(-a, low, b), (a, low, b), (half, high, 0), (-half, high, 0)]
    if half < 1e-3:
        front = front[:3]
    m.poly(front, mat, tint=tint)
    m.poly([(-x, h, -z) for x, h, z in front], mat, tint=tint)
    m.poly([(a, low, b), (a, low, -b), (half, high, 0)], mat, tint=tint)
    m.poly([(-a, low, -b), (-a, low, b), (-half, high, 0)], mat, tint=tint)
    m.poly([(-a, low - thick, -b), (a, low - thick, -b), (a, low - thick, b), (-a, low - thick, b)], "planks", tint=DARK)
    for p, q in (((-a, b), (a, b)), ((a, b), (a, -b)), ((a, -b), (-a, -b)), ((-a, -b), (-a, b))):
        m.poly([(p[0], low - thick, p[1]), (q[0], low - thick, q[1]), (q[0], low, q[1]), (p[0], low, p[1])],
               mat if mat == "thatch" else "timber", tint=OLD)
    cap = {"thatch": "hay", "tiles": "tiles"}.get(mat, "timber")
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.tube((sx * a, low, sz * b), (sx * half, high, 0), 0.075, sides=5, mat=cap, tint=OLD)
    if half > 1e-3:
        m.tube((-half, high, 0), (half, high, 0), 0.1, sides=6, mat=cap, tint=OLD, caps="ab")


def cone_roof(m, r, y, rise, mat, sides=12, over=0.35, tint=WHITE, thick=0.14):
    low = y - over * rise / r
    m.tube((0, low + thick, 0), (0, y + rise + thick, 0), r + over, 0, sides, mat, around=True, tint=tint)
    m.tube((0, low, 0), (0, low + thick, 0), r + over, r + over, sides, mat if mat == "thatch" else "timber", around=True, tint=OLD)
    m.disc((0, low, 0), (0, -1, 0), r + over, sides, "planks", DARK)


def lean_to(m, w, d, y_back, y_front, mat, over=0.25, thick=0.1, tint=WHITE):
    """A single slope from a wall at z = 0 down to z = d."""
    slope = (y_back - y_front) / d
    z, low, x = d + over, y_front - over * slope, w / 2 + 0.2
    m.poly([(-x, low + thick, z), (x, low + thick, z), (x, y_back + thick, 0), (-x, y_back + thick, 0)], mat, tint=tint)
    m.poly([(x, low, z), (-x, low, z), (-x, y_back, 0), (x, y_back, 0)], "planks", tint=DARK)
    edge = mat if mat == "thatch" else "timber"
    m.poly([(-x, low, z), (x, low, z), (x, low + thick, z), (-x, low + thick, z)], edge, tint=OLD)
    m.poly([(x, low, z), (x, y_back, 0), (x, y_back + thick, 0), (x, low + thick, z)], edge, (0, slope, -1), OLD)
    m.poly([(-x, y_back, 0), (-x, low, z), (-x, low + thick, z), (-x, y_back + thick, 0)], edge, (0, slope, -1), OLD)


# --- Openings ----------------------------------------------------------------

def door(m, x=0, w=0.95, h=1.95, y=0, tint=WHITE, step=True, trim="timber", double=False):
    with m.at(x, y, 0):
        m.box(0, 0, 0.0, w, h, 0.1, "planks", skip="bdu", along=UP, tint=tint)
        for s in (-1, 1):
            m.beam((s * (w / 2 + 0.07), 0, 0.05), (s * (w / 2 + 0.07), h + 0.07, 0.05), 0.15, 0.2, trim, ends=False)
        m.beam((-w / 2 - 0.2, h + 0.08, 0.06), (w / 2 + 0.2, h + 0.08, 0.06), 0.24, 0.18, trim)
        for q in (0.22, 0.75):
            m.box(0, h * q, 0.06, w * 0.96, 0.07, 0.03, "iron", skip="bdlru" if not double else "bd")
        if double:
            m.box(0, 0, 0.055, 0.04, h, 0.02, "dark", skip="bdlru")
        m.box(w * 0.32 if not double else 0.08, h * 0.47, 0.06, 0.07, 0.12, 0.05, "iron", skip="bd")
        if step:
            m.box(0, -y, 0.28, w + 0.5, max(0.1, y - 0.02), 0.45, "ashlar", skip="bd")


def window(m, x=0, y=1.0, w=0.6, h=0.7, shutters=True, tint=WHITE, trim="timber", team=False):
    with m.at(x, y, 0):
        m.poly([(-w / 2, 0, 0.02), (w / 2, 0, 0.02), (w / 2, h, 0.02), (-w / 2, h, 0.02)], "dark")
        m.beam((0, 0, 0.04), (0, h, 0.04), 0.05, 0.04, trim, ends=False)
        m.beam((-w / 2, h * 0.5, 0.04), (w / 2, h * 0.5, 0.04), 0.04, 0.05, trim, ends=False)
        for s in (-1, 1):
            m.beam((s * w / 2, 0, 0.05), (s * w / 2, h, 0.05), 0.09, 0.12, trim, ends=False)
        m.beam((-w / 2 - 0.08, h, 0.055), (w / 2 + 0.08, h, 0.055), 0.14, 0.1, trim)
        m.beam((-w / 2 - 0.12, -0.02, 0.08), (w / 2 + 0.12, -0.02, 0.08), 0.2, 0.09, trim)
        if shutters:
            for s in (-1, 1):
                m.box(s * (w * 0.75 + 0.09), 0, 0.05, w / 2, h, 0.05, "cloth" if team else "planks", skip="bd",
                      along=UP, tint=OLD if team else tint, team=team)


def arch_points(w, h, sides=8):
    """The outline of an opening with a round top, from the lower left, clockwise over the top."""
    r = w / 2
    return [(-r, 0)] + [(-r * math.cos(math.pi * k / sides), h - r + r * math.sin(math.pi * k / sides)) for k in range(sides + 1)] + [(r, 0)]


def arch(m, x=0, y=0, w=1.2, h=2.4, fill="planks", ring=0.24, out=0.1, mat="ashlar", tint=PALE, sides=8, bars=False, team=False):
    """A round-headed door or window with a stone surround."""
    with m.at(x, y, 0):
        inner, outer = arch_points(w, h, sides), arch_points(w + 2 * ring, h + ring, sides)
        if fill:
            m.poly([(a, b, 0.05) for a, b in reversed(inner)], fill, UP if fill == "planks" else None, team=team)
        for (a, b), (c, d) in zip(zip(inner, inner[1:]), zip(outer, outer[1:])):
            m.poly([(*a, out), (*b, out), (*d, out), (*c, out)][::-1], mat, tint=tint)
            m.poly([(*c, out), (*d, out), (*d, 0), (*c, 0)][::-1], mat, tint=tint)
            m.poly([(*a, 0.0), (*b, 0.0), (*b, out), (*a, out)][::-1], mat, tint=OLD)
        if bars:
            for q in (0.25, 0.7):
                m.box(0, (h - w / 2) * q, 0.06, w * 0.95, 0.08, 0.03, "iron", skip="bdlr")
            m.box(0, 0, 0.06, 0.04, h * 0.97, 0.02, "dark", skip="bdlr")


def slit(m, x, y, h=0.8, w=0.14):
    m.box(x, y - 0.06, 0.0, w + 0.22, h + 0.12, 0.05, "ashlar", skip="bd", tint=PALE)
    m.poly([(x - w / 2, y, 0.03), (x + w / 2, y, 0.03), (x + w / 2, y + h, 0.03), (x - w / 2, y + h, 0.03)], "dark")


def steps(m, w, count, rise=0.17, run=0.3, mat="ashlar"):
    """Stairs going up towards -Z and ending at z = 0."""
    for k in range(count):
        m.box(0, 0, (count - k - 0.5) * run, w, rise * (k + 1), run, mat, skip="bd", tint=PALE)


# --- Colours -----------------------------------------------------------------

def banner(m, x, y, w=0.6, h=1.5, z=0.12, pole=True):
    """Cloth hanging on a wall from height y, with a swallow tail."""
    with m.at(x, y, z):
        if pole:
            m.beam((-w / 2 - 0.1, 0.02, 0), (w / 2 + 0.1, 0.02, 0), 0.06)
        for s in (1, -1):
            z0 = 0.015 * s
            for points in ([(-w / 2, -h, z0), (0, -h * 0.84, z0), (0, 0, z0), (-w / 2, 0, z0)],
                           [(0, -h * 0.84, z0), (w / 2, -h, z0), (w / 2, 0, z0), (0, 0, z0)]):
                m.poly(points[::s], "cloth", team=True)
            m.poly([(-w / 2, -h * 0.2, z0 * 1.8), (w / 2, -h * 0.2, z0 * 1.8), (w / 2, -h * 0.13, z0 * 1.8), (-w / 2, -h * 0.13, z0 * 1.8)][::s], "gold")
        m.disc((0, -h * 0.48, 0.03), (0, 0, 1), w * 0.24, 8, "gold")


def flag(m, x, y, z, h=3.0, size=1.0, foot=0.0):
    """A pole with a pennant flying to the right."""
    with m.at(x, y, z):
        m.tube((0, foot, 0), (0, h, 0), 0.045, 0.03, 5, "timber", tint=OLD)
        m.tube((0, h, 0), (0, h + 0.14, 0), 0.06, 0.0, 5, "gold")
        bend = [(0, 0), (0.45, 0.1), (0.9, -0.03), (1.3, 0.07)]
        tall = [0.75, 0.62, 0.42, 0.06]
        for i in range(3):
            (a, za), (b, zb) = bend[i], bend[i + 1]
            top = h - 0.08
            face = [(a * size, top - tall[i] * size, za), (b * size, top - (0.5 * tall[0] + 0.5 * tall[i + 1]) * size, zb),
                    (b * size, top - (0.5 * tall[0] - 0.5 * tall[i + 1]) * size, zb), (a * size, top, za)]
            if i:
                face[0] = (a * size, top - (0.5 * tall[0] + 0.5 * tall[i]) * size, za)
                face[3] = (a * size, top - (0.5 * tall[0] - 0.5 * tall[i]) * size, za)
            m.poly(face, "cloth", team=True)
            m.poly(face[::-1], "cloth", team=True)


def shield(m, x, y, z=0.08, r=0.32):
    with m.at(x, y, z):
        m.disc((0, 0, 0), (0, 0, 1), r, 10, "iron")
        m.tube((0, 0, 0.005), (0, 0, 0.05), r * 0.88, r * 0.7, 10, "cloth", team=True)
        m.disc((0, 0, 0.05), (0, 0, 1), r * 0.7, 10, "cloth", team=True)
        m.tube((0, 0, 0.05), (0, 0, 0.13), r * 0.24, 0.0, 6, "gold")


def awning(m, w, d, y_back, y_front, stripes=6, legs=True):
    """Striped cloth on poles, from a wall at z = 0."""
    for k in range(stripes):
        a, b = -w / 2 + k * w / stripes, -w / 2 + (k + 1) * w / stripes
        team = k % 2 == 0
        for face in ([(a, y_front, d), (b, y_front, d), (b, y_back, 0), (a, y_back, 0)],
                     [(a, y_front - 0.2, d + 0.01), (b, y_front - 0.2, d + 0.01), (b, y_front, d), (a, y_front, d)]):
            m.poly(face, "cloth", team=team, tint=WHITE if team else CREAM)
            m.poly(face[::-1], "cloth", team=team, tint=OLD)
    if legs:
        for s in (-1, 1):
            m.beam((s * (w / 2 - 0.06), 0, d - 0.06), (s * (w / 2 - 0.06), y_front + 0.02, d - 0.06), 0.09, ends=False)


# --- Objects -----------------------------------------------------------------

def barrel(m, x, z, y=0, r=0.26, h=0.72):
    with m.at(x, y, z, turn=m.vary(0, 90)):
        m.tube((0, 0, 0), (0, h * 0.5, 0), r * 0.82, r, 8, "planks", tint=PALE)
        m.tube((0, h * 0.5, 0), (0, h, 0), r, r * 0.82, 8, "planks", tint=PALE)
        for q in (0.2, 0.74):
            m.tube((0, h * q, 0), (0, h * q + 0.05, 0), r * 0.97, r * 0.97, 8, "iron")
        m.disc((0, h - 0.03, 0), (0, 1, 0), r * 0.82, 8, "planks", OLD)


def crate(m, x, z, y=0, s=0.6, turn=0):
    with m.at(x, y, z, turn=turn):
        m.box(0, 0.02, 0, s, s * 0.9, s, "planks", tint=PALE)
        for a in (-1, 1):
            for b in (-1, 1):
                m.beam((a * s / 2, 0, b * s / 2), (a * s / 2, s * 0.94, b * s / 2), 0.08)


def sack(m, x, z, y=0, s=0.5, turn=0):
    with m.at(x, y, z, turn=turn):
        m.tube((0, 0, 0), (0, s * 0.62, 0), s * 0.42, s * 0.36, 7, "cloth", tint=(0.72, 0.6, 0.42))
        m.tube((0, s * 0.62, 0), (0, s * 0.92, 0), s * 0.36, s * 0.1, 7, "cloth", tint=(0.78, 0.66, 0.47))
        m.tube((0, s * 0.92, 0), (0, s * 1.06, 0), s * 0.09, s * 0.17, 5, "cloth", tint=(0.66, 0.55, 0.38))


def bale(m, x, z, y=0, turn=0, w=0.9):
    with m.at(x, y, z, turn=turn):
        m.box(0, 0, 0, w, 0.46, 0.5, "hay")


def haystack(m, x, z, r=0.9, h=1.5):
    with m.at(x, 0, z):
        m.tube((0, 0, 0), (0, h * 0.5, 0), r * 0.88, r, 9, "hay", around=True, tint=OLD)
        m.tube((0, h * 0.5, 0), (0, h * 0.86, 0), r, r * 0.5, 9, "hay", around=True)
        m.tube((0, h * 0.86, 0), (0, h, 0), r * 0.5, 0, 9, "hay", around=True)
        m.tube((0, h * 0.9, 0), (0, h * 1.18, 0), 0.04, sides=5, mat="timber")


def log_pile(m, x, z, length=2.0, rows=3, r=0.15, turn=0, y=0):
    with m.at(x, y, z, turn=turn):
        for row in range(rows):
            for k in range(rows - row + 1):
                shake = m.vary(-0.08, 0.08)
                zz, yy = (k - (rows - row) / 2) * 2 * r, r + row * r * 1.75
                m.tube((-length / 2 + shake, yy, zz), (length / 2 + shake, yy, zz), r, sides=6, caps="ab")


def fire(m, x, z, r=0.5):
    with m.at(x, 0, z):
        for k in range(9):
            a = k * 2 * math.pi / 9
            m.box(math.cos(a) * r, -0.03, math.sin(a) * r, 0.24, 0.2, 0.22, "rock", taper=0.05)
        m.disc((0, 0.03, 0), (0, 1, 0), r * 0.85, 8, "dark")
        m.tube((0, 0.03, 0), (0, 0.13, 0), r * 0.6, r * 0.2, 7, "ember", caps="b")
        for k in range(5):
            a = k * 2 * math.pi / 5 + 0.4
            m.tube((math.cos(a) * r * 0.85, 0.04, math.sin(a) * r * 0.85), (math.cos(a) * -0.05, 0.42, math.sin(a) * -0.05), 0.065, sides=5)
        m.flame(0, 0.08, 0, r * 2.4)


def bench(m, x, z, w=1.4, turn=0):
    with m.at(x, 0, z, turn=turn):
        m.box(0, 0.36, 0, w, 0.08, 0.34, "planks", skip="", tint=PALE)
        for s in (-1, 1):
            m.box(s * w * 0.36, 0, 0, 0.1, 0.36, 0.28, "timber")


def log_seat(m, x, z, w=1.3, turn=0):
    with m.at(x, 0, z, turn=turn):
        m.tube((-w / 2, 0.17, 0), (w / 2, 0.17, 0), 0.18, sides=7, caps="ab")


def well(m, x, z, roof="shingles"):
    with m.at(x, 0, z):
        m.tube((0, 0, 0), (0, 0.8, 0), 0.68, 0.66, 10, "rubble", around=True)
        m.tube((0, 0.8, 0), (0, 0.9, 0), 0.72, 0.72, 10, "ashlar", around=True)
        m.tube((0, 0.9, 0), (0, 0.9001, 0), 0.72, 0.46, 10, "ashlar", around=True, tint=PALE)
        m.disc((0, 0.86, 0), (0, 1, 0), 0.5, 10, "dark")
        for s in (-1, 1):
            m.beam((s * 0.6, 0.8, 0), (s * 0.6, 2.1, 0), 0.12, ends=False)
        m.tube((-0.62, 1.6, 0), (0.62, 1.6, 0), 0.08, sides=6, mat="timber")
        m.tube((0.1, 1.05, 0), (0.1, 1.3, 0), 0.12, 0.14, 7, "planks")
        m.beam((0.1, 1.3, 0), (0.1, 1.6, 0), 0.025, tint=DARK)
        gable_roof(m, 1.2, 0.9, 2.05, 0.45, roof, over=0.18, side=0.12, thick=0.07)


def rack(m, x, z, turn=0, w=1.6, count=5):
    """Spears and shields for the soldiers."""
    with m.at(x, 0, z, turn=turn):
        for s in (-1, 1):
            m.beam((s * w / 2, 0, 0), (s * w / 2, 1.15, 0), 0.1)
        for y in (0.45, 1.05):
            m.beam((-w / 2, y, 0), (w / 2, y, 0), 0.08)
        for k in range(count):
            px = -w / 2 + (k + 0.5) * w / count
            m.tube((px, 0.02, 0.28), (px, 2.0, -0.02), 0.025, sides=4, mat="timber", tint=PALE)
            m.tube((px, 2.0, -0.02), (px, 2.28, -0.065), 0.055, 0, 4, "iron", tint=(1.3, 1.3, 1.3))
        shield(m, 0, 0.55, 0.36, 0.3)


def dummy(m, x, z, turn=0):
    """A straw figure to practise on."""
    with m.at(x, 0, z, turn=turn):
        m.tube((0, 0, 0), (0, 1.0, 0), 0.06, sides=5, mat="timber")
        m.tube((0, 0.75, 0), (0, 1.45, 0), 0.17, 0.24, 7, "hay", caps="ab")
        m.tube((0, 1.5, 0), (0, 1.82, 0), 0.13, 0.12, 6, "cloth", caps="b", tint=(0.72, 0.6, 0.42))
        m.tube((-0.6, 1.33, 0), (0.6, 1.33, 0), 0.06, sides=5, mat="hay", caps="ab")
        m.tube((0, 0.98, 0), (0, 1.08, 0), 0.215, sides=7, mat="cloth", team=True)


def target(m, x, z, turn=0, r=0.55):
    with m.at(x, 0, z, turn=turn):
        for s in (-1, 1):
            m.beam((s * 0.42, 0, 0.12), (s * 0.1, 1.75, -0.12), 0.07)
        m.beam((0, 0, -0.75), (0, 1.6, -0.1), 0.07)
        with m.at(0, 1.05, 0.05, tilt=-9):
            m.tube((0, 0, -0.08), (0, 0, 0.08), r, sides=12, mat="hay", caps="ab")
            for k, (q, team) in enumerate(((0.86, False), (0.62, True), (0.36, False))):
                m.disc((0, 0, 0.09 + 0.012 * k), (0, 0, 1), r * q, 12, "cloth", CREAM, team)
            m.disc((0, 0, 0.126), (0, 0, 1), r * 0.15, 6, "gold")


def fence(m, points, h=0.95, spacing=1.6, rails=2, tint=OLD):
    for a, b in zip(points, points[1:]):
        a, b = np.array([a[0], 0, a[1]], float), np.array([b[0], 0, b[1]], float)
        count = max(1, round(np.linalg.norm(b - a) / spacing))
        for k in range(count + 1):
            p = a + (b - a) * k / count
            m.tube(p, p + UP * (h + m.vary(0, 0.12)), 0.06, 0.05, 5, "bark", tint=tint, caps="b")
        for r in range(rails):
            y = h * (0.45 + 0.42 * r)
            m.beam(a + UP * y, b + UP * y, 0.05, 0.1, tint=tint)


def palisade(m, x0, x1, h=2.6, r=0.14, tint=WHITE, z=0):
    """Sharpened logs side by side."""
    count = max(1, round((x1 - x0) / (r * 1.86)))
    for k in range(count):
        x = x0 + (k + 0.5) * (x1 - x0) / count
        top = h + m.vary(-0.14, 0.14)
        lean = m.vary(-0.03, 0.03)
        shade = m.vary(0.82, 1.05)
        t = tuple(c * shade for c in tint)
        m.tube((x, 0, z), (x + lean, top - 0.32, z), r, r * 0.95, 6, "bark", tint=t)
        m.tube((x + lean, top - 0.32, z), (x + lean, top, z), r * 0.95, 0, 6, "timber", tint=(1.5, 1.4, 1.25))


def chimney(m, x, z, y, h, w=0.6, mat="rubble", smoke=True):
    m.box(x, y, z, w, h, w, mat)
    m.box(x, y + h, z, w + 0.14, 0.14, w + 0.14, "ashlar", skip="")
    if smoke:
        m.box(x, y + h + 0.14, z, w * 0.55, 0.25, w * 0.55, "tiles", top="dark", tint=OLD)


def tent(m, x, z, w=2.2, d=2.8, h=1.9, turn=0, team=True):
    """A canvas ridge tent, open at the front, with a team-coloured band."""
    with m.at(x, 0, z, turn=turn):
        canvas = (0.93, 0.86, 0.72)
        for s in (-1, 1):
            for low, high, colour in ((0, 0.2, team), (0.2, 1, False)):
                face = [(s * w / 2 * (1 - low), h * low, d / 2 * s), (s * w / 2 * (1 - low), h * low, -d / 2 * s),
                        (s * w / 2 * (1 - high), h * high, -d / 2 * s), (s * w / 2 * (1 - high), h * high, d / 2 * s)]
                m.poly(face, "cloth", team=colour, tint=WHITE if colour else canvas, cell=1.5)
                m.poly(face[::-1], "cloth", tint=OLD, cell=1.5)
        m.poly([(w / 2, 0, -d / 2), (-w / 2, 0, -d / 2), (0, h, -d / 2)], "cloth", tint=canvas)
        m.poly([(-w / 2, 0, d / 2 - 0.02), (-w * 0.17, 0, d / 2 - 0.02), (0, h, d / 2 - 0.02)], "cloth", tint=canvas)
        m.poly([(w * 0.17, 0, d / 2 - 0.02), (w / 2, 0, d / 2 - 0.02), (0, h, d / 2 - 0.02)], "cloth", tint=canvas)
        m.poly([(-w * 0.17, 0, d / 2 - 0.3), (w * 0.17, 0, d / 2 - 0.3), (0, h, d / 2 - 0.3)], "dark")
        m.beam((0, h, -d / 2 - 0.15), (0, h, d / 2 + 0.15), 0.07)
        for s in (-1, 1):
            m.beam((0, 0, s * d / 2), (0, h + 0.15, s * d / 2), 0.07)


def ladder(m, a, b, w=0.45):
    a, b = np.asarray(a, float), np.asarray(b, float)
    side = unit(np.cross(b - a, (0, 0, 1) if abs((b - a)[2]) < abs((b - a)[0]) else (1, 0, 0))) * w / 2
    side = np.array([side[0], 0, side[2]]) if np.linalg.norm([side[0], side[2]]) > 0.05 else np.array([w / 2, 0, 0])
    for s in (-1, 1):
        m.beam(a + side * s, b + side * s, 0.06, tint=PALE)
    count = round(np.linalg.norm(b - a) / 0.34)
    for k in range(1, count):
        p = a + (b - a) * k / count
        m.beam(p - side, p + side, 0.045, tint=PALE, ends=False)


def column(m, x, z, y, h, r=0.26, sides=10):
    """A plain round column with base and capital, banded in the team colour."""
    with m.at(x, y, z):
        m.box(0, 0, 0, r * 2.7, 0.14, r * 2.7, "ashlar", tint=PALE)
        m.tube((0, 0.14, 0), (0, 0.24, 0), r * 1.22, r * 1.05, sides, "ashlar", around=True)
        m.tube((0, 0.24, 0), (0, h - 0.34, 0), r, r * 0.84, sides, "plaster", around=True, tint=CREAM)
        m.tube((0, h - 0.42, 0), (0, h - 0.34, 0), r * 0.9, r * 0.9, sides, "cloth", team=True)
        m.tube((0, h - 0.34, 0), (0, h - 0.16, 0), r * 0.86, r * 1.3, sides, "ashlar", around=True)
        m.box(0, h - 0.16, 0, r * 2.8, 0.16, r * 2.8, "ashlar", skip="", tint=PALE)


def rock(m, x, z, r, y=0, mat="rock", squash=0.75, tint=WHITE, sides=7, rings=4):
    """A boulder with flat facets."""
    with m.at(x, y - r * 0.18, z, turn=m.vary(0, 360)):
        rows = []
        for i in range(rings + 1):
            t = i / rings * math.pi * 0.62 + 0.0
            ring_r, height = r * math.cos(t * 0.72) if i < rings else 0, r * squash * math.sin(t)
            rows.append([np.array([math.cos(a) * ring_r, height, math.sin(a) * ring_r]) * m.vary(0.8, 1.16)
                         for a in (2 * math.pi * (k + 0.5 * (i % 2)) / sides for k in range(sides))])
        top = np.array([m.vary(-0.15, 0.15) * r, r * squash * 1.08, m.vary(-0.15, 0.15) * r])
        rows[-1] = [top] * sides
        for i in range(rings):
            for k in range(sides):
                j = (k + 1) % sides
                a, b, c, d = rows[i][k], rows[i][j], rows[i + 1][j], rows[i + 1][k]
                diagonal = ((a, c, b), (a, d, c)) if i % 2 == 0 else ((a, d, b), (b, d, c))
                for face in diagonal:
                    if np.linalg.norm(np.cross(face[1] - face[0], face[2] - face[0])) > 1e-6:
                        shade = m.vary(0.88, 1.06)
                        m.poly(list(face), mat, tint=tuple(c0 * shade for c0 in tint))
