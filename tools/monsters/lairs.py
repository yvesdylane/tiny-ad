"""Where monsters live, and what their skills leave on others: a burrow, a nest, a camp, webs, a marsh and dust.

The first three are shapes like the monsters. The others are flat cards with a painted picture.
"""
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from .rig import TO_GAME, Glb
from .shape import Noise, Shape, bake, rgb, unfold, vec

SIZE = 2.5  # how much larger than the sketch, as for the monsters


def save(path, name, points, faces, normals, places, picture):
    glb = Glb()
    glb.credit = "Tiny-ad"
    root = glb.node(name)
    mesh = glb.add("meshes", {"name": name, "primitives": [{
        "attributes": {"POSITION": glb.accessor(np.asarray(points, float).tolist(), "VEC3", bounds=True),
                       "NORMAL": glb.accessor(np.asarray(normals, float).tolist(), "VEC3"),
                       "TEXCOORD_0": glb.accessor(np.asarray(places, float).tolist(), "VEC2")},
        "indices": glb.accessor([(int(i),) for i in np.asarray(faces).ravel()], "SCALAR", "H")}]})
    glb.node("body", root, mesh=mesh)
    glb.save(path / f"{name}.glb", root)
    picture.save(path / f"{name}.png")


def solid(path, name, shape, triangles, cell, picture=512):
    points, faces, normals, field = shape.mesh(triangles, cell)
    points, faces, normals, places = unfold(points, faces, normals, picture)
    image = bake(shape, points, faces, normals, places, field, picture, 0, len(name), 1)
    save(path, name, points @ TO_GAME.T * SIZE, faces, normals @ TO_GAME.T, places, image)


class Cards:
    """Pieces of one picture, standing or lying somewhere. Their light is that of flat ground."""

    def __init__(self):
        self.points, self.faces, self.places = [], [], []

    def add(self, corner, right, up, part=(0, 0, 1, 1)):
        """`part`: the left, top, right and bottom of the piece in the picture."""
        first = len(self.points)
        corner, right, up = vec(*corner), vec(*right), vec(*up)
        self.points += [corner, corner + right, corner + right + up, corner + up]
        left, top, end, bottom = part
        self.places += [(left, bottom), (end, bottom), (end, top), (left, top)]
        self.faces += [(first, first + 1, first + 2), (first, first + 2, first + 3)]

    def save(self, path, name, picture):
        save(path, name, self.points, self.faces, [(0, 1, 0)] * len(self.points), self.places, picture)


# The shapes

def burrow(path):
    s = Shape()
    earth, dark = "#5d4730", "#1c140d"
    chance = np.random.default_rng(3)
    s.ell((-.1, 0, 0), (1.0, .42, .85), earth, .1, .04)
    s.ell((-.5, .05, .35), (.7, .36, .55), "#66502f", .15, .05)
    s.ell((.75, 0, -.35), (.55, .13, .45), "#6d5437", .12, .02)
    s.cut((.72, .16, .02), (.62, .20, .24), dark, .03, pitch=-12)
    s.ell((.30, .13, .02), (.14, .17, .21), dark, .01)
    for _ in range(26):
        angle, far, r = chance.uniform(0, 6.28), chance.uniform(.75, 1.5), chance.uniform(.02, .075)
        s.ell((far * math.cos(angle), r * .4, far * math.sin(angle) * .9), (r, r * .7, r * .9), "#6d5a44", .02)
    for x, z, turn in ((1.15, .5, 20), (1.3, -.1, 70), (.95, -.75, -40)):  # what they ate
        s.cap((x, .03, z), .018, (x + .2 * math.cos(turn), .03, z + .2 * math.sin(turn)), .018, "#d8ccb0", .003)
    solid(path, "burrow", s, 1500, .03)


