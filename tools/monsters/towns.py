"""What the monsters build: homes, storehouses, halls for their chiefs, walls, gates and towers.

Each people builds in its own way: goblins with crooked sticks and rags, orcs with thick logs and
tusks, centaurs with open round halls and standing stones, lizardfolk with mud and reeds.
A wall and a gate run along x, the outer side is +z. The door of the others looks towards +x.
Lengths are those of the sketches, 2.5 times smaller than in the game.
"""
import math

import numpy as np

from .lairs import solid
from .shape import Shape, vec

WALL = 2.4  # the length of one piece of a wall


def on_ring(r, degrees, y=0., x=0., z=0.):
    a = math.radians(degrees)
    return vec(x + r * math.cos(a), y, z + r * math.sin(a))


def cone(s, middle, r, low, high, sides, tones, thick=.035, tip=0., door=None, fur=.02, twist=0., rough=0., chance=None):
    """A round roof or tent of flat pieces. `door`: how many degrees stay open towards +x."""
    x, z = middle
    start = (door or 0) / 2
    turns = np.linspace(start, 360 - start, sides + 1) + twist
    radii = [r * (1 + (chance.uniform(-rough, rough) if chance is not None else 0)) for _ in turns]
    if not door:
        radii[-1] = radii[0]
    for i in range(sides):
        a, b = on_ring(radii[i], turns[i], low, x, z), on_ring(radii[i + 1], turns[i + 1], low, x, z)
        tone = tones[i % len(tones)]
        if tip:
            c, d = on_ring(tip, turns[i], high, x, z), on_ring(tip, turns[i + 1], high, x, z)
            s.tri(a, b, d, thick, tone, .012, fur, d - a)
            s.tri(a, d, c, thick, tone, .012, fur, c - a)
        else:
            s.tri(a, b, (x, high, z), thick, tone, .012, fur, vec(x, high, z) - a)


def gable(s, x, half, wide, low, high, tones, thick=.045, fur=.03, z=0., parts=5):
    """A roof with its ridge along x, of strips that lie a bit differently."""
    edges = np.linspace(x - half, x + half, parts + 1)
    for side in (1, -1):
        for i in range(parts):
            a, b, lift = edges[i], edges[i + 1], .03 * (i % 2)
            low_a, low_b = vec(a, low + lift, z + wide * side), vec(b, low + lift, z + wide * side)
            top_a, top_b = vec(a, high + lift, z), vec(b, high + lift, z)
            tone = tones[(i + (side > 0)) % len(tones)]
            s.tri(low_a, low_b, top_b, thick, tone, .01, fur, top_b - low_b)
            s.tri(low_a, top_b, top_a, thick, tone, .01, fur, top_a - low_a)


def logs(s, a, b, r, count, tones, step=None):
    """Logs that lie on each other between two places."""
    for i in range(count):
        up = vec(0, r + i * (step or r * 1.85), 0)
        s.cap(vec(*a) + up, r, vec(*b) + up, r * .94, tones[i % len(tones)], .01, .03)


def skull(s, at, size=1., horns=True, yaw=0.):
    first = len(s.parts)
    bone = "#d8ccae"
    s.ell((0, 0, 0), (.17, .14, .14), bone, .02)
    s.cap((.08, -.06, 0), .09, (.26, -.10, 0), .06, bone, .03)
    for side in (1, -1):
        s.cut((.13, .02, .075 * side), (.04, .04, .035), "#1d1510", .005)
        if horns:
            s.chain([(-.02, .06, .10 * side, .05), (.02, .14, .30 * side, .04), (.12, .30, .38 * side, .012)], "#b9a883", .02, 0, 3)
    s.place(first, size, vec(*at), yaw)


def rag(s, top, down, side, tones, thick=.022):
    """A cloth that hangs, torn at its end."""
    top, down, side = vec(*top), vec(*down), vec(*side)
    s.tri(top, top + side, top + down * .8, thick, tones[0], .005, .01, down)
    s.tri(top + side, top + side + down * .95, top + down * .8, thick, tones[0], .005, .01, down)
    s.tri(top + down * .78, top + side * .5 + down * .8, top + side * .2 + down * 1.15, thick, tones[-1], .005, .01, down)


def sack(s, x, z, r, tone, y=0.):
    s.ell((x, y + r * .75, z), (r, r * .85, r * .9), tone, .02, .01)
    s.cap((x, y + r * 1.45, z), r * .28, (x + r * .15, y + r * 1.75, z), r * .4, tone, .06, .01)


def barrel(s, x, z, r, high, tone="#6f4d2f", y=0.):
    s.cap((x, y + r * .5, z), r * .92, (x, y + high - r * .5, z), r * .92, tone, 0, .02)
    s.ell((x, y + high / 2, z), (r * 1.08, high * .55, r * 1.08), tone, .03, .02)
    for t in (.22, .78):
        s.ell((x, y + high * t, z), (r * 1.08, .035, r * 1.08), "#3b3835", .004)


# Goblins: whatever they found, tied together

STICKS = ["#5e482f", "#6d5539", "#4d3b28", "#7b6345"]
RAGS = ["#7a6a45", "#6a5a3a", "#8a7548", "#5d5f3c", "#7c5338"]


