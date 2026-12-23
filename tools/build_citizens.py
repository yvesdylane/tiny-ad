"""Build the citizens: unarmed townspeople in the elf's slim style, made for phones.

Usage: blender -b --factory-startup --python-exit-code 1 \
           -P tools/build_citizens.py -- men|women OUTPUT.glb

Each file holds five bodies and six hairstyles on one skeleton. Skin, hair,
clothes and team colours are chosen in the game (see scripts/citizen.gd), so
the texture stores only their shading. Bones named grip_l, grip_r, back and
belt carry no skin: they are the places where equipment is attached.
Everything here is original.
"""
import math
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import model_kit
from model_kit import Part, TINTS, build_light, mix, oval, set_materials, tube

model_kit.TEXTURE_SIZE = 1024

set_materials({
    "skin": ((0.80, 0.78, 0.76), (0.97, 0.96, 0.95), (3, 3, 3), 0.1, True),
    "hair": ((0.24, 0.24, 0.24), (1.0, 1.0, 1.0), (22, 2.5, 22), 0.3, True),
    "garment": ((0.62, 0.62, 0.62), (0.95, 0.95, 0.95), (12, 3, 12), 0.4, True),
    "team": ((0.60, 0.60, 0.60), (0.92, 0.92, 0.92), (12, 3, 12), 0.4, True),
    "linen": ((0.36, 0.31, 0.23), (0.53, 0.47, 0.37), (12, 4, 12), 0.4, False),
    "leather": ((0.10, 0.052, 0.027), (0.22, 0.125, 0.065), (8, 8, 8), 0.8, False),
    "trousers": ((0.075, 0.062, 0.052), (0.15, 0.125, 0.10), (12, 5, 12), 0.4, False),
    "lining": ((0.10, 0.085, 0.07), (0.17, 0.145, 0.12), (12, 4, 12), 0.2, False),
    "brass": ((0.38, 0.22, 0.05), (0.75, 0.50, 0.14), (8, 8, 8), 1.2, False),
})
TINTS.update({"skin": (1, 0, 0, 0), "hair": (0, 1, 0, 0), "garment": (0, 0, 1, 0), "team": (0, 0, 0, 1)})

WHO, OUTPUT = sys.argv[sys.argv.index("--") + 1:]
del sys.argv[sys.argv.index("--") + 1]  # build_light() expects only the output
MALE = {"men": True, "women": False}[WHO]
SHOULDER = 0.395 if MALE else 0.335

SKELETON = [  # bone, parent, position at rest
    ("root", None, (0, 0, 0)), ("pelvis", "root", (0, 2.18, 0)), ("spine_01", "pelvis", (0, 2.45, 0)),
    ("spine_03", "spine_01", (0, 2.88, 0)), ("Head", "spine_03", (0, 3.64, 0)),
    ("back", "spine_03", (0, 3.10, -0.32)), ("belt", "pelvis", (0.36, 2.36, 0.02))]
for _side, _s in (("l", 1), ("r", -1)):
    SKELETON += [
        (f"upperarm_{_side}", "spine_03", (SHOULDER * _s, 3.35, -0.02)), (f"lowerarm_{_side}", f"upperarm_{_side}", ((SHOULDER + .15) * _s, 2.86, -0.02)),
        (f"hand_{_side}", f"lowerarm_{_side}", ((SHOULDER + .30) * _s, 2.38, 0.05)), (f"grip_{_side}", f"hand_{_side}", ((SHOULDER + .315) * _s, 2.21, 0.09)),
        (f"thigh_{_side}", "pelvis", (0.19 * _s, 2.12, 0)), (f"calf_{_side}", f"thigh_{_side}", (0.23 * _s, 1.18, 0.02)),
        (f"foot_{_side}", f"calf_{_side}", (0.25 * _s, 0.20, -0.04))]

# --- The ten people ----------------------------------------------------------
# chest, waist, hips and limb scale the figure; belly adds depth in front.
# face: jaw width, chin length, nose size, eye size, brow thickness, lip colour.

PEOPLE = {
    "men": {
        "average": dict(chest=1.00, waist=1.00, hips=1.00, limb=1.00, belly=0.00, face=(1.00, 1.00, 1.00, 1.00, 1.0, .35)),
        "tall": dict(chest=0.93, waist=0.90, hips=0.93, limb=0.88, belly=0.00, face=(0.90, 1.18, 1.20, 0.94, 0.9, .30)),
        "stout": dict(chest=1.10, waist=1.34, hips=1.18, limb=1.14, belly=0.13, face=(1.16, 0.90, 1.18, 0.92, 1.3, .35)),
        "strong": dict(chest=1.20, waist=1.08, hips=1.04, limb=1.26, belly=0.00, face=(1.13, 1.10, 1.05, 0.92, 1.4, .30)),
        "small": dict(chest=0.90, waist=0.95, hips=0.94, limb=0.90, belly=0.02, face=(0.94, 0.86, 0.85, 1.10, 0.9, .40))},
    "women": {
        "average": dict(chest=1.00, waist=1.00, hips=1.00, limb=1.00, belly=0.00, face=(1.00, 1.00, 1.00, 1.00, 1.0, .80)),
        "tall": dict(chest=0.95, waist=0.93, hips=0.94, limb=0.92, belly=0.00, face=(0.93, 1.14, 1.15, 0.97, 0.9, .95)),
        "stout": dict(chest=1.14, waist=1.36, hips=1.18, limb=1.20, belly=0.07, face=(1.15, 0.92, 1.00, 0.97, 1.0, .75)),
        "strong": dict(chest=1.12, waist=1.12, hips=1.03, limb=1.18, belly=0.00, face=(1.08, 1.04, 1.08, 0.95, 1.3, .55)),
        "small": dict(chest=0.91, waist=0.94, hips=0.92, limb=0.90, belly=0.00, face=(0.97, 0.88, 0.80, 1.12, 0.9, .75))},
}[WHO]

TORSO = np.array([  # y, half width, front, back
    (2.02, .260, .210, .220), (2.22, .335, .235, .270), (2.46, .300, .225, .225), (2.68, .275, .210, .200), (2.92, .325, .245, .230),
    (3.12, .370, .275, .255), (3.32, .375, .230, .265), (3.46, .300, .165, .210), (3.55, .155, .125, .145), (3.64, .115, .110, .115), (3.86, .105, .100, .110)]
    if MALE else [
    (2.02, .265, .210, .230), (2.22, .360, .235, .290), (2.46, .285, .205, .215), (2.68, .232, .185, .175), (2.92, .270, .225, .190),
    (3.10, .305, .285, .215), (3.30, .318, .200, .225), (3.45, .255, .145, .190), (3.55, .130, .112, .130), (3.64, .092, .092, .097), (3.86, .086, .086, .092)])


