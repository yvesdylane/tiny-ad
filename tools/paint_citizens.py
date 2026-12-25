"""Paints the citizens' texture: skin, hair, cloth and leather in many mixed shades.

Every pixel knows its place and direction on the model, so the colours can follow
the body: folds run down a skirt, boots are muddy at the sole, cheeks are red.
Skin, hair, clothes and team colours are multiplied in by the game where alpha is
low; whatever is covered with a colour of its own (dirt, stubble, eyes) raises alpha.
"""
import numpy as np


# --- Tools -------------------------------------------------------------------

def noise(p, scale, seed=0):
    """Smooth noise from -1 to 1. scale is the number of bumps per unit, per axis."""
    q = p * np.asarray(scale, dtype=np.float32) + 37.7 + seed * 11.3
    cell = np.floor(q).astype(np.int64)
    t = (q - cell).astype(np.float32)
    t = t * t * (3 - 2 * t)
    total = 0.0
    for corner in range(8):
        step = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
        h = (cell + step) * np.array([73856093, 19349663, 83492791])
        h = (h[:, 0] ^ h[:, 1] ^ h[:, 2]) + seed * 2654435761
        h = (h ^ (h >> 13)) * 1274126177 & 0x7FFFFFFF
        value = ((h ^ (h >> 16)) & 0xFFFF).astype(np.float32) / 32767.5 - 1
        total = total + value * np.prod(np.where(step, t, 1 - t), axis=1)
    return total


def clouds(p, scale, seed=0, octaves=4, rough=.55):
    """Noise at several sizes, about -1 to 1."""
    total, size, weight = 0.0, np.asarray(scale, dtype=np.float32) * np.ones(3, dtype=np.float32), 1.0
    for octave in range(octaves):
        total = total + noise(p, size, seed + octave * 7) * weight
        size, weight = size * 2.03, weight * rough
    return total * 1.15


def step(value, low, high):
    """0 below low, 1 above high, soft between them."""
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def gradient(t, *colours):
    """Colours spread evenly over t from 0 to 1."""
    places = np.linspace(0, 1, len(colours))
    return np.stack([np.interp(t, places, [c[i] for c in colours]) for i in range(3)], axis=1)


class Canvas:
    """The pixels of one material while they are painted, as screen (sRGB) colours."""

    def __init__(self, p, n, person):
        self.p, self.n, self.person = p, n, person
        self.rgb = np.ones_like(p)
        self.alpha = np.zeros(len(p), dtype=np.float32)

    def shade(self, amount):
        """Darken below 1, brighten above."""
        self.rgb *= amount[:, None]

    def tint(self, amount, colour):
        """Multiply by a colour, as thin paint does."""
        self.rgb *= 1 - amount[:, None] * (1 - np.array(colour, dtype=np.float32))

    def cover(self, amount, colour):
        """Lay a colour of its own over what is there."""
        amount = np.clip(amount, 0, 1)
        self.rgb += (np.asarray(colour, dtype=np.float32) - self.rgb) * amount[:, None]
        self.alpha = np.maximum(self.alpha, amount)


def lit_from_above(canvas, strength):
    """Surfaces that look up are paler and warmer, those that look down darker and cooler."""
    up = canvas.n[:, 1]
    canvas.shade(1 + strength * np.clip(up, -1, .8))
    canvas.tint(strength * np.clip(-up, 0, 1), (.80, .86, 1))


def folds(p, seed, bumps=5.0, length=.55):
    """Hanging folds: -1 in the valleys to 1 on the ridges, bending as they fall."""
    bent = p + .16 * np.stack([noise(p, .9, seed + 1), 0 * p[:, 0], noise(p, .9, seed + 2)], axis=1)
    big = noise(bent, (bumps, length, bumps), seed + 3)
    small = noise(bent, (bumps * 2.6, length * 1.8, bumps * 2.6), seed + 4)
    ridge = 1 - 2 * np.abs(big * .8 + small * .35)
    return np.clip(ridge, -1, 1) * .55 + big * .5 + small * .3


def weave(p, seed):
    """Threads, uneven like cloth woven by hand."""
    return noise(p, (70, 9, 70), seed) * .5 + noise(p, (9, 80, 9), seed + 1) * .5


# --- Materials ---------------------------------------------------------------