def sticks(s, chance, x, z, r, count, high):
    for i in range(count):
        a = chance.uniform(0, 360)
        foot = on_ring(r * chance.uniform(.2, 1), a, 0, x, z)
        s.cap(foot, .055, foot + vec(chance.normal(0, .10), high * chance.uniform(.8, 1.15), chance.normal(0, .10)), .025, STICKS[i % 4], .01, .03)


def goblin_hut(s, chance, x, z, r, high, lean):
    first = len(s.parts)
    top = vec(lean, high, 0)
    n = 9
    for i in range(n):
        a, b = 26 + i * 308 / n, 26 + (i + 1) * 308 / n
        p, q = on_ring(r * chance.uniform(.92, 1.08), a), on_ring(r * chance.uniform(.92, 1.08), b)
        p[1], q[1] = chance.uniform(-.02, .10), chance.uniform(-.02, .10)
        s.tri(p, q, top, .035, RAGS[i % 5], .012, .02, top - p)
        if i % 2 == 0:  # a patch
            m = p * .42 + q * .18 + top * .40
            s.tri(m, m + (q - p) * .5, m + (top - p) * .28, .05, RAGS[(i + 2) % 5], .004, .01, top - p)
        s.cap(on_ring(r * 1.06, a), .045, top * 1.12 + on_ring(.16, a + 180) , .02, STICKS[i % 4], .01, .03)
    for side in (1, -1):  # the way in
        s.cap(on_ring(r * 1.12, 25 * side), .06, on_ring(r * .62, 12 * side, high * .56), .045, STICKS[1], .01, .03)
    s.tri(on_ring(r * .60, 14, high * .54), on_ring(r * .60, -14, high * .54), top, .035, RAGS[4], .01, .02)
    s.ell((r * .35, 0, 0), (r * .5, .03, r * .4), "#2b2118", .02)
    s.place(first, 1, (x, 0, z))


def goblin_home(path):
    s, chance = Shape(), np.random.default_rng(21)
    goblin_hut(s, chance, 0, 0, 1.25, 2.1, -.18)
    sack(s, 1.15, 1.15, .24, "#8a7a55")
    barrel(s, .55, -1.42, .22, .55)
    solid(path, "goblin_home", s, 3000, .04, 512)


def goblin_store(path):
    s, chance = Shape(), np.random.default_rng(22)
    feet = [(1.5, 1.2, 1.7), (1.45, -1.25, 1.5), (-1.4, 1.15, 1.25), (-1.5, -1.2, 1.35)]
    tops = [vec(x * .95 + chance.normal(0, .05), h, z * .95) for x, z, h in feet]
    for (x, z, h), top in zip(feet, tops):
        s.cap((x, 0, z), .065, top + vec(0, .12, 0), .05, STICKS[int(chance.integers(4))], .01, .03)
    mid = vec(0, 1.95, 0)
    for i, (a, b) in enumerate(((0, 1), (1, 3), (3, 2), (2, 0))):
        s.tri(tops[a], tops[b], mid, .035, RAGS[i], .012, .02, mid - tops[a])
    s.cap((0, 0, 0), .06, (0, 2.15, 0), .05, STICKS[0], .01, .03)
    for x, z, r, k in ((.6, .5, .30, 0), (.1, .75, .26, 1), (-.55, .55, .32, 2), (.55, -.15, .24, 1), (-.8, -.05, .27, 0)):
        sack(s, x, z, r, ["#9a8a62", "#857449", "#a08d5f"][k])
    sack(s, .2, .62, .24, "#9a8a62", .42)
    barrel(s, -.35, -.65, .27, .7)
    barrel(s, .35, -.75, .25, .62, "#7a5636")
    s.box((-1.05, .22, -.75), (.25, .22, .25), "#7d6141", .005, .02, .015, yaw=25)
    s.box((1.05, .20, -.85), (.22, .20, .22), "#6a5136", .005, .02, .015, yaw=-15)
    solid(path, "goblin_store", s, 3600, .04, 512)


def goblin_hall(path):
    s, chance = Shape(), np.random.default_rng(23)
    goblin_hut(s, chance, 0, 0, 2.0, 3.5, -.25)
    goblin_hut(s, chance, -1.2, 1.9, 1.15, 2.0, .15)
    goblin_hut(s, chance, -1.2, -1.9, 1.2, 2.3, .1)
    for side in (1, -1):  # the way to the chief
        s.cap((2.7, 0, 1.0 * side), .07, (2.6, 2.1, 1.05 * side), .045, STICKS[0], .01, .03)
        skull(s, (2.6, 2.25, 1.05 * side), 1.0, side > 0)
        rag(s, (2.64, 1.95, .98 * side), (0, -.9, 0), (0, 0, .42 * side), ["#8c3a26", "#6e2c1e"])
    skull(s, (1.05, 2.25, 0), 1.7)
    barrel(s, 1.9, 1.75, .28, .7)
    sack(s, 1.6, -1.9, .32, "#9a8a62")
    sack(s, 2.1, -1.65, .25, "#857449")
    solid(path, "goblin_hall", s, 6000, .05, 1024)


