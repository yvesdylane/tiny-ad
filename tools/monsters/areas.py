"""The areas of the bosses: what stands there, and the ground around it. Also what they guard, and roots.

What stands is a shape like the monsters. The ground, NAME_ground, is one flat card with a painted picture.
Lengths are those of the sketches, 2.5 times smaller than in the game.
"""
import math

import numpy as np
from PIL import Image

from .lairs import Cards, solid, spots
from .shape import Shape, rgb, vec

SIZE = 1024  # of a picture of the ground


def ring(chance, count, least, most):
    """Places around the middle, not too close to each other. Each: x, z and a turn in degrees."""
    found = []
    for i in range(count):
        a = (i + chance.uniform(-.3, .3)) * math.tau / count
        far = chance.uniform(least, most)
        found.append((far * math.cos(a), far * math.sin(a), chance.uniform(0, 360)))
    return found


def bones(s, x, z, turn, scale=1., colour="#cfc4a6"):
    """Ribs and a backbone, half in the ground."""
    c, d = math.cos(math.radians(turn)), math.sin(math.radians(turn))

    def at(a, y, b):
        return vec(x + (a * c - b * d) * scale, y * scale, z + (a * d + b * c) * scale)
    s.cap(at(-.9, .08, 0), .07 * scale, at(.8, .10, 0), .05 * scale, colour, .02)
    for i in range(6):
        a, wide = -.7 + i * .25, .42 - .04 * abs(i - 2)
        for side in (1, -1):
            s.chain([(*at(a, .1, 0), .04 * scale), (*at(a, .42, wide * .9 * side), .035 * scale), (*at(a + .04, .62, wide * .55 * side), .018 * scale)], colour, .01, 0, 3)
    s.ell(at(1.15, .14, .05), (.2 * scale, .15 * scale, .14 * scale), colour, .02, yaw=turn)
    s.cap(at(1.25, .10, .05), .1 * scale, at(1.48, .07, .05), .06 * scale, colour, .03)
    s.cut(at(1.2, .2, .15), (.045 * scale, .045 * scale, .05 * scale), "#2a2118", .005)


def rocks(s, chance, x, z, r, count, greys, moss=None):
    for i in range(count):
        q = r * (1 if i == 0 else chance.uniform(.35, .7))
        off = chance.normal(0, .75, 2) * r * (i > 0)
        s.box((x + off[0], q * .3, z + off[1]), (q, q * chance.uniform(.5, .95), q * chance.uniform(.7, 1)), greys[chance.integers(len(greys))], .03 * r, q * .28, 0,
              *chance.uniform(-25, 25, 3))
    if moss:
        s.ell((x, r * 1.0, z), (r * .8, r * .2, r * .7), moss, .05, .05)


def ruins(path):
    s, chance = Shape(), np.random.default_rng(4)
    stone = ["#a39b88", "#958d7b", "#b0a894"]
    for i, (x, z, turn) in enumerate(ring(chance, 9, 5.2, 6.6)):  # columns, few of them whole
        high = (2.9, 1.2, 2.2, .5, 2.9, .9, 1.7, 2.9, .6)[i]
        s.box((x, .12, z), (.42, .14, .42), stone[i % 3], .01, .03, yaw=turn)
        s.cap((x, .2, z), .27, (x + chance.normal(0, .03), high, z), .235, stone[i % 3], .02)
        if high > 2.5:
            s.box((x, high + .1, z), (.38, .13, .38), stone[(i + 1) % 3], .02, .03, yaw=turn)
        else:  # the rest of it lies there
            a = math.radians(turn)
            s.cap((x + .8 * math.cos(a), .22, z + .8 * math.sin(a)), .23, (x + 2.0 * math.cos(a), .22, z + 2.0 * math.sin(a)), .23, stone[(i + 1) % 3], .02)
    for x, z, turn, long_ in ((-3.6, 4.3, 20, 1.6), (3.9, -3.9, 110, 1.4), (-4.6, -2.6, 75, 1.2)):  # walls
        c, d = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        for k in range(4):
            for i in range(int(long_ * 4) - k * 2 + int(chance.integers(2))):
                a = -long_ + i * .52 + (k % 2) * .24
                s.box((x + a * c, .19 + k * .36, z + a * d), (.25, .17, .24), stone[chance.integers(3)], .012, .03, yaw=turn + chance.uniform(-4, 4))
    bones(s, 2.4, 2.6, 40, .8)
    bones(s, -1.9, -4.6, 200, .7)
    solid(path, "ruins", s, 9000, .045, 1024)