def nest(path):
    s = Shape()
    chance = np.random.default_rng(5)
    s.ell((0, 0, 0), (1.0, .10, 1.0), "#7a6440", .05, .06)
    for i in range(120):
        angle, turn = chance.uniform(0, 6.28), chance.normal(1.45, .3)
        height = chance.uniform(.02, .34)
        far, length = 1.08 + chance.normal(0, .1) - .15 * height, chance.uniform(.3, .62)
        middle = vec(far * math.cos(angle), height, far * math.sin(angle))
        way = vec(math.cos(angle + turn), chance.normal(0, .16), math.sin(angle + turn)) * length
        colour = ("#5b442c", "#6e5637", "#4a3825", "#85704e")[i % 4]
        s.cap(middle - way, chance.uniform(.02, .036), middle + way, .012, colour, .004, .02)
    for x, z, lean in ((.12, .2, 20), (-.22, -.02, -15), (.16, -.24, 60)):
        s.ell((x, .20, z), (.19, .15, .15), "#d9cfb4", .004, yaw=lean, pitch=14)
    solid(path, "nest", s, 4200, .024, 1024)


def hearth(s, chance):
    s.ell((0, -.02, 0), (.42, .05, .42), "#2a2420", .03)
    for i in range(9):
        a = i * 6.283 / 9
        s.ell((.42 * math.cos(a), .05, .42 * math.sin(a)), (.09, .08, .075), ("#77716a", "#8a847a", "#66605a")[i % 3], .008, yaw=math.degrees(a) + chance.uniform(-20, 20))
    for i in range(4):
        a = i * 1.57 + .4
        s.cap((.3 * math.cos(a), .05, .3 * math.sin(a)), .04, (-.05 * math.cos(a), .15, -.05 * math.sin(a)), .035, "#3a2a1e", .005, .03)


def fireplace(path):
    """In the middle of a town of monsters."""
    s, chance = Shape(), np.random.default_rng(8)
    hearth(s, chance)
    for i in range(4):  # logs to sit on
        a = i * math.pi / 2 + .6
        x, z, u, v = 1.25 * math.cos(a), 1.25 * math.sin(a), -.42 * math.sin(a), .42 * math.cos(a)
        s.cap((x - u, .13, z - v), .13, (x + u, .13, z + v), .12, "#5f4a34", .006, .05)
    solid(path, "fireplace", s, 1400, .026, 512)


def camp(path):
    s, chance = Shape(), np.random.default_rng(8)
    hearth(s, chance)
    for x, z, turn in ((-1.7, 1.0, -30), (-1.5, -1.35, 40)):  # tents of hide
        c, d = math.cos(math.radians(turn)), math.sin(math.radians(turn))

        def at(a, y, b):
            return vec(x + a * c - b * d, y, z + a * d + b * c)
        for side in (1, -1):
            a, b, e, f = at(.75, 0, .72 * side), at(-.8, 0, .72 * side), at(.68, 1.12, 0), at(-.72, .98, 0)
            tone = "#8a6d49" if side > 0 else "#7b5f3e"
            s.tri(a, b, e, .022, tone, .02, .02)
            s.tri(b, f, e, .022, tone, .02, .02)
            for end, top in ((.72, 1.12), (-.77, .98)):
                s.cap(at(end, 0, .76 * side), .03, at(end * .93, top + .2, -.12 * side), .022, "#5a4229", .004, .02)
        s.tri(at(-.76, 0, .7), at(-.76, 0, -.7), at(-.7, .98, 0), .022, "#6e5537", .02, .02)
        s.cap(at(.72, 1.12, 0), .024, at(-.76, .98, 0), .024, "#5a4229", .004)
        for t in (.25, .55):
            s.ell(at(.1, 1.05 * (1 - t), .72 * t + .02), (.16, .1, .1), "#5f452b", .02, .02, yaw=turn)
    for x, z in ((1.05, .75), (.95, -.85)):  # logs to sit on
        s.cap((x - .3, .13, z), .13, (x + .32, .13, z * .7), .12, "#5f4a34", .006, .05)
    s.cap((-.55, 0, -.55), .02, (-.42, 1.15, -.62), .016, "#5a4229", .003)  # a skull on a stick
    s.ell((-.42, 1.22, -.62), (.12, .10, .09), "#ddd2b8", .02)
    s.ell((-.32, 1.17, -.62), (.07, .055, .05), "#ddd2b8", .03)
    solid(path, "camp", s, 4200, .026, 1024)


