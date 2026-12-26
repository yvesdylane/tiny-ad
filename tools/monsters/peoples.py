"""The monsters that live in towns: goblins, orcs, lizardfolk and centaurs."""
import math

from .kind import Kind, toes
from .moves import Legs, bump, ease, wave
from .rig import Rig
from .shape import Shape, unit, vec


class Body:
    """The joints of someone on two legs, those of the right side. Everyone here has the same bones."""

    def __init__(self, hip, knee, ankle, shoulder, elbow, wrist, waist, chest, neck, head, width, toe=None):
        self.hip, self.knee, self.ankle = vec(*hip), vec(*knee), vec(*ankle)
        self.shoulder, self.elbow, self.wrist = vec(*shoulder), vec(*elbow), vec(*wrist)
        self.waist, self.chest, self.neck, self.head = vec(*waist), vec(*chest), vec(*neck), vec(*head)
        self.width = width  # of a leg at the hip
        self.toe = vec(*toe) if toe else self.ankle + vec(.14, -.04, 0)

    def rig(self):
        r, w = Rig(), self.width
        r.bone("hips", None, self.waist, self.waist + vec(.01, -.12, 0), w * 1.5)
        r.bone("chest", "hips", self.waist + vec(0, .04, 0), self.chest, w * 1.7)
        r.bone("head", "chest", self.neck, self.head, w * 1.5, "head")
        r.pair("arm", "chest", self.shoulder, self.elbow, w * .8, "arm*")
        r.pair("fore", "arm*", self.elbow, self.wrist, w * .6, "arm*")
        r.pair("hand", "fore*", self.wrist, self.wrist + vec(.06, -.03, 0), w * .6, "hand*")
        r.pair("thigh", "hips", self.hip, self.knee, w, "leg*")
        r.pair("shin", "thigh*", self.knee, self.ankle, w * .7, "leg*")
        r.pair("foot", "shin*", self.ankle, self.toe, w * .6, "foot*")
        return r

    def legs(self):
        return Legs({side: (f"thigh{side}", f"shin{side}", f"foot{side}", self.ankle * vec(1, 1, sign), late)
                     for side, sign, late in (("R", 1, 0), ("L", -1, .5))})

    def moves(self, stride, rounds, armed="chop", tail=False, lean=8, warns=False, slow=1.0):
        """The movements they share. `armed` is how the right hand strikes: chop, or thrust with a spear."""
        legs = self.legs()
        size = length(self.hip - self.ankle)
        high = self.waist[1]

        def swish(pose, t, much=6):
            if tail:
                for i in range(5):
                    pose.turn(f"tail{i + 1}", yaw=much * wave(t, .1 * i))

        def rest(pose, t):
            """How the arms hang. The hands are never quite still."""
            pose.turn("foreR", pitch=22 + 3 * wave(t))
            pose.turn("foreL", pitch=14 + 3 * wave(t, .3))
            if armed == "thrust":
                pose.point("handR", pitch=-4 + 2 * wave(t))
                pose.point("handL")

        def idle(pose, t):
            pose.move(y=-size * .02 + size * .008 * wave(2 * t))
            pose.turn("chest", pitch=-lean * .5 + 1.5 * wave(2 * t, .1), yaw=4 * wave(t))
            pose.turn("head", yaw=22 * wave(t, .1), pitch=lean * .4)
            rest(pose, t)
            swish(pose, t)
            legs.stand(pose)

        def graze(pose, t):  # looks at the ground, scratches itself
            down, up = bump(t, .05, .2, .45), bump(t, .5, .62, .95)
            pose.move(y=-size * (.02 + .10 * down))
            pose.turn("chest", pitch=-lean * .5 - 24 * down)
            pose.turn("head", yaw=20 * wave(2 * t) * down, pitch=-14 * down + 5 * up)
            rest(pose, t)
            pose.turn("armL", pitch=88 * up)
            pose.turn("foreL", pitch=(72 + 10 * wave(8 * t)) * up)
            swish(pose, t)
            legs.stand(pose)

        def walk(pose, t):
            pose.move(y=-size * .05 + size * .025 * wave(2 * t, .1))
            pose.turn("hips", yaw=7 * wave(t, .25))
            pose.turn("chest", yaw=-13 * wave(t, .25), pitch=-lean)
            pose.turn("head", yaw=6 * wave(t, .25), pitch=lean * .7)
            rest(pose, t)
            pose.turn("armR", pitch=-20 * wave(t, .75))
            pose.turn("armL", pitch=20 * wave(t, .75))
            if armed == "thrust":
                pose.point("handR", pitch=-8)
                pose.point("handL")
            swish(pose, t, 9)
            legs.walk(pose, t, stride, size * .16, .58)

        def run(pose, t):
            pose.move(y=-size * .08 + size * .06 * wave(2 * t, .05))
            pose.turn("hips", yaw=10 * wave(t, .25))
            pose.turn("chest", yaw=-20 * wave(t, .25), pitch=-lean - 14)
            pose.turn("head", yaw=10 * wave(t, .25), pitch=lean * .6 + 10)
            for side, sign in (("R", -1), ("L", 1)):
                pose.turn("arm" + side, pitch=sign * 36 * wave(t, .75))
                pose.turn("fore" + side, pitch=62)
            if armed == "thrust":
                pose.point("handR", pitch=-58)
                pose.point("handL", pitch=-10)
            swish(pose, t, 9)
            legs.walk(pose, t, stride * 1.3, size * .30, .38)

        def attack(pose, t):
            up, strike = bump(t, 0, .32, .5), bump(t, .38, .52, .95)
            pose.move(x=size * (-.05 * up + .16 * strike), y=-size * (.03 + .08 * strike))
            if armed == "chop":
                pose.turn("chest", yaw=24 * up - 26 * strike, pitch=10 * up - 26 * strike)
                pose.turn("armR", pitch=158 * up + 62 * strike)
                pose.turn("foreR", pitch=22 + 46 * up - 12 * strike)
                pose.turn("handR", pitch=-26 * strike)
                pose.turn("armL", pitch=34 * up - 24 * strike)
                pose.turn("foreL", pitch=50)
            else:
                pose.turn("chest", yaw=30 * up - 26 * strike, pitch=-6 - 12 * strike)
                level = ease(t, 0, .25) - ease(t, .8, 1)
                goal = self.wrist + (vec(-.34, .26, .06) * up + vec(.52, .28, -.10) * strike) * size
                pose.reach("armR", "foreR", goal)
                pose.point("handR", pitch=-88 * level)
                pose.turn("armL", pitch=34 + 10 * up)
                pose.turn("foreL", pitch=58)
                pose.point("handL")
            pose.turn("head", pitch=6 * up + 12 * strike)
            swish(pose, t, 12)
            legs.stand(pose, {"R": (-size * .16, 0, 0), "L": (size * .20 + size * .10 * strike, size * .12 * bump(t, .3, .42, .52), 0)})

        def warn(pose, t):
            pose.move(y=-size * .05)
            pose.turn("chest", pitch=-10, yaw=10)
            pose.turn("head", pitch=6 + 5 * wave(3 * t), yaw=-8)
            shake = 10 * wave(2 * t)
            pose.turn("armR", pitch=112 + shake)
            pose.turn("foreR", pitch=50)
            pose.turn("armL", pitch=40)
            pose.turn("foreL", pitch=52)
            if armed == "thrust":
                pose.point("handR", pitch=-62 + shake)
                pose.point("handL")
            swish(pose, t, 14)
            legs.stand(pose, {"R": (-size * .15, 0, 0), "L": (size * .18, 0, 0)})

        def death(pose, t):
            knees, down = ease(t, 0, .4), ease(t, .25, .85)
            pose.turn("hips", pitch=88 * down, roll=10 * down)
            pose.move(y=-size * .22 * knees * (1 - down) - (high - self.width * 1.5) * down, x=-size * .25 * down)
            pose.turn("chest", pitch=-14 * knees * (1 - down))
            pose.turn("head", yaw=36 * down, pitch=-10 * knees)
            for side, sign in (("R", 1), ("L", -1)):
                pose.turn("arm" + side, roll=-sign * 58 * down, pitch=-20 * down)
                pose.turn("fore" + side, pitch=24 * down)
                pose.turn("thigh" + side, pitch=34 * knees * (1 - .8 * down), roll=-sign * 9 * down)
                pose.turn("shin" + side, pitch=-58 * knees * (1 - .8 * down))
            swish(pose, .2, 10 * down)

        clips = {"idle-loop": (3.4, idle), "graze-loop": (4.2, graze), "walk-loop": (rounds[0], walk), "run-loop": (rounds[1], run),
                 "attack": (1.1 * slow, attack), "death": (1.2, death)}
        if warns:
            clips["warn-loop"] = (1.8, warn)
        return clips, {"walk": stride / .58, "run": stride * 1.3 / .38}


