"""The five that live alone in their own area: minotaur, stone giant, forest guardian, hydra and dragon."""
import math

import numpy as np

from .kind import Kind
from .moves import Legs, bump, ease, wave
from .peoples import Body, hand
from .rig import Rig
from .shape import Shape, unit, vec


# Minotaur

def minotaur():
    s = Shape()
    coat, skin, hoof, iron, f = "#5a3a28", "#8a5a40", "#1f1712", "#8b8f90", .05
    b = Body((-.02, .92, .17), (.17, .63, .27), (-.10, .33, .30), (.04, 1.66, .38), (-.02, 1.34, .56), (.22, 1.08, .56),
             (0, 1.04, 0), (.06, 1.60, 0), (.10, 1.76, 0), (.42, 1.97, 0), .17, (.02, .06, .31))
    s.chain([(-.02, 1.02, 0, .22), (0, 1.22, 0, .215), (.08, 1.55, 0, .30), (.08, 1.72, 0, .22)], skin, .09, .008)
    s.ell((-.02, 1.74, 0), (.23, .17, .34), coat, .10, f)
    s.ell((.02, .98, 0), (.25, .16, .25), coat, .08, f)
    with s.both_sides():
        s.ell((.25, 1.62, .13), (.12, .13, .17), skin, .06, .006)
        for i in range(3):
            s.ell((.215 - .01 * i, 1.36 - .10 * i, .065), (.04, .05, .06), skin, .03)
    s.box((.0, 1.03, 0), (.25, .05, .26), "#2f2118", .01, .05)
    s.box((.26, 1.03, 0), (.02, .06, .065), "#b08a3e", 0, .015)
    s.tri((.235, 1.03, -.13), (.235, 1.03, .13), (.27, .60, .02), .014, "#7a2f22", .02)
    s.limb = "head"
    s.cap((.10, 1.78, 0), .19, (.28, 1.90, 0), .16, coat, .08, f)
    s.ell((.34, 1.98, 0), (.16, .155, .135), coat, .06, f)
    s.cap((.40, 1.93, 0), .115, (.60, 1.77, 0), .085, coat, .05, f * .4)
    s.ell((.63, 1.74, 0), (.07, .07, .085), "#a88468", .03)
    s.ell((.675, 1.755, 0), (.03, .036, .055), "#1c1210", .015)
    s.chain([(.665, 1.735, -.03, .010), (.70, 1.69, -.02, .011), (.70, 1.68, .02, .011), (.665, 1.735, .03, .010)], "#c9a040", .002)
    s.cut((.62, 1.69, 0), (.10, .012, .09), "#35120e", .006, pitch=-20)
    with s.both_sides():
        s.ell((.455, 2.0, .105), (.024, .02, .022), "#d9461e", .004)
        s.ell((.472, 2.002, .113), (.010, .011, .010), "#120808", 0)
        s.ell((.43, 2.035, .10), (.06, .022, .04), coat, .02, .02)
        s.chain([(.30, 2.08, .10, .055), (.30, 2.14, .26, .052), (.38, 2.20, .42, .040), (.52, 2.34, .46, .026), (.58, 2.50, .41, .008)], "#d8cba8", .012,
                end_colour="#3b2f24")
        s.ell((.27, 2.0, .20), (.045, .035, .095), coat, .03, .03)
        s.limb = "arm*"
        s.ell((.04, 1.70, .37), (.17, .17, .16), skin, .08, .01)
        s.chain([(*b.shoulder, .14), (*b.elbow, .115), (*b.wrist, .08)], skin, .06, .01)
        s.cap(b.elbow * .7 + b.wrist * .3, .108, b.elbow * .15 + b.wrist * .85, .095, "#3a281c", .004)
        s.limb = "hand*"
        grip = hand(s, b.wrist, .095, skin)
        s.limb = "leg*"
        s.chain([(*b.hip, .18), (*b.knee, .125), (*b.ankle, .07)], coat, .07, f)
        s.limb = "foot*"
        s.cap(b.ankle, .07, (.0, .12, .31), .062, coat, .04, f)
        s.cap((0, .10, .31), .065, (.05, .055, .315), .085, hoof, .006)
    s.limb = "handR"
    way = unit(vec(1, .62, 0))
    low, high = grip - way * .42, grip + way * .95
    s.cap(low, .030, high, .030, "#6b4a2c", 0)
    side, middle = unit(vec(-way[1], way[0], 0)), high - way * .16
    for sign in (1, -1):
        far = middle + side * sign * .42
        s.tri(middle - way * .11, middle + way * .11, far - way * .27, .018, iron, .01)
        s.tri(middle + way * .11, far - way * .27, far + way * .27, .018, iron, .01)
    clips, rounds = b.moves(.66, (1.15, .62), lean=9, warns=True)

    def charge(pose, t):  # head down, horns first
        clips["run-loop"][1](pose, t)
        pose.turn("chest", pitch=-20)
        pose.turn("head", pitch=-8)
        for side in "RL":
            pose.turn("arm" + side, pitch=-40)

    clips["charge-loop"] = (.55, charge)
    return Kind(s, b.rig(), clips, rounds, 3.625, 4800, .013, 1024)


# Stone giant