def paint_cloth(c, seed, depth=1.0):
    """Shared by garments, team cloth and linen: folds, threads, faded and grubby places."""
    p, y = c.p, c.p[:, 1]
    hanging = step(2.45 - y, 0, .5)
    fold = folds(p, seed) * (.55 + .45 * hanging)
    pulled = clouds(p @ np.array([[.8, .6, 0], [-.6, .8, 0], [0, 0, 1]]), (3.2, 1.1, 3.2), seed + 20, 3) * (1 - hanging)
    c.shade(.80 + depth * (.27 * fold + .17 * pulled + .05 * weave(p, seed + 30) + .06 * clouds(p, 1.6, seed + 40)))
    deep = np.clip(-fold - .15, 0, 1)
    c.tint(deep * .8 * depth, (.72, .70, .82))  # valleys turn cooler
    c.tint(np.clip(fold, 0, 1) * .5, (1, .97, .90))
    worn = clouds(p, (2.4, 1.7, 2.4), seed + 50)
    c.tint(step(worn, .1, .9) * .45, (1, .94, .80))  # sun and age
    c.tint(step(-worn, .15, .9) * .40, (.80, .82, .86))
    lit_from_above(c, .10)


def soil(c, seed, low, high, strength):
    """Dust and mud, thickest below the height low and gone above high."""
    rough = clouds(c.p, (6, 4, 6), seed)
    amount = np.clip(step(high - c.p[:, 1] + rough * .22 * (high - low), 0, high - low), 0, 1)
    mud = gradient(clouds(c.p, 5, seed + 5) * .5 + .5, (.25, .19, .13), (.40, .31, .21), (.52, .43, .31))
    c.cover(amount * strength * (.75 + .35 * rough), mud)


def paint_garment(c, seed):
    paint_cloth(c, seed)
    stain = clouds(c.p, (3.1, 2.6, 3.1), seed + 60, 5)
    c.tint(step(stain, .15, 1.1) * .50, (.62, .54, .46))
    c.cover(step(-stain, .3, 1.2) * .22, (.62, .57, .48))
    hem = np.array([1.62, 1.42, 1.78, 1.66, 1.60])[c.person]
    soil(c, seed + 70, .45, 1.15, .55)
    c.tint(step(hem + .42 - c.p[:, 1], 0, .5) * .22, (.70, .62, .52))


def paint_team(c, seed):
    paint_cloth(c, seed, 1.25)
    c.shade(np.full(len(c.p), .80, dtype=np.float32))
    # A dyed cloth is never one pure colour: grey-brown thread shows through where it wears.
    bare = clouds(c.p, (7, 5, 7), seed + 60, 5)
    c.cover(.16 + .16 * step(bare, 0, 1.2), gradient(bare * .5 + .5, (.16, .16, .19), (.30, .29, .29), (.44, .42, .39)))


def paint_linen(c, seed):
    c.rgb[:] = gradient(clouds(c.p, (2.2, 1.6, 2.2), seed + 90) * .5 + .5, (.64, .57, .46), (.75, .70, .60), (.83, .80, .72))
    paint_cloth(c, seed, 1.1)
    c.tint(step(clouds(c.p, 3, seed + 60, 5), .1, 1.1) * .5, (.74, .64, .50))
    soil(c, seed + 70, .45, 1.2, .6)
    c.alpha[:] = 1


def paint_leather(c, seed):
    p, y = c.p, c.p[:, 1]
    tone = clouds(p, (2.2, 1.5, 2.2), seed, 3) * .42 + clouds(p, 13, seed + 9, 3) * .16 + .50
    c.rgb[:] = gradient(tone, (.17, .105, .075), (.31, .19, .125), (.43, .285, .18), (.55, .40, .265))
    red = clouds(p, 1.9, seed + 12)
    c.tint(step(red, .1, .8) * .5, (1, .82, .70))
    c.tint(step(-red, .2, .9) * .4, (.84, .92, .88))
    c.shade(1 + .16 * noise(p, 34, seed + 14) + .10 * noise(p, 70, seed + 15))
    crease = 1 - np.abs(noise(p, (4, 13, 4), seed + 16)) * 5  # where a boot bends
    ankle = step(.75 - y, 0, .35) * step(y - .12, 0, .1) + .08
    c.shade(1 - .38 * np.clip(crease, 0, 1) * np.clip(ankle, 0, 1))
    scuff = clouds(p, 16, seed + 18, 3)
    c.cover(step(scuff, .55, 1.0) * .45, (.60, .46, .33))
    lit_from_above(c, .14)
    soil(c, seed + 30, .03, .42, .75)
    c.alpha[:] = 1