def crags(path):
    s, chance = Shape(), np.random.default_rng(6)
    greys = ["#8c8a80", "#7a786f", "#9c998c", "#6d6a62"]
    for i, (x, z, _) in enumerate(ring(chance, 13, 5.4, 7.2)):
        rocks(s, chance, x, z, chance.uniform(.45, 1.25), 5, greys, "#6d7a3c" if i % 3 == 0 else None)
    for x, z, _ in ring(chance, 16, 2.6, 5.4):
        rocks(s, chance, x, z, chance.uniform(.12, .28), 3, greys)
    solid(path, "crags", s, 8000, .045, 1024)


def old_grove(path):
    s, chance = Shape(), np.random.default_rng(7)
    bark, inside = "#5b4532", "#a98a5c"
    for i, (x, z, turn) in enumerate(ring(chance, 7, 3.4, 6.8)):
        r, a = chance.uniform(.32, .5), math.radians(turn)
        s.cap((x, 0, z), r * 1.15, (x + .05, .5, z), r, bark, .08, .08)  # a broken tree, and its roots
        for k in range(5):
            b = a + k * math.tau / 5
            s.chain([(x, .15, z, r * .5), (x + r * 1.8 * math.cos(b), .06, z + r * 1.8 * math.sin(b), r * .28), (x + r * 3 * math.cos(b), -.02, z + r * 3 * math.sin(b), r * .1)], bark, .08, .06, 3)
            s.cap((x + r * .5 * math.cos(b), .5, z + r * .5 * math.sin(b)), r * .2, (x + r * .6 * math.cos(b), chance.uniform(.7, 1.3), z + r * .6 * math.sin(b)), .03, inside, .03, .08)
        if i % 2 == 0:
            far = vec(math.cos(a), 0, math.sin(a))
            foot, top = vec(x, r * .75, z) + far * .9, vec(x, r * .6, z) + far * 3.1
            s.cap(foot, r * .8, top, r * .55, bark, .02, .08)
            for t in (.35, .6, .85):
                side = vec(-far[2], .5, far[0]) * chance.choice([-1, 1])
                s.cap(foot + (top - foot) * t, .09, foot + (top - foot) * t + side * .7, .03, bark, .05, .05)
            s.ell(foot + (top - foot) * .5 + vec(0, r * .62, 0), (.7, .08, .18), "#66763a", .06, .06, yaw=turn)
        for _ in range(4):  # mushrooms
            b, far = chance.uniform(0, math.tau), chance.uniform(1.1, 1.7)
            u, v, h = x + far * r * 1.6 * math.cos(b), z + far * r * 1.6 * math.sin(b), chance.uniform(.12, .24)
            s.cap((u, 0, v), .03, (u, h, v), .026, "#d9cba8", .01)
            s.ell((u, h, v), (.1, .055, .1), "#a4502f", .008)
    solid(path, "old_grove", s, 9000, .04, 1024)


def lake(path):
    s, chance = Shape(), np.random.default_rng(12)
    for i, (x, z, _) in enumerate(ring(chance, 8, 5.6, 7.0)):
        rocks(s, chance, x, z, chance.uniform(.25, .6), 4, ["#6f7468", "#5e6359", "#7e8276"], "#5f7a3c" if i % 2 else None)
    bones(s, 5.0, 1.6, 100, 1.2)
    bones(s, -4.4, -3.4, 330, .8)
    bones(s, -1.0, 5.4, 170, .7)
    solid(path, "lake", s, 6000, .04, 1024)


