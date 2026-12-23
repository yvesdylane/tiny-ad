#!/usr/bin/env python3
"""Paint the two textures shared by every building and plant.

Usage: python3 tools/world_textures.py assets/world      (needs numpy and Pillow)

structures.png is a stack of horizontal strips. Each strip is one material and
repeats sideways without a seam, so walls of any length can use it. A strip
also repeats upwards. foliage.png holds leaf cards with transparent gaps.
Everything here is computed; no photographs or other people's textures are used.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SIZE = 2048
PER_METRE = 94
WIDTH = SIZE / PER_METRE  # metres before a strip repeats
GUTTER = 8  # wrapped pixels around a strip, so that mipmaps do not bleed
# name: height in metres, from the top of the texture down
STRIPS = {
    "thatch": 1.4, "tiles": 1.4, "shingles": 1.2, "plaster": 1.8, "rubble": 1.8, "ashlar": 1.75, "planks": 1.0,
    "timber": 0.3, "bark": 0.5, "wattle": 0.9, "cloth": 0.7, "hay": 0.6, "soil": 1.0, "cobble": 1.0, "rock": 1.0,
    "ore": 0.9, "iron": 0.2, "gold": 0.2, "dark": 0.1, "ember": 0.1, "log_end": 0.25,
}


def strip_rows():
    """name: (first pixel row, pixel height), without the gutter"""
    rows, y = {}, 0
    for name, metres in STRIPS.items():
        height = round(metres * PER_METRE)
        rows[name] = (y + GUTTER, height)
        y += height + 2 * GUTTER
    assert y <= SIZE, y
    return rows


# --- Noise and light ---------------------------------------------------------

rng = np.random.default_rng(7)


def noise(h, w, scale, stretch=(1, 1), rough=2.0):
    """Seamless noise, mean 0 and deviation 1. scale is the largest blob in pixels.
    stretch above 1 squeezes the blobs down (y) or sideways (x), below 1 pulls them out."""
    fy = np.fft.fftfreq(h)[:, None] / stretch[0]
    fx = np.fft.fftfreq(w)[None, :] / stretch[1]
    f = np.sqrt(fy ** 2 + fx ** 2)
    power = 1 / (1 + (f * scale) ** 2) ** (rough / 2 + 0.25)
    power[0, 0] = 0
    out = np.fft.ifft2(np.fft.fft2(rng.standard_normal((h, w))) * power).real
    return out / (out.std() + 1e-9)


def blur(a, radius):
    fy, fx = np.fft.fftfreq(a.shape[0])[:, None], np.fft.fftfreq(a.shape[1])[None, :]
    return np.fft.ifft2(np.fft.fft2(a) * np.exp(-2 * (np.pi * radius) ** 2 * (fx ** 2 + fy ** 2))).real


def smooth(a, low, high):
    t = np.clip((a - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def ramp(t, *colours):
    t = np.clip(t, 0, 1) * (len(colours) - 1)
    c = np.array(colours, float) / 255
    i = np.clip(t.astype(int), 0, len(colours) - 2)
    return c[i] + (c[i + 1] - c[i]) * (t - i)[..., None]


def light(height, strength=1.0, cavity=1.0, radius=5):
    """Paint sunlight from the upper left and dirt in the gaps onto a height map in pixels."""
    up = np.roll(height, 1, 0) - np.roll(height, -1, 0)
    left = np.roll(height, 1, 1) - np.roll(height, -1, 1)
    lit = 1 - strength * (0.16 * up + 0.08 * left)
    gap = height - blur(height, radius)
    return (np.clip(lit, 0.45, 1.5) * np.clip(1 + cavity * 0.12 * gap, 0.4, 1.25))[..., None]


def cells(h, w, cy, cx, jitter=0.8):
    """Stones: distance to the edge between two stones (in pixels), and each pixel's stone number."""
    ny, nx = max(1, round(h / cy)), max(1, round(w / cx))
    py = (np.arange(ny)[:, None] + 0.5 + jitter * (rng.random((ny, nx)) - 0.5)) * h / ny
    px = (np.arange(nx)[None, :] + 0.5 * (np.arange(ny)[:, None] % 2) + 0.5 + jitter * (rng.random((ny, nx)) - 0.5)) * w / nx
    y, x = np.mgrid[0:h, 0:w].astype(float)
    x += 2.2 * noise(h, w, 24)
    y += 2.2 * noise(h, w, 24)
    gy, gx = (y * ny / h).astype(int), (x * nx / w).astype(int)
    best, second = np.full((h, w), 1e9), np.full((h, w), 1e9)
    owner = np.zeros((h, w), int)
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            iy, ix = (gy + dy) % ny, (gx + dx) % nx
            ddy = np.abs(y - py[iy, ix])
            ddx = np.abs(x - px[iy, ix]) % w
            d = np.hypot(np.minimum(ddy, np.abs(h - ddy)), np.minimum(ddx, w - ddx) * cy / cx)
            closer = d < best
            second = np.where(closer, best, np.minimum(second, d))
            owner = np.where(closer, iy * nx + ix, owner)
            best = np.where(closer, d, best)
    return second - best, owner