TROUSERS = np.array([  # dark and light, one pair for each of the five people
    ((.20, .175, .15), (.41, .365, .31)), ((.17, .165, .14), (.36, .35, .285)), ((.23, .165, .12), (.45, .345, .255)),
    ((.165, .15, .15), (.355, .325, .315)), ((.21, .185, .13), (.43, .385, .28))])


def paint_trousers(c, seed):
    p, y = c.p, c.p[:, 1]
    wrinkle = clouds(p, (3.5, 7, 3.5), seed + 3, 3) * (.5 + step(.35 - np.abs(y - 1.2), 0, .3)) + .5 * folds(p, seed + 6, 6, .8)
    t = np.clip(.48 + .42 * wrinkle + .18 * clouds(p, 2, seed), 0, 1)[:, None]
    dark, light = TROUSERS[c.person].transpose(1, 0, 2)
    c.rgb[:] = dark + (light - dark) * t
    c.shade(1 + .12 * weave(p, seed + 30))
    c.cover(step(clouds(p, 4, seed + 40), .3, 1.0) * .35, (.46, .40, .31))  # rubbed knees and seat
    lit_from_above(c, .10)
    soil(c, seed + 70, .5, 1.15, .5)
    c.alpha[:] = 1


def paint_lining(c, seed):
    c.rgb[:] = gradient(clouds(c.p, (6, 1.5, 6), seed) * .5 + .5, (.17, .15, .125), (.30, .265, .22))
    c.alpha[:] = 1


def paint_brass(c, seed):
    c.rgb[:] = gradient(clouds(c.p, 16, seed, 3) * .6 + .5, (.24, .16, .08), (.52, .38, .16), (.72, .57, .28), (.90, .80, .52))
    c.alpha[:] = 1


def paint_hair(c, seed):
    p = c.p
    bent = p + .05 * np.stack([noise(p, 4, seed), 0 * p[:, 0], noise(p, 4, seed + 1)], axis=1)
    locks = noise(bent, (13, 1.8, 13), seed + 2)
    strands = noise(bent, (36, 2.6, 36), seed + 3) * .6 + noise(bent, (80, 4, 80), seed + 4) * .4
    c.shade(np.clip(.66 + .24 * locks + .30 * strands, .16, 1))
    c.tint(step(strands, .0, .8) * .5, (1, .90, .74))  # sun-bleached strands
    c.tint(step(-locks, .1, .8) * .55, (.70, .62, .62))
    c.shade(1 - .30 * step(3.62 - p[:, 1], 0, .5))  # darker at the nape and below
    c.cover(step(noise(bent, (60, 3, 60), seed + 6), .72, 1) * .22, (.50, .46, .42))  # a few pale hairs
    lit_from_above(c, .22)


def paint_skin(c, seed):
    p = c.p
    c.rgb[:] = (.90, .875, .86)
    blood = clouds(p, (3.4, 2.6, 3.4), seed)
    c.tint(step(blood, .05, .9) * .45, (1, .85, .80))
    c.tint(step(-blood, .05, .9) * .45, (.90, .90, .78))
    c.shade(1 + .055 * clouds(p, 7, seed + 8) + .035 * noise(p, 55, seed + 9))
    c.tint(step(clouds(p, 19, seed + 10, 2), .55, 1.0) * .28, (.78, .60, .50))  # spots and freckles
    # Arms: sinew along them, sunburn on top, shade between arm and body.
    arm = step(np.abs(p[:, 0]) - .30, 0, .06) * step(3.4 - p[:, 1], 0, .1)
    c.shade(1 + arm * .15 * noise(p, (9, 1.7, 9), seed + 12))
    inward = -c.n[:, 0] * np.sign(p[:, 0])
    c.tint(arm * np.clip(inward, 0, 1) * .55, (.70, .58, .54))
    c.tint(arm * np.exp(-((p[:, 1] - 2.86) / .09) ** 2) * .30, (.92, .66, .58))  # elbows
    hand = arm * step(2.45 - p[:, 1], 0, .08)
    c.tint(hand * .25, (.94, .78, .70))
    c.tint(hand * (1 - step(np.abs(noise(p, (22, 3, 22), seed + 14)), 0, .3)) * .35, (.55, .40, .34))  # between the fingers
    c.cover(hand * step(clouds(p, 12, seed + 16), .1, 1) * .28, (.36, .27, .20))  # working hands
    lit_from_above(c, .16)


# --- Faces -------------------------------------------------------------------