def stone_giant():
    s = Shape()
    dice = np.random.default_rng(5)
    greys, moss = ["#8c8a80", "#7a786f", "#9c998c", "#6d6a62"], "#6d7a3c"
    b = Body((0, 2.75, .62), (.22, 1.5, .85), (.0, .70, .90), (.10, 4.70, 1.35), (.12, 3.35, 2.35), (.62, 2.40, 2.55),
             (0, 3.0, 0), (.10, 4.8, 0), (.45, 5.2, 0), (1.1, 5.5, 0), .62, (.55, .25, .92))

    def rock(place, r, count=5, wide=.5, flat=.8):
        for i in range(count):
            off = dice.normal(0, wide, 3) * r * (i > 0)
            q = r * (1 if i == 0 else dice.uniform(.45, .75))
            s.box(vec(*place) + off, (q * dice.uniform(.75, 1), q * flat * dice.uniform(.8, 1.05), q * dice.uniform(.75, 1)), greys[dice.integers(4)],
                  .05 * r, q * .32, 0, *dice.uniform(-35, 35, 3))

    rock((0, 3.0, 0), .95, 6)
    rock((.15, 4.0, 0), 1.15, 7, .55)
    rock((.05, 4.85, 0), 1.05, 6, .6, .7)
    s.cap((0, 3, 0), .8, (.1, 4.8, 0), 1.0, greys[1], .3)
    s.ell((-.15, 5.45, .85), (.55, .19, .55), moss, .12, .05)
    s.ell((-.2, 5.4, -.85), (.55, .19, .55), moss, .12, .05)
    s.ell((-.5, 5.0, 0), (.6, .21, .6), moss, .12, .05)
    for x, z, high in ((-.35, .9, .75), (-.15, 1.25, .5), (-.4, -.8, .6)):  # small trees on its shoulders
        s.cap((x, 5.45, z), .06, (x - .05, 5.55 + high, z), .04, "#4f3a26", .02)
        for _ in range(4):
            s.ell((x - .05 + dice.normal(0, .1), 5.6 + high + dice.normal(0, .09), z + dice.normal(0, .1)), (.21, .17, .21), "#5b7038", .05, .08)
    s.limb = "head"
    s.ell((.75, 5.45, 0), (.55, .52, .5), greys[0], .2)
    rock((.75, 5.5, 0), .50, 4, .25)
    s.box((1.12, 5.68, 0), (.22, .13, .52), greys[3], .06, .05, pitch=-12)
    s.box((1.05, 5.08, 0), (.33, .17, .42), greys[1], .08, .07)
    s.box((1.28, 5.42, 0), (.12, .17, .12), greys[2], .05, .05)
    s.cut((1.38, 5.24, 0), (.25, .05, .32), "#241c16", .02)
    s.ell((.45, 5.98, 0), (.34, .12, .34), moss, .12, .05)
    with s.both_sides():
        s.ell((1.24, 5.49, .22), (.12, .085, .105), "#1c1610", .01)
        s.ell((1.33, 5.49, .225), (.06, .055, .055), "#ffb03a", 0)
    for side, sign in (("R", 1), ("L", -1)):
        flip = vec(1, 1, sign)
        s.limb = "leg" + side
        rock((.1, 2.15, .75 * sign), .60, 4, .35)
        rock((.18, 1.35, .86 * sign), .50, 4, .3)
        s.cap((0, 2.7, .55 * sign), .5, b.ankle * flip, .38, greys[1], .2)
        s.limb = "foot" + side
        rock((.16, .36, .92 * sign), .56, 5, .35, .62)
        s.limb = "arm" + side
        rock((.1, 4.75, 1.4 * sign), .80, 5, .4)
        rock(b.elbow * flip, .58, 4, .3)
        s.cap((.1, 4.6, 1.2 * sign), .5, b.elbow * flip, .42, greys[3], .2)
        s.cap(b.elbow * flip, .42, b.wrist * flip, .40, greys[3], .2)
        s.limb = "hand" + side
        rock((b.wrist + vec(.08, -.22, 0)) * flip, .66, 6, .4)
        for i in range(3):
            s.box((b.wrist + vec(.42, -.75, (i - 1) * .42)) * flip, (.20, .34, .17), greys[i], .04, .07, pitch=15)
    legs = b.legs()
    clips, rounds = b.moves(1.5, (2.1, 1.3), lean=5, warns=True, slow=1.5)

    def attack(pose, t):  # both fists from above
        up, strike = bump(t, 0, .4, .55), bump(t, .45, .57, .95)
        pose.move(x=-.15 * up + .35 * strike, y=-.10 - .30 * strike)
        pose.turn("chest", pitch=14 * up - 34 * strike)
        pose.turn("head", pitch=-6 * up + 18 * strike)
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, pitch=140 * up + 62 * strike, roll=sign * 12 * up)
            pose.turn("fore" + side, pitch=20 + 30 * up)
        legs.stand(pose, {"R": (-.35, 0, 0), "L": (.45 + .2 * strike, .25 * bump(t, .3, .42, .54), 0)})

    def throw(pose, t):  # takes a rock out of the ground, lifts it over its head and throws
        down, up, out = bump(t, 0, .22, .42), bump(t, .28, .52, .68), bump(t, .60, .70, 1)
        pose.move(y=-.15 - .75 * down, x=-.3 * up + .4 * out)
        pose.turn("chest", pitch=-52 * down + 20 * up - 28 * out)
        pose.turn("head", pitch=16 * down - 8 * up + 14 * out)
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, pitch=48 * down + 145 * up + 70 * out, roll=sign * 16 * max(down, up))
            pose.turn("fore" + side, pitch=16 + 14 * up)
        legs.stand(pose, {"R": (-.40, 0, 0), "L": (.55, 0, 0)})

    def sleep(pose, t):  # crouched like a hill
        breath = .012 * wave(t)
        pose.move(x=-.1, y=-1.05 + breath)
        pose.turn("chest", pitch=-62)
        pose.turn("head", pitch=-14)
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, pitch=62, roll=sign * 6)
            pose.turn("fore" + side, pitch=14)
        legs.stand(pose, {"R": (-.25, 0, 0), "L": (.25, 0, 0)})

    clips.update({"attack": (1.6, attack), "throw": (2.2, throw), "sleep-loop": (5, sleep)})
    clips["death"] = (2.0, clips["death"][1])
    return Kind(s, b.rig(), clips, rounds, 2.5, 5200, .012, 1024, grain=1.6, shrink=.30)