def goblin_wall(path):
    s, chance = Shape(), np.random.default_rng(24)
    for i in range(12):
        x = -WALL / 2 + (i + .5) * WALL / 12
        s.cap((x, -.1, chance.normal(0, .05)), .10, (x + chance.normal(0, .09), chance.uniform(1.25, 1.85), chance.normal(0, .08)), .05, STICKS[i % 4], .01, .04)
    for y in (.45, 1.05):
        s.cap((-WALL / 2, y + .05, .11), .05, (WALL / 2, y - .04, .11), .05, STICKS[2], .01, .03)
    s.tri((-.55, 1.2, .16), (.05, 1.15, .16), (-.3, .45, .17), .025, RAGS[4], .005, .01)
    for x in (-.8, .3, .95):
        s.cap((x, .05, .75), .05, (x + .08, .95, .02), .05, STICKS[1], .01, .03)
    solid(path, "goblin_wall", s, 1700, .035, 512)


def goblin_gate(path):
    s, chance = Shape(), np.random.default_rng(25)
    for side in (1, -1):
        sticks(s, chance, 1.35 * side, 0, .32, 9, 2.4)
        s.ell((1.35 * side, 1.0, 0), (.36, .07, .36), "#8d7a50", .02, .01)
        rag(s, (1.15 * side, 2.0, .33), (0, -.9, 0), (.4 * side, 0, 0), ["#8c3a26", "#6e2c1e"])
    s.cap((-1.6, 2.25, 0), .08, (1.6, 2.4, 0), .06, STICKS[0], .01, .04)
    skull(s, (0, 2.45, .05), 1.4, True, 90)
    solid(path, "goblin_gate", s, 2600, .04, 512)


def goblin_tower(path):
    s, chance = Shape(), np.random.default_rng(26)
    for i in range(4):
        s.cap(on_ring(.95, 45 + i * 90), .085, on_ring(.55, 45 + i * 90 + 8, 3.1), .06, STICKS[i % 4], .01, .04)
        for low, high in ((.4, 1.6), (1.6, 2.8)):
            a, b = .95 - low * .13, .95 - high * .13
            s.cap(on_ring(a, 45 + i * 90, low), .04, on_ring(b, 135 + i * 90, high), .035, STICKS[(i + 1) % 4], .01, .03)
    s.box((0, 3.0, 0), (.85, .06, .85), "#7a6142", .01, .03, .03, yaw=6)
    for i in range(14):
        p = on_ring(.86, i * 360 / 14, 2.95)
        s.cap(p, .05, p * vec(1.08, 1, 1.08) + vec(0, chance.uniform(.5, .8), 0), .03, STICKS[i % 4], .01, .03)
    s.cap((0, 3.0, 0), .05, (0, 4.7, 0), .04, STICKS[0], .01, .03)
    cone(s, (0, 0), 1.05, 3.95, 4.65, 7, RAGS, .035, 0, None, .02, 10, .12, chance)
    solid(path, "goblin_tower", s, 3400, .04, 512)


# Orcs: heavy logs, dark hides, tusks and red

LOGS = ["#4f3b2a", "#5b4531", "#463424", "#64503a"]
HIDES = ["#3f3129", "#4c3a2e", "#362a24", "#55433a"]
RED = ["#8d2a1e", "#6d1f17"]
TUSK = "#d6c8a4"


def tusk(s, foot, out, size=1.):
    foot, out = vec(*foot), vec(*out)
    s.chain([(*foot, .085 * size), (*(foot + out * .5 + vec(0, .18, 0) * size), .07 * size), (*(foot + out * .75 + vec(0, .62, 0) * size), .012 * size)], TUSK, .02, 0, 4)


def longhouse(s, half, wide, high, top):
    r = high / 7.4
    for side in (1, -1):
        logs(s, (-half, 0, wide * side), (half, 0, wide * side), r, 4, LOGS)
        logs(s, (half, 0, wide * side), (half, 0, wide * .42 * side), r, 4, LOGS[::-1])
        s.tri((half, high, wide * side), (half, high, 0), (half, top, 0), .06, HIDES[1], .01, .03)
        s.cap((half + .05, 0, wide * .40 * side), .12, (half + .05, high + .12, wide * .40 * side), .11, LOGS[3], .01, .04)
    logs(s, (-half, 0, -wide), (-half, 0, wide), r, 4, LOGS)
    s.tri((-half, high, wide), (-half, high, -wide), (-half, top, 0), .06, HIDES[1], .01, .03)
    s.box((half - .12, high / 2, 0), (.05, high / 2, wide * .36), "#1d1511", 0, .01)
    s.cap((half + .06, high + .1, -wide * .62), .12, (half + .06, high + .1, wide * .62), .12, LOGS[0], .01, .04)
    gable(s, 0, half + .28, wide + .32, high - .10, top + .08, HIDES)
    s.cap((-half - .5, top + .14, 0), .10, (half + .55, top + .14, 0), .10, LOGS[2], .01, .04)
    for x in (half + .30, -half - .30):  # beams that cross above the ridge
        for side in (1, -1):
            s.cap((x, high - .25, (wide + .42) * side), .075, (x, top + .62, -.34 * side), .045, LOGS[3], .01, .04)