def torso_ring(who, y, grow=0.0):
    """Half width, front and back of a person at height y."""
    width, front, back = (float(np.interp(y, TORSO[:, 0], TORSO[:, i])) for i in (1, 2, 3))
    size = float(np.interp(y, (2.0, 2.22, 2.5, 2.75, 3.1, 3.4, 3.56), (who["hips"], who["hips"], who["waist"], who["waist"], who["chest"], who["chest"], 1 + (who["limb"] - 1) * .6)))
    belly = who["belly"] * math.exp(-((y - 2.52) / .30) ** 2)
    depth = 1 + (size - 1) * .8
    return width * size + grow, front * depth + belly + grow, back * depth + grow


def torso_weights(p):
    stops = [(2.15, "pelvis"), (2.50, "spine_01"), (2.92, "spine_03"), (3.54, "spine_03"), (3.74, "Head")]
    if p[1] <= stops[0][0]:
        return {"pelvis": 1.0}
    for (y0, a), (y1, b) in zip(stops, stops[1:]):
        if p[1] <= y1:
            t = (p[1] - y0) / (y1 - y0)
            return {a: 1.0} if a == b else {a: 1 - t, b: t}
    return {"Head": 1.0}


def skirt_weights(p):
    """Skirts hang from the pelvis and follow the legs."""
    x, y, _ = p
    if y >= 2.2:
        return torso_weights(p)
    follow = min((2.2 - y) / .7, 1.0) * .88
    left = min(max(.5 + x / .44, 0), 1)
    low = min(max((1.25 - y) / .8, 0), 1) * .55
    weights = {"pelvis": 1 - follow}
    for side, share in (("l", left), ("r", 1 - left)):
        weights[f"thigh_{side}"] = follow * share * (1 - low)
        weights[f"calf_{side}"] = follow * share * low
    return {name: w for name, w in weights.items() if w > .001}


# --- Clothes -----------------------------------------------------------------

def shell(part, who, stops, material, sides=12):
    """An open band around the torso. stops are (y, grow)."""
    part.loft([oval(y, *torso_ring(who, y, g), 0, sides) for y, g in stops], material, [torso_weights] * len(stops), caps=(False, False))


def skirt(part, who, hem, flare, material="garment", trim="team", top=2.44, grow=.03, band=.10):
    """A closed skirt from the waist to the hem, with a coloured band and a lining."""
    width, front, back = torso_ring(who, 2.22, grow + .01)
    rows = [(top, *torso_ring(who, top, grow)), (2.22, width, front, back)]
    steps = 1 if hem > 1.6 else 3
    for k in range(1, steps + 1):
        t = k / steps
        y = 2.22 + (hem + band - 2.22) * t
        rows.append((y, width + flare * t, front + flare * t, back + flare * 1.15 * t))
    y, w, f, b = rows[-1]
    rows += [(hem, w + .012, f + .012, b + .012), (hem + .01, w - .02, f - .02, b - .02), (hem + .30, w - .05, f - .05, b - .05)]
    rings = []
    for y, w, f, b in rows:
        fold = .022 * min(max((2.1 - y) / .8, 0), 1)
        rings.append([(x * (1 + fold * (1 if k % 2 else -1) / .4), y, z * (1 + fold * (1 if k % 2 else -1) / .4)) for k, (x, y, z) in enumerate(oval(y, w, f, b, 0, 14))])
    part.loft(rings, [material] * steps + [material, trim, trim, "lining"], [skirt_weights] * len(rings), caps=(False, False))


def panels(part, who, hem, material, under, opening=34, trim="linen", grow=.05):
    """An open vest or overdress: two panels joined at the back. under is the hem and
    flare of the skirt below, which the panels must clear.
    """
    columns, heights = 6, [3.40, 3.12, 2.68, 2.44] + ([2.10, hem] if hem > 1.4 else [2.16, 1.55, hem])
    for s in (1, -1):
        layers = []
        for inset in (0, .03):
            grid = []
            for y in heights:
                spread = under[1] * max(2.22 - y, 0) / (2.22 - under[0]) + (.045 if y < 2.3 else 0)
                width, front, back = torso_ring(who, max(y, 2.22), grow - inset + spread)
                row = []
                for k in range(columns):
                    a = math.radians(opening + (180 - opening) * (0 if k == 0 else .09 + .91 * (k - 1) / (columns - 2)))
                    p = (width * math.sin(a) * s, y, (front if math.cos(a) > 0 else back) * math.cos(a))
                    row.append(part.vert(p, skirt_weights(p)))
                grid.append(row)
            layers.append(grid)
        outer, inner = layers
        last = len(heights) - 1
        for r in range(last):
            for k in range(columns - 1):
                part.face((outer[r][k], outer[r][k + 1], outer[r + 1][k + 1], outer[r + 1][k]), trim if k == 0 else material)
                if heights[r + 1] < 2.3:  # only the hanging part shows its inside
                    part.face((inner[r][k + 1], inner[r][k], inner[r + 1][k], inner[r + 1][k + 1]), "lining")
            part.face((outer[r][0], outer[r + 1][0], inner[r + 1][0], inner[r][0]), trim)
        for r in (0, last):
            for k in range(columns - 1):
                part.face((outer[r][k], inner[r][k], inner[r][k + 1], outer[r][k + 1]), material)


def belt(part, who, material="leather", buckle=True, height=.10, grow=.055):
    shell(part, who, [(2.42 - height * .6, .01), (2.42 - height * .55, grow), (2.42 + height * .55, grow), (2.42 + height * .6, .01)], material)
    z = torso_ring(who, 2.42)[1] + grow
    if buckle:
        part.loft([[(x * g, 2.42 + y * g, z + d) for x, y in ((.055, -.06), (.055, .06), (-.055, .06), (-.055, -.06))] for g, d in ((1, -.02), (1, .02), (.6, .028))],
                  "brass", [torso_weights] * 3, caps=(False, True))


def sash(part, who, grow=.05):
    """A wide cloth belt in the team colour, with hanging ends."""
    belt(part, who, "team", False, .17, grow)
    x, z = torso_ring(who, 2.4)[0] * .62, torso_ring(who, 2.3)[1] * .80 + .02 + grow
    for dx, length in ((0, .62), (.09, .48)):
        part.loft([[(x + dx + a * w, y, z + dz + c) for a, c in ((-1, 0), (1, -.02), (1, -.045), (-1, -.03))]
                   for y, w, dz in ((2.42, .035, 0), (2.36, .05, .035), (2.40 - length, .065, .10))], "team", [skirt_weights] * 3)


def scarf(part, who):
    k = 1 + (who["chest"] - 1) * .5
    part.loft([oval(y, w * k, f * k, b * k, 0, 10) for y, w, f, b in ((3.44, .23, .19, .21), (3.45, .30, .25, .27), (3.55, .255, .235, .25), (3.63, .17, .165, .175), (3.60, .12, .11, .12))],
              "team", [torso_weights] * 5, caps=(False, False))
    part.cone([(0, 3.52, .20 * k), (.02, 3.42, .27 * k), (.05, 3.22, .30 * k + who["belly"] * .3)], [(.05, .03), (.07, .025)], 4, "team", {"spine_03": 1.0})