# Forest guardian

def forest_guardian():
    s = Shape()
    dice = np.random.default_rng(8)
    bark, dark, leaves, f = "#6d533a", "#4c3827", ["#5f7a34", "#4d6a2e", "#7a8a3c"], .10
    b = Body((0, 2.0, .42), (.14, 1.25, .65), (.0, .55, .78), (.12, 4.15, .70), (.10, 3.05, 1.45), (.62, 2.15, 1.75),
             (-.02, 2.3, 0), (.13, 4.1, 0), (.17, 4.3, 0), (.35, 5.4, 0), .5, (.45, .2, .80))
    s.chain([(0, 1.7, 0, .75), (-.05, 2.6, 0, .72), (.10, 3.6, 0, .88), (.15, 4.3, 0, .74)], bark, .3, f)
    for i in range(16):
        a = i / 16 * math.tau
        x, z = math.sin(a), math.cos(a)
        s.chain([(.68 * x, 1.5, .68 * z, .10), (.66 * x - .02, 2.6, .66 * z, .08), (.86 * x + .1, 3.5, .86 * z, .10), (.70 * x + .15, 4.25, .70 * z, .07)],
                dark if i % 2 else bark, .10, f, 2)
    s.limb = "head"
    s.chain([(.15, 4.25, 0, .73), (.2, 4.6, 0, .66), (.3, 5.0, 0, .5)], bark, .2, f)
    s.ell((.75, 4.55, 0), (.32, .55, .48), bark, .2, f, flow=(0, -1, 0))
    s.ell((1.0, 4.86, 0), (.17, .11, .47), dark, .10, .05)
    s.chain([(1.02, 4.78, 0, .10), (1.2, 4.5, 0, .12), (1.08, 4.38, 0, .07)], bark, .08, .04)
    s.cut((1.05, 4.2, 0), (.22, .06, .28), "#1c120a", .03)
    with s.both_sides():
        s.ell((1.03, 4.68, .2), (.09, .085, .10), "#140d08", .01)
        s.ell((1.10, 4.68, .205), (.055, .055, .06), "#c9e04a", 0)
    for i in range(9):  # a beard of moss
        z = (i - 4) * .085
        s.chain([(.98, 4.08, z, .07), (1.02, 3.75 - .1 * (i % 2), z * .9, .055), (.98, 3.3 + .09 * abs(i - 4) + .1 * (i % 3), z * .6, .03)], "#6f7f45", .03, .12, 2)
    for i in range(11):
        a, r = i / 11 * math.tau + .3, dice.uniform(.8, 1.7)
        end = vec(r * math.cos(a) * .8, dice.uniform(5.9, 7.1), r * math.sin(a))
        s.chain([(.15 + .2 * math.cos(a), 4.8, .25 * math.sin(a), .22), (.1 + .45 * math.cos(a), 5.4, .45 * math.sin(a), .14), (*end, .05)], bark, .1, .05, 3)
        for j in range(6 if i % 4 != 3 else 3):
            s.ell(end + dice.normal(0, .30, 3) * vec(1, .7, 1), (.40, .32, .40), leaves[dice.integers(3)], .08, .12, flow=(dice.normal(), -.9, dice.normal()))
    for side, sign in (("R", 1), ("L", -1)):
        flip = vec(1, 1, sign)
        s.limb = "leg" + side
        s.chain([(0, 2.0, .42 * sign, .55), (*(b.knee * flip), .42), (*(b.ankle * flip), .40)], bark, .2, f)
        s.limb = "foot" + side
        x, y, z = b.ankle * flip
        s.cap((x, y, z), .40, (x, .35, z), .44, bark, .15, f)
        for angle in (-70, -30, 10, 50, 100, 170):  # roots
            a = math.radians(angle)
            s.chain([(x, .42, z, .26), (x + .6 * math.cos(a), .2, z + .55 * math.sin(a), .16), (x + 1.15 * math.cos(a + .2), .07, z + 1.0 * math.sin(a + .2), .05)],
                    bark, .12, f, 3)
        s.limb = "arm" + side
        s.chain([(*(b.shoulder * flip), .42), (*(b.elbow * flip), .31), (*(b.wrist * flip), .24)], bark, .2, f)
        s.limb = "hand" + side
        way = unit((b.wrist - b.elbow) * flip)
        for i in range(5):  # twigs for fingers
            off = vec(dice.normal(0, .2), dice.normal(0, .15), (i - 2) * .42)
            middle = b.wrist * flip + (way * .9 + off) * .42
            s.chain([(*(b.wrist * flip), .15), (*middle, .10), (*(middle + (way * .8 + off * 1.2 + vec(.35, -.1, 0)) * .38), .04)], bark, .05, .05, 3)
    legs = b.legs()
    clips, rounds = b.moves(1.0, (2.2, 1.3), lean=3, warns=True, slow=1.4)

    def sleep(pose, t):  # like any tree in the wind
        pose.turn("chest", roll=.7 * wave(t))
        pose.turn("head", roll=.9 * wave(t, .1), pitch=-6)
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, roll=sign * (4 + 1.2 * wave(t, .15)))
        legs.stand(pose)

    def call(pose, t):  # both arms up, and the forest listens
        up = ease(t, 0, .35) - ease(t, .8, 1)
        pose.move(y=-.15 * up)
        pose.turn("chest", pitch=7 * up)
        pose.turn("head", pitch=8 * up, roll=3 * wave(5 * t) * up)
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, pitch=132 * up, roll=sign * (10 + 6 * wave(5 * t)) * up)
            pose.turn("fore" + side, pitch=16 * up)
        legs.stand(pose)

    clips.update({"sleep-loop": (5, sleep), "call": (2.0, call)})
    clips["death"] = (2.2, clips["death"][1])
    return Kind(s, b.rig(), clips, rounds, 2.5, 6500, .012, 1024, shrink=.30)


