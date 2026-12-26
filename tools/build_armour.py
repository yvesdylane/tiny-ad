#!/usr/bin/env python3
"""Paint the armour that people wear, from 0 A.D.'s textures.

Usage: python3 tools/build_armour.py ART_DIR assets

ART_DIR is 0 A.D.'s public/art folder. Writes citizens/armour.png with a row for each level
from 2 to 6: leather, rings, heavy rings, steel plates and the master's plates. The upper
part of a row goes around the body, with the chest in the middle, and the lower fifth around
an upper arm. The shell itself is made in cpp/src/models/citizen.cpp. Also adds the
pictures of armour to ui/items.jpg and that of leather to ui/icons.png, so run it after
build_ui_art.py. Needs NumPy and Pillow.

The textures are by Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/
"""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ART, OUTPUT = Path(sys.argv[1]) / "textures", Path(sys.argv[2])
WIDTH, BODY, SLEEVE = 512, 164, 41
CELL = 128


def load(name):
    return Image.open(ART / f"{name}.cached.dds").convert("RGB")


def tiles(name, size, box):
    """A picture of the technologies, repeated over an area."""
    one = load(f"ui/session/portraits/technologies/{name}.png").resize((size, size), Image.LANCZOS)
    area = Image.new("RGB", box)
    for x in range(0, box[0], size):
        for y in range(0, box[1], size):
            area.paste(one, (x, y))
    return area


def dye(image, dark, light, power=1.0):
    """Keeps only the light and shade of a picture, in other colours."""
    tone = (np.asarray(image.convert("L"), float) / 255)[..., None] ** power
    return Image.fromarray((np.array(dark) * (1 - tone) + np.array(light) * tone).clip(0, 255).astype(np.uint8))


def shade(image, light=0.16):
    """Darker at the sides, where the arms hang, and towards the belt."""
    x = np.linspace(0, 1, image.width)[None, :, None]
    y = np.linspace(0, 1, image.height)[:, None, None]
    tone = 1 + light * np.cos(4 * np.pi * x) - 0.18 * y
    return Image.fromarray((np.asarray(image, float) * tone).clip(0, 255).astype(np.uint8))