def orc_home(path):
    s = Shape()
    longhouse(s, 1.6, 1.15, 1.35, 2.35)
    for side in (1, -1):
        tusk(s, (1.75, 0, 1.25 * side), (.35, 0, .3 * side), 1.1)
    skull(s, (1.86, 1.95, 0), 1.0)
    solid(path, "orc_home", s, 3400, .045, 512)


def orc_store(path):
    s = Shape()
    for x in (-1.6, 1.6):
        for z in (-1.15, 1.15):
            s.cap((x, 0, z), .13, (x, 1.75, z), .12, LOGS[1], .01, .04)
    logs(s, (-1.6, 0, -1.15), (1.6, 0, -1.15), .15, 4, LOGS)
    logs(s, (-1.6, 0, -1.15), (-1.6, 0, 1.15), .15, 3, LOGS)
    gable(s, 0, 1.95, 1.5, 1.6, 2.35, HIDES)
    s.cap((-2.1, 2.42, 0), .09, (2.1, 2.42, 0), .09, LOGS[2], .01, .04)
    for x, z in ((-1.05, -.6), (-.45, -.65), (-1.05, .1)):
        barrel(s, x, z, .29, .78, "#5f4128")
    s.box((.45, .3, -.55), (.32, .3, .32), "#6c5237", .005, .02, .02, yaw=10)
    s.box((.5, .82, -.55), (.22, .2, .22), "#7a5e40", .005, .02, .02, yaw=30)
    sack(s, 1.1, -.45, .32, "#8b7950")
    sack(s, 1.2, .25, .27, "#7a6843")
    for i in range(3):  # meat that dries
        s.ell((-.4 + i * .55, 1.15, 1.12), (.11, .26, .07), "#7d3a2b", .01, .01)
    s.cap((-1.6, 1.45, 1.15), .045, (1.6, 1.45, 1.15), .045, LOGS[3], .01, .02)
    solid(path, "orc_store", s, 4200, .045, 512)


def orc_hall(path):
    s = Shape()
    longhouse(s, 2.7, 1.8, 1.95, 3.6)
    for side in (1, -1):
        s.cap((3.7, 0, 1.75 * side), .13, (3.7, 3.0, 1.75 * side), .10, LOGS[0], .01, .04)
        s.cap((3.7, 2.75, 1.35 * side), .05, (3.7, 2.75, 2.15 * side), .05, LOGS[3], .01, .02)
        rag(s, (3.78, 2.7, 1.42 * side), (0, -1.5, 0), (0, 0, .66 * side), RED)
        skull(s, (3.72, 3.15, 1.75 * side), 1.0, False)
        for i in range(3):
            tusk(s, (-1.8 + i * 1.7, 0, 2.15 * side), (0, 0, .7 * side), 1.6)
    skull(s, (3.05, 2.85, 0), 2.2)
    for x in (-1.6, 0., 1.6):
        s.cap((x, 3.6, 0), .09, (x, 4.35, 0), .012, TUSK, .02)
    solid(path, "orc_hall", s, 6500, .06, 1024)


def pointed(s, x, z, r, high, tone, lean=(0, 0)):
    top = vec(x + lean[0], high, z + lean[1])
    s.cap((x, -.1, z), r, top - vec(0, r * 2.2, 0), r * .96, tone, .008, .04)
    s.cap(top - vec(0, r * 2.2, 0), r * .92, top + vec(0, r * .8, 0), .012, "#8a6d4a", .02, .02)


def orc_wall(path):
    s, chance = Shape(), np.random.default_rng(34)
    for i in range(8):
        pointed(s, -WALL / 2 + (i + .5) * WALL / 8, 0, .165, chance.uniform(2.0, 2.3), LOGS[i % 4], chance.normal(0, .02, 2))
    for y in (.6, 1.5):
        s.cap((-WALL / 2, y, -.2), .08, (WALL / 2, y, -.2), .08, LOGS[2], .01, .04)
    for x in (-.8, .0, .8):  # stakes against those who come
        s.cap((x, .05, .25), .08, (x, .95, 1.05), .012, LOGS[3], .01, .04)
    solid(path, "orc_wall", s, 2000, .035, 512)


def orc_gate(path):
    s = Shape()
    for side in (1, -1):
        for dx in (-.24, .24):
            for z in (-.24, .24):
                pointed(s, 1.5 * side + dx, z, .22, 3.0 + dx * side * .8, LOGS[(dx > 0) + 2 * (z > 0)])
        tusk(s, (1.15 * side, 0, .5), (-.1 * side, 0, .6), 1.6)
        rag(s, (1.2 * side, 2.35, .50), (0, -1.1, 0), (.55 * side, 0, 0), RED)
    s.cap((-1.9, 2.65, 0), .17, (1.9, 2.65, 0), .17, LOGS[0], .01, .05)
    skull(s, (0, 2.95, .1), 2.0, True, 90)
    solid(path, "orc_gate", s, 3400, .045, 512)