def length(a):
    return float((a @ a) ** .5)


def hand(s, wrist, r, colour):
    """A fist around something."""
    x, y, z = wrist
    s.ell((x + r * .3, y - r * .5, z), (r * 1.0, r * .95, r * .8), colour, r * .5)
    for i in range(4):
        s.cap((x + r * .8, y + r * (.05 - .40 * i), z + r * .5), r * .27, (x + r * 1.15, y + r * (.0 - .40 * i), z - r * .3), r * .25, colour, r * .1)
    return vec(x + r * .55, y - r * .5, z)


def goblin():
    s = Shape()
    skin, cloth, f = "#7c8a4c", "#6a4a30", .006
    b = Body((-.03, .42, .09), (.05, .25, .115), (-.03, .07, .12), (.05, .83, .15), (-.03, .65, .235), (.06, .49, .27),
             (-.04, .50, 0), (.07, .84, 0), (.10, .92, 0), (.20, 1.05, 0), .075)
    s.chain([(-.04, .48, 0, .13), (-.03, .62, 0, .145), (.03, .78, 0, .13), (.08, .86, 0, .09)], cloth, .05, .02)
    s.cap((-.04, .36, 0), .15, (-.03, .50, 0), .14, cloth, .05, .03)
    for i in range(9):  # rags
        a, w = i / 9 * math.tau, .8
        s.tri((-.04 + .14 * math.cos(a), .40, .14 * math.sin(a)), (-.04 + .14 * math.cos(a + w), .40, .14 * math.sin(a + w)),
              (-.04 + .17 * math.cos(a + .4), .24 + .04 * (i % 3), .17 * math.sin(a + .4)), .012, cloth, .02, .03)
    s.box((-.035, .52, 0), (.15, .028, .15), "#33241a", .01, .03)
    s.box((.115, .52, 0), (.012, .035, .04), "#b08a3e", 0, .008)
    s.ell((-.21, .84, 0), (.14, .18, .17), "#93774c", .02, .012, pitch=10)  # its bag
    s.cap((-.17, 1.02, 0), .05, (-.13, 1.06, .02), .03, "#93774c", .04)
    s.cap((-.05, .93, .10), .02, (.13, .62, .11), .018, "#33241a", .01)
    s.limb = "head"
    s.cap((.08, .88, 0), .065, (.15, .98, 0), .07, skin, .04, f)
    s.ell((.18, 1.05, 0), (.145, .125, .14), skin, .04, f)
    s.ell((.25, .975, 0), (.085, .05, .09), skin, .04, f)
    s.ell((.24, 1.105, 0), (.08, .03, .115), skin, .03)
    s.chain([(.31, 1.06, 0, .026), (.40, 1.03, 0, .028), (.455, .975, 0, .020)], "#8f8c50", .02)
    s.cut((.335, .965, 0), (.04, .014, .07), "#3a1512", .006, pitch=8)
    with s.both_sides():
        s.cap((.33, .968, .035), .009, (.337, .99, .036), .002, "#efe6c4", 0)
        s.ell((.305, 1.07, .062), (.024, .024, .024), "#e8c23a", .002)
        s.ell((.326, 1.071, .066), (.007, .013, .007), "#120c08", 0)
        s.tri((.14, 1.12, .12), (.17, 1.0, .12), (.02, 1.17, .40), .014, skin, .02)
        s.tri((.145, 1.09, .135), (.165, 1.02, .135), (.05, 1.14, .34), .012, "#a8855c", .004)
    for i in range(7):
        s.cap((.14 - .02 * i, 1.16 - .0024 * i * i, (i % 3 - 1) * .03), .012, (.03 - .05 * i, 1.22 + .03 * (i % 2), (i % 3 - 1) * .06), .004, "#241a12", .01, .04)
    with s.both_sides():
        s.limb = "arm*"
        s.ell((.05, .83, .13), (.06, .055, .06), skin, .04)
        s.chain([(*b.shoulder, .052), (*b.elbow, .040), (*b.wrist, .033)], skin, .03, f)
        s.limb = "hand*"
        grip = hand(s, b.wrist, .042, skin)
        s.limb = "leg*"
        s.chain([(*b.hip, .075), (*b.knee, .05), (*b.ankle, .035)], skin, .03, f)
        s.limb = "foot*"
        s.cap(b.ankle, .038, b.ankle + vec(.10, -.035, .006), .032, skin, .03)
        toes(s, b.ankle + vec(.11, -.05, .006), skin)
    s.limb = "handR"
    way = unit(vec(1, .55, 0))
    s.cap(grip - way * .06, .015, grip + way * .07, .015, "#4a3020", 0)
    s.tri(grip + way * .07 + vec(-.03, .04, 0), grip + way * .07 + vec(.03, -.04, 0), grip + way * .33, .008, "#aab0ad", .003)
    clips, rounds = b.moves(.30, (.8, .46), lean=12, slow=.8)
    return Kind(s, b.rig(), clips, rounds, 2.5, 3000, .009, grain=1.4)