def burnt(path):
    s, chance = Shape(), np.random.default_rng(15)
    black, ash = "#2a2521", "#4a433c"
    for i, (x, z, turn) in enumerate(ring(chance, 10, 4.8, 8.4)):  # what is left of the trees
        lean, high, r = chance.normal(0, .25, 2), chance.uniform(1.2, 2.8), chance.uniform(.14, .26)
        top = vec(x + lean[0], high, z + lean[1])
        s.cap((x, 0, z), r * 1.3, top, r * .45, black, .05, .06)
        for t in (.5, .72, .9):
            b = chance.uniform(0, math.tau)
            from_ = vec(x, 0, z) + (top - vec(x, 0, z)) * t
            s.cap(from_, r * .4, from_ + vec(math.cos(b), .7, math.sin(b)) * chance.uniform(.3, .8), .02, black, .04, .04)
    for x, z, _ in ring(chance, 9, 6.0, 8.8):
        rocks(s, chance, x, z, chance.uniform(.35, .9), 4, [ash, "#3a342f", "#574e45"])
    for x, z, turn, scale in ((3.3, 2.7, 30, 1.7), (-3.9, 2.0, 140, 1.1), (1.2, -4.6, 260, 1.2), (-4.4, -3.6, 80, .8)):
        bones(s, x, z, turn, scale, "#b8ac90")
    solid(path, "burnt", s, 9000, .05, 1024)


# The ground. Everything fades out at the edge.

def lay(path, name, half, colour, alpha):
    picture = np.dstack([np.clip(colour, 0, 1), np.clip(alpha, 0, 1)])
    cards = Cards()
    cards.add((-half, .04, half), (2 * half, 0, 0), (0, 0, -2 * half))
    cards.save(path, name, Image.fromarray((picture * 255).astype(np.uint8), "RGBA"))


def plane(rough_seed, rough=.4):
    """x, z, and how far each point is from the middle, 1 at the edge, with a rough line."""
    v, u = np.mgrid[0:SIZE, 0:SIZE] / (SIZE / 2) - 1
    return u, v, np.hypot(u, v) + (spots(SIZE, 8, rough_seed) - .5) * rough


def mix(a, b, share):
    return a * (1 - share[..., None]) + b * share[..., None]


def cracks(scale, seed, wide):
    """1 on the lines between irregular pieces."""
    from .shape import Noise
    v, u = np.mgrid[0:SIZE, 0:SIZE] / SIZE * scale
    bent = (spots(SIZE, 11, seed + 1) - .5) * .8
    edge = Noise(seed).cells(np.stack([(u + bent).ravel(), (v + bent).ravel(), np.full(u.size, .5)], -1)).reshape(SIZE, SIZE)
    return np.clip(1 - edge / wide, 0, 1)


def ruins_ground(path):
    u, v, far = plane(3)
    fine = spots(SIZE, 60, 5)
    size = 15  # paving stones, one of three is missing
    a, b = (u + 1) / 2 * size * 2, (v + 1) / 2 * size * 2
    a = a + (np.floor(b) % 2) * .5
    chance = np.random.default_rng(2)
    tones = chance.uniform(.78, 1.12, (64, 64))[np.floor(b).astype(int), np.floor(a).astype(int)]
    there = chance.uniform(0, 1, (64, 64))[np.floor(b).astype(int), np.floor(a).astype(int)] > .30
    gap = np.minimum(np.minimum(a % 1, 1 - a % 1), np.minimum(b % 1, 1 - b % 1)) + (fine - .5) * .08
    stone = rgb("#9c9480") * (tones * (.72 + .5 * fine) * np.clip(.5 + gap * 7, .5, 1))[..., None]
    earth = rgb("#74644a") * (.65 + .7 * fine)[..., None]
    lay(path, "ruins_ground", 20, mix(earth, stone, there * np.clip(gap * 30, 0, 1)), np.clip((.93 - far) * 5, 0, 1) * np.where(there, 1, .8))