def cowl(part, who):
    """A short shoulder cape with its hood down, easy to see from above."""
    k = 1 + (who["chest"] - 1) * .9
    if not MALE:
        k *= .90
    rows = [(3.10, .52, .33, .34), (3.115, .54, .345, .355), (3.30, .49, .30, .32), (3.43, .35, .22, .25), (3.53, .20, .17, .19), (3.62, .19, .175, .20), (3.60, .125, .11, .12)]
    part.loft([oval(y, w * k, f * k, b * k, 0, 12) for y, w, f, b in rows], "team",
              [lambda p: mix(spine_03=1 - min(abs(p[0]) / .55, .8), **{"upperarm_l" if p[0] > 0 else "upperarm_r": min(abs(p[0]) / .55, .8) + .001})] * 4 + [torso_weights] * 3, caps=(False, False))
    part.loft([oval(y, w, .04, d, -.15 * k, 8) for y, w, d in ((3.60, .13, .06), (3.53, .20, .13), (3.42, .19, .17), (3.28, .11, .155), (3.17, .03, .12))], "team", [{"spine_03": 1.0}] * 5)


def apron(part, who, hem, material):
    """A cloth hanging down the front, from the chest or the waist."""
    rows = []
    for y, half in ((3.12, .16), (2.80, .19), (2.46, .24), (2.20, .28), ((2.2 + hem) / 2, .31), (hem, .32)):
        width, front, _ = torso_ring(who, max(y, 2.22), .055 if y > 2.4 else .085)
        front += max(2.22 - y, 0) * (.17 if hem < 1.2 else .22)
        width += max(2.22 - y, 0) * .17
        rows.append((y, half, width, front))
    grid = []
    for y, half, width, front in rows:
        row = []
        for x in (-half, -half * .5, 0, half * .5, half):
            p = (x, y, front * math.sqrt(max(1 - (x / width) ** 2, 0)))
            row.append(part.vert(p, skirt_weights(p)))
        row += [part.vert((x, y, front * math.sqrt(max(1 - (x / width) ** 2, 0)) - .03), skirt_weights((x, y, 0))) for x in (half, -half)]
        grid.append(row)
    for low, high in zip(grid, grid[1:]):
        for i in range(7):
            part.face((low[i], low[(i + 1) % 7], high[(i + 1) % 7], high[i]), material)
    part.face(grid[0], material)
    part.face(grid[-1], material)


# --- Limbs -------------------------------------------------------------------

def build_arm(body, who, side, s, sleeve):
    """sleeve: long, shirt, short, rolled or bare."""
    upper, lower, hand = (f"{b}_{side}" for b in ("upperarm", "lowerarm", "hand"))
    k = who["limb"] * (1 if MALE else .84)
    push = (torso_ring(who, 3.32)[0] - TORSO[6, 1]) * .8
    cloth = {"shirt": "linen", "rolled": "linen", "bare": "skin"}.get(sleeve, "garment")
    fore = "skin" if sleeve in ("short", "rolled", "bare") else cloth
    x = SHOULDER
    rows = [  # position, radius, weights, material up to the next row
        ((x - .235, 3.435, -.025), .060, {"spine_03": 1.0}, cloth if sleeve != "bare" else "garment"),
        ((x - .105, 3.385, -.02), .112, mix(spine_03=.8, **{upper: .2}), cloth if sleeve != "bare" else "garment"),
        ((x + .005, 3.295, -.02), .132, mix(spine_03=.3, **{upper: .7}), cloth), ((x + .065, 3.15, -.02), .122, {upper: 1.0}, cloth)]
    if sleeve == "short":
        rows += [((x + .10, 3.05, -.02), .134, {upper: 1.0}, cloth), ((x + .10, 3.055, -.02), .100, {upper: 1.0}, fore)]
    rows += [((x + .15, 2.87, -.02), .094, mix(**{upper: 1, lower: 1}), cloth if sleeve == "rolled" else fore)]
    if sleeve == "rolled":
        rows += [((x + .17, 2.80, -.012), .118, {lower: 1.0}, cloth), ((x + .185, 2.74, -.005), .118, {lower: 1.0}, cloth), ((x + .185, 2.745, -.005), .09, {lower: 1.0}, fore)]
    rows += [((x + .20, 2.70, 0), .098, {lower: 1.0}, fore)]
    if fore == "skin":
        rows += [((x + .295, 2.40, .045), .056, mix(**{lower: 1, hand: 1}), "skin")]
        if sleeve == "bare":  # leather wristband
            rows[-1:-1] = [((x + .245, 2.555, .025), .078, {lower: 1.0}, "leather"), ((x + .246, 2.55, .025), .092, {lower: 1.0}, "leather"), ((x + .285, 2.43, .04), .078, {lower: 1.0}, "leather")]
    else:
        rows += [((x + .275, 2.47, .035), .084, {lower: 1.0}, "linen" if cloth == "garment" else "leather"), ((x + .29, 2.41, .045), .088, {lower: 1.0}, "linen" if cloth == "garment" else "leather"),
                 ((x + .292, 2.415, .045), .055, mix(**{lower: 1, hand: 1}), "skin")]
    body.loft(tube([((px + push) * s, y, z) for (px, y, z), *_ in rows], [r[1] * k for r in rows], 7), [r[3] for r in rows[:-1]], [r[2] for r in rows], caps=(False, False))

    h = (1 + (who["limb"] - 1) * .5) * (1 if MALE else .87)

    def slab(cx, y, cz, half_x, half_z):
        return [((x + cx + push + half_x * h * a) * s, y, cz + half_z * h * b) for a, b in ((1, -.6), (1, .6), (0, 1), (-1, .6), (-1, -.6), (0, -1))]
    # A relaxed hand: palm, then fingers curling slightly forwards and in.
    body.loft([slab(.295, 2.42, .045, .045, .055), slab(.312, 2.31, .065, .048, .092), slab(.312, 2.22, .085, .046, .090), slab(.295, 2.13, .105, .038, .078), slab(.265, 2.07, .115, .026, .060)],
              "skin", [{hand: 1.0}] * 5, caps=(False, True))
    body.cone([((x + .30 + push) * s, 2.33, .12), ((x + .275 + push) * s, 2.26, .165), ((x + .26 + push) * s, 2.18, .175)], [.030 * h, .026 * h], 4, "skin", {hand: 1.0})