# The pictures

def threads(size, spokes, rounds, seed, torn=.12):
    """A spider's web, white on nothing."""
    chance = np.random.default_rng(seed)
    big = size * 2
    image = Image.new("L", (big, big), 0)
    draw = ImageDraw.Draw(image)
    turns = np.linspace(0, 2 * math.pi, spokes, endpoint=False) + chance.normal(0, .07, spokes)
    ends = big / 2 * chance.uniform(.84, .98, spokes)

    def at(i, share):
        i %= spokes
        return big / 2 + ends[i] * share * math.cos(turns[i]), big / 2 + ends[i] * share * math.sin(turns[i])
    for i in range(spokes):
        draw.line([at(i, 0), at(i, 1)], fill=235, width=max(big // 150, 2))
        for k in range(1, rounds):
            if chance.random() < torn:
                continue
            share = (k + chance.normal(0, .14)) / rounds
            a, b = at(i, share), at(i + 1, share)
            sag = ((a[0] + b[0]) / 2 * .94 + big * .03, (a[1] + b[1]) / 2 * .94 + big * .03)
            draw.line([a, sag, b], fill=int(chance.uniform(170, 240)), width=max(big // 210, 2), joint="curve")
    thin = image.resize((size, size), Image.LANCZOS)
    haze = thin.filter(ImageFilter.GaussianBlur(size / 60)).point(lambda v: v * .8)
    alpha = Image.fromarray(np.maximum(np.asarray(thin), np.asarray(haze)))
    picture = Image.new("RGBA", (size, size), (246, 246, 240, 0))
    picture.putalpha(alpha)
    return picture


def web(path):
    cards = Cards()
    cards.add((-4.5, .12, 4.5), (9, 0, 0), (0, .12, -9))
    for turn, far, lean in ((.3, 2.6, 1.2), (2.4, 2.9, .9), (4.4, 2.7, 1.4)):
        out, side = vec(math.cos(turn), 0, math.sin(turn)), vec(-math.sin(turn), 0, math.cos(turn))
        cards.add(out * far - side * 2.4, side * 4.8, out * lean + vec(0, 3.4, 0))
    cards.save(path, "web", threads(512, 15, 11, 2))


def cobweb(path):
    """Around someone's legs."""
    cards = Cards()
    cards.add((-1.7, .1, 1.7), (3.4, 0, 0), (0, 0, -3.4))
    for i in range(6):
        turn = i * math.pi / 3
        out, side = vec(math.cos(turn), 0, math.sin(turn)), vec(-math.sin(turn), 0, math.cos(turn))
        cards.add(out * 1.25 - side * .95, side * 1.9, -out * .75 + vec(0, 2.7, 0))
    cards.save(path, "cobweb", threads(256, 13, 9, 4, .03))


def spots(size, scale, seed):
    """Soft noise from 0 to 1."""
    v, u = np.mgrid[0:size, 0:size] / size * scale
    noise = Noise(seed)
    layers = [noise.at(np.stack([u * f, v * f, np.full_like(u, 7.3 * f)], -1).reshape(-1, 3)).reshape(size, size) for f in (1, 2, 4, 8)]
    return sum(layer * share for layer, share in zip(layers, (.45, .28, .17, .10)))


def dust(path):
    size = 256
    v, u = np.mgrid[0:size, 0:size] / (size / 2) - 1
    cloud = np.clip(1 - np.hypot(u, v), 0, 1) ** .8 * np.clip(spots(size, 5, 6) * 2.6 - .75, 0, 1)
    colour = rgb("#cdb588") * (.8 + .4 * spots(size, 9, 2))[..., None]
    picture = np.dstack([np.clip(colour, 0, 1), np.clip(cloud * 1.15, 0, .92)])
    cards = Cards()
    for turn in (0, 1.05, 2.1):
        side = vec(math.cos(turn), 0, math.sin(turn))
        cards.add(vec(0, 2.3, 0) - side * 1.7, side * 3.4, (0, 3.2, 0))
    cards.save(path, "dust", Image.fromarray((picture * 255).astype(np.uint8), "RGBA"))


def marsh(path):
    """The upper three quarters of the picture are the ground, below it are reeds."""
    size = 1024
    v, u = np.mgrid[0:size, 0:size] / (size / 2) - 1
    rough, fine = spots(size, 7, 11), spots(size, 40, 12)
    far = np.hypot(u, v) + (rough - .5) * .55
    wet = np.clip((spots(size, 9, 14) - .46) * 14, 0, 1) * np.clip((.86 - far) * 6, 0, 1)
    mud = rgb("#4b4128") * (.62 + .75 * fine)[..., None] * (1 - .35 * rough[..., None]) + rgb("#28330f") * (.35 * rough)[..., None]
    shine = .75 + .6 * spots(size, 18, 15)
    water = rgb("#2f3d33") * shine[..., None] + np.clip(shine - 1.08, 0, 1)[..., None] * 1.1
    rim = np.clip(1 - np.abs(wet - .5) * 2, 0, 1)[..., None]
    ground = mud * (1 - wet[..., None]) + water * wet[..., None]
    ground *= 1 - .35 * rim
    alpha = np.clip((.95 - far) * 4, 0, 1) * (.86 + .14 * wet)
    ground = Image.fromarray((np.dstack([np.clip(ground, 0, 1), alpha]) * 255).astype(np.uint8), "RGBA").resize((1024, 768), Image.LANCZOS)

    chance = np.random.default_rng(9)
    wide, high = 2048, 512
    reeds = Image.new("RGBA", (wide, high), (92, 100, 48, 0))
    draw = ImageDraw.Draw(reeds)
    for clump in range(4):
        middle = (clump + .5) * wide / 4
        for i in range(34):
            foot, lean, tall = middle + chance.normal(0, 46), chance.normal(0, 60), chance.uniform(.45, .97) * high
            tone = chance.uniform(.65, 1.25)
            colour = tuple(int(c * tone) for c in ((104, 116, 52), (134, 128, 66), (78, 96, 42))[i % 3]) + (255,)
            top = (min(max(foot + lean, middle - 240), middle + 240), high - tall)
            bend = (foot + lean * .35, high - tall * .55)
            thick = chance.uniform(6, 11)
            draw.polygon([(foot - thick / 2, high), (bend[0] - thick / 2, bend[1]), top, (bend[0] + thick / 2, bend[1]), (foot + thick / 2, high)], fill=colour)
            if i % 6 == 0:  # with a brown head
                draw.rounded_rectangle([top[0] - 9, top[1] - 6, top[0] + 9, top[1] + 74], 9, fill=(92, 58, 32, 255))
    picture = Image.new("RGBA", (1024, 1024), (84, 92, 46, 0))
    picture.paste(ground, (0, 0))
    picture.paste(reeds.resize((1024, 256), Image.LANCZOS), (0, 768))

    cards = Cards()
    cards.add((-20, .05, 20), (40, 0, 0), (0, 0, -40), (.002, .002, .998, .747))
    for i in range(46):
        turn, out = chance.uniform(0, 6.283), 16.5 * math.sqrt(chance.uniform(.12, 1))
        foot, wide = vec(out * math.cos(turn), 0, out * math.sin(turn)), chance.uniform(2.6, 3.8)
        clump, lean = chance.integers(4), chance.uniform(0, 3.14)
        for cross in (0, 1.57):
            side = vec(math.cos(lean + cross), 0, math.sin(lean + cross))
            cards.add(foot - side * wide / 2, side * wide, (0, wide * 1.05, 0), (clump / 4 + .003, .755, clump / 4 + .247, .998))
    cards.save(path, "marsh", picture)


LAIRS = {function.__name__: function for function in (burrow, nest, camp, fireplace, web, cobweb, dust, marsh)}


def build(folder, function):
    function(Path(folder))
    print(f"{function.__name__}: done")
