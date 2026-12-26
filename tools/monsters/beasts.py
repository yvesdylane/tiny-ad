"""The beasts: giant rat, giant spider and griffin. Their shapes are those of the approved sketches."""
import math

from .kind import Kind, eye, feather, paw, toes
from .moves import Legs, bump, ease, fall, wave
from .rig import Rig
from .shape import Shape, vec

# Giant rat

def rat():
    s = Shape()
    coat, skin, fur = "#5c4c3e", "#b98577", .035
    s.chain([(-.32, .19, 0, .13), (-.16, .24, 0, .155), (.03, .22, 0, .13), (.15, .21, 0, .10)], coat, .05, fur)
    s.ell((-.05, .13, 0), (.22, .07, .11), "#8f7c67", .05, fur)
    s.limb = "head"
    s.cap((.14, .215, 0), .095, (.27, .20, 0), .075, coat, .05, fur * .7)
    s.cap((.26, .195, 0), .07, (.42, .15, 0), .026, coat, .04, fur * .5)
    s.ell((.44, .15, 0), (.016, .015, .018), skin, .006)
    s.cap((.405, .128, 0), .012, (.418, .092, 0), .007, "#efdba0", .002)
    with s.both_sides():
        eye(s, (.315, .215, .047), .015, "#5a0f0a", coat)
        s.ell((.20, .295, .075), (.018, .058, .052), skin, .012, 0, yaw=25)
        s.ell((.19, .295, .075), (.018, .064, .057), coat, .01, .01, yaw=25)
    s.limb = "tail"
    tail = [(-.40, .18, 0, .038), (-.58, .09, 0, .030), (-.76, .05, 0, .024), (-.94, .06, 0, .017), (-1.08, .10, 0, .008)]
    s.chain(tail, skin, .02)
    with s.both_sides():
        s.limb = "front*"
        s.chain([(.08, .17, .085, .05), (.05, .10, .105, .028), (.10, .035, .11, .019)], coat, .03, .015, 3, skin)
        toes(s, (.10, .025, .11), skin)
        s.limb = "back*"
        s.ell((-.22, .14, .10), (.12, .10, .055), coat, .04, fur)
        s.chain([(-.22, .14, .11, .07), (-.14, .08, .135, .035), (-.21, .035, .14, .021)], coat, .03, .015, 3, skin)
        toes(s, (-.20, .025, .14), skin)

    r = Rig()
    r.bone("hips", None, (-.16, .22, 0), (-.34, .19, 0), .14)
    r.bone("chest", "hips", (-.12, .23, 0), (.12, .21, 0), .13)
    r.bone("head", "chest", (.14, .215, 0), (.42, .15, 0), .08, "head")
    r.line("tail", "hips", [p[:3] for p in tail], .05, "tail")
    r.pair("arm", "chest", (.08, .17, .085), (.05, .10, .105), .04, "front*")
    r.pair("hand", "arm*", (.05, .10, .105), (.10, .035, .11), .03, "front*")
    r.pair("thigh", "hips", (-.22, .14, .11), (-.14, .08, .135), .06, "back*")
    r.pair("foot", "thigh*", (-.14, .08, .135), (-.21, .035, .14), .03, "back*")
    legs = Legs({"FR": ("armR", "handR", None, (.10, .035, .11), 0), "BL": ("thighL", "footL", None, (-.21, .035, -.14), .06),
                 "FL": ("armL", "handL", None, (.10, .035, -.11), .5), "BR": ("thighR", "footR", None, (-.21, .035, .14), .56)})

    def tail_sways(pose, t, much=9):
        for i in range(4):
            pose.turn(f"tail{i + 1}", yaw=much * wave(t, .12 * i))

    def idle(pose, t):
        pose.move(y=.004 * wave(2 * t))
        pose.turn("head", yaw=16 * wave(t), pitch=6 * wave(3 * t))
        tail_sways(pose, t)
        legs.stand(pose)

    def graze(pose, t):
        pose.turn("chest", pitch=-5)
        pose.turn("head", yaw=9 * wave(t), pitch=-20 + 5 * wave(5 * t))
        tail_sways(pose, t, 6)
        legs.stand(pose)

    def walk(pose, t):
        pose.move(y=.006 * wave(2 * t))
        pose.turn("hips", yaw=5 * wave(t))
        pose.turn("chest", yaw=-9 * wave(t))
        pose.turn("head", yaw=4 * wave(t), pitch=3 * wave(2 * t))
        tail_sways(pose, t, 12)
        legs.walk(pose, t, .13, .035, .6)

    def run(pose, t):
        pose.move(y=.02 + .025 * wave(t, .1))
        pose.turn("hips", pitch=9 * wave(t))
        pose.turn("chest", pitch=-15 * wave(t))
        pose.turn("head", pitch=8 * wave(t))
        for i in range(4):
            pose.turn(f"tail{i + 1}", pitch=-6 * wave(t, .1 * i))
        legs.walk(pose, t, .19, .05, .42, {"FR": .5, "FL": .6, "BR": 0, "BL": .1})

    def attack(pose, t):
        back, bite = bump(t, 0, .25, .5), bump(t, .3, .5, .9)
        pose.move(x=-.05 * back + .16 * bite, y=.03 * bite)
        pose.turn("hips", pitch=12 * bite)
        pose.turn("head", pitch=26 * back - 14 * bite, yaw=12 * wave(t))
        tail_sways(pose, t, 14)
        legs.stand(pose, {"FR": (.12 * bite, .07 * bite, 0), "FL": (.10 * bite, .09 * bite, 0)})

    def death(pose, t):
        fall(pose, "hips", t, .13)
        pose.turn("head", pitch=-18 * ease(t, .2, .8))
        pose.turn_row("tail", yaw=-9 * ease(t, .2, 1))
        legs.let_go(pose, ease(t, .1, .7))

    return Kind(s, r, {"idle-loop": (3, idle), "graze-loop": (3, graze), "walk-loop": (.6, walk), "run-loop": (.34, run), "attack": (.8, attack),
                       "death": (.8, death)}, {"walk": .13 / .6, "run": .19 / .42}, 3.6, 2000, .008, grain=2)