def build_leg(body, who, side, s, boots, hidden):
    """boots: high, low or shoes. hidden legs start below the skirt's lining."""
    thigh, calf, foot = (f"{b}_{side}" for b in ("thigh", "calf", "foot"))
    k = (1 + (who["limb"] - 1) * .75) * (1 if MALE else .92)
    leg = "trousers" if boots != "shoes" else "linen"
    rows = [  # y, x, radius, z, weights, material up to the next row
        (2.10, .175, .185, 0, mix(pelvis=1, **{thigh: 1}), leg), (1.85, .195, .19, 0, {thigh: 1.0}, leg), (1.50, .215, .155, .012, {thigh: 1.0}, leg),
        (1.30, .224, .132, .018, mix(**{thigh: .75, calf: .25}), leg), (1.10, .232, .122, .018, mix(**{thigh: .25, calf: .75}), leg)]
    if hidden:
        rows = rows[3:]
    if boots == "high":
        rows += [(1.02, .234, .128, .01, {calf: 1.0}, "leather"), (1.015, .234, .155, .01, {calf: 1.0}, "leather"), (.90, .236, .150, -.005, {calf: 1.0}, "leather")]
    elif boots == "low":
        rows += [(.86, .237, .130, -.015, {calf: 1.0}, leg), (.60, .243, .118, -.03, {calf: 1.0}, "leather"), (.595, .243, .138, -.03, {calf: 1.0}, "leather"), (.50, .245, .130, -.035, {calf: 1.0}, "leather")]
    else:
        rows += [(.86, .237, .130, -.015, {calf: 1.0}, leg), (.55, .243, .100, -.03, {calf: 1.0}, leg)]
    rows += [(.30, .248, .080 if boots == "shoes" else .095, -.04, mix(**{calf: .7, foot: .3}), "leather" if boots != "shoes" else leg), (.12, .25, .085, -.045, {foot: 1.0}, "leather")]
    body.loft([oval(y, r * k, r * k, r * k * 1.08, z, 8, x * s) for y, x, r, z, *_ in rows], [r[5] for r in rows[:-1]], [r[4] for r in rows], caps=(False, False))
    f = 1 if MALE else .87

    def section(z, half, height):
        half *= f
        return [((.255 - half) * s, 0, z * f), ((.255 + half) * s, 0, z * f), ((.255 + half) * s, height * .55, z * f),
                ((.255 + half * .5) * s, height, z * f), ((.255 - half * .5) * s, height, z * f), ((.255 - half) * s, height * .55, z * f)]
    body.loft([section(-.17, .065, .17), section(-.06, .092, .22), section(.12, .100, .15), section(.27, .088, .105), section(.35, .045, .07)], "leather", [{foot: 1.0}] * 5)


# --- Head --------------------------------------------------------------------

HEAD_AT, HEAD_SCALE = (0, 3.82, .015), (1.17 if MALE else 1.14)
SKULL = np.array([  # y, half width, front, back
    (-.170, .045, .130, .02), (-.150, .080, .188, .06), (-.110, .112, .212, .12), (-.060, .140, .222, .165), (-.010, .158, .228, .20), (.050, .174, .232, .235),
    (.145, .188, .231, .262), (.200, .193, .232, .272), (.270, .192, .222, .275), (.340, .176, .190, .255), (.410, .135, .135, .205), (.460, .075, .075, .125)])
COLUMNS = (0, 7, 15, 25, 38, 56, 82, 112, 146, 180)
FACE_ROWS = (-.170, -.150, -.112, -.075, -.052, -.034, -.012, .022, .052, .100, .145, .190, .250, .330, .410, .460)
EYE = (.079, .143)


def skull(y, angle):
    width, front, back = (float(np.interp(y, SKULL[:, 0], SKULL[:, i])) for i in (1, 2, 3))
    a = math.radians(angle)
    return width * math.sin(a), (front if angle <= 90 else back) * math.cos(a)


def face_point(face, y, angle):
    """The sculpted head: eye sockets, brow, nose, cheeks, lips and chin."""
    jaw, chin, nose, *_ = face
    x, z = skull(y, angle)
    lower = min(max((.08 - y) / .16, 0), 1)
    x *= 1 + (jaw - 1) * lower
    if angle < 80:
        def bump(cx, cy, sx, sy):
            return math.exp(-((x - cx) / sx) ** 2 - ((y - cy) / sy) ** 2)
        z -= .022 * bump(EYE[0], EYE[1] + .004, .040, .030)
        z += .010 * bump(.070, .196, .055, .022) + .009 * bump(.112, .070, .040, .040)
        z += .011 * bump(0, -.050, .055, .020) + .008 * bump(0, -.030, .050, .012)
        z += .012 * bump(0, -.125, .075, .040)
        ridge = float(np.interp(y, (-.005, .020, .034, .052, .100, .165, .20), (0, .022, .052, .060, .036, .010, 0)))
        z += ridge * nose * math.exp(-(x / (.020 if y > .08 else .027)) ** 2)
        z += .012 * nose * bump(.026, .034, .014, .016)  # nostrils
    if y < -.05:
        y = -.05 + (y + .05) * chin
    return x, y, z


def head_place(p):
    return tuple(o + c * HEAD_SCALE for o, c in zip(HEAD_AT, p))


def build_head(body, who):
    rows = []
    for y in FACE_ROWS:
        half = [face_point(who["face"], y, a) for a in COLUMNS]
        rows.append([body.vert(head_place(p), {"Head": 1.0}) for p in half + [(-x, h, z) for x, h, z in half[-2:0:-1]]])
    count, front = len(rows[0]), 5  # columns up to 56 degrees are painted as the face
    for r, (low, high) in enumerate(zip(rows, rows[1:])):
        for i in range(count):
            if (i < front or i >= count - front) and 1 <= r < 13:
                body.planar.add(len(body.faces))
            body.face((low[i], low[(i + 1) % count], high[(i + 1) % count], high[i]), "skin")
    body.face(rows[-1], "skin")
    for s in (1, -1):
        body.loft([[head_place((x * s, .100 + y * g, z - .02 + c * g)) for y, c in ((-.050, .012), (-.010, .032), (.040, .030), (.058, -.004), (.030, -.030), (-.030, -.014))]
                   for x, z, g in ((.176, 0, .8), (.205, -.012, 1.0), (.212, -.016, .75))], "skin", [{"Head": 1.0}] * 3, caps=(False, True))


def build_beard(body, who, full):
    face = who["face"]
    heights = (.045, .000, -.045, -.085, -.125, -.165) if full else (.030, -.010, -.050, -.090, -.125, -.146)
    grid = []
    for r, y in enumerate(heights):
        row = []
        for a in (112, 82, 56, 38, 22, 10):
            # The mouth stays open: the top edge dips below the lips in front.
            level = min(y, float(np.interp(a, (10, 22, 38, 56), (-.070, -.062, -.022, .06) if full else (-.082, -.074, -.03, .06))) - .012 * r) if r < 4 else y
            x, h, z = face_point(face, max(level, -.168), a)
            grow = (0 if r == 0 else .030 if full else .013) + (.045 if full and y < -.1 and a < 60 else 0)
            row.append((x * (1 + grow * 2.2), h - (.05 * (r - 3) if full and r > 3 and a < 60 else 0), z + grow * math.cos(math.radians(a))))
        grid.append([body.vert(head_place(p), {"Head": 1.0}) for p in row + [(-x, h, z) for x, h, z in row[::-1]]])
    for low, high in zip(grid, grid[1:]):
        for i in range(len(low) - 1):
            body.face((low[i], low[i + 1], high[i + 1], high[i]), "hair")
    body.face(grid[-1], "hair")
    if full:  # moustache
        for s in (1, -1):
            body.cone([head_place(p) for p in ((.004 * s, -.004, .252), (.050 * s, -.020, .236), (.095 * s, -.075, .200))], [(.017, .016), (.019, .015)], 4, "hair", {"Head": 1.0})