def crags_ground(path):
    _, _, far = plane(8)
    fine, broad = spots(SIZE, 70, 9), spots(SIZE, 9, 10)
    line = cracks(26, 4, .10)
    grey = rgb("#85806f") * (.55 + .8 * fine)[..., None] * (.8 + .4 * broad)[..., None]
    lay(path, "crags_ground", 21, grey * (1 - .4 * line[..., None]), np.clip((.92 - far) * 4, 0, 1) * np.clip(.65 + broad * .7, 0, 1))


def old_grove_ground(path):
    _, _, far = plane(13)
    fine, broad = spots(SIZE, 80, 14), spots(SIZE, 10, 15)
    leaves = mix(np.broadcast_to(rgb("#4b3b24"), (SIZE, SIZE, 3)), np.broadcast_to(rgb("#6b4a24"), (SIZE, SIZE, 3)), np.clip((spots(SIZE, 120, 16) - .5) * 6, 0, 1))
    ground = mix(leaves, np.broadcast_to(rgb("#3f5224"), (SIZE, SIZE, 3)), np.clip((broad - .45) * 6, 0, 1)) * (.55 + .85 * fine)[..., None]
    lay(path, "old_grove_ground", 22, ground, np.clip((.93 - far) * 3, 0, 1) * .93)


def lake_ground(path):
    u, v, far = plane(18, .3)
    shore = np.hypot(u, v) + (spots(SIZE, 5, 21) - .5) * .5
    fine = spots(SIZE, 60, 19)
    wet = np.clip((.60 - shore) * 22, 0, 1)
    deep = np.clip((.50 - shore) * 3, 0, 1)
    mud = rgb("#5a4c30") * (.6 + .75 * fine)[..., None]
    light = spots(SIZE, 26, 20)
    water = mix(np.broadcast_to(rgb("#4d6a5c"), (SIZE, SIZE, 3)), np.broadcast_to(rgb("#1f3f48"), (SIZE, SIZE, 3)), deep) * (.8 + .4 * light)[..., None]
    water = water + np.clip(light - .62, 0, 1)[..., None] * 1.6
    foam = np.clip(1 - np.abs(wet - .5) * 2, 0, 1)
    ground = mix(mix(mud, water, wet), np.broadcast_to(rgb("#a7ad8c"), (SIZE, SIZE, 3)), foam * .35)
    lay(path, "lake_ground", 22, ground, np.clip((.90 - far) * 4, 0, 1))


def burnt_ground(path):
    _, _, far = plane(23)
    fine, broad = spots(SIZE, 70, 24), spots(SIZE, 7, 25)
    line = cracks(17, 9, .085)
    soil = mix(np.broadcast_to(rgb("#1d1815"), (SIZE, SIZE, 3)), np.broadcast_to(rgb("#5c5148"), (SIZE, SIZE, 3)), np.clip((broad - .4) * 2.2, 0, 1)) * (.55 + .85 * fine)[..., None]
    hot = line * np.clip((.62 - far) * 4, 0, 1) * np.clip((spots(SIZE, 6, 26) - .38) * 7, 0, 1)  # fire below, near the middle
    glow = rgb("#ff7a1e") * np.clip(hot * 1.5, 0, 1)[..., None] + np.array([.5, .45, .1]) * np.clip(hot * 2 - 1.1, 0, 1)[..., None]
    ground = soil * (1 - .55 * line[..., None]) * (1 - np.clip(hot, 0, 1)[..., None]) + glow
    lay(path, "burnt_ground", 26, ground, np.clip((.93 - far) * 3, 0, 1) * .97)


# What they guard, and what holds people