# Hydra and dragon

def scaled(s, points, colour, belly, spikes, soft=.12, fur=.05, back=(-.35, 1, 0)):
    """A neck or a tail: spikes along its back, and paler below. Returns points along it, for the bones."""
    q = s.chain(points, colour, soft, fur, 5)
    for i in range(2, len(q) - 1, 2):
        way = unit(q[i + 1][:3] - q[i - 1][:3])
        up = unit(vec(*back) - way * (vec(*back) @ way))
        r = q[i][3]
        root = q[i][:3] + up * r * .9
        s.tri(root - way * r * .35, root + way * r * .35, root + up * r * .7 - way * r * .35, max(r * .07, .03), spikes, r * .05)
    if belly != colour:
        s.chain([(*(p[:3] + vec(p[3] * .42, -p[3] * .32, 0)), p[3] * .80) for p in q[::4]], belly, .05, 0, 3)
    return q


MOUTH = 26  # degrees that a jaw is open in the model


def dragon_head(s, name, place, yaw, pitch, scale, colour, belly, eyes="#f0b030", horn="#d8cba8"):
    """Returns where the head begins, where it ends, and the same of its jaw."""
    first, f = len(s.parts), .03
    a = math.radians(-MOUTH)

    def jaw(x, y=0., z=0.):
        return .05 + x * math.cos(a) - y * math.sin(a), -.09 + x * math.sin(a) + y * math.cos(a), z

    s.limb = "head" + name
    s.ell((.05, .03, 0), (.30, .20, .21), colour, .08, f)
    s.cap((.15, .05, 0), .155, (.72, -.0, 0), .085, colour, .08, f)
    s.ell((.74, .03, 0), (.09, .07, .085), colour, .03, f)
    s.cap((.22, -.08, 0), .07, (.62, -.055, 0), .035, "#6a1a16", .02)
    with s.both_sides():
        s.ell((.24, .135, .125), (.05, .042, .036), eyes, .01)
        s.ell((.262, .137, .152), (.014, .032, .014), "#120c08", 0)
        s.cap((.12, .20, .12), .045, (.36, .155, .12), .025, colour, .03, f)
        s.ell((.80, .065, .035), (.018, .015, .015), "#120c08", 0)
        s.chain([(-.05, .15, .12, .055), (-.28, .26, .18, .045), (-.52, .29, .20, .028), (-.72, .38, .18, .012)], horn, .02)
        s.chain([(-.08, .0, .17, .035), (-.25, .0, .26, .024), (-.36, .04, .30, .012)], horn, .02)
        for i in range(6):
            s.cap((.32 + .075 * i, -.04, .085 - .006 * i), .020, (.33 + .075 * i, -.125 + .012 * i, .085 - .006 * i), .006, "#f4ecd6", 0)
    s.limb = "jaw" + name
    s.cap(jaw(0), .12, jaw(.62), .055, belly, .05)
    s.cap(jaw(.1, .05), .06, jaw(.55, .045), .03, "#6a1a16", .01)
    s.chain([(*jaw(.2, .09), .035), (*jaw(.45, .12), .03), (*jaw(.66, .13), .016)], "#b0352a", .01)
    with s.both_sides():
        for i in range(5):
            s.cap(jaw(.22 + .09 * i, .04, .075 - .007 * i), .017, jaw(.225 + .09 * i, .13, .075 - .007 * i), .006, "#f4ecd6", 0)
    s.place(first, scale, place, yaw, pitch)
    before = len(s.parts)
    for tip in ((0, 0, 0), (.75, 0, 0), jaw(0), jaw(.62)):
        s.cap(tip, .1, tip, .1, colour)
    s.place(before, scale, place, yaw, pitch)
    points = [part.a for part in s.parts[before:]]
    del s.parts[before:]
    return points


def add_neck(r, name, parent, q, width):
    points = [p[:3] for p in q[::3]]
    r.line("neck" + name, parent, points, width, "neck" + name)
    return f"neck{name}{len(points) - 1}"


def claws(s, x, z, r, colour, claw):
    for side in (-1, 0, 1):
        s.cap((x, r * 1.1, z + side * r), r, (x + r * 3.1, r * .7, z + side * r * 2.6), r * .7, colour, r * .5)
        s.cap((x + r * 3.3, r * .8, z + side * r * 2.7), r * .42, (x + r * 5, r * .25, z + side * r * 3), r * .15, claw, 0)