# --- Hairstyles: worn by any body, since every skull is alike above the brow --

def hair_weights(p):
    low = min(max((3.62 - p[1]) / .35, 0), 1)
    return {"Head": 1.0} if low == 0 else {"Head": 1 - low, "spine_03": low} if low < 1 else {"spine_03": 1.0}


def scaled(p, grow):
    return p[0] * (1 + grow), .13 + (p[1] - .13) * (1 + grow), -.02 + (p[2] + .02) * (1 + grow)


def cap(part, edge, grow=.13, front=None):
    """Hair over the skull. edge maps an angle from the front to the hairline's height."""
    angles = (0, 14, 30, 48, 68, 90, 118, 150, 180)
    rows = []
    for t, g in ((0, .015), (.03, .75), (.32, 1), (.60, 1), (.84, 1), (1, 1)):
        half = []
        for k, a in enumerate(angles):
            low = float(np.interp(a, *zip(*edge)))
            if t < .1 and a < 60:  # a broken hairline
                low += .016 if a in (14, 48) else -.006
            y = low + (.44 - low) * t
            x, z = skull(y, a)
            lift = g * (grow if front is None else float(np.interp(a, (0, 50, 100), (front, front, grow))))
            lift *= 1.18 if k % 2 else .86  # ridges, like combed strands
            half.append(scaled((x, y, z), lift))
        rows.append(half + [(-x, h, z) for x, h, z in half[-2:0:-1]])
    part.loft([[head_place(p) for p in row] for row in rows], "hair", [hair_weights] * len(rows), caps=(False, False))
    crown = [part.vert(head_place((x * .5, .485 + grow * .22, -.02 + (z + .02) * .5)), {"Head": 1.0}) for x, _, z in rows[-1]]
    last = len(part.verts) - 2 * len(crown)
    for i in range(len(crown)):
        j = (i + 1) % len(crown)
        part.face((last + i, last + j, crown[j], crown[i]), "hair")
    part.face(crown, "hair")


def lock(part, path, radii, sides=5):
    """A tapering strand. path is in head units; long strands rest on the back."""
    points = [head_place(p) for p in path]
    radii = [r if isinstance(r, tuple) else (r, r) for r in radii]
    along = [b - a for a, b in zip(points[0], points[-1])]
    if abs(along[0]) < .7 * math.hypot(*along):  # keep the wide side facing outwards
        reference, radii = (1, 0, 0), [(thick, wide) for wide, thick in radii]
    else:
        reference = None
    rings = tube(points[:-1], [(a * HEAD_SCALE, b * HEAD_SCALE) for a, b in radii], sides, points[-1], reference)
    rows = [[part.vert(p, hair_weights(p)) for p in ring] for ring in rings]
    tip = part.vert(points[-1], hair_weights(points[-1]))
    for low, high in zip(rows, rows[1:]):
        for i in range(sides):
            part.face((low[i], low[(i + 1) % sides], high[(i + 1) % sides], high[i]), "hair")
    for i in range(sides):
        part.face((rows[-1][i], rows[-1][(i + 1) % sides], tip), "hair")
    part.face(rows[0], "hair")


def mane(part, bottom, width=.21):
    """Loose hair down the back of the neck."""
    rows = [(.16, width * .95, .05, .24, -.09), (-.02, width * 1.04, .06, .235, -.09), (-.18, width * 1.06, .05, .21, -.11)]
    if bottom < -.4:
        rows += [(-.38, width * 1.12, .03, .13, -.20), ((bottom - .38) / 2, width * 1.0, .03, .11, -.225)]
    rows += [(bottom, width * .62, .025, .06, rows[-1][4] - .02)]
    part.loft([[head_place((x, y + (.03 * (k % 2) if i == len(rows) - 1 else 0), z)) for k, (x, _, z) in enumerate(oval(0, w, f, b, z, 10))] for i, (y, w, f, b, z) in enumerate(rows)],
              "hair", [hair_weights] * len(rows))


HAIRLINE = [(0, .262), (30, .262), (48, .225), (68, .10), (82, .055), (100, .10), (118, .02), (150, -.055), (180, -.07)]
WOMAN = [(0, .285), (30, .262), (48, .190), (68, .085), (90, .070), (118, .02), (150, -.055), (180, -.07)]