def orc():
    s = Shape()
    skin, iron, hide, f = "#77805a", "#7b7f80", "#4b3424", .006
    b = Body((-.03, .86, .15), (.05, .50, .20), (-.05, .13, .22), (.02, 1.58, .36), (-.02, 1.26, .50), (.10, .98, .52),
             (-.02, 1.0, 0), (.05, 1.52, 0), (.09, 1.66, 0), (.22, 1.85, 0), .155)
    s.chain([(-.03, .95, 0, .22), (0, 1.15, 0, .225), (.05, 1.42, 0, .27), (.05, 1.55, 0, .20)], hide, .08, .01)
    s.ell((.10, 1.42, 0), (.24, .23, .30), iron, .03)
    s.ell((.02, 1.60, 0), (.17, .13, .27), skin, .08, f)
    s.box((-.02, 1.02, 0), (.235, .055, .25), "#2f2118", .01, .05)
    s.ell((.225, 1.02, 0), (.02, .06, .07), "#a5803a", 0)
    for z in (-.16, -.055, .055, .16):
        s.box((.19 - .12 * abs(z), .83, z), (.022, .15, .048), hide, .004, .012, pitch=-6)
    for z in (-.16, 0, .16):
        s.box((-.22, .83, z), (.022, .16, .07), hide, .004, .012, pitch=6)
    s.cap((-.02, .80, 0), .20, (-.02, .95, 0), .20, "#3b2a20", .04, .02)
    s.limb = "head"
    s.cap((.08, 1.62, 0), .15, (.17, 1.74, 0), .135, skin, .06, f)
    s.ell((.20, 1.84, 0), (.155, .165, .135), skin, .05, f)
    s.ell((.28, 1.735, 0), (.11, .075, .115), skin, .05, f)
    s.ell((.30, 1.875, 0), (.06, .032, .115), skin, .03)
    s.ell((.36, 1.80, 0), (.038, .034, .045), skin, .02)
    s.cut((.375, 1.742, 0), (.05, .012, .085), "#2c100d", .008)
    s.chain([(.18, 2.0, 0, .05), (.05, 2.05, 0, .06), (-.08, 1.95, 0, .05), (-.12, 1.78, 0, .02)], "#1b1410", .02, .10)
    with s.both_sides():
        s.ell((.325, 1.838, .055), (.02, .015, .02), "#d9a52a", .002)
        s.ell((.342, 1.838, .057), (.008, .009, .008), "#120c08", 0)
        s.chain([(.355, 1.72, .060, .017), (.375, 1.77, .066, .013), (.365, 1.82, .07, .003)], "#efe6c8", .003)
        s.tri((.19, 1.87, .12), (.20, 1.80, .125), (.10, 1.92, .235), .014, skin, .015)
        s.limb = "arm*"
        s.ell((.02, 1.60, .31), (.15, .13, .13), skin, .06, f)
        s.ell((.02, 1.66, .34), (.18, .115, .16), iron, 0, roll=20)
        for x in (-.08, .02, .12):
            s.cap((x, 1.74, .38), .03, (x * 1.3, 1.86, .44), .003, "#c9bfa6", .006)
        s.chain([(*b.shoulder, .125), (*b.elbow, .10), (*b.wrist, .072)], skin, .05, f)
        s.cap(b.elbow * .75 + b.wrist * .25, .10, b.elbow * .1 + b.wrist * .9, .085, "#33251a", .004)
        s.limb = "hand*"
        grip = hand(s, b.wrist, .085, skin)
        s.limb = "leg*"
        s.chain([(*b.hip, .155), (*b.knee, .105), (*b.ankle, .07)], skin, .05, f)
        s.cap(b.ankle + vec(0, .03, 0), .095, b.knee * .8 + b.ankle * .2, .115, "#33251a", .01)
        s.limb = "foot*"
        s.cap(b.ankle + vec(-.01, -.02, 0), .085, b.ankle + vec(.17, -.075, .015), .062, "#33251a", .06)
    s.limb = "handR"
    way = unit(vec(1, .5, 0))
    low, high = grip - way * .34, grip + way * .86
    s.cap(low, .024, high, .024, "#6b4a2c", 0)
    side, middle = unit(vec(-way[1], way[0], 0)), high - way * .16
    for sign, wide in ((1, .22), (-1, .32)):
        far = middle + side * sign * wide
        s.tri(middle - way * .09, middle + way * .09, far - way * .20, .014, iron, .008)
        s.tri(middle + way * .09, far - way * .20, far + way * .18, .014, iron, .008)
    clips, rounds = b.moves(.56, (1.1, .62), lean=8, warns=True)
    return Kind(s, b.rig(), clips, rounds, 2.5, 3600, .013)