def paint_faces(c, people, male, head_at, head_scale, eye_at, seed):
    """Everything here is soft: a face is read from its shadows, not from lines."""
    local = (c.p - np.array(head_at)) / head_scale
    noisy = clouds(local, 9, seed)
    fine = noise(local, 90, seed + 5)
    for number, who in enumerate(people.values()):
        jaw, chin, nose, eye, brow, lips = who["face"]
        x, y, z = local.T
        here = (np.abs(x) < .23) & (y > -.22) & (y < .42) & (z > .0) & (c.person == number)
        u = np.abs(x)
        age = (.35, .75, .6, .55, .1)[number] * (1 if male else .35)
        gaunt = 1 if male else .55  # women's faces are rounder, with softer hollows

        def inside(distance, blur):
            return np.clip(.5 - distance / (2 * blur), 0, 1) * here

        def spot(cx, cy, sx, sy, tilt=0.0):
            dx, dy = u - cx, y - cy
            return np.exp(-((dx + tilt * dy) / sx) ** 2 - ((dy - tilt * dx) / sy) ** 2) * here

        # The skull under the skin: temples, sockets, cheekbones, nose, jaw.
        c.tint(gaunt * .62 * spot(.185, .10, .050, .13), (.62, .48, .43))
        c.tint(.60 * spot(eye_at[0] - .012, eye_at[1] + .012, .052, .030), (.52, .36, .31))
        c.tint(.45 * spot(.030, eye_at[1] + .010, .016, .034), (.50, .34, .29))
        c.tint(gaunt * .38 * spot(eye_at[0], eye_at[1] - .036, .040, .012, -.2), (.60, .45, .46))  # tired skin below the eye
        c.tint(gaunt * .34 * spot(.034, .058, .013, .050), (.58, .42, .36))
        c.tint(.50 * spot(.022, .016, .026, .010), (.40, .25, .22))
        c.tint(gaunt * .40 * spot(.125, -.010, .034, .060, .5), (.62, .47, .42))
        c.tint(gaunt * .55 * spot(.055, -.150, .110, .036), (.50, .39, .36))
        c.tint(.32 * spot(0, -.083, .036, .009), (.50, .36, .33))
        # Blood close to the skin, blurred and uneven.
        flush = .75 + .5 * noisy
        c.tint(.50 * spot(.112, .038, .044, .036) * flush, (1, .62, .54))
        c.tint(.42 * spot(0, .040, .026, .022) * flush, (1, .62, .55))
        c.tint(.22 * spot(0, -.125, .040, .024) * flush, (1, .70, .62))
        c.tint(.20 * spot(.06, .25, .09, .04) * flush, (1, .80, .70))
        # Light on the bone, where the paint is thinnest.
        c.shade(1 + here * (.09 * spot(0, .085, .011, .05) + .08 * spot(.105, .078, .034, .014) + .07 * spot(.0, .245, .08, .032) + .05 * spot(0, -.118, .024, .014)))
        # Lines of age: from the nose to the mouth, and across the brow.
        c.tint(age * .55 * inside(np.abs(u - .046 - (.030 - y) * .38) - .001, .007) * (y < .030) * (y > -.055), (.52, .36, .32))
        for line in (.232, .254):
            c.tint(age * .30 * inside(np.abs(y - line - .05 * noisy * .2) - .001, .006) * (u < .085), (.55, .40, .35))
        if male:
            beard = np.clip(np.maximum(step(-.030 - y + (u - .05) * .75, 0, .055), .9 * spot(0, -.016, .042, .010)), 0, 1) * here
            c.cover(beard * (.17 + .15 * age) * (1 + .5 * fine), (.27, .225, .21))
        c.tint(.62 * inside(.268 - y, .05), (.52, .40, .35))  # shadow of the hair

        # The eye: small, in shadow, with soft edges.
        half, up, down = .0315 * eye, (.0128 if male else .0155) * eye, .0085 * eye
        ex = (u - eye_at[0]) / half
        ey = y - eye_at[1] - .0025 * ex
        arch = np.clip(1 - ex ** 2, 0, 1)
        lid, floor = up * arch ** .7, -down * arch ** .8
        almond = np.maximum(np.maximum(ey - lid, floor - ey), (np.abs(ex) - 1) * half)
        white = inside(almond, .0035)
        under = np.clip((lid - ey) / (.016 * eye), 0, 1)
        c.cover(white * .92, gradient(under, (.36, .27, .24), (.66, .58, .53), (.76, .70, .65)))
        iris = np.minimum(inside(np.hypot(u - eye_at[0], ey - .002) - .0118 * eye, .0035), white)
        colour = ((.25, .16, .10), (.26, .28, .22), (.24, .30, .34), (.22, .14, .09), (.28, .20, .11))[number]
        c.cover(iris * .95, gradient(np.clip((.006 - ey) / (.018 * eye), 0, 1), [k * .45 for k in colour], colour, [min(k * 1.35, 1) for k in colour]))
        c.cover(np.minimum(inside(np.hypot(u - eye_at[0], ey - .002) - .0048 * eye, .003), white) * .9, (.055, .04, .04))
        c.cover(np.minimum(inside(np.hypot(x - np.sign(x) * eye_at[0] - .004, ey - .0060) - .0018 * eye, .0022), white) * .55, (.85, .85, .84))
        reach = np.clip((1.12 - np.abs(ex)) * 5, 0, 1)
        c.cover(inside(np.abs(ey - lid - .002) - (.0014 if male else .0026), .0035) * reach * (.70 if male else .85), (.13, .085, .07))
        c.tint(inside(np.abs(ey - up * 1.9 * np.clip(1 - (ex / 1.25) ** 2, 0, 1) ** .6 - .004) - .001, .005) * reach * .50, (.48, .33, .28))
        c.tint(inside(np.abs(ey - floor + .002) - .001, .004) * reach * .40, (.52, .32, .29))

        # Brows of separate hairs.
        bx = (u - .026) / .092
        by = y - (.184 + .020 * np.sin(np.clip(bx, 0, 1) * 2.3) - .012 * bx)
        weight = (.0085 if male else .0055) * brow * np.clip(1.15 - bx * .85, .1, 1)
        hairs = .75 + .45 * noise(np.stack([x + np.sign(x) * by * .8, y, z], axis=1), (170, 30, 5), seed + 8)
        c.cover(inside(np.abs(by) - weight, .006) * inside(np.abs(bx - .5) - .5, .08) * hairs * .92, (.13, .09, .07))

        # Lips: two tones that melt into the skin.
        width = .044 if male else .041
        my = y + .0415 - .10 * u ** 2 / width
        bow = np.clip(1 - (u / width) ** 2, 0, 1)
        upper, lower = .0095 * bow ** .7 * (1 - .22 * np.exp(-(u / .008) ** 2)), .0135 * bow ** .6
        mouth = inside(np.maximum(my - upper, -lower - my), .006) * inside(u - width * .95, .005)
        c.tint(mouth * (.50 + .45 * lips), (.90, .52, .50))
        c.tint(np.minimum(mouth, inside(-my, .005)) * .35, (.62, .45, .45))
        c.shade(1 + .10 * spot(0, -.052, .018, .005))
        c.tint(inside(np.abs(my) - .0010, .0045) * inside(u - width, .008) * .80, (.32, .18, .17))