def hydra():
    s = Shape()
    colour, belly, dark, f = "#3f6b66", "#c0b27c", "#23413f", .006
    s.chain([(-1.6, 1.0, 0, .65), (-.7, 1.25, 0, 1.0), (.3, 1.35, 0, 1.0), (1.0, 1.5, 0, .75)], colour, .4, f)
    s.chain([(-.9, .75, 0, .75), (.2, .8, 0, .85), (1.1, 1.15, 0, .6)], belly, .15, 0)
    s.limb = "tail"
    tail = scaled(s, [(-1.7, 1.0, 0, .62), (-2.9, .62, 0, .45), (-3.9, .38, 0, .32), (-4.9, .28, 0, .2), (-5.8, .25, 0, .11), (-6.5, .28, 0, .05)], colour, colour, dark, .12, f)
    r = Rig()
    r.bone("hips", None, (-.3, 1.25, 0), (-1.6, 1.0, 0), .9)
    r.bone("chest", "hips", (-.2, 1.3, 0), (.9, 1.4, 0), .9)
    r.line("tail", "hips", [p[:3] for p in tail[::4]], .4, "tail")
    necks = {  # where each begins, bends and ends, and which way its head looks
        "A": ((1.0, 1.7, 0), (1.8, 2.7, .1), (1.35, 4.0, .15), (1.9, 5.0, .2), 8, -5),
        "B": ((.9, 1.6, .45), (1.9, 2.1, 1.3), (1.9, 3.1, 2.0), (2.7, 3.5, 2.3), -14, -8),
        "C": ((.9, 1.6, -.45), (1.7, 2.3, -1.3), (1.3, 3.5, -2.0), (2.0, 4.3, -2.2), 14, 2),
        "D": ((.9, 1.4, .6), (2.4, 1.4, 1.5), (3.0, 1.9, 2.4), (3.7, 1.9, 2.6), -14, -14),
        "E": ((.8, 1.75, -.2), (.6, 3.0, -.8), (-.2, 4.0, -1.1), (.1, 5.0, -1.2), 22, 10)}
    for name, (a, b, c, d, yaw, pitch) in necks.items():
        s.limb = "neck" + name
        q = scaled(s, [(*a, .46), (*b, .34), (*c, .27), (*d, .24)], colour, belly, dark, .12, f)
        last = add_neck(r, name, "chest", q, .3)
        head, nose, jaw, chin = dragon_head(s, name, vec(*d) + vec(.12, .05, 0), yaw, pitch, 1.15, colour, belly)
        r.bone("head" + name, last, head, nose, .22, "head" + name)
        r.bone("jaw" + name, "head" + name, jaw, chin, .12, "jaw" + name)
    with s.both_sides():
        s.limb = "front*"
        s.chain([(.9, 1.2, .7, .45), (1.05, .75, 1.15, .30), (1.25, .2, 1.2, .22)], colour, .2, f)
        claws(s, 1.25, 1.2, .13, colour, "#1f1a14")
        s.limb = "back*"
        s.chain([(-1.2, 1.0, .7, .5), (-1.0, .7, 1.15, .32), (-1.2, .2, 1.15, .22)], colour, .2, f)
        claws(s, -1.2, 1.15, .13, colour, "#1f1a14")
    r.pair("upper", "chest", (.9, 1.2, .7), (1.05, .72, 1.15), .4, "front*")
    r.pair("lower", "upper*", (1.05, .72, 1.15), (1.25, .2, 1.2), .28, "front*")
    r.pair("paw", "lower*", (1.25, .2, 1.2), (1.7, .1, 1.25), .22, "front*")
    r.pair("thigh", "hips", (-1.2, 1.0, .7), (-1.0, .7, 1.15), .4, "back*")
    r.pair("shank", "thigh*", (-1.0, .7, 1.15), (-1.2, .2, 1.15), .28, "back*")
    r.pair("foot", "shank*", (-1.2, .2, 1.15), (-.75, .1, 1.2), .22, "back*")
    legs = Legs({"FR": ("upperR", "lowerR", "pawR", (1.25, .2, 1.2), 0), "BL": ("thighL", "shankL", "footL", (-1.2, .2, -1.15), .06),
                 "FL": ("upperL", "lowerL", "pawL", (1.25, .2, -1.2), .5), "BR": ("thighR", "shankR", "footR", (-1.2, .2, 1.15), .56)})

    def sway(pose, t, much=1., mouth=20.):
        """Every head for itself."""
        for i, name in enumerate(necks):
            for k in range(1, 6):
                pose.turn(f"neck{name}{k}", yaw=2.6 * much * wave(t, .17 * i + .07 * k), pitch=2.0 * much * wave(t, .31 * i + .09 * k))
            pose.turn("head" + name, yaw=9 * much * wave(t, .23 * i + .3), pitch=5 * much * wave(2 * t, .19 * i))
            pose.turn("jaw" + name, pitch=mouth + 4 * wave(2 * t, .19 * i))
        for k in range(1, 7):
            if f"tail{k}" in r.numbers:
                pose.turn(f"tail{k}", yaw=6 * much * wave(t, .1 * k))

    def idle(pose, t):
        pose.move(y=-.05 + .02 * wave(2 * t))
        sway(pose, t)
        legs.stand(pose)

    def graze(pose, t):  # the low ones drink, the others keep watch
        down = ease(t, .1, .3) - ease(t, .75, .95)
        pose.move(y=-.05)
        sway(pose, t)
        for name, much in (("B", 13), ("D", 5)):
            for k in range(1, 6):
                pose.turn(f"neck{name}{k}", pitch=-much * down)
            pose.turn("head" + name, pitch=1.5 * much * down)
        legs.stand(pose)

    def warn(pose, t):
        pose.move(y=.03 * wave(2 * t))
        pose.turn("chest", pitch=5)
        sway(pose, t, 2.0, 2)
        for name in "ABCDE":
            pose.turn(f"neck{name}1", pitch=8)
            pose.turn("head" + name, pitch=-6)
        legs.stand(pose)

    def walk(pose, t):
        pose.move(y=-.10 + .04 * wave(2 * t))
        pose.turn("hips", yaw=4 * wave(t))
        pose.turn("chest", yaw=-7 * wave(t))
        sway(pose, t, 1.2)
        legs.walk(pose, t, .95, .24, .62)

    def run(pose, t):
        pose.move(y=-.05 + .10 * wave(2 * t, .1))
        pose.turn("hips", yaw=6 * wave(t))
        pose.turn("chest", yaw=-10 * wave(t))
        sway(pose, t, 1.3, 8)
        for name in "ACE":
            pose.turn(f"neck{name}1", pitch=-12)
        legs.walk(pose, t, 1.15, .34, .48)

    def attack(pose, t):  # five bites, one right after the other
        pose.move(x=.25 * bump(t, .2, .5, 1), y=-.08)
        sway(pose, t, .5, 16)
        for i, name in enumerate("ACBED"):
            back, bite = bump(t, .02 + .04 * i, .22 + .05 * i, .36 + .05 * i), bump(t, .28 + .05 * i, .40 + .05 * i, .76 + .05 * i)
            low = {"A": 13, "B": 6, "C": 10, "D": 1, "E": 13}[name]
            for k in range(1, 6):
                pose.turn(f"neck{name}{k}", pitch=(9 if k < 3 else -3) * back - low * (1.5 if k < 4 else .4) * bite)
            pose.turn("head" + name, pitch=8 * back + 2.2 * low * bite)
            pose.turn("jaw" + name, pitch=-24 * back + 6 * bite)
        legs.stand(pose)

    def death(pose, t):
        down = ease(t, .1, .6)
        pose.move(y=-.42 * down)
        pose.turn("hips", roll=7 * down)
        legs.stand(pose, {name: (0, 0, .45 * down * (1 if name[1] == "R" else -1)) for name in ("FR", "FL", "BR", "BL")})
        for i, (name, out) in enumerate((("A", (1, 0, .12)), ("B", (.7, 0, .75)), ("C", (.8, 0, -.6)), ("D", (.25, 0, 1)), ("E", (.1, 0, -1)))):
            fall_ = ease(t, .05 + .07 * i, .55 + .09 * i)
            pose.lay("neck" + name, out, fall_, .26)
            pose.aim("head" + name, out, fall_)
            pose.turn("jaw" + name, pitch=14 * fall_)

    return Kind(s, r, {"idle-loop": (4.5, idle), "graze-loop": (6, graze), "warn-loop": (2.2, warn), "walk-loop": (1.9, walk), "run-loop": (1.0, run),
                       "attack": (1.6, attack), "death": (2.0, death)}, {"walk": .95 / .62, "run": 1.15 / .48}, 2.5, 11000, .010, 1024, .055, shrink=.33)