def chest(path):
    s = Shape()
    wood, iron, gold = "#6b4527", "#4d4a47", "#d9a935"
    s.box((0, .22, 0), (.30, .22, .46), wood, .004, .02, .02)
    s.cap((-.30, .62, -.44), .035, (-.30, .62, .44), .035, wood, .01)
    s.box((-.38, .72, 0), (.07, .30, .46), wood, .01, .03, .02, pitch=16)  # the lid stands open
    for z in (-.30, 0, .30):
        s.box((.005, .22, z), (.31, .225, .035), iron, .002, .01)
    s.ell((0, .43, 0), (.26, .10, .40), gold, .02)
    chance = np.random.default_rng(3)
    for _ in range(26):
        x, z = chance.uniform(-.24, .24), chance.uniform(-.36, .36)
        s.ell((x, .49 + chance.uniform(0, .05), z), (.055, .014, .055), gold, .004, pitch=chance.uniform(-40, 40), roll=chance.uniform(-40, 40))
    s.cap((.02, .42, -.16), .018, (.16, .98, -.30), .018, "#c9ced0", .002)  # a sword in it
    s.cap((.10, .80, -.36), .02, (.17, .86, -.17), .02, "#b08a3e", .002)
    s.ell((.05, .56, .16), (.07, .07, .07), "#a8262a", .002)
    solid(path, "chest", s, 2200, .014)


def gold(path):
    """What a dragon sleeps on."""
    s, chance = Shape(), np.random.default_rng(5)
    tones = ["#d9a935", "#c8932a", "#e6bf55"]
    s.ell((0, -.05, 0), (1.5, .55, 1.3), tones[1], .1)
    s.ell((.7, -.05, .6), (.8, .35, .7), tones[0], .1)
    s.ell((-.8, -.05, -.4), (.8, .38, .8), tones[0], .1)
    for i in range(190):
        a, far = chance.uniform(0, math.tau), math.sqrt(chance.uniform(0, 1)) * 1.9
        x, z = far * math.cos(a), far * .9 * math.sin(a)
        y = max(.5 * math.sqrt(max(1 - (x / 1.5) ** 2 - (z / 1.3) ** 2, 0)) - .03, .02)
        s.ell((x, y, z), (.09, .022, .09), tones[i % 3], .006, pitch=chance.uniform(-35, 35), roll=chance.uniform(-35, 35))
    s.chain([(.2, .45, .3, .06), (.2, .62, .3, .12), (.2, .78, .3, .10), (.2, .92, .3, .14)], "#e2c05c", .01)  # a cup
    s.cap((-.5, .30, -.3), .03, (-.2, 1.25, -.5), .025, "#c9ced0", .002)
    s.cap((-.37, 1.0, -.62), .03, (-.17, 1.0, -.32), .03, "#8a6428", .002)
    s.ell((.7, .30, .7), (.12, .12, .12), "#a8262a", .002)
    s.ell((-.7, .34, .3), (.10, .10, .10), "#2f6fa8", .002)
    s.ell((.3, .48, -.5), (.09, .09, .09), "#2f8a4c", .002)
    solid(path, "gold", s, 6500, .02, 1024)


def roots(path):
    """Out of the ground and around someone's legs."""
    s, chance = Shape(), np.random.default_rng(9)
    for i in range(6):
        a, way = i * math.tau / 6, chance.choice([-1, 1])
        points = [(1.0 * math.cos(a), -.06, .9 * math.sin(a), .07)]
        for k in range(1, 6):
            b, far = a + way * k * .55, (.62, .36, .27, .25, .22)[k - 1]
            points.append((far * math.cos(b), .06 + k * .15 + chance.uniform(-.03, .03), far * math.sin(b), .066 - .010 * k))
        s.chain(points, "#5b4630" if i % 2 else "#6b5338", .01, .05, 3)
        x, y, z, _ = points[3]
        s.ell((x * 1.25, y + .05, z * 1.25), (.06, .015, .04), "#5f7a34", .004, yaw=math.degrees(a), pitch=30)
    solid(path, "roots", s, 1800, .02)


AREAS = {function.__name__: function for function in
         (ruins, crags, old_grove, lake, burnt, ruins_ground, crags_ground, old_grove_ground, lake_ground, burnt_ground, chest, gold, roots)}