PAINTERS = {"garment": paint_garment, "team": paint_team, "linen": paint_linen, "leather": paint_leather, "trousers": paint_trousers,
            "lining": paint_lining, "brass": paint_brass, "hair": paint_hair, "skin": paint_skin}


def painter(people, male, head_at, head_scale, eye_at):
    """Returns the function that model_kit.bake() calls with the baked creases and edges."""
    def paint(light, surface):
        """light: how much light reaches each pixel, 1 in the open. Returns colours and alpha."""
        rgb, alpha = np.ones((len(light), 3), dtype=np.float32), np.zeros(len(light), dtype=np.float32)
        for number, (name, brush) in enumerate(PAINTERS.items()):
            chosen = surface.material == name
            part = surface.part[chosen]
            # A shift per person, so that no two wear the same folds and stains.
            canvas = Canvas(surface.position[chosen], surface.normal[chosen], np.minimum(part, len(people) - 1))
            place, canvas.p = canvas.p, canvas.p + part[:, None] * np.array([0, 0, 9.0], dtype=np.float32)
            brush(canvas, 100 * (number + 1) + (0 if male else 50))
            if name == "skin":
                canvas.p = place
                paint_faces(canvas, people, male, head_at, head_scale, eye_at, 7)
            shadow = light[chosen]
            canvas.shade(shadow)
            canvas.tint(np.clip(1 - shadow, 0, 1) * .45, (.80, .74, .78))
            rgb[chosen], alpha[chosen] = canvas.rgb, canvas.alpha
        # Godot's importer repaints pixels whose alpha is near 0, so store 0 as 0.1.
        # The shader undoes this.
        return np.clip(rgb, 0, 1), .1 + .9 * np.clip(alpha, 0, 1)
    return paint