def style(name):
    part = Part("hair_" + name)
    side = (1, -1)
    if name == "short":
        cap(part, HAIRLINE, .085, .10)
        for x, y, tx in ((.13, .40, .075), (.07, .42, .0), (.0, .42, -.075), (-.08, .40, -.145)):
            lock(part, [(x + .03, y + .03, .04), (x, y, .15), (x - .03, .325, .232), (tx, .255 - abs(tx) * .1, .235 - abs(tx) * .3)], [(.03, .02), (.058, .034), (.045, .022)])
    elif name == "swept":
        cap(part, HAIRLINE, .11, .15)
        for x, h in ((.125, -.03), (.055, .0), (-.02, .005), (-.095, -.02)):
            lock(part, [(x, .265, .215 - abs(x) * .3), (x + .005, .345, .262 - abs(x) * .35), (x - .015, .435 + h, .225), (x - .035, .490 + h, .08), (x - .045, .455, -.12)], [(.030, .014), (.050, .030), (.055, .036), (.05, .03)])
    elif name == "messy":
        cap(part, HAIRLINE, .12)
        for x, y, z, dx, dy, dz in ((.10, .39, .15, .07, -.13, .09), (.0, .41, .17, -.05, -.14, .09), (-.10, .39, .14, -.07, -.12, .08), (.15, .38, -.02, .11, .02, .0), (-.15, .37, -.04, -.11, .04, -.01),
                                    (.05, .45, -.02, .05, .11, .02), (-.06, .45, -.08, -.04, .10, -.05), (.08, .33, -.22, .04, .03, -.11), (-.08, .22, -.26, -.05, -.03, -.10), (.03, .08, -.26, .01, -.10, -.06)):
            lock(part, [(x - dx * .3, y - dy * .3, z - dz * .3), (x + dx * .45, y + dy * .4, z + dz * .6), (x + dx, y + dy, z + dz)], [(.075, .05), (.055, .035)])
    elif name == "tied":
        cap(part, HAIRLINE, .09)
        for x in (.135, .07, .0, -.07, -.135):  # combed back to the knot
            z = .225 - x * x * 3.2
            lock(part, [(x * .9, .262, z - .012), (x, .350, z + .004), (x * 1.05, .475 - x * x * 3, .05), (x * .8, .400 - x * x * 2, -.21), (x * .2, .13, -.30)],
                 [(.022, .012), (.040, .022), (.046, .024), (.036, .022)])
        lock(part, [(0, .10, -.25), (0, .08, -.34), (0, -.08, -.36), (0, -.34, -.33)], [.040, .055, (.05, .04)])
    elif name == "receding":
        cap(part, [(0, .385), (30, .385), (48, .33), (68, .12), (82, .055), (100, .10), (118, .02), (150, -.055), (180, -.07)], .055)
    elif name == "shoulder":
        cap(part, HAIRLINE, .12)
        mane(part, -.27, .20)
        for s in side:
            lock(part, [(.045 * s, .42, .15), (.13 * s, .33, .19), (.198 * s, .16, .115), (.200 * s, -.08, .06), (.17 * s, -.22, .03)], [(.05, .03), (.055, .03), (.05, .035), (.045, .035)])
    elif name in ("long", "bob", "ponytail", "bun", "braid", "crown"):
        cap(part, WOMAN, .12 if name in ("long", "bob") else .085)
        if name in ("long", "bob"):
            mane(part, -.95 if name == "long" else -.20, .205)
            for s in side:
                end = [(.205 * s, -.10, .085), (.175 * s, -.40, .09)] if name == "long" else [(.215 * s, -.05, .09), (.165 * s, -.16, .12)]
                lock(part, [(.02 * s, .43, .14), (.10 * s, .35, .205), (.195 * s, .18, .125)] + end, [(.05, .03), (.055, .028), (.05, .035), (.045, .035)])
            if name == "bob":
                for x in (.09, .03, -.03, -.09):
                    lock(part, [(x * .8, .42, .15), (x, .34, .225), (x * 1.1, .232, .243)], [(.05, .025), (.042, .02)])
        else:
            for s in side:
                lock(part, [(.01 * s, .42, .155), (.085 * s, .335, .225), (.172 * s, .20, .160), (.185 * s, .02, .130)], [(.045, .025), (.05, .022), (.026, .02)])
        if name == "ponytail":
            lock(part, [(0, .30, -.26), (0, .35, -.36), (0, .24, -.45), (0, -.08, -.46), (0, -.50, -.40)], [.045, .060, (.085, .065), (.075, .05)], 6)
        elif name == "bun":
            part.loft([[head_place((r * math.cos(a), .335 + .30 * d + r * .85 * math.sin(a), -.255 - d)) for a in (2 * math.pi * k / 8 for k in range(8))]
                       for d, r in ((-.02, .07), (.02, .105), (.08, .115), (.14, .085), (.165, .03))], "hair", [{"Head": 1.0}] * 5)
        elif name == "braid":
            path = [(0, .02, -.27), (.02, -.14, -.31), (.06, -.34, -.34), (.10, -.56, -.36), (.13, -.78, -.355)]
            rings, radii = [], []
            for k in range(9):  # beads of hair, alternately thick and thin
                t = k / 8 * 4
                i = min(int(t), 3)
                rings.append(head_place([a + (b - a) * (t - i) for a, b in zip(path[i], path[i + 1])]))
                radii.append((.060 if k % 2 else .040) * (1 - k * .035) * HEAD_SCALE)
            part.loft(tube(rings, radii, 5, None, (1, 0, 0)), "hair", [hair_weights] * 9)
            lock(part, [(.13, -.77, -.355), (.135, -.84, -.35), (.14, -.95, -.34)], [.028, .036], 5)
        elif name == "crown":
            ring = []
            for k in range(14):
                a = 2 * math.pi * k / 14
                r = 1.0 if k % 2 else 1.09
                ring.append((.198 * r * math.sin(a), .335 - .035 * math.cos(a), -.02 + .235 * r * math.cos(a)))
            rows = [[part.vert(head_place((x * (1 + dx), y + dy, z * (1 + dx))), {"Head": 1.0}) for x, y, z in ring] for dx, dy in ((-.12, -.045), (.10, -.035), (.14, .02), (-.02, .06))]
            for low, high in zip(rows, rows[1:]):
                for i in range(14):
                    part.face((low[i], low[(i + 1) % 14], high[(i + 1) % 14], high[i]), "hair")
    return part


STYLES = ("short", "swept", "messy", "tied", "receding", "shoulder") if MALE else ("long", "ponytail", "bun", "bob", "braid", "crown")

# --- Bodies ------------------------------------------------------------------


def build_person(name, who):
    body = Part(name)
    shirt = {"stout": "linen"} if MALE else {"tall": "linen", "strong": "linen"}
    top = shirt.get(name, "garment")
    heights = TORSO[:, 0]
    body.loft([oval(y, *torso_ring(who, y), 0, 12) for y in heights], ["trousers"] + [top] * (len(heights) - 4) + ["skin"] * 2, [torso_weights] * len(heights), caps=(True, False))
    if MALE:
        sleeve = {"average": "long", "tall": "shirt", "stout": "rolled", "strong": "bare", "small": "short"}[name]
        boots = {"average": "high", "tall": "high", "stout": "low", "strong": "high", "small": "low"}[name]
        skirt(body, who, {"average": 1.62, "tall": 1.42, "stout": 1.78, "strong": 1.66, "small": 1.60}[name], .07, "garment", "team")
        if name == "tall":
            panels(body, who, 1.56, "leather", (1.42, .07), trim="leather")
        if name == "stout":
            apron(body, who, 1.45, "leather")
        {"average": scarf, "tall": scarf, "stout": scarf, "strong": sash, "small": cowl}[name](body, who)
        if name != "strong":
            belt(body, who, grow=.085 if name == "tall" else .055, buckle=name != "stout")
        if name in ("stout", "strong"):
            build_beard(body, who, name == "stout")
    else:
        sleeve = {"average": "long", "tall": "shirt", "stout": "rolled", "strong": "rolled", "small": "short"}[name]
        boots = {"strong": "high", "small": "low"}.get(name, "shoes")
        if name == "strong":
            skirt(body, who, 1.66, .06, "linen", "team")
            panels(body, who, 1.98, "garment", (1.66, .06), trim="garment", opening=26)
        else:
            skirt(body, who, {"small": 1.05, "tall": .36}.get(name, .42), {"small": .20}.get(name, .22), "linen" if name == "tall" else "garment", "team")
        if name == "tall":
            panels(body, who, .62, "garment", (.36, .22), opening=36, trim="team")
        if name == "stout":
            apron(body, who, .85, "linen")
        {"average": sash, "tall": lambda *a: sash(*a, .085), "stout": scarf, "strong": scarf, "small": cowl}[name](body, who)
        if name in ("stout", "strong", "small"):
            belt(body, who, grow=.085 if name == "strong" else .055, buckle=name != "stout")
    for side, s in (("l", 1), ("r", -1)):
        build_arm(body, who, side, s, sleeve)
        build_leg(body, who, side, s, boots, not MALE and name in ("average", "tall", "stout"))
    build_head(body, who)
    return body