def orc_tower(path):
    s = Shape()
    for x in (-.85, .85):
        for z in (-.85, .85):
            s.cap((x * 1.12, 0, z * 1.12), .17, (x, 3.3, z), .14, LOGS[1], .01, .05)
    for i in range(4):
        q = [on_ring(1.25 - .02 * k, 45 + 90 * (i + k), 0) for k in (0, 1)]
        logs(s, q[0], q[1], .15, 5, LOGS)
        s.cap(q[0] * vec(.98, 0, .98) + vec(0, 1.5, 0), .06, q[1] * vec(.96, 0, .96) + vec(0, 3.0, 0), .06, LOGS[2], .01, .03)
    s.box((0, 3.25, 0), (1.15, .09, 1.15), "#5d4732", .01, .02, .03)
    for i in range(20):
        side, t = i // 5, (i % 5 - 2) * .46
        x, z = ((1.1, t), (t, 1.1), (-1.1, t), (t, -1.1))[side]
        pointed(s, x, z, .11, 4.05, LOGS[i % 4])
    for i in range(4):
        out = on_ring(1.0, 45 + 90 * i)
        s.cap(out * 1.45 + vec(0, 3.2, 0), .09, out * 2.0 + vec(0, 3.75, 0), .012, TUSK, .02)
    rag(s, (1.32, 3.6, -.4), (0, -1.3, 0), (0, 0, .8), RED)
    solid(path, "orc_tower", s, 5000, .05, 512)


# Centaurs: high open halls with round roofs, where nobody has to bend, and standing stones

POSTS = ["#8a6a45", "#7a5c3b", "#957650"]
THATCH = ["#b0955a", "#a1874f", "#bda268", "#957b46"]
STONES = ["#9a968a", "#888478", "#a8a498"]
BLUE = ["#3d6a8c", "#2f5470"]


def round_hall(s, chance, r, high, top, posts, door=70, second=0.):
    for i in range(posts):
        a = i * 360 / posts + 180 / posts
        p = on_ring(r, a)
        s.cap(p, .09, p + vec(0, high, 0), .075, POSTS[i % 3], .01, .03)
        s.ell(p + vec(0, .05, 0), (.17, .10, .17), STONES[i % 3], .01)
        b = a + 360 / posts
        s.cap(on_ring(r, a, high), .07, on_ring(r, b, high), .07, POSTS[(i + 1) % 3], .01, .03)
        middle = (a + 180 / posts) % 360
        if min(middle, 360 - middle) > door:  # a low wall of woven branches
            for k in range(6):
                bend = .05 if (i + k) % 2 else -.05
                y = .14 + k * .17
                mid = on_ring(r * math.cos(math.radians(180 / posts)) + bend, a + 180 / posts, y)
                s.chain([(*on_ring(r, a, y), .065), (*mid, .065), (*on_ring(r, b, y), .065)], ["#8f774c", "#7d673f"][k % 2], .01, .02, 2)
    cone(s, (0, 0), r * 1.32, high - .28, top, posts * 2, THATCH, .06, r * .20 if second else 0, None, .05)
    cone(s, (0, 0), r * 1.36, high - .40, high + (top - high) * .22, posts * 2, THATCH[1:], .05, r * 1.02, None, .05, 9)
    if second:
        for i in range(6):
            s.cap(on_ring(r * .26, i * 60, top - .2), .05, on_ring(r * .26, i * 60, top + .4), .05, POSTS[i % 3], .01, .02)
        cone(s, (0, 0), r * .58, top + .15, top + second, 9, THATCH, .05, 0, None, .05)
        top += second
    s.cap((0, top - .1, 0), .10, (0, top + .5, 0), .02, POSTS[1], .03, .02)


def centaur_home(path):
    s, chance = Shape(), np.random.default_rng(41)
    round_hall(s, chance, 1.55, 1.85, 3.2, 8)
    s.ell((-.4, .12, .3), (.8, .13, .6), "#b99f5e", .03, .05)  # a bed of straw
    solid(path, "centaur_home", s, 4600, .045, 512)


def jar(s, x, z, r, tone="#a8613c"):
    s.ell((x, r * 1.0, z), (r, r * 1.1, r), tone, .02)
    s.cap((x, r * 1.9, z), r * .42, (x, r * 2.25, z), r * .5, tone, .04)
    s.ell((x, r * 1.15, z), (r * 1.02, r * .14, r * 1.02), "#e3d6b2", .004)


def centaur_store(path):
    s, chance = Shape(), np.random.default_rng(42)
    for x in (-1.5, 0., 1.5):
        for z in (-1.0, 1.0):
            s.cap((x, 0, z), .09, (x, 2.0 if z < 0 else 2.45, z), .075, POSTS[int(x > 0)], .01, .03)
    for i in range(6):
        a, b = -1.8 + i * .6, -1.2 + i * .6
        p, q, u, v = vec(a, 1.85, -1.45), vec(b, 1.85, -1.45), vec(a, 2.68, 1.45), vec(b, 2.68, 1.45)
        s.tri(p, q, v, .06, THATCH[i % 4], .02, .05, v - q)
        s.tri(p, v, u, .06, THATCH[i % 4], .02, .05, v - q)
    for k in range(6):
        s.cap((-1.5, .14 + k * .2, -1.0), .06, (1.5, .14 + k * .2, -1.0), .06, ["#8f774c", "#7d673f"][k % 2], .01, .02)
    s.ell((-.85, .4, -.25), (.68, .62, .62), "#c3a85e", .06, .06)  # hay
    s.ell((-.75, .9, -.3), (.42, .35, .4), "#b89c52", .06, .06)
    for x, z, r in ((.35, -.5, .28), (.85, -.35, .33), (1.25, -.75, .24), (.75, .3, .25)):
        jar(s, x, z, r, ["#a8613c", "#97512f"][int(x > .8)])
    for i in range(3):  # bows on the beam
        x = -1.0 + i * .5
        s.chain([(x, 1.15, 1.08, .022), (x + .16, 1.6, 1.08, .03), (x, 2.05, 1.08, .022)], "#5f3f22", .005, 0, 4)
    s.cap((-1.5, 1.95, 1.04), .05, (1.5, 1.95, 1.04), .05, POSTS[2], .01, .02)
    solid(path, "centaur_store", s, 4200, .045, 512)