def lizardfolk():
    s = Shape()
    skin, belly, dark, f = "#5d7a5a", "#c2b683", "#3b5344", 0
    b = Body((-.05, .84, .12), (.10, .55, .16), (-.08, .10, .16), (.06, 1.37, .21), (.02, 1.10, .32), (.22, .96, .34),
             (-.05, .90, 0), (.08, 1.36, 0), (.11, 1.44, 0), (.26, 1.68, 0), .10)
    s.chain([(-.06, .88, 0, .15), (-.02, 1.05, 0, .145), (.06, 1.28, 0, .185), (.10, 1.40, 0, .13)], skin, .06, f)
    s.chain([(.07, .90, 0, .10), (.10, 1.08, 0, .10), (.17, 1.28, 0, .12), (.20, 1.42, 0, .07)], belly, .03, 0)
    for i in range(6):
        s.box((.19 + .015 * i, .93 + .075 * i, 0), (.012, .004, .075), "#8f8358", .004, .003)
    s.box((-.03, .88, 0), (.165, .03, .165), "#6e4a2c", .008, .03)
    s.tri((.13, .88, -.09), (.13, .88, .09), (.17, .55, .0), .010, "#8a3b26", .01)
    s.limb = "tail"
    tail = [(-.12, .86, 0, .13), (-.38, .66, 0, .11), (-.68, .40, 0, .08), (-.98, .22, 0, .05), (-1.26, .18, 0, .028), (-1.48, .26, 0, .008)]
    s.chain(tail, skin, .05, f, end_colour=dark)
    s.limb = "head"
    s.chain([(.10, 1.40, 0, .10), (.16, 1.53, 0, .085), (.21, 1.62, 0, .085)], skin, .05, f)
    s.ell((.24, 1.68, 0), (.115, .085, .085), skin, .04, f)
    s.cap((.29, 1.67, 0), .066, (.50, 1.625, 0), .042, skin, .04, f)
    s.cut((.46, 1.605, 0), (.15, .010, .08), "#4a1a16", .004, pitch=-9)
    s.cap((.27, 1.60, 0), .05, (.46, 1.572, 0), .03, belly, .02)
    for i in range(9):  # its crest
        t = i / 8
        x, y = .24 - .30 * t, 1.77 - .40 * t
        s.tri((x + .03, y - .03, 0), (x - .04, y - .07, 0), (x - .09, y + .06 - .03 * t, 0), .010, "#b5532e", .006)
    with s.both_sides():
        s.ell((.285, 1.722, .062), (.026, .024, .024), "#d98f22", .01)
        s.ell((.302, 1.724, .078), (.006, .017, .007), "#120c08", 0)
        for x in (.38, .42, .46, .50):
            s.cap((x, 1.618, .047 - .03 * (x - .38)), .006, (x, 1.594, .047 - .03 * (x - .38)), .0015, "#f2ead2", 0)
        s.limb = "arm*"
        s.ell((.06, 1.37, .19), (.085, .08, .08), skin, .05, f)
        s.chain([(*b.shoulder, .07), (*b.elbow, .052), (*b.wrist, .038)], skin, .04, f)
        s.limb = "hand*"
        grip = hand(s, b.wrist, .05, skin)
        s.limb = "leg*"
        s.chain([(*b.hip, .115), (*b.knee, .075), (-.12, .32, .16, .045), (*b.ankle, .038)], skin, .05, f)
        s.limb = "foot*"
        s.cap(b.ankle + vec(0, -.04, 0), .045, b.ankle + vec(.15, -.065, .01), .036, skin, .04)
        toes(s, b.ankle + vec(.16, -.075, .01), skin)
    first = len(s.parts)
    s.limb = "handL"
    middle = b.wrist * vec(1, 1, -1) + vec(.09, .02, -.03)
    s.ell(middle, (.035, .30, .26), "#7d5a34", 0, .02, yaw=-22)
    s.ell(middle + vec(.03, 0, -.012), (.03, .07, .07), "#a5803a", .01, yaw=-22)
    for i in range(6):
        a = i * math.tau / 6
        s.ell(middle + vec(.022, .20 * math.cos(a), .17 * math.sin(a)), (.018, .018, .018), "#a5803a", .002)
    s.limb = "handR"
    s.cap(grip - vec(0, .80, 0), .018, grip + vec(0, .95, 0), .018, "#6b4a2c", 0)
    for side in (vec(0, 0, .06), vec(.06, 0, 0)):
        s.tri(grip + vec(0, .95, 0) - side, grip + vec(0, .95, 0) + side, grip + vec(0, 1.24, 0), .010, "#cfc6ae", .01)
    s.cap(grip + vec(0, .88, 0), .028, grip + vec(0, .96, 0), .026, "#8a2f22", 0)
    s.without_scales(first)
    r = b.rig()
    r.line("tail", "hips", [p[:3] for p in tail], .10, "tail")
    clips, rounds = b.moves(.50, (1.0, .60), "thrust", True, 6, True)
    return Kind(s, r, clips, rounds, 2.5, 3800, .011, scales=.034)