# --- Faces, painted into the texture -----------------------------------------

def paint_faces(rgb, alpha, position):
    """Eyes, brows and lips drawn into the skin's shading. Pixels with alpha 0 are
    later multiplied by the skin colour; the eyes keep their own colours."""
    for number, who in enumerate(PEOPLE.values()):
        jaw, chin, nose, eye, brow, lips = who["face"]
        local = (position - np.array(HEAD_AT) - np.array((number * 3.0, 0, 0))) / HEAD_SCALE
        x, y, z = (local[:, :, i] for i in range(3))
        here = (np.abs(x) < .20) & (y > -.2) & (y < .40) & (z > .06) & (alpha < .5)
        u = np.abs(x)
        soft = .0022

        def inside(distance, blur=soft):
            """1 where distance is negative, fading over blur."""
            return np.clip(.5 - distance / (2 * blur), 0, 1) * here

        def tint(amount, colour):
            for i in range(3):
                rgb[:, :, i] *= 1 - amount * (1 - colour[i])

        def cover(amount, colour):
            for i in range(3):
                rgb[:, :, i] += (colour[i] - rgb[:, :, i]) * amount
            alpha[:] = np.maximum(alpha, amount)

        def spot(cx, cy, sx, sy):
            return np.exp(-((u - cx) / sx) ** 2 - ((y - cy) / sy) ** 2) * here
        # Warm cheeks, a shaded socket, the sides and underside of the nose, under the lip.
        tint(.30 * spot(.105, .035, .045, .035), (1, .62, .55))
        tint(.34 * spot(EYE[0] - .004, EYE[1] + .022, .050, .022), (.70, .50, .45))
        tint(.35 * spot(.026, .020, .022, .010), (.55, .34, .30))
        tint(.22 * spot(0, -.080, .040, .010), (.62, .45, .42))
        tint(.40 * inside(.285 - y, .05), (.72, .60, .56))  # shadow of the hair

        # The eye: an almond, its outer corner slightly raised.
        half, up, down = .0375 * eye, (.0205 if MALE else .0235) * eye, .0135 * eye
        ex = (u - EYE[0]) / half
        ey = y - EYE[1] - .0035 * ex
        arch = np.clip(1 - ex ** 2, 0, 1)
        lid, floor = up * arch ** .75, -down * arch ** .85
        almond = np.maximum(ey - lid, floor - ey)
        almond = np.where(np.abs(ex) > 1, np.maximum(almond, (np.abs(ex) - 1) * half), almond)
        white = inside(almond)
        shade = np.clip((lid - ey) / (.018 * eye), 0, 1)  # the lid's shadow on the eye
        cover(white, (.90, .87, .84))
        tint(white * (1 - shade) * .55, (.55, .48, .48))
        ring = np.hypot(u - EYE[0] + .001, (ey - .0035)) - .0168 * eye
        iris = np.minimum(inside(ring), white)
        cover(iris, (.33, .22, .14))
        glow = np.clip((.004 - ey) / (.018 * eye), 0, 1)
        cover(iris * glow * .7, (.56, .40, .25))
        cover(np.minimum(inside(np.abs(ring + .001) - .0016), white) * .7, (.13, .08, .06))
        tint(iris * (1 - shade) * .6, (.35, .30, .30))
        cover(np.minimum(inside(np.hypot(u - EYE[0] + .001, ey - .0035) - .0075 * eye), white), (.05, .035, .035))
        cover(np.minimum(inside(np.hypot(x - np.sign(x) * EYE[0] - .006, ey - .0095) - .0036 * eye), white), (.97, .97, .97))
        # Lash line along the upper lid, thicker towards the outer corner; crease above; faint lower lid.
        reach = np.clip((1.10 - np.abs(ex - .04)) * 6, 0, 1)
        thick = (.0030 if MALE else .0044) * (1 + .45 * np.clip(ex, -1, 1.1))
        cover(inside(np.abs(ey - lid - thick * .4) - thick) * reach * .92, (.12, .075, .06))
        crease = up * 1.05 * np.clip(1 - (ex / 1.15) ** 2, 0, 1) ** .6 + .0105
        tint(inside(np.abs(ey - crease) - .0012, .003) * np.clip((1.1 - np.abs(ex)) * 4, 0, 1) * .45, (.50, .32, .28))
        tint(inside(np.abs(ey - floor + .001) - .0010, .0025) * np.clip((1 - np.abs(ex)) * 5, 0, 1) * .50, (.45, .28, .25))

        # Brows: soft, tapering outwards.
        bx = (u - .030) / .092
        by = y - (.190 + .020 * np.sin(np.clip(bx, 0, 1) * 2.3) - .010 * bx)
        weight = (.0085 if MALE else .0055) * brow * np.clip(1.15 - bx * .85, .1, 1)
        tint(inside(np.abs(by) - weight, .0035) * inside(np.abs(bx - .5) - .5, .05) * .80, (.30, .20, .16))

        # Lips: colour, then the line between them with softly raised corners.
        width = .046 if MALE else .042
        my = y + .0415 - .10 * u ** 2 / width
        bow = np.clip(1 - (u / width) ** 2, 0, 1)
        upper = .0125 * bow ** .7 * (1 - .22 * np.exp(-(u / .008) ** 2))
        lower = .0165 * bow ** .6
        mouth = inside(np.maximum(my - upper, -lower - my), .0035) * inside(u - width * .97, .003)
        tint(mouth * lips, (.86, .47, .45))
        tint(np.minimum(mouth, inside(-my, .003)) * .22, (.62, .45, .45))
        tint(inside(np.abs(my) - .0016 * np.clip(1.2 - u / width, .2, 1), .0022) * inside(u - width * 1.04, .006) * .85, (.34, .17, .16))
    # Godot's importer repaints pixels whose alpha is near 0, so store 0 as 0.1.
    # The shader undoes this.
    alpha[:] = .1 + .9 * alpha


# --- Animations: turns are degrees about X, Y, Z. -X swings a limb forwards. --

def WAVE(t, shift=0.0):
    return math.sin(2 * math.pi * (t + shift))


def pose(turns, moves=None):
    moves = moves or {}
    return {bone: (turns.get(bone, (0, 0, 0)), moves.get(bone, (0, 0, 0))) for bone in {**turns, **moves}}


def added(base, **extra):
    result = dict(base)
    for bone, turn in extra.items():
        result[bone] = tuple(a + b for a, b in zip(base.get(bone, (0, 0, 0)), turn))
    return result


def keyed(keys):
    """Blend between (time, turns, moves) with a soft start and stop."""
    def motion(t):
        for (t0, turns0, moves0), (t1, turns1, moves1) in zip(keys, keys[1:]):
            if t <= t1:
                break
        k = (t - t0) / (t1 - t0)
        k = k * k * (3 - 2 * k)

        def blend(a, b):
            return {bone: tuple(x + (y - x) * k for x, y in zip(a.get(bone, (0, 0, 0)), b.get(bone, (0, 0, 0)))) for bone in {**a, **b}}
        return pose(blend(turns0, turns1), blend(moves0, moves1))
    return motion