def strips(image, top, colour, stud):
    """Hanging strips of leather from the belt down, and the belt."""
    draw = ImageDraw.Draw(image)
    step = 16
    for x in range(0, image.width, step):
        tone = 0.86 + 0.24 * ((x // step * 7) % 5) / 4
        draw.rectangle((x, top, x + step - 1, image.height), fill=tuple(int(c * tone) for c in colour))
        draw.line((x, top, x, image.height), fill=(18, 12, 8), width=2)
        draw.line((x + 3, top, x + 3, image.height), fill=tuple(min(255, int(c * tone * 1.3)) for c in colour))
        draw.rectangle((x + 6, image.height - 13, x + 11, image.height - 8), fill=stud)
    draw.rectangle((0, top - 5, image.width, top + 7), fill=tuple(int(c * 0.6) for c in colour))
    draw.line((0, top - 5, image.width, top - 5), fill=tuple(min(255, int(c * 1.5)) for c in colour), width=1)
    draw.rectangle((image.width // 2 - 9, top - 6, image.width // 2 + 9, top + 8), fill=stud, outline=(30, 24, 16))
    return image


def rim(image, colour, high=6):
    draw = ImageDraw.Draw(image)
    draw.rectangle((0, 0, image.width, high), fill=colour)
    draw.line((0, high, image.width, high), fill=tuple(c // 3 for c in colour), width=2)
    return image


def cuirass(dark, light):
    """The bronze cuirass of 0 A.D. in another metal, without the cloth beside it."""
    skin = load("skins/skeletal/cart/cuirass_01_01.png").crop((0, 66, 256, 176))
    pixels = np.asarray(skin, float)
    metal = pixels[..., 0] - pixels[..., 2] > 45
    grey = pixels.max(-1) * metal + 70 * ~metal
    soft = np.asarray(Image.fromarray(grey.clip(0, 255).astype(np.uint8)).resize((WIDTH, BELT + 4), Image.LANCZOS).filter(ImageFilter.GaussianBlur(0.8)))
    body = Image.new("RGB", (WIDTH, BODY))
    body.paste(dye(Image.fromarray(soft), dark, light, 0.8), (0, 0))
    return body


def row(body, sleeve):
    image = Image.new("RGB", (WIDTH, BODY + SLEEVE))
    image.paste(shade(body), (0, 0))
    image.paste(sleeve, (0, BODY))
    return image


BELT = 112  # in the body part
LEATHER, STEEL, GOLD = (112, 72, 42), (176, 184, 192), (206, 160, 72)
hide = dye(tiles("armor_leather", 40, (WIDTH, BODY)), (38, 22, 12), (196, 138, 88), 0.9)
hide_sleeve = dye(tiles("armor_leather", 32, (WIDTH, SLEEVE)), (38, 22, 12), (180, 126, 80), 0.9)
rings = dye(tiles("armor_chain", 32, (WIDTH, BODY)), (34, 34, 38), (214, 218, 224), 0.75)
ring_sleeve = rings.crop((0, 0, WIDTH, SLEEVE))
scales = dye(tiles("armor_plates_iron", 48, (WIDTH, BODY)), (30, 32, 38), (188, 194, 204), 0.9)
ROWS = [
    row(rim(strips(hide.copy(), BELT, (96, 60, 34), (150, 120, 70)), (74, 46, 26)), rim(hide_sleeve, (74, 46, 26), 3)),
    row(rim(strips(rings.copy(), BELT + 14, LEATHER, STEEL), (86, 56, 32)), ring_sleeve),
    row(rim(strips(scales.copy(), BELT + 14, (70, 44, 28), STEEL), (60, 40, 26)), scales.crop((0, 0, WIDTH, SLEEVE))),
    row(rim(strips(cuirass((26, 28, 34), (222, 228, 236)), BELT, LEATHER, STEEL), STEEL, 4), strips(Image.new("RGB", (WIDTH, SLEEVE)), 8, LEATHER, STEEL)),
    row(rim(strips(cuirass((38, 34, 34), (250, 246, 236)), BELT, (118, 34, 28), GOLD), GOLD, 7), strips(Image.new("RGB", (WIDTH, SLEEVE)), 8, (118, 34, 28), GOLD)),
]
sheet = Image.new("RGB", (WIDTH, len(ROWS) * (BODY + SLEEVE)))
for i, image in enumerate(ROWS):
    sheet.paste(image, (0, i * (BODY + SLEEVE)))
sheet.resize((512, 1024), Image.LANCZOS).save(OUTPUT / "citizens/armour.png")

items = Image.open(OUTPUT / "ui/items.jpg").convert("RGB")
pictures = Image.new("RGB", (3 * CELL, 10 * CELL))
pictures.paste(items.crop((0, 0, 3 * CELL, 9 * CELL)), (0, 0))
for i, name in enumerate(("armor_leather", "armor_chain", "armor_plates_iron")):
    pictures.paste(load(f"ui/session/portraits/technologies/{name}.png").resize((CELL, CELL)), (i * CELL, 9 * CELL))
pictures.save(OUTPUT / "ui/items.jpg", quality=92)

# The picture of leather among the resources: a skin, cut out like the other ones.
number = json.loads((OUTPUT / "ui/icons.json").read_text())["leather"]
icons = Image.open(OUTPUT / "ui/icons.png")
half = [(64, 10), (74, 20), (86, 16), (102, 6), (114, 18), (103, 34), (100, 50), (103, 68), (104, 84), (120, 104), (106, 116), (88, 104), (74, 108), (64, 122)]
mask = Image.new("L", (4 * CELL, 4 * CELL))
ImageDraw.Draw(mask).polygon([(4 * x, 4 * y) for x, y in half] + [(4 * (CELL - x), 4 * y) for x, y in half[::-1]], fill=255)
mask = mask.filter(ImageFilter.GaussianBlur(9)).point([0 if v < 110 else 255 if v > 145 else (v - 110) * 255 // 35 for v in range(256)]).resize((CELL, CELL), Image.LANCZOS)
picture = dye(tiles("armor_leather", 256, (CELL, CELL)).filter(ImageFilter.GaussianBlur(3)), (86, 46, 22), (214, 150, 92))
edge = np.asarray(mask.filter(ImageFilter.GaussianBlur(5)), float)[..., None] / 255
picture = Image.fromarray((np.asarray(picture, float) * (0.35 + 0.75 * edge)).clip(0, 255).astype(np.uint8)).convert("RGBA")
picture.putalpha(mask)
columns = icons.width // CELL
icons.paste(picture, (number % columns * CELL, number // columns * CELL))
icons.save(OUTPUT / "ui/icons.png")