def centaur():
    s = Shape()
    coat, dark, skin, f = "#8a6238", "#2a1b12", "#b98660", .03
    s.chain([(-.72, 1.18, 0, .25), (-.45, 1.22, 0, .285), (-.05, 1.15, 0, .29), (.35, 1.16, 0, .285), (.58, 1.2, 0, .23)], coat, .08, f)
    s.ell((-.68, 1.2, 0), (.25, .25, .25), coat, .10, f)
    s.ell((.50, 1.08, 0), (.22, .26, .2), coat, .10, f)
    s.limb = "tail"
    tail = [(-.90, 1.30, 0, .055), (-1.04, 1.22, 0, .075), (-1.10, .95, 0, .085), (-1.07, .62, 0, .05), (-1.02, .46, 0, .01)]
    s.chain(tail, dark, .04, .16)
    s.limb = "chest"
    s.chain([(.60, 1.30, 0, .22), (.68, 1.55, 0, .165), (.70, 1.78, 0, .185), (.70, 1.92, 0, .13)], skin, .10)
    s.ell((.60, 1.36, 0), (.2, .13, .19), coat, .10, .03)
    s.cap((.60, 1.98, -.17), .035, (.83, 1.54, .15), .035, "#4a2e1c", .004)
    s.cap((.50, 1.55, -.10), .06, (.42, 2.0, -.16), .07, "#5a3a22", 0)  # the quiver
    for i in range(4):
        x, z = .41 + .03 * i, -.19 + .03 * (i % 2)
        s.cap((x + .01, 1.95, z), .008, (x - .03, 2.18, z), .008, "#cdb98a", 0)
        s.box((x - .03, 2.18, z), (.008, .045, .02), "#b8473a", 0, .002)
    s.limb = "head"
    s.cap((.72, 1.96, 0), .075, (.75, 2.10, 0), .068, skin, .04)
    s.ell((.775, 2.21, 0), (.105, .125, .09), skin, .04)
    s.cap((.875, 2.215, 0), .014, (.90, 2.175, 0), .018, skin, .014)
    s.ell((.735, 2.255, 0), (.11, .115, .10), dark, .01, .06)
    s.chain([(.68, 2.28, 0, .07), (.60, 2.12, 0, .075), (.55, 1.92, 0, .05), (.52, 1.75, 0, .015)], dark, .03, .13)
    s.chain([(.835, 2.135, 0, .06), (.87, 2.06, 0, .05), (.88, 1.97, 0, .014)], dark, .02, .07)
    shoulder, elbow, wrist = vec(.70, 1.90, .22), vec(.68, 1.66, .33), vec(.80, 1.46, .34)
    with s.both_sides():
        s.ell((.863, 2.225, .040), (.014, .011, .015), "#1a120c", 0)
        s.cap((.868, 2.25, .02), .008, (.850, 2.255, .065), .007, dark, 0)
        s.limb = "chest"
        s.ell((.80, 1.84, .085), (.075, .075, .10), skin, .04)
        s.limb = "arm*"
        s.ell((.70, 1.92, .21), (.085, .085, .085), skin, .05)
        s.chain([(*shoulder, .077), (*elbow, .06), (*wrist, .042)], skin, .04)
        s.cap(elbow * .7 + wrist * .3, .058, elbow * .15 + wrist * .85, .052, "#4a2e1c", .003)
        s.limb = "hand*"
        grip = hand(s, wrist, .05, skin)
        s.limb = "front*"
        s.chain([(.45, 1.02, .13, .125), (.50, .62, .13, .066), (.46, .20, .125, .042), (.46, .10, .125, .046)], coat, .015, .08, 3, "#2b1c14")
        s.cap((.46, .10, .125), .046, (.50, .05, .125), .056, "#2c241c", .006)
        s.limb = "back*"
        s.ell((-.62, 1.0, .14), (.18, .24, .11), coat, .09, f)
        s.chain([(-.62, .98, .14, .14), (-.54, .74, .14, .085), (-.76, .52, .14, .056), (-.70, .20, .135, .043), (-.68, .10, .135, .047)], coat, .015, .08, 3, "#2b1c14")
        s.cap((-.68, .10, .135), .047, (-.64, .05, .135), .057, "#2c241c", .006)
    s.limb = "handL"
    bow = grip * vec(1, 1, -1)
    s.chain([(*(bow + vec(*p, 0)), r) for p, r in (
        ((-.24, .73), .010), ((-.06, .59), .018), ((.04, .29), .022), ((0, 0), .024), ((.04, -.29), .022), ((-.06, -.59), .018), ((-.24, -.73), .010))], "#6b4526", .004)
    s.cap(bow + vec(-.24, .73, 0), .006, bow + vec(-.24, -.73, 0), .006, "#d8cba8", 0)

    r = Rig()
    r.bone("hips", None, (-.15, 1.17, 0), (-.75, 1.18, 0), .28)
    r.bone("fore", "hips", (-.05, 1.16, 0), (.52, 1.16, 0), .28)
    r.bone("chest", "fore", (.60, 1.34, 0), (.70, 1.90, 0), .18, "chest")
    r.bone("head", "chest", (.72, 1.98, 0), (.77, 2.20, 0), .11, "head")
    r.line("tail", "hips", [tail[0][:3], tail[2][:3], tail[4][:3]], .09, "tail")
    r.pair("arm", "chest", shoulder, elbow, .08, "arm*")
    r.pair("elbow", "arm*", elbow, wrist, .06, "arm*")
    r.pair("hand", "elbow*", wrist, wrist + vec(.06, -.03, 0), .06, "hand*")
    r.pair("upper", "fore", (.45, 1.02, .13), (.50, .62, .13), .11, "front*")
    r.pair("lower", "upper*", (.50, .62, .13), (.46, .10, .125), .06, "front*")
    r.pair("thigh", "hips", (-.62, .98, .14), (-.54, .74, .14), .13, "back*")
    r.pair("shank", "thigh*", (-.54, .74, .14), (-.76, .52, .14), .08, "back*")
    r.pair("foot", "shank*", (-.76, .52, .14), (-.68, .10, .135), .06, "back*")
    legs = Legs({"FR": ("upperR", "lowerR", None, (.46, .10, .125), 0), "BL": ("thighL", "shankL", "footL", (-.76, .52, -.14), .06),
                 "FL": ("upperL", "lowerL", None, (.46, .10, -.125), .5), "BR": ("thighR", "shankR", "footR", (-.76, .52, .14), .56)})

    def tail_sways(pose, t, much=8):
        pose.turn("tail1", yaw=much * wave(t))
        pose.turn("tail2", yaw=much * wave(t, .15))

    def idle(pose, t):
        pose.turn("chest", yaw=5 * wave(t), pitch=1.5 * wave(2 * t))
        pose.turn("head", yaw=24 * wave(t, .1))
        pose.turn("elbowR", pitch=8 + 3 * wave(t))
        pose.turn("elbowL", pitch=12)
        tail_sways(pose, t)
        legs.stand(pose)

    def graze(pose, t):  # paws the ground, looks at its bow
        look = bump(t, .4, .55, .95)
        pose.turn("head", yaw=20 * wave(t), pitch=-16 * look)
        pose.turn("armL", pitch=44 * look)
        pose.turn("elbowL", pitch=12 + 34 * look)
        tail_sways(pose, t, 14)
        legs.stand(pose, {"FR": (.12 * wave(3 * t) * bump(t, .02, .15, .38), .14 * bump(t, .02, .12, .38), 0)})

    def walk(pose, t):
        pose.move(y=.015 * wave(2 * t))
        pose.turn("hips", yaw=3 * wave(t))
        pose.turn("fore", yaw=-5 * wave(t))
        pose.turn("chest", yaw=5 * wave(t), pitch=2 * wave(2 * t))
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, pitch=10 * sign * wave(t))
            pose.turn("elbow" + side, pitch=16)
        tail_sways(pose, t, 8)
        legs.walk(pose, t, .62, .17, .62)

    def run(pose, t):
        pose.move(y=.06 + .08 * wave(t, .1))
        pose.turn("hips", pitch=7 * wave(t))
        pose.turn("fore", pitch=-11 * wave(t))
        pose.turn("chest", pitch=-12 + 5 * wave(t))
        pose.turn("head", pitch=9)
        for side, sign in (("R", 1), ("L", -1)):
            pose.turn("arm" + side, pitch=14 + 12 * sign * wave(t))
            pose.turn("elbow" + side, pitch=48)
        pose.point("handL", pitch=-20)
        pose.turn("tail1", pitch=-48 + 9 * wave(t))
        pose.turn("tail2", pitch=-14 + 9 * wave(t, .15))
        legs.walk(pose, t, .95, .27, .38, {"FR": .5, "FL": .62, "BR": 0, "BL": .12})

    def attack(pose, t):  # draws the bow and lets go at 0.5
        up = ease(t, 0, .22) - ease(t, .75, 1)
        pull = ease(t, .18, .45) * (0 if t > .5 else 1)
        pose.turn("chest", yaw=46 * up)
        pose.turn("head", yaw=-42 * up)
        aim = vec(1.32, 1.86, -.06)
        pose.reach("armL", "elbowL", (wrist * vec(1, 1, -1)) * (1 - up) + aim * up)
        pose.point("handL")
        string = aim + vec(-.22 - .34 * pull, .0, .04 + .06 * pull)
        pose.reach("armR", "elbowR", wrist * (1 - up) + string * up)
        tail_sways(pose, t, 6)
        legs.stand(pose)

    def warn(pose, t):
        pose.turn("chest", pitch=4)
        pose.turn("head", pitch=5 * wave(2 * t))
        pose.turn("armL", pitch=62)
        pose.turn("elbowL", pitch=20)
        pose.point("handL")
        pose.turn("armR", pitch=150 + 10 * wave(2 * t), roll=-16)
        pose.turn("elbowR", pitch=14)
        tail_sways(pose, t, 16)
        legs.stand(pose, {"FL": (.10 * wave(2 * t), .16 * max(wave(2 * t, .2), 0), 0)})

    def death(pose, t):
        down = ease(t, .1, .75)
        pose.turn("hips", roll=86 * down)
        pose.move(y=-.88 * down)
        pose.turn("chest", pitch=-28 * down, roll=8 * down)
        pose.turn("head", roll=16 * down)
        for side in "RL":
            pose.turn("arm" + side, pitch=54 * down)
            pose.turn("elbow" + side, pitch=20 * down)
        tail_sways(pose, .3, 10 * down)
        legs.let_go(pose, ease(t, .1, .7), 26)

    return Kind(s, r, {"idle-loop": (3.6, idle), "graze-loop": (4.6, graze), "warn-loop": (1.8, warn), "walk-loop": (1.5, walk), "run-loop": (.62, run),
                       "attack": (1.5, attack), "death": (1.3, death)}, {"walk": .62 / .62, "run": .95 / .38}, 2.5, 4600, .013, 1024)


PEOPLES = {"goblin": goblin, "orc": orc, "lizardfolk": lizardfolk, "centaur": centaur}