def standing(s, x, z, r, high, tone, lean=0., yaw=0.):
    s.box((x, high / 2 - .1, z), (r, high / 2 + .1, r * .62), tone, .02, r * .3, .04, yaw=yaw, pitch=lean)
    s.ell((x, high * .42, z + r * .6), (r * .5, high * .2, .05), "#74804a", .03, .03)


def centaur_hall(path):
    s, chance = Shape(), np.random.default_rng(43)
    round_hall(s, chance, 2.6, 2.3, 4.1, 12, 40, 1.2)
    for i in range(12):
        a = 15 + i * 30
        if min(a, 360 - a) > 30:
            standing(s, *on_ring(3.95, a)[[0, 2]], .26, chance.uniform(.8, 1.3), STONES[i % 3], chance.uniform(-6, 6), chance.uniform(-20, 20) - a + 90)
    for side in (1, -1):
        standing(s, 3.9, 1.35 * side, .42, 2.6, STONES[side > 0], 3 * side)
        rag(s, (2.72, 2.2, .75 * side), (0, -1.3, 0), (-.25, 0, .55 * side), BLUE)
    solid(path, "centaur_hall", s, 8000, .06, 1024)


def centaur_wall(path):
    s, chance = Shape(), np.random.default_rng(44)
    x = -WALL / 2
    for row in range(2):
        x = -WALL / 2 + .05 * row
        while x < WALL / 2 - .1:
            long_ = min(chance.uniform(.18, .30), (WALL / 2 - x) / 2)
            s.box((x + long_, .17 + row * .32, chance.normal(0, .02)), (long_, .165, .24 - .03 * row), STONES[chance.integers(3)], .008, .06, .03, yaw=chance.uniform(-4, 4))
            x += long_ * 2
    for i in range(3):
        px = (-1 + i) * WALL / 2 * .96
        s.cap((px, 0, 0), .085, (px, 1.5, 0), .07, POSTS[i], .01, .03)
    for y in (.95, 1.33):
        s.cap((-WALL / 2, y, .05), .055, (WALL / 2, y + .03, .05), .05, POSTS[1], .01, .03)
    solid(path, "centaur_wall", s, 1500, .035, 512)


def centaur_gate(path):
    s = Shape()
    for side in (1, -1):
        standing(s, 1.45 * side, 0, .42, 3.1, STONES[side > 0], 1.5 * side)
        rag(s, (1.15 * side, 2.55, .34), (0, -1.2, 0), (.55 * side, 0, 0), BLUE)
    s.box((0, 3.25, 0), (2.05, .24, .32), STONES[2], .015, .08, .04, roll=2, pitch=1)
    s.chain([(-1.0, 3.0, .25, .05), (0, 2.72, .3, .06), (1.0, 3.0, .25, .05)], "#68783a", .02, .07, 5)
    solid(path, "centaur_gate", s, 2400, .045, 512)


def centaur_tower(path):
    s, chance = Shape(), np.random.default_rng(46)
    for k in range(4):
        for i in range(9):
            a = i * 40 + (k % 2) * 20
            p = on_ring(1.18 - .05 * k, a, .22 + k * .42)
            s.box(p, (.24, .21, .40), STONES[int(chance.integers(3))], .01, .07, .03, yaw=a)
    s.cap((0, 0, 0), .95, (0, 1.5, 0), .85, "#7e7a6e", .02)
    for i in range(6):
        s.cap(on_ring(.92, i * 60, 1.6), .08, on_ring(.95, i * 60, 4.0), .06, POSTS[i % 3], .01, .03)
        s.cap(on_ring(1.05, i * 60, 3.3), .05, on_ring(1.05, i * 60 + 60, 3.3), .05, POSTS[1], .01, .02)
        s.cap(on_ring(1.05, i * 60, 3.05), .04, on_ring(1.05, i * 60 + 60, 3.05), .04, POSTS[0], .01, .02)
    s.ell((0, 2.62, 0), (1.22, .10, 1.22), POSTS[1], .01, .03)
    cone(s, (0, 0), 1.4, 3.8, 4.9, 12, THATCH, .06, 0, None, .05)
    rag(s, (1.1, 3.0, -.3), (0, -1.1, 0), (0, 0, .6), BLUE)
    solid(path, "centaur_tower", s, 4600, .05, 512)


# Lizardfolk: mud, reeds and shells, a bit above the wet ground