# Giant spider

def spider():
    s = Shape()
    coat, band, fur = "#3a2b22", "#7a5a36", .05
    s.limb = "back"
    s.ell((-.42, .62, 0), (.42, .34, .36), coat, .05, fur, pitch=-10)
    for x, y, size in ((-.62, .93, .07), (-.44, .965, .08), (-.27, .92, .06)):
        s.ell((x, y, 0), (size, .03, size * 1.5), "#c08a3a", .02, .03)
    s.ell((-.82, .52, 0), (.07, .06, .06), band, .03, .03)
    s.limb = "body"
    s.ell((.10, .50, 0), (.24, .17, .21), coat, .05, fur * .6)
    legs = {}
    r = Rig()
    r.bone("body", None, (.05, .50, 0), (.30, .50, 0), .2)
    r.bone("back", "body", (-.10, .54, 0), (-.80, .60, 0), .3, "back")
    with s.both_sides():
        s.limb = "fang*"
        s.chain([(.28, .50, .07, .07), (.38, .44, .075, .065), (.42, .34, .07, .045)], "#52301f", .02, .02)
        s.chain([(.42, .32, .07, .026), (.42, .24, .055, .018), (.38, .17, .035, .004)], "#140c0a", .004)
        s.limb = "body"
        for x, y, z, size in ((.325, .575, .035, .026), (.30, .60, .095, .021), (.265, .635, .045, .017), (.225, .635, .105, .015)):
            s.ell((x, y, z), (size,) * 3, "#5a1712", 0)
        s.limb = "feeler*"
        s.chain([(.27, .45, .13, .035), (.42, .52, .22, .03), (.53, .42, .24, .026), (.56, .28, .22, .02)], band, .02, .03)
        for i, (angle, length, knee) in enumerate(((36, 1.12, 1.0), (74, 1.0, 1.02), (112, 1.02, 1.0), (148, 1.25, 1.04))):
            s.limb = f"leg{i}*"
            dx, dz = math.cos(math.radians(angle)), math.sin(math.radians(angle))
            start = vec(.10 + .13 * dx, .48, .17 * dz)

            def at(out, y, start=start, dx=dx, dz=dz):
                return vec(start[0] + dx * out, y, start[2] + dz * out)
            line = s.chain([(*start, .05), (*at(.16 * length, .58), .052), (*at(.46 * length, knee), .046), (*at(.62 * length, knee - .05), .040),
                            (*at(.92 * length, .45), .028), (*at(1.02 * length, .16), .021), (*at(1.18 * length, .015), .010)], coat, .015, .045, 3)
            for j in (4, 10, 14):
                s.cap(line[j][:3], line[j][3] * 1.12, line[j + 1][:3], line[j + 1][3] * 1.12, band, .008, .04)
            high, low = at(.54 * length, knee), at(1.18 * length, .015)
            r.pair(f"upper{i}", "body", start, high, .05, f"leg{i}*")
            r.pair(f"lower{i}", f"upper{i}*", high, low, .04, f"leg{i}*")
            for side, sign, late in (("R", 1, (i % 2) * .5), ("L", -1, ((i + 1) % 2) * .5)):
                legs[f"{i}{side}"] = (f"upper{i}{side}", f"lower{i}{side}", None, (low[0], low[1], low[2] * sign), late + i * .04)
    r.pair("fang", "body", (.30, .50, .07), (.42, .24, .055), .06, "fang*")
    r.pair("feeler", "body", (.27, .45, .13), (.56, .28, .22), .04, "feeler*")
    legs = Legs(legs)

    def feel(pose, t, much=12):
        for side, late in (("R", 0), ("L", .4)):
            pose.turn("feeler" + side, pitch=much * wave(2 * t, late))
            pose.turn("fang" + side, pitch=5 * wave(3 * t, late))

    def idle(pose, t):
        pose.move(y=.02 * wave(t))
        pose.turn("back", pitch=3 * wave(t, .2))
        feel(pose, t)
        legs.stand(pose)

    def graze(pose, t):
        pose.move(y=-.10 + .012 * wave(t))
        pose.turn("body", pitch=-4)
        feel(pose, t, 20)
        legs.stand(pose, {"0R": (.04, .16 * bump(t, .2, .35, .5), 0)})

    def walk(pose, t):
        pose.move(y=.02 * wave(2 * t))
        pose.turn("body", yaw=2.5 * wave(t), roll=2 * wave(t, .25))
        pose.turn("back", yaw=-5 * wave(t), pitch=2 * wave(2 * t))
        feel(pose, t, 8)
        legs.walk(pose, t, .42, .20, .6)

    def run(pose, t):
        pose.move(y=-.04 + .03 * wave(2 * t))
        pose.turn("body", yaw=4 * wave(t), pitch=3)
        pose.turn("back", yaw=-8 * wave(t), pitch=4 * wave(2 * t))
        feel(pose, t, 8)
        legs.walk(pose, t, .58, .24, .5)

    def attack(pose, t):
        up, bite = bump(t, 0, .3, .55), bump(t, .35, .52, .95)
        pose.move(x=-.12 * up + .30 * bite, y=.14 * up - .10 * bite)
        pose.turn("body", pitch=26 * up - 12 * bite)
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("fang" + side, pitch=55 * up - 10 * bite, yaw=14 * sign * up)
            pose.turn("feeler" + side, pitch=40 * up)
        legs.stand(pose, {name: (.10 * up + .35 * bite, .75 * up + .18 * bite, 0) for name in ("0R", "0L")})

    def death(pose, t):
        # Onto its back, with the legs drawn in.
        over, fold = ease(t, .05, .6), ease(t, .3, 1)
        pose.turn("body", roll=172 * over)
        pose.move(y=-.13 * over + .35 * bump(t, 0, .3, .6))
        for i in range(4):
            for side in "RL":
                sign = 1 if side == "R" else -1
                pose.turn(f"upper{i}{side}", roll=78 * sign * fold)
                pose.turn(f"lower{i}{side}", roll=48 * sign * fold)

    return Kind(s, r, {"idle-loop": (2.6, idle), "graze-loop": (3.2, graze), "walk-loop": (1.1, walk), "run-loop": (.5, run), "attack": (.9, attack),
                       "death": (1.1, death)}, {"walk": .42 / .6, "run": .58 / .5}, 2.1, 3000, .011)