STAND = {"upperarm_l": (4, 0, -11), "lowerarm_l": (-14, 0, 0), "upperarm_r": (4, 0, 11), "lowerarm_r": (-14, 0, 0),
         "thigh_l": (-3, 0, 1), "thigh_r": (3, 0, -1), "calf_l": (3, 0, 0), "calf_r": (3, 0, 0), "foot_r": (-5, 0, 0)}


def idle(t):
    breath, sway = WAVE(t * 2), WAVE(t)
    return pose(added(STAND, pelvis=(0, 0, 1.2 * sway), spine_01=(0, 0, -1.4 * sway), spine_03=(1.0 * breath, 2 * sway, -.6 * sway), Head=(-1.0 * breath + 1.5 * WAVE(t, .3), 11 * WAVE(t, .15), 0),
                      upperarm_l=(-1.5 * breath, 0, 1.2 * sway), upperarm_r=(-1.5 * breath, 0, 1.2 * sway), thigh_l=(0, 0, -1.2 * sway), thigh_r=(0, 0, -1.2 * sway)),
                {"pelvis": (.018 * sway, -.012 + .005 * breath, 0)})


def stride(swing, knee, bob, lean, arms, bend):
    def motion(t):
        turns = {"spine_01": (lean, 5 * WAVE(t), 0), "spine_03": (lean * .4, 4 * WAVE(t), 0), "Head": (-lean, -7 * WAVE(t), 0),
                 "pelvis": (0, -5 * WAVE(t), 2 * WAVE(t, .25))}
        for side, shift, s in (("l", 0.0, 1), ("r", 0.5, -1)):
            forward, lift = WAVE(t, shift), max(0.0, WAVE(t, shift + .25))
            turns[f"thigh_{side}"] = (-swing * forward - knee * .25 * lift, 0, 0)
            turns[f"calf_{side}"] = (6 + knee * lift, 0, 0)
            turns[f"foot_{side}"] = (swing * .35 * forward - 6, 0, 0)
            turns[f"upperarm_{side}"] = (arms * forward, 0, -10 * s)
            turns[f"lowerarm_{side}"] = (-bend + bend * .35 * forward, 0, 0)
        return pose(turns, {"pelvis": (0, bob * abs(WAVE(t, .25)) - bob * 1.4, 0)})
    return motion


# Both hands lift and strike: works for chopping, digging or hammering once a tool is held.
_reach = added(STAND, spine_01=(14, 0, 0), spine_03=(8, 0, 0), thigh_l=(-16, 0, 0), calf_l=(20, 0, 0), thigh_r=(12, 0, 0), foot_r=(-6, 0, 0))
work = keyed([
    (0.00, added(_reach, upperarm_l=(-62, -20, -4), upperarm_r=(-62, 20, 4), lowerarm_l=(-16, 0, 0), lowerarm_r=(-16, 0, 0)), {"pelvis": (0, -.07, .06)}),
    (0.12, added(_reach, upperarm_l=(-58, -20, -4), upperarm_r=(-58, 20, 4), lowerarm_l=(-20, 0, 0), lowerarm_r=(-20, 0, 0), Head=(4, 0, 0)), {"pelvis": (0, -.07, .06)}),
    (0.58, added(STAND, upperarm_l=(-128, -14, 24), upperarm_r=(-136, 14, -24), lowerarm_l=(-52, 0, 0), lowerarm_r=(-56, 0, 0), spine_01=(-6, 0, 0), spine_03=(-7, 0, 0), Head=(8, 0, 0)), {"pelvis": (0, -.01, -.05)}),
    (0.70, added(STAND, upperarm_l=(-132, -14, 24), upperarm_r=(-140, 14, -24), lowerarm_l=(-56, 0, 0), lowerarm_r=(-60, 0, 0), spine_01=(-7, 0, 0), spine_03=(-8, 0, 0), Head=(9, 0, 0)), {"pelvis": (0, -.01, -.06)}),
    (0.88, added(_reach, upperarm_l=(-60, -20, -4), upperarm_r=(-60, 20, 4), lowerarm_l=(-12, 0, 0), lowerarm_r=(-12, 0, 0), spine_01=(4, 0, 0)), {"pelvis": (0, -.09, .07)}),
    (1.00, added(_reach, upperarm_l=(-62, -20, -4), upperarm_r=(-62, 20, 4), lowerarm_l=(-16, 0, 0), lowerarm_r=(-16, 0, 0)), {"pelvis": (0, -.07, .06)})])

FALLEN = {"root": (-88, 0, 0), "upperarm_l": (-10, 0, 52), "lowerarm_l": (-25, 0, 0), "upperarm_r": (-10, 0, -44), "lowerarm_r": (-30, 0, 0),
          "thigh_l": (-20, 0, 5), "calf_l": (38, 0, 0), "thigh_r": (-3, 0, -5), "calf_r": (8, 0, 0), "Head": (6, 26, 0)}
death = keyed([
    (0.00, STAND, {}),
    (0.18, added(STAND, spine_01=(14, 0, 0), spine_03=(12, 0, 0), Head=(16, 0, 0), upperarm_l=(-34, 0, 0), upperarm_r=(-34, 0, 0), lowerarm_l=(-60, 0, 0), lowerarm_r=(-60, 0, 0), calf_l=(16, 0, 0), calf_r=(16, 0, 0)), {"pelvis": (0, -.10, -.05)}),
    (0.38, {**FALLEN, "root": (-26, 0, 0), "calf_r": (30, 0, 0), "Head": (-10, 10, 0)}, {}),
    (0.66, FALLEN, {"root": (0, .28, .3)}), (0.76, {**FALLEN, "root": (-84, 0, 0), "Head": (0, 26, 0)}, {"root": (0, .32, .3)}),
    (0.88, FALLEN, {"root": (0, .28, .3)}), (1.00, FALLEN, {"root": (0, .28, .3)})])


def main():
    parts = [build_person(name, who) for name, who in PEOPLE.items()] + [style(name) for name in STYLES]
    for number, part in enumerate(parts):
        part.bake_at = (number * 3.0, 0, 0)  # apart, so they cast no shadow on each other
    step = 25 if MALE else 22
    build_light(f"citizens_{WHO}", parts, SKELETON, {
        "idle-loop": (4.0, idle), "walk-loop": (1.0, stride(step, 40, .045, 2, step * .8, 16)), "run-loop": (0.64, stride(step * 1.6, 80, .10, 11, 40, 74)),
        "work-loop": (1.5, work), "death": (1.5, death)},
        {part.name: [part.name] for part in parts}, far_triangles=lambda name, count: 90 if name.startswith("hair_") else 520, paint=paint_faces, planar_detail=5.6)


if __name__ == "__main__":
    main()