MUD = ["#8d7550", "#7f6846", "#99815b"]
REEDS = ["#9a8d4e", "#87803f", "#a99a58", "#75743a"]
SHELL = "#e2d3b4"
CREST = ["#b5532e", "#8f3f24"]


def reeds(s, chance, middle, r, low, high, count, lean=.0, thick=.05):
    """Bundles that stand around something, or cover it when they lean inwards."""
    for i in range(count):
        a = i * 360 / count
        foot = on_ring(r * chance.uniform(.97, 1.04), a, low + chance.uniform(-.06, .06), *middle)
        s.cap(foot, thick, on_ring(max(r - lean, .03), a + chance.uniform(-3, 3), high * chance.uniform(.96, 1.05), *middle), thick * .7, REEDS[i % 4], .02, .05)


def mud_house(s, chance, r, high, crest=1.):
    for i in range(8):
        s.cap(on_ring(r * .95, i * 45 + 22, -.1), .09, on_ring(r * .95, i * 45 + 22, .35), .09, "#5c4a30", .01, .03)
    s.ell((0, .36, 0), (r * 1.22, .12, r * 1.22), "#6f5a3a", .02, .04)
    s.ell((0, .45, 0), (r, high - .45, r), MUD[0], .05, .035)
    for y in (.75, 1.05):  # rings pressed into the mud
        q = r * math.sqrt(max(1 - ((y - .45) / (high - .45)) ** 2, .1))
        for i in range(18):
            s.cap(on_ring(q, i * 20, y), .05, on_ring(q, i * 20 + 20, y), .05, MUD[(i + int(y * 10)) % 3], .05, .02)
    reeds(s, chance, (0, 0), r * .82, high * .74, high * 1.10, 32, r * .78, .085)
    s.cut((r * 1.0, .85, 0), (r * .55, .58, .38), "#241a11", .03)
    for i in range(9):  # around the door
        a = math.radians(-20 + i * 27.5)
        s.ell((r * .93 - .05 * math.sin(a), .72 + .62 * math.sin(a), .46 * math.cos(a)), (.10, .07, .07), SHELL, .01)
    for i in range(5):  # a crest like their own
        t = -.42 + i * .21
        x, y = r * t, high * (1.12 - .5 * t * t)
        s.tri((x + .16, y - .12, 0), (x - .16, y - .12, 0), (x - .2, y + (.42 - .5 * abs(t)) * crest, 0), .025, CREST[i % 2], .01, .01)
    s.box((r * 1.45, .16, 0), (.42, .05, .36), "#6f5a3a", .01, .02, .03, pitch=-22)


def lizardfolk_home(path):
    s, chance = Shape(), np.random.default_rng(51)
    mud_house(s, chance, 1.35, 1.95)
    solid(path, "lizardfolk_home", s, 4200, .04, 512)


def basket(s, x, z, r, y, tone, full):
    s.cap((x, y + r * .4, z), r * .82, (x, y + r * .9, z), r, tone, .01, .03)
    s.cut((x, y + r * 1.9, z), (r * .86, r * .75, r * .86), "#4e4326", .01)
    for i in range(5):
        p = on_ring(r * .42, i * 72, y + r * 1.32, x, z)
        s.ell(p, (r * .36, r * .22, r * .26), full, .01, yaw=i * 72)


def lizardfolk_store(path):
    s, chance = Shape(), np.random.default_rng(52)
    for x in (-1.4, 1.4):
        for z in (-1.1, 1.1):
            s.cap((x, -.1, z), .10, (x, 1.95, z), .08, "#5c4a30", .01, .03)
    s.box((0, .42, 0), (1.65, .07, 1.35), "#75603e", .01, .03, .04)
    for side in (1, -1):
        for i in range(27):
            x = -1.75 + i * .135
            s.cap((x, 1.62 + chance.uniform(-.08, .05), 1.65 * side), .07, (x, 2.62, -.08 * side), .06, REEDS[i % 4], .02, .05)
    s.cap((-1.95, 2.66, 0), .08, (1.95, 2.66, 0), .08, "#5c4a30", .01, .03)
    basket(s, -.95, -.6, .34, .48, "#9b8450", "#8d9aa0")
    basket(s, -.15, -.7, .30, .48, "#8a7444", "#a55b3a")
    basket(s, .65, -.55, .36, .48, "#9b8450", "#8d9aa0")
    basket(s, -.9, .3, .28, .48, "#8a7444", "#b99c4e")
    for i in range(5):  # fish that dries
        x = -1.0 + i * .5
        s.ell((x, 1.32, 1.12), (.05, .22, .09), "#9aa5a2", .01)
        s.tri((x, 1.12, 1.12), (x, .98, 1.02), (x, .98, 1.22), .015, "#7f8b89", .01)
    s.cap((-1.4, 1.58, 1.12), .035, (1.4, 1.58, 1.12), .035, "#5c4a30", .01, .02)
    s.box((2.0, .20, 0), (.45, .05, .4), "#6f5a3a", .01, .02, .03, pitch=-22)
    solid(path, "lizardfolk_store", s, 4600, .045, 512)