# Griffin

def griffin():
    s = Shape()
    coat, wing, white, claw, fur = "#b08748", "#6d4d2e", "#e6d9b8", "#d39a2c", .05
    s.chain([(-.78, 1.02, 0, .24), (-.45, 1.05, 0, .25), (0, 1.03, 0, .30), (.35, 1.12, 0, .32), (.52, 1.2, 0, .26)], coat, .09, fur)
    s.limb = "neck"
    s.chain([(.45, 1.2, 0, .29), (.68, 1.5, 0, .215), (.80, 1.75, 0, .175)], wing, .08, .12)
    s.chain([(.62, 1.1, 0, .2), (.80, 1.38, 0, .15), (.90, 1.66, 0, .12)], white, .08, .11)
    s.limb = "head"
    s.ell((.88, 1.84, 0), (.18, .155, .14), white, .05, .07)
    s.chain([(.99, 1.86, 0, .085), (1.12, 1.85, 0, .07), (1.21, 1.77, 0, .045), (1.225, 1.68, 0, .008)], claw, .012)
    s.cap((1.0, 1.785, 0), .055, (1.13, 1.755, 0), .025, "#b57f20", .01)
    with s.both_sides():
        s.ell((.985, 1.90, .098), (.026, .026, .02), "#2a1606", .004)
        s.cap((.90, 1.965, .10), .028, (1.04, 1.93, .085), .014, wing, .02, .03)
        s.tri((.74, 1.95, .07), (.84, 1.98, .10), (.66, 2.16, .12), .018, wing, .02, .06)
    s.limb = "tail"
    tail = [(-1.0, 1.08, 0, .045), (-1.22, .92, 0, .036), (-1.42, .68, 0, .03), (-1.66, .60, 0, .027), (-1.86, .72, 0, .025)]
    s.chain(tail, coat, .03, .02)
    s.ell((-1.92, .80, 0), (.075, .13, .075), wing, .03, .12, flow=(-.2, 1, 0))
    with s.both_sides():
        s.limb = "front*"
        s.chain([(.42, .98, .19, .17), (.38, .64, .21, .105), (.42, .42, .21, .07)], wing, .09, .09)
        s.chain([(.42, .45, .21, .055), (.46, .07, .21, .045)], claw, .02)
        for t in (-.55, 0, .55):
            a = vec(.46, .06, .21)
            b = a + vec(.19 * math.cos(t), -.025, .19 * math.sin(t))
            s.cap(a, .043, b, .034, claw, .02)
            s.cap(b, .03, b + vec(.09 * math.cos(t), -.02, .09 * math.sin(t)), .004, "#1d1510", 0)
        s.limb = "back*"
        s.ell((-.68, .88, .15), (.22, .27, .13), coat, .10, fur)
        s.chain([(-.66, .80, .18, .15), (-.58, .56, .18, .085), (-.78, .34, .18, .055), (-.70, .09, .18, .06)], coat, .05, .03, 3)
        paw(s, (-.70, .08, .18), .06, coat)
        # The wing, spread. Feathers in two rows, the long ones at its tip.
        shoulder, elbow, wrist, tip = vec(.25, 1.30, .18), vec(.06, 1.42, .72), vec(.30, 1.46, 1.22), vec(.30, 1.46, 1.62)
        s.limb = "arm*"
        s.chain([(*shoulder, .15), (*elbow, .10)], wing, .08, .09)
        s.limb = "hand*"
        s.chain([(*elbow, .10), (*wrist, .07)], wing, .05, .09)
        s.limb = "tip*"
        s.chain([(*wrist, .07), (*tip, .035)], wing, .03, .09)
        for i in range(9):  # those of the hand
            t = i / 8
            feather(s, wrist + (tip - wrist) * (1 - t) ** 1.2, vec(-.12 - .95 * t, 0, 1.0 - .72 * t), 1.12 - .16 * t, i, wing)
        s.limb = "plume*"
        for i in range(10):
            t = i / 9
            feather(s, wrist * (1 - t) + shoulder * t * .75 + elbow * t * .25, vec(-1, -.01, .26 - .30 * t), .88 - .10 * t, i, wing)
        for i in range(10):  # the short ones over them
            t = i / 9
            feather(s, wrist * (1 - t) + shoulder * t * .8 + elbow * t * .2 + vec(.05, .035, 0), vec(-1, .0, .35 - .4 * t), .46, i, coat, "#c49a58", coat)

    r = Rig()
    r.bone("hips", None, (-.25, 1.05, 0), (-.80, 1.02, 0), .26)
    r.bone("chest", "hips", (-.15, 1.05, 0), (.45, 1.15, 0), .30)
    r.bone("neck", "chest", (.48, 1.22, 0), (.80, 1.70, 0), .2, "neck")
    r.bone("head", "neck", (.82, 1.76, 0), (1.15, 1.84, 0), .14, "head")
    r.line("tail", "hips", [p[:3] for p in tail], .06, "tail")
    r.pair("upper", "chest", (.42, .98, .19), (.38, .64, .21), .12, "front*")
    r.pair("lower", "upper*", (.38, .64, .21), (.46, .07, .21), .07, "front*")
    r.pair("thigh", "hips", (-.66, .80, .18), (-.58, .56, .18), .14, "back*")
    r.pair("shank", "thigh*", (-.58, .56, .18), (-.78, .34, .18), .08, "back*")
    r.pair("foot", "shank*", (-.78, .34, .18), (-.70, .07, .18), .06, "back*")
    r.pair("arm", "chest", shoulder, elbow, .12, "arm*")
    r.pair("hand", "arm*", elbow, wrist, .1, "hand*")
    r.pair("tip", "hand*", wrist, tip, .1, "tip*")
    r.pair("plume", "hand*", (elbow + shoulder) / 2, (elbow + shoulder) / 2 + vec(-.8, 0, .1), .2, "plume*")
    legs = Legs({"FR": ("upperR", "lowerR", None, (.46, .07, .21), 0), "BL": ("thighL", "shankL", "footL", (-.78, .34, -.18), .06),
                 "FL": ("upperL", "lowerL", None, (.46, .07, -.21), .5), "BR": ("thighR", "shankR", "footR", (-.78, .34, .18), .56)})

    def wings(pose, folded, lift=0., late=0.):
        """`folded` from 0, spread, to 1, along the body. `lift` in degrees."""
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, roll=-sign * (lift + 6 * folded))
            pose.turn("arm" + side, roll=sign * 62 * folded)
            pose.turn("arm" + side, yaw=sign * 62 * folded)
            pose.turn("hand" + side, yaw=-sign * 128 * folded, roll=-sign * late)
            pose.turn("plume" + side, yaw=sign * 72 * folded)
            pose.turn("tip" + side, yaw=sign * 128 * folded, roll=-sign * late)

    def tail_sways(pose, t, much=9):
        for i in range(4):
            pose.turn(f"tail{i + 1}", yaw=much * wave(t, .12 * i))

    def idle(pose, t):
        pose.move(y=.008 * wave(2 * t))
        pose.turn("neck", yaw=14 * wave(t), pitch=3 * wave(2 * t))
        pose.turn("head", yaw=16 * wave(t, .05))
        wings(pose, 1 - .06 * bump(t, .6, .7, .8))
        tail_sways(pose, t)
        legs.stand(pose)

    def graze(pose, t):  # combs its feathers
        down = ease(t, .1, .25) - ease(t, .75, .9)
        pose.turn("neck", yaw=70 * down, pitch=-18 * down)
        pose.turn("head", yaw=60 * down, pitch=-20 * down + 9 * wave(6 * t) * down)
        wings(pose, 1 - .10 * down)
        tail_sways(pose, t, 6)
        legs.stand(pose)

    def warn(pose, t):
        pose.turn("hips", pitch=4)
        pose.turn("neck", pitch=10 + 3 * wave(2 * t))
        pose.turn("head", pitch=-14 + 8 * wave(2 * t), yaw=8 * wave(t))
        wings(pose, .18, 48 + 9 * wave(t), 8)
        tail_sways(pose, t, 16)
        legs.stand(pose)

    def walk(pose, t):
        pose.move(y=.015 * wave(2 * t))
        pose.turn("hips", yaw=3 * wave(t))
        pose.turn("chest", yaw=-6 * wave(t))
        pose.turn("neck", yaw=3 * wave(t), pitch=3 * wave(2 * t))
        wings(pose, 1)
        tail_sways(pose, t, 9)
        legs.walk(pose, t, .50, .13, .62)

    def run(pose, t):
        pose.move(y=.07 + .08 * wave(t, .1))
        pose.turn("hips", pitch=8 * wave(t))
        pose.turn("chest", pitch=-13 * wave(t))
        pose.turn("neck", pitch=-14 + 8 * wave(t))
        wings(pose, .92)
        for i in range(4):
            pose.turn(f"tail{i + 1}", pitch=-6 * wave(t, .1 * i))
        legs.walk(pose, t, .70, .20, .40, {"FR": .5, "FL": .6, "BR": 0, "BL": .1})

    def fly(pose, t):
        pose.move(y=.12 * wave(t, .5))
        pose.turn("hips", pitch=4)
        pose.turn("neck", pitch=-32)
        pose.turn("head", pitch=24)
        wings(pose, .05, 8 + 38 * wave(t), 22 * wave(t, .16))
        tail_sways(pose, t, 5)
        for side in "RL":
            pose.turn("upper" + side, pitch=-55)
            pose.turn("lower" + side, pitch=70)
            pose.turn("thigh" + side, pitch=-50)
            pose.turn("shank" + side, pitch=-12)
            pose.turn("foot" + side, pitch=-30)

    def attack(pose, t):
        up, strike = bump(t, 0, .3, .5), bump(t, .35, .5, .95)
        pose.move(x=-.08 * up + .34 * strike, y=.06 * up)
        pose.turn("hips", pitch=22 * up)
        pose.turn("neck", pitch=16 * up - 46 * strike)
        pose.turn("head", pitch=-14 * up + 10 * strike)
        wings(pose, 1 - .8 * max(up, strike), 42 * up + 12 * strike, 10 * up)
        tail_sways(pose, t, 16)
        legs.stand(pose, {"FR": (.10 * up + .55 * strike, .62 * up + .10 * strike, 0), "FL": (.05 * up + .28 * strike, .42 * up + .04 * strike, 0)})

    def death(pose, t):
        fall(pose, "hips", t, .30)
        pose.turn("neck", pitch=-30 * ease(t, .2, .8), yaw=14 * ease(t, .3, 1))
        wings(pose, 1 - .45 * ease(t, .1, .5) + .15 * ease(t, .5, 1), 0)
        pose.turn_row("tail", yaw=-10 * ease(t, .2, 1))
        legs.let_go(pose, ease(t, .1, .7), 30)

    return Kind(s, r, {"idle-loop": (4, idle), "graze-loop": (4.5, graze), "warn-loop": (1.8, warn), "walk-loop": (1.5, walk), "run-loop": (.75, run),
                       "fly-loop": (.9, fly), "attack": (1.1, attack), "death": (1.2, death)},
                {"walk": .50 / .62, "run": .70 / .40}, 2.3, 4600, .012, 1024)


BEASTS = {"rat": rat, "spider": spider, "griffin": griffin}