def courses(h, w, rows, mean, spread, shift=True):
    """Bricks: distances to the nearest side and end of a block, and each pixel's block number."""
    y, x = np.mgrid[0:h, 0:w].astype(float)
    row_h = h / rows
    row = (y // row_h).astype(int) % rows
    side = np.minimum(y % row_h, row_h - y % row_h)
    ends, owner = np.zeros((h, w)), np.zeros((h, w), int)
    for r in range(rows):
        n = round(w / mean)
        cuts = np.cumsum(1 + spread * (rng.random(n) - 0.5))
        cuts = cuts / cuts[-1] * w
        xs = (np.arange(w) + (rng.random() * w if shift else 0)) % w
        k = np.searchsorted(cuts, xs, side="right").clip(0, n - 1)
        low = np.concatenate([[0], cuts])[k]
        d = np.minimum(xs - low, cuts[k] - xs)
        ends[row == r] = np.broadcast_to(d, (h, w))[row == r]
        owner[row == r] = np.broadcast_to(k + r * n, (h, w))[row == r]
    return side, ends, owner, (y % row_h) / row_h


def each(owner):
    """One random number per stone."""
    return rng.random(owner.max() + 1)[owner]


# --- Materials ---------------------------------------------------------------

def thatch(h, w):
    y = np.mgrid[0:h, 0:w][0].astype(float)
    straw = noise(h, w, 40, (0.12, 2.2), 1.2)
    clump = noise(h, w, 60, (0.5, 1.6))
    row = h / 2
    t = ((y + 3 * clump + 2 * straw) % row) / row  # 0 under the course above, 1 at the tips
    tone = 0.5 + 0.17 * straw + 0.1 * clump + 0.08 * noise(h, w, 300)
    colour = ramp(tone, (82, 68, 49), (124, 105, 75), (150, 130, 96), (174, 155, 119))
    shade = 0.76 + 0.3 * smooth(t, 0.0, 0.3) - 0.08 * smooth(t, 0.85, 1.0)
    return colour * shade[..., None] * light(straw * 0.9, 0.7)


def tiles(h, w):
    columns, rows = 92, 4
    y, x = np.mgrid[0:h, 0:w].astype(float)
    cw, rh = w / columns, h / rows
    column = (x // cw).astype(int)
    slip = rng.random(columns)[column] * 3
    t = ((y + slip) % rh) / rh
    row = ((y + slip) // rh).astype(int) % rows
    across = (x % cw) / cw
    cover = across < 0.62  # convex cover tiles, with the channel tiles between them
    profile = np.where(cover, np.sin(np.pi * across / 0.62), 0.25 * np.abs((across - 0.81) / 0.19) - 0.25)
    pick = rng.random((rows, columns))[row, column]
    age = noise(h, w, 260)
    tone = 0.18 + 0.62 * pick + 0.09 * age + 0.05 * noise(h, w, 8)
    colour = ramp(tone, (112, 66, 50), (146, 86, 62), (168, 104, 76), (184, 130, 98), (192, 156, 124))
    colour = colour * (0.55 + 0.5 * np.clip(profile, 0, 1))[..., None]
    colour *= (0.6 + 0.45 * smooth(t, 0.0, 0.22) - 0.25 * smooth(t, 0.93, 1.0))[..., None]
    lichen = smooth(noise(h, w, 34), 1.35, 2.3)[..., None] * 0.35
    return colour * (1 - lichen) + lichen * np.array([0.52, 0.5, 0.36])


def shingles(h, w):
    side, ends, owner, t = courses(h, w, 5, 0.15 * PER_METRE, 0.7)
    grain = noise(h, w, 30, (0.15, 2.5), 1.2)
    tone = 0.15 + 0.6 * each(owner) + 0.09 * grain + 0.08 * noise(h, w, 200)
    colour = ramp(tone, (66, 52, 41), (98, 78, 60), (126, 104, 82), (146, 130, 110))
    shade = 0.55 + 0.5 * smooth(t, 0, 0.3) - 0.3 * smooth(t, 0.92, 1)
    return colour * (shade * (0.5 + 0.5 * smooth(ends, 0.3, 2)))[..., None] * light(grain * 0.5, 0.7)


def plaster(h, w):
    large, fine = noise(h, w, 220), noise(h, w, 10, rough=1.2)
    drips = noise(h, w, 120, (0.25, 2.0))
    tone = 0.66 + 0.09 * large + 0.07 * drips + 0.05 * fine
    colour = ramp(tone, (146, 124, 96), (190, 172, 140), (218, 204, 174), (236, 226, 202))
    crack = np.abs(noise(h, w, 90, rough=2.2))
    colour *= (1 - 0.22 * (1 - smooth(crack, 0, 0.03)) * smooth(noise(h, w, 160), 0.5, 1.2))[..., None]
    return colour * light(fine * 0.3 + 1.2 * large, 0.6)


def rubble(h, w):
    edge, owner = cells(h, w, 0.24 * PER_METRE, 0.36 * PER_METRE)
    pick, fine = each(owner), noise(h, w, 14, rough=1.3)
    dome = smooth(edge, 0.5, 9)
    tone = 0.1 + 0.75 * pick + 0.08 * fine + 0.05 * noise(h, w, 200)
    stone = ramp(tone, (112, 102, 88), (146, 134, 114), (166, 156, 138), (184, 168, 136), (196, 188, 170))
    mortar = ramp(0.5 + 0.2 * fine, (112, 101, 82), (146, 133, 110))
    colour = mortar + (stone - mortar) * smooth(edge, 1, 3.5)[..., None]
    return colour * light(3.2 * dome + 0.5 * fine, 0.65, 0.7)


def ashlar(h, w):
    side, ends, owner, _ = courses(h, w, 5, 0.72 * PER_METRE, 0.8)
    edge = np.minimum(side, ends) + 0.5 * noise(h, w, 16)
    pick, fine = each(owner), noise(h, w, 12, rough=1.2)
    tone = 0.2 + 0.55 * pick + 0.08 * fine + 0.07 * noise(h, w, 260)
    stone = ramp(tone, (166, 150, 122), (190, 176, 148), (206, 194, 168), (222, 212, 190))
    pits = smooth(noise(h, w, 9), 1.7, 2.6)
    height = 3.2 * smooth(edge, 0.4, 4) + 0.6 * fine - 2 * pits
    return stone * (0.58 + 0.42 * smooth(edge, 0.2, 2.0))[..., None] * light(height, 0.8, 0.9)


def planks(h, w):
    side, ends, owner, _ = courses(h, w, 5, 3.0 * PER_METRE, 0.5)
    grain = noise(h, w, 50, (3.0, 0.1), 1.3)
    tone = 0.2 + 0.5 * each(owner) + 0.13 * grain + 0.05 * noise(h, w, 200)
    colour = ramp(tone, (74, 52, 34), (112, 82, 54), (142, 108, 74), (166, 134, 98))
    edge = np.minimum(side, ends)
    return colour * (0.35 + 0.65 * smooth(edge, 0.2, 2.6))[..., None] * light(grain * 0.7 + 2 * smooth(edge, 0, 3), 0.8)


def timber(h, w):
    grain, y = noise(h, w, 40, (2.6, 0.08), 1.3), np.mgrid[0:h, 0:w][0]
    tone = 0.45 + 0.17 * grain + 0.1 * noise(h, w, 200)
    colour = ramp(tone, (52, 36, 24), (84, 60, 40), (112, 84, 58), (134, 104, 76))
    edge = np.minimum(y, h - 1 - y)
    crack = 1 - 0.4 * smooth(noise(h, w, 60, (5, 0.15)), 1.6, 2.4)
    return colour * (crack * (0.8 + 0.2 * smooth(edge, 0, 4)))[..., None] * light(grain, 0.8)


def bark(h, w):
    ridge = np.abs(noise(h, w, 26, (1.5, 0.3), 1.8))
    tone = 0.2 + 0.42 * np.clip(ridge, 0, 2) + 0.1 * noise(h, w, 120)
    return ramp(tone, (54, 40, 29), (92, 71, 52), (122, 98, 74), (142, 120, 96)) * light(2.4 * ridge, 0.8)


def wattle(h, w):
    y, x = np.mgrid[0:h, 0:w].astype(float)
    rods, stakes = 13, 50
    rh, sw = h / rods, w / stakes
    row = ((y / rh).astype(int)) % rods
    over = np.sin(np.pi * x / sw + np.pi * (row % 2))  # rods weave in front of and behind the stakes
    rod = np.sqrt(np.clip(1 - ((y % rh) / rh * 2 - 1) ** 2, 0, 1))
    grain = noise(h, w, 30, (2, 0.15), 1.3)
    tone = 0.2 + 0.5 * rng.random((rods, stakes))[row, ((x + row * 97) // (sw * 5)).astype(int) % stakes] + 0.12 * grain
    colour = ramp(tone, (84, 62, 40), (124, 96, 64), (152, 124, 88), (172, 148, 110))
    colour *= ((0.4 + 0.65 * rod) * (0.78 + 0.27 * over))[..., None]
    stake = np.abs((x / sw + 0.5) % 1 - 0.5) < 0.09
    hidden = stake & (over < 0.35) & (np.cos(np.pi * x / sw + np.pi * (row % 2)) < 0)
    colour[hidden] = colour[hidden] * 0.5 + np.array([0.36, 0.28, 0.19]) * 0.5
    return colour


def cloth(h, w):
    fold = noise(h, w, 60, (0.3, 1.4))
    weave = noise(h, w, 3, rough=0.6)
    return np.repeat((0.86 + 0.05 * fold + 0.02 * weave)[..., None], 3, 2)


def hay(h, w):
    a, b = noise(h, w, 30, (2.4, 0.25), 1.1), noise(h, w, 30, (0.4, 2.0), 1.1)
    tone = 0.5 + 0.16 * np.maximum(a, b) + 0.08 * noise(h, w, 60)
    return ramp(tone, (112, 92, 56), (160, 134, 84), (192, 166, 110), (212, 192, 142)) * light(np.maximum(a, b), 0.9)


def soil(h, w):
    y = np.mgrid[0:h, 0:w][0].astype(float)
    fine, lumps = noise(h, w, 10, rough=1.3), noise(h, w, 30)
    furrow = np.cos(2 * np.pi * (y + 2 * lumps) * 2 / h)
    tone = 0.45 + 0.2 * furrow + 0.1 * fine + 0.06 * lumps
    return ramp(tone, (66, 47, 32), (98, 72, 49), (126, 96, 67), (146, 116, 84)) * light(2.5 * furrow + 1.2 * fine, 0.7)


def cobble(h, w):
    edge, owner = cells(h, w, 0.3 * PER_METRE, 0.36 * PER_METRE, 0.7)
    fine = noise(h, w, 12, rough=1.3)
    stone = ramp(0.15 + 0.65 * each(owner) + 0.08 * fine, (128, 118, 102), (156, 146, 126), (180, 170, 150))
    dirt = ramp(0.5 + 0.2 * fine, (96, 80, 58), (130, 112, 84))
    return (dirt + (stone - dirt) * smooth(edge, 1.5, 4)[..., None]) * light(3 * smooth(edge, 0, 8) + 0.6 * fine, 0.7)


def rock(h, w):
    edge, owner = cells(h, w, 0.5 * PER_METRE, 0.6 * PER_METRE, 1.0)
    fine, large = noise(h, w, 24, rough=1.4), noise(h, w, 150)
    tone = 0.5 + 0.1 * (each(owner) - 0.5) + 0.12 * large + 0.1 * fine
    colour = ramp(tone, (98, 94, 88), (134, 129, 120), (160, 155, 144), (186, 181, 168))
    moss = (smooth(large + 0.4 * fine, 1.3, 2.2) * 0.3)[..., None]
    colour = colour * (1 - moss) + moss * np.array([0.42, 0.45, 0.28])
    return colour * light(2.5 * smooth(edge, 0, 6) + 0.6 * fine + 3 * large, 0.8)


def ore(h, w):
    base = rock(h, w) * np.array([0.72, 0.66, 0.64])
    vein = smooth(1 - np.abs(noise(h, w, 50, rough=2.0)), 0.62, 0.92)
    fine = noise(h, w, 9, rough=1.2)
    rust = ramp(0.5 + 0.2 * fine, (92, 42, 24), (154, 78, 40), (190, 112, 62))
    colour = base + (rust - base) * (vein * 0.85)[..., None]
    glint = smooth(fine + vein, 2.2, 3.0)[..., None]
    return colour + (np.array([0.78, 0.76, 0.74]) - colour) * glint * 0.8


def iron(h, w):
    n = noise(h, w, 20, rough=1.3)
    return ramp(0.5 + 0.16 * n, (52, 52, 56), (84, 84, 88), (118, 118, 122)) * light(n, 0.6)


def gold(h, w):
    n = noise(h, w, 20, rough=1.3)
    return ramp(0.5 + 0.16 * n, (138, 94, 34), (196, 148, 60), (232, 196, 110)) * light(n, 0.6)


def dark(h, w):
    return ramp(0.5 + 0.1 * noise(h, w, 30), (34, 27, 23), (58, 46, 37))


def ember(h, w):
    n = noise(h, w, 9)
    return ramp(0.5 + 0.22 * n, (110, 24, 8), (232, 92, 20), (255, 190, 80))


def log_end(h, w):
    count = round(WIDTH / STRIPS["log_end"])
    y, x = np.mgrid[0:h, 0:w].astype(float)
    cw = w / count
    r = np.hypot((x % cw) / cw - 0.5, y / h - 0.5) * 2 + 0.02 * noise(h, w, 20)
    colour = ramp(0.55 + 0.2 * np.sin(r * 26) - 0.12 * r + 0.06 * noise(h, w, 6), (118, 86, 54), (168, 130, 86), (202, 168, 120))
    rim = smooth(r, 0.86, 0.95)[..., None]
    return colour * (1 - rim) + rim * np.array([0.32, 0.24, 0.17])


def structures():
    sheet = np.zeros((SIZE, SIZE, 3))
    for name, (y, h) in strip_rows().items():
        strip = np.clip(globals()[name](h, SIZE), 0, 1)
        sheet[y - GUTTER:y + h + GUTTER] = np.take(strip, np.arange(-GUTTER, h + GUTTER), 0, mode="wrap")
    return Image.fromarray((np.clip(sheet, 0, 1) * 255 + 0.5).astype(np.uint8))


# --- Leaves ------------------------------------------------------------------

LEAF_SIZE = 1024
# name: (x, y, width, height) in pixels of foliage.png
LEAF_CELLS = {
    "oak": (0, 0, 384, 384), "pine": (384, 0, 384, 384), "berry": (768, 0, 256, 256), "olive": (0, 384, 384, 384),
    "wheat": (384, 384, 256, 256), "grass": (640, 384, 256, 256), "cabbage": (768, 256, 128, 128),
    "flower": (896, 256, 128, 128), "young": (896, 384, 128, 256), "bark": (0, 896, 1024, 128),
    "wheat_green": (384, 640, 256, 256), "leek": (640, 640, 256, 256),
}


def leaf(draw, x, y, angle, length, width, colour):
    d, n = np.array([np.cos(angle), np.sin(angle)]), np.array([-np.sin(angle), np.cos(angle)])
    points = [(0, 0), (0.3, 0.5), (0.65, 0.42), (1, 0), (0.65, -0.42), (0.3, -0.5)]
    shape = [tuple(np.array([x, y]) + d * a * length + n * b * width) for a, b in points]
    draw.polygon(shape, fill=colour)
    lit = tuple(min(255, int(c * 1.16)) for c in colour)
    draw.polygon([shape[0], *shape[1:4]], fill=lit)


def shade(colour, k):
    return tuple(int(np.clip(c * k, 0, 255)) for c in colour)


def card(name, w, h):
    s = 3
    image = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    r = rng
    W, H = w * s, h * s
    if name in ("oak", "olive", "berry"):
        base = {"oak": (98, 118, 48), "olive": (128, 138, 92), "berry": (74, 104, 44)}[name]
        count, size = {"oak": (640, 82), "olive": (820, 78), "berry": (420, 66)}[name]
        for _ in range(9):  # twigs
            a = r.random() * 6.3
            draw.line([(W / 2, H / 2), (W / 2 + np.cos(a) * W * 0.36, H / 2 + np.sin(a) * H * 0.36)], fill=(84, 62, 42), width=8)
        clumps = [(W * (0.5 + 0.31 * np.cos(a) * q), H * (0.5 + 0.31 * np.sin(a) * q)) for a, q in
                  [(k * 2.4, np.sqrt((k + 0.5) / 15)) for k in range(15)]]
        for i in range(count):
            depth = i / count
            cx, cy = clumps[r.integers(len(clumps))]
            a, q = r.random() * 6.3, np.sqrt(r.random()) * W * 0.16
            x, y = cx + np.cos(a) * q, cy + np.sin(a) * q
            k = (0.5 + 0.62 * depth) * (1.12 - 0.3 * y / H) * r.uniform(0.86, 1.14)
            thin = 0.3 if name == "olive" else 0.62
            leaf(draw, x, y, a + r.uniform(-0.7, 0.7), size * r.uniform(0.8, 1.25), size * thin, shade(base, k))
        if name == "berry":
            for _ in range(60):
                x, y = W * r.uniform(0.16, 0.84), H * r.uniform(0.16, 0.84)
                draw.ellipse([x - 17, y - 17, x + 17, y + 17], fill=shade((176, 30, 44), r.uniform(0.8, 1.15)))
                draw.ellipse([x - 6, y - 8, x, y - 2], fill=(236, 130, 130))
    elif name == "pine":  # one flat bough, stem at the left middle, tip at the right
        draw.line([(0, H / 2), (W * 0.94, H / 2)], fill=(88, 66, 46), width=14)
        for layer in range(2):
            for t in np.linspace(0.04, 0.95, 21):
                for sign in (-1, 1):
                    reach = H * 0.47 * (1 - t) ** 0.7 * r.uniform(0.8, 1.05) + 14
                    x0, a = W * t, sign * r.uniform(0.85, 1.05)
                    tip = (x0 + np.cos(a) * reach, H / 2 + np.sin(a) * reach)
                    draw.line([(x0, H / 2), tip], fill=(78, 64, 42), width=5)
                    for q in np.linspace(0.05, 1, max(4, int(reach / 15))):
                        px, py = x0 + (tip[0] - x0) * q, H / 2 + (tip[1] - H / 2) * q
                        for side in (-0.6, 0.6, 0):
                            b, l = a + side + r.uniform(-0.2, 0.2), 30 * r.uniform(0.8, 1.2)
                            colour = shade((66, 90, 56), (0.62 + 0.4 * layer + 0.15 * q) * r.uniform(0.85, 1.15))
                            draw.line([(px, py), (px + np.cos(b) * l, py + np.sin(b) * l)], fill=colour, width=8)
    elif name in ("wheat", "wheat_green", "grass", "young", "leek"):
        base = {"wheat": (206, 168, 84), "wheat_green": (142, 158, 74), "grass": (118, 134, 62), "young": (112, 142, 58),
                "leek": (104, 138, 78)}[name]
        count = {"wheat": 70, "wheat_green": 70, "grass": 90, "young": 22, "leek": 26}[name]
        for i in range(count):
            x = W * r.uniform(0.05, 0.95)
            tall = H * r.uniform(0.55, 0.95) * (0.72 if name == "grass" else 1)
            lean = r.uniform(-0.16, 0.16) * W * (1 if name in ("grass", "leek") else 0.4)
            colour = shade(base, (0.62 + 0.5 * i / count) * r.uniform(0.9, 1.1))
            path = [(x + lean * t * t, H - tall * t) for t in np.linspace(0, 1, 7)]
            thick = {"grass": 9, "young": 11, "leek": 17}.get(name, 6)
            for a, b, t in zip(path, path[1:], range(6)):
                draw.line([a, b], fill=shade(colour, 0.66 + 0.07 * t), width=max(3, int(thick * (1 - t / 9))))
            if name.startswith("wheat"):
                x, y = path[-1]
                for k in range(8):
                    for sign in (-1, 1):
                        leaf(draw, x, y + k * 12, -np.pi / 2 + sign * 0.45, 24, 13, shade(colour, 1.12 - 0.03 * k))
    elif name in ("cabbage", "flower"):
        for ring, count in ((0.46, 9), (0.32, 8), (0.18, 6)):
            for k in range(count):
                a = 2 * np.pi * (k + ring) / count
                tone = 0.72 + (0.46 - ring) * 1.3
                colour = shade((122, 156, 88) if name == "cabbage" else (214, 196, 120), tone * r.uniform(0.94, 1.06))
                leaf(draw, W / 2, H / 2, a, W * ring, W * ring * 0.95, colour)
    return image.resize((w, h), Image.LANCZOS)


def foliage():
    sheet = Image.new("RGBA", (LEAF_SIZE, LEAF_SIZE), (0, 0, 0, 0))
    for name, (x, y, w, h) in LEAF_CELLS.items():
        if name == "bark":
            strip = np.clip(bark(h, w), 0, 1)
            sheet.paste(Image.fromarray((strip * 255).astype(np.uint8)).convert("RGBA"), (x, y))
            continue
        pad = 4
        cell = card(name, w - 2 * pad, h - (pad if name in ("wheat", "wheat_green", "grass", "young", "leek") else 2 * pad))
        sheet.paste(cell, (x + pad, y + pad))
    # Fill the gaps with leaf colour, so that no dark rims appear when the texture is shrunk.
    pixels = np.asarray(sheet).astype(float)
    alpha = pixels[..., 3:] / 255
    colour, weight = pixels[..., :3] * alpha, alpha.copy()
    fill, known = np.zeros_like(colour), np.zeros_like(alpha)
    for radius in (2, 6, 20, 60):
        c = np.dstack([blur(colour[..., k], radius) for k in range(3)])
        a = blur(weight[..., 0], radius)[..., None]
        use = (known == 0) & (a > 0.02)
        fill = np.where(use, c / np.maximum(a, 1e-3), fill)
        known = np.where(use, 1, known)
    rgb = np.where(alpha > 0.5, pixels[..., :3], fill)
    return Image.fromarray(np.dstack([np.clip(rgb, 0, 255), pixels[..., 3]]).astype(np.uint8), "RGBA")


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    structures().save(folder / "structures.png", optimize=True)
    foliage().save(folder / "foliage.png", optimize=True)