def totem(s, x, z, high, size=1.):
    s.cap((x, 0, z), .15 * size, (x, high, z), .12 * size, "#6a5030", .01, .04)
    for i, y in enumerate(np.linspace(.35, high - .25, 4)):
        s.ell((x, y, z), (.21 * size, .05, .21 * size), [SHELL, CREST[0]][i % 2], .01)
    first = len(s.parts)
    s.ell((0, .10, 0), (.20, .15, .15), "#5d7a5a", .02)
    s.cap((.12, .06, 0), .10, (.42, .02, 0), .06, "#5d7a5a", .04)
    s.tri((.05, .20, 0), (-.18, .16, 0), (-.22, .52, 0), .025, CREST[0], .01)
    for side in (1, -1):
        s.ell((.12, .17, .11 * side), (.05, .05, .04), "#e0a53a", .005)
    s.place(first, size * 1.5, (x, high, z))


def lizardfolk_hall(path):
    s, chance = Shape(), np.random.default_rng(53)
    for i, (r, y) in enumerate(((3.1, .28), (2.7, .60))):  # steps of mud and logs
        s.ell((0, y - .22, 0), (r, .30, r), MUD[i], .05, .04)
        for k in range(16):
            s.cap(on_ring(r * .97, k * 22.5, y - .16), .10, on_ring(r * .97, k * 22.5 + 22.5, y - .16), .10, "#5c4a30", .02, .04)
    first = len(s.parts)
    mud_house(s, chance, 2.05, 3.0, 1.9)
    s.place(first, 1, (-.2, .45, 0))
    for side in (1, -1):
        totem(s, 2.75, 1.45 * side, 2.0, 1.1)
    s.box((3.0, .35, 0), (.55, .07, .6), "#6f5a3a", .01, .02, .03, pitch=-24)
    solid(path, "lizardfolk_hall", s, 7000, .055, 1024)


def lizardfolk_wall(path):
    s, chance = Shape(), np.random.default_rng(54)
    s.box((0, .42, 0), (WALL / 2, .5, .22), MUD[0], .04, .10, .05)
    s.box((0, .10, 0), (WALL / 2, .2, .34), MUD[1], .08, .10, .05)
    for i in range(11):
        x = -WALL / 2 + (i + .5) * WALL / 11
        s.cap((x, .6, 0), .075, (x + chance.normal(0, .04), chance.uniform(1.5, 1.9), chance.normal(0, .04)), .012, ["#6a5738", "#7a6642", "#5a4a30"][i % 3], .02, .04)
    for x in (-.7, .1, .85):
        s.ell((x, .55, .23), (.12, .12, .05), SHELL, .01)
    solid(path, "lizardfolk_wall", s, 1600, .035, 512)


def lizardfolk_gate(path):
    s, chance = Shape(), np.random.default_rng(55)
    for side in (1, -1):
        s.cap((1.55 * side, 0, 0), .50, (1.5 * side, 1.3, 0), .36, MUD[side > 0], .05, .05)
        for i in range(4):
            s.ell((1.5 * side + .3 * math.cos(i * 1.57 + .8), 1.0, .36), (.09, .09, .06), SHELL, .01)
        s.chain([(1.5 * side, 1.4, 0, .16), (1.6 * side, 2.3, 0, .14), (1.1 * side, 3.0, 0, .10), (.45 * side, 3.25, 0, .02)], "#d8c9a5", .03, 0, 6)  # ribs of something large
        for i in range(6):
            s.cap(on_ring(.46, i * 60, .2, 1.55 * side), .05, on_ring(.60, i * 60, 1.05, 1.55 * side), .02, REEDS[i % 4], .02, .04)
    solid(path, "lizardfolk_gate", s, 2400, .04, 512)


def lizardfolk_tower(path):
    s, chance = Shape(), np.random.default_rng(56)
    for i in range(3):
        s.cap(on_ring(1.05, i * 120), .12, on_ring(.45, i * 120 + 25, 3.0), .09, "#5c4a30", .01, .04)
    reeds(s, chance, (0, 0), .42, .0, 2.9, 12, .05, .10)
    for y in (.7, 1.5, 2.3):
        s.ell((0, y, 0), (.58, .06, .58), "#c4b27a", .02, .02)
    s.ell((0, 3.0, 0), (1.18, .26, 1.18), "#7f6c3f", .03, .06)
    for i in range(20):  # like a nest
        a = i * 18
        s.cap(on_ring(1.12, a, 3.05), .06, on_ring(1.22, a + 24, 3.45 + .1 * (i % 3)), .035, REEDS[i % 4], .02, .05)
    for i in range(4):
        s.cap(on_ring(.95, 45 + i * 90, 3.0), .05, on_ring(.8, 45 + i * 90, 4.5), .04, "#5c4a30", .01, .02)
    reeds(s, chance, (0, 0), 1.25, 4.15, 5.2, 40, 1.2, .10)
    s.tri((.25, 5.05, 0), (-.25, 5.05, 0), (-.3, 5.65, 0), .025, CREST[0], .01)
    solid(path, "lizardfolk_tower", s, 4400, .045, 512)


PEOPLES = ("goblin", "orc", "centaur", "lizardfolk")
TOWNS = {f"{people}_{what}": globals()[f"{people}_{what}"] for people in PEOPLES for what in ("home", "store", "hall", "wall", "gate", "tower")}