def dragon():
    s = Shape()
    colour, belly, dark, skin, f = "#8c2f22", "#d3a860", "#3c1712", "#b5653a", .006
    s.chain([(-2.0, 2.1, 0, .75), (-1.0, 2.3, 0, .95), (.2, 2.45, 0, 1.1), (1.1, 2.65, 0, .85)], colour, .35, f)
    s.chain([(-1.6, 1.75, 0, .6), (.1, 1.8, 0, .85), (1.25, 2.3, 0, .65)], belly, .12)
    for i, high in enumerate((3.38, 3.42, 3.46, 3.42, 3.34, 3.24, 3.12, 2.98, 2.82)):
        x = 1.0 - 3.0 * i / 8
        s.tri((x + .18, high, 0), (x - .18, high - .05, 0), (x - .3, high + .42, 0), .045, dark, .03)
    s.limb = "neck"
    neck = scaled(s, [(1.0, 2.7, 0, .75), (1.95, 3.5, 0, .52), (2.1, 4.5, 0, .40), (2.7, 5.35, 0, .34)], colour, belly, dark, .25, f)
    head, nose, jaw, chin = dragon_head(s, "", (2.95, 5.45, 0), 0, -10, 2.0, colour, belly)
    s.limb = "tail"
    tail = scaled(s, [(-2.0, 2.1, 0, .72), (-3.4, 1.5, 0, .52), (-4.8, .85, 0, .36), (-6.1, .50, 0, .24), (-7.2, .45, 0, .15), (-8.1, .55, 0, .08)], colour, colour, dark, .25, f)
    s.tri((-8.0, .55, 0), (-8.5, .58, .42), (-9.1, .6, 0), .05, dark, .03)
    s.tri((-8.0, .55, 0), (-8.5, .58, -.42), (-9.1, .6, 0), .05, dark, .03)
    shoulder, elbow, wrist = vec(.6, 3.05, .55), vec(.25, 3.30, 2.1), vec(1.15, 3.40, 3.5)
    tips = [vec(.70, 3.40, 6.9), vec(-.95, 3.30, 6.3), vec(-1.95, 3.25, 4.8), vec(-2.1, 3.15, 3.0)]
    root = vec(-1.5, 2.95, .75)
    with s.both_sides():
        s.limb = "front*"
        s.chain([(1.0, 2.2, .7, .5), (.95, 1.35, 1.05, .34), (1.15, .3, 1.05, .24)], colour, .25, f)
        claws(s, 1.18, 1.06, .17, colour, "#1f1410")
        s.limb = "back*"
        s.ell((-1.75, 1.95, .65), (.8, .75, .42), colour, .25, f)
        s.chain([(-1.6, 1.7, .8, .55), (-1.2, 1.05, 1.1, .36), (-1.9, .70, 1.1, .25), (-1.6, .25, 1.1, .22)], colour, .25, f)
        claws(s, -1.6, 1.1, .17, colour, "#1f1410")
        s.limb = "wing*"
        s.chain([(*shoulder, .32), (*elbow, .20), (*wrist, .12)], colour, .1, .03, 3)
        s.cap(wrist, .07, wrist + vec(.42, .2, .1), .03, "#e2d6b4", 0)
        edge = [*tips, root]
        for tip in tips:
            s.chain([(*wrist, .10), (*((wrist + tip) / 2 + vec(0, .08, 0)), .075), (*tip, .045)], colour, .03, .02, 4)
        for i in range(4):  # the skin between its fingers, hollow at the edge
            a, b = edge[i], edge[i + 1]
            middle = (a + b) / 2
            middle = middle + ((wrist if i < 3 else elbow) - middle) * .2
            s.tri(wrist, a, middle, .036, skin, .01, 0, middle - wrist)
            s.tri(wrist, middle, b, .036, skin, .01, 0, b - wrist)
        s.tri(wrist, elbow, root, .036, skin, .01, 0, (-1, 0, -1))
        s.tri(elbow, shoulder, root, .036, skin, .01, 0, (-1, 0, -1))
    r = Rig()
    r.bone("hips", None, (-.6, 2.35, 0), (-2.0, 2.1, 0), .95)
    r.bone("chest", "hips", (-.4, 2.4, 0), (1.0, 2.6, 0), 1.0)
    last = add_neck(r, "", "chest", neck, .45)
    r.bone("head", last, head, nose, .35, "head")
    r.bone("jaw", "head", jaw, chin, .2, "jaw")
    r.line("tail", "hips", [p[:3] for p in tail[::4]], .5, "tail")
    r.pair("upper", "chest", (1.0, 2.2, .7), (.95, 1.35, 1.05), .45, "front*")
    r.pair("lower", "upper*", (.95, 1.35, 1.05), (1.15, .3, 1.05), .3, "front*")
    r.pair("paw", "lower*", (1.15, .3, 1.05), (1.7, .12, 1.1), .25, "front*")
    r.pair("thigh", "hips", (-1.6, 1.7, .8), (-1.2, 1.05, 1.1), .5, "back*")
    r.pair("shank", "thigh*", (-1.2, 1.05, 1.1), (-1.9, .70, 1.1), .3, "back*")
    r.pair("foot", "shank*", (-1.9, .70, 1.1), (-1.4, .2, 1.1), .28, "back*")
    r.pair("flank", "chest", shoulder, root, .35, "wing*")
    r.pair("arm", "chest", shoulder, elbow, .35, "wing*")
    r.pair("hand", "arm*", elbow, wrist, .3, "wing*")
    for i, tip in enumerate(tips):
        r.pair(f"finger{i}", "hand*", wrist, tip, .3, "wing*")
    legs = Legs({"FR": ("upperR", "lowerR", "pawR", (1.15, .3, 1.05), 0), "BL": ("thighL", "shankL", "footL", (-1.9, .70, -1.1), .06),
                 "FL": ("upperL", "lowerL", "pawL", (1.15, .3, -1.05), .5), "BR": ("thighR", "shankR", "footR", (-1.9, .70, 1.1), .56)})

    def wings(pose, folded, lift=0., late=0.):
        """`folded` from 0, spread, to 1, along the body. `lift` in degrees."""
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, roll=-sign * (lift + 26 * folded))
            pose.turn("arm" + side, yaw=sign * 56 * folded)
            pose.turn("hand" + side, yaw=-sign * 112 * folded, roll=-sign * late)
            for i, turn in enumerate((132, 104, 74, 46)):
                pose.turn(f"finger{i}{side}", yaw=sign * turn * folded, roll=-sign * (late * .8 - 30 * folded))

    def tail_sways(pose, t, much=6):
        for k in range(1, 7):
            pose.turn(f"tail{k}", yaw=much * wave(t, .1 * k))

    def curve(pose, low, high):
        """Bends the neck: its lower and its upper half."""
        for k in range(1, 6):
            pose.turn(f"neck{k}", pitch=low if k < 3 else high)

    def idle(pose, t):
        pose.move(y=.02 * wave(2 * t))
        curve(pose, 1 * wave(t), 1.5 * wave(2 * t, .1))
        pose.turn("neck1", yaw=5 * wave(t))
        pose.turn("head", yaw=16 * wave(t, .08), pitch=4 * wave(2 * t))
        pose.turn("jaw", pitch=20 + 3 * wave(2 * t))
        wings(pose, 1 - .04 * bump(t, .55, .65, .8))
        tail_sways(pose, t)
        legs.stand(pose)

    def graze(pose, t):  # sniffs at the ground
        down = ease(t, .1, .3) - ease(t, .75, .95)
        curve(pose, -30 * down, -17 * down)
        pose.turn("head", yaw=12 * wave(3 * t) * down, pitch=46 * down)
        pose.turn("jaw", pitch=20)
        wings(pose, 1)
        tail_sways(pose, t, 5)
        legs.stand(pose)

    def warn(pose, t):
        pose.turn("hips", pitch=3)
        curve(pose, 7, 3 + 2 * wave(2 * t))
        pose.turn("head", pitch=-12 + 5 * wave(2 * t), yaw=8 * wave(t))
        pose.turn("jaw", pitch=-8 + 5 * wave(4 * t))
        wings(pose, .25, 34 + 7 * wave(t), 8)
        tail_sways(pose, t, 10)
        legs.stand(pose)

    def walk(pose, t):
        pose.move(y=-.10 + .05 * wave(2 * t))
        pose.turn("hips", yaw=4 * wave(t))
        pose.turn("chest", yaw=-7 * wave(t))
        curve(pose, -4, 2 * wave(2 * t))
        pose.turn("head", yaw=4 * wave(t))
        pose.turn("jaw", pitch=21)
        wings(pose, 1)
        tail_sways(pose, t, 7)
        legs.walk(pose, t, 1.35, .40, .62)

    def run(pose, t):
        pose.move(y=.05 + .16 * wave(t, .1))
        pose.turn("hips", pitch=5 * wave(t))
        pose.turn("chest", pitch=-8 * wave(t))
        curve(pose, -11, -4 + 3 * wave(t))
        pose.turn("head", pitch=24)
        pose.turn("jaw", pitch=10)
        wings(pose, .85, 8)
        tail_sways(pose, t, 5)
        legs.walk(pose, t, 1.7, .55, .42, {"FR": .5, "FL": .6, "BR": 0, "BL": .1})

    def fly(pose, t):
        pose.move(y=.35 * wave(t, .5))
        curve(pose, -15, -8 + 2 * wave(t, .3))
        pose.turn("head", pitch=36)
        pose.turn("jaw", pitch=18)
        wings(pose, 0, 6 + 30 * wave(t), 18 * wave(t, .16))
        for k in range(1, 7):
            pose.turn(f"tail{k}", pitch=(-4 if k < 3 else 2) + 2.5 * wave(t, .1 * k))
        for side in "RL":
            pose.turn("upper" + side, pitch=-50)
            pose.turn("lower" + side, pitch=62)
            pose.turn("paw" + side, pitch=-40)
            pose.turn("thigh" + side, pitch=-42)
            pose.turn("shank" + side, pitch=-14)
            pose.turn("foot" + side, pitch=-24)

    def attack(pose, t):
        back, bite = bump(t, 0, .3, .46), bump(t, .36, .5, .95)
        pose.move(x=-.2 * back + .5 * bite, y=-.05 - .12 * bite)
        pose.turn("chest", pitch=6 * back - 5 * bite)
        curve(pose, 13 * back - 28 * bite, -6 * back - 8 * bite)
        pose.turn("head", pitch=-10 * back + 40 * bite)
        pose.turn("jaw", pitch=18 - 34 * back)
        wings(pose, 1 - .5 * max(back, bite), 24 * back, 6 * back)
        tail_sways(pose, t, 10)
        legs.stand(pose, {"FR": (.55 * bite, .5 * bump(t, .25, .4, .55), 0)})

    def breath(pose, t):  # draws in air, and then the fire comes
        back, out = bump(t, 0, .28, .42), ease(t, .3, .42) - ease(t, .88, 1)
        pose.turn("chest", pitch=7 * back - 3 * out)
        curve(pose, 14 * back - 17 * out, 4 * back - 5 * out)
        pose.turn("head", pitch=-16 * back + 14 * out, yaw=16 * wave(1.4 * (t - .4)) * out)
        pose.turn("jaw", pitch=20 - 34 * out)
        wings(pose, 1 - .75 * max(back, out), 30 * max(back, out) + 4 * wave(3 * t), 6)
        tail_sways(pose, t, 8)
        legs.stand(pose)

    def death(pose, t):
        down = ease(t, .1, .6)
        pose.move(y=-1.05 * down)
        pose.turn("hips", roll=9 * down)
        legs.stand(pose, {name: ((.5 if name[0] == "F" else -.2) * down, (0 if name[0] == "F" else -.35) * down, .55 * down * (1 if name[1] == "R" else -1))
                          for name in ("FR", "FL", "BR", "BL")})
        fall_ = ease(t, .1, .8)
        pose.lay("neck", (1, 0, .35), fall_, .42)
        pose.aim("head", (1, .02, .5), fall_)
        pose.turn("jaw", pitch=12)
        wings(pose, 1 - .55 * ease(t, .1, .6), 10 * bump(t, .1, .3, .6) - 26 * ease(t, .3, .85))
        pose.lay("tail", (-1, 0, .3), ease(t, .3, 1), .2)

    return Kind(s, r, {"idle-loop": (5, idle), "graze-loop": (6, graze), "warn-loop": (2.4, warn), "walk-loop": (2.0, walk), "run-loop": (1.0, run),
                       "fly-loop": (1.5, fly), "attack": (1.5, attack), "breath": (2.6, breath), "death": (2.2, death)},
                {"walk": 1.35 / .62, "run": 1.7 / .42}, 2.5, 9500, .0105, 1024, .06, shrink=.30)


BOSSES = {"minotaur": minotaur, "stone_giant": stone_giant, "forest_guardian": forest_guardian, "hydra": hydra, "dragon": dragon}
