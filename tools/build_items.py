#!/usr/bin/env python3
"""Build the tools, weapons, bags and carried goods from 0 A.D.'s models.

Usage: python3 tools/build_items.py ART_DIR assets/world

ART_DIR is 0 A.D.'s public/art folder. Writes one items/KIND.glb per item with a mesh
per level, and items.png, the texture that all of them share, so that everything in
people's hands needs one material. Sizes are those of 0 A.D., whose people are as tall
as ours. The origin of an item is where 0 A.D. holds it.
Needs NumPy and Pillow.

The models and textures are by Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/
"""
import json
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageEnhance

sys.path.insert(0, str(Path(__file__).resolve().parent))
from actor_to_glb import Mesh, compiled

SIZE = 1024
BORDER = 4  # pixels around a texture, so that neighbours don't bleed into it

# name: (file, part of it as left, top, right, bottom from 0 to 1, size on the sheet)
SHEET = {
    "weapons": ("props/prop_weap.dds", None, (512, 512)),
    "bow": ("props/spart_sail_a.png", (0, 0.75, 1, 1), (256, 64)),
    "bamboo": ("props/maur_props_1.png", (0, 0.5, 1, 1), (256, 64)),
    "blocks": ("props/shuttle_blocks.png", (0.52, 0.03, 0.98, 0.97), (128, 128)),
    "planks": ("props/wood_c.png", None, (128, 128)),
    "bark": ("props/wood_c.png", (0, 0, 0.5, 0.5), (128, 128)),
    "basket": ("props/basket_iber_1.dds", None, (64, 128)),
    "berries": ("props/basket_rome_1.dds", None, (64, 128)),
    "leather": ("props/quiver_cavalry_leather.png", (0.02, 0.62, 0.55, 0.9), (128, 64)),
    "bronze": ("props/shield/aspis_01_bronze.png", None, (128, 128)),
    "small_bronze": ("props/shield/aspis_bronze.png", None, (128, 128)),
    "team_shield": ("props/shield/aspis_player_color_01.png", None, (128, 128)),
    "wood_shield": ("props/shield/pelte_round_wood.png", None, (128, 128)),
    "painted_shield": ("props/shield/iber_round_01_05.png", None, (256, 128)),
    "shield_back": ("props/shield/hele_round_back.dds", None, (64, 64)),
    "steel": ("props/shield/aspis_player_color_01.png", (0.25, 0.25, 0.75, 0.75), (128, 128)),
    "brass": ("props/shield/aspis_bronze.png", (0.28, 0.28, 0.72, 0.72), (64, 64)),
}


def paint(name, image):
    """Changes to the textures of 0 A.D., mostly for materials that it has no picture of."""
    rgb = image.convert("RGB")
    if name == "steel":  # brighter, with less rust
        rgb = ImageEnhance.Contrast(ImageEnhance.Brightness(ImageEnhance.Color(rgb).enhance(0.35)).enhance(1.45)).enhance(1.25)
    elif name == "weapons":  # shafts and grips would be almost black under our light
        rgb = rgb.point([round(255 * (v / 255) ** 0.72) for v in range(256)] * 3)
    elif name == "team_shield":  # scratches and dents in the dye
        rgb = ImageEnhance.Contrast(rgb).enhance(1.7)
    elif name == "bark":
        grain = np.asarray(rgb.convert("L"), float)[..., None] / 255
        rough = np.random.default_rng(4).normal(0, 0.09, grain.shape[:1] + (1, 1)) + np.random.default_rng(5).normal(0, 0.05, grain.shape)
        tone = np.clip(grain * 0.9 + rough, 0, 1)
        rgb = Image.fromarray((np.array([34, 25, 18]) + tone * np.array([118, 92, 66])).clip(0, 255).astype(np.uint8))
    alpha = image.getchannel("A").point([70 + v * 185 // 255 for v in range(256)]) if name == "team_shield" else Image.new("L", image.size, 255)
    rgb.putalpha(alpha)
    return rgb


def make_sheet(art):
    sheet = Image.new("RGBA", (SIZE, SIZE), (110, 100, 85, 255))
    places, x, y, row = {}, 0, 0, 0
    for name, (file, part, size) in sorted(SHEET.items(), key=lambda e: -e[1][2][1]):
        image = Image.open(compiled(art / "textures/skins" / file, "dds")).convert("RGBA")
        if part:
            image = image.crop(tuple(round(p * s) for p, s in zip(part, image.size * 2)))
        image = paint(name, image).resize(size, Image.LANCZOS)
        if x + size[0] + 2 * BORDER > SIZE:
            x, y, row = 0, y + row, 0
        pixels = np.pad(np.asarray(image), ((BORDER, BORDER), (BORDER, BORDER), (0, 0)), "edge")
        sheet.paste(Image.fromarray(pixels), (x, y))
        places[name] = ((x + BORDER) / SIZE, (y + BORDER) / SIZE, size[0] / SIZE, size[1] / SIZE, part or (0, 0, 1, 1))
        x, row = x + size[0] + 2 * BORDER, max(row, size[1] + 2 * BORDER)
    return sheet, places


class Item:
    """Triangles of a model of 0 A.D.: points, normals and places on a named texture."""

    def __init__(self, art, file, texture):
        mesh = Mesh(compiled(art / "meshes/props" / f"{file}.dae", "pmd").read_bytes())
        rows = np.array(mesh.vertices)[np.array(mesh.indices)].reshape(-1, 3, 8)
        rows = rows[:, ::-1]  # mirroring turns the triangles around
        self.points, self.normals = rows[..., 0:3] * (1, 1, -1), rows[..., 3:6] * (1, 1, -1)
        self.uvs = np.stack([rows[..., 6], 1 - rows[..., 7]], -1)
        self.textures = np.array([texture] * len(rows), object)
        self.tints = np.ones((len(rows), 3))

    def where(self, low, high, axis=1):
        middle = self.points[..., axis].mean(1)
        return (middle >= low) & (middle <= high)

    def scale(self, x=1.0, y=1.0, z=1.0, faces=None, about=(0, 0, 0)):
        faces = np.ones(len(self.points), bool) if faces is None else faces
        self.points[faces] = (self.points[faces] - about) * (x, y, z) + about
        return self

    def move(self, x=0.0, y=0.0, z=0.0, faces=None):
        self.points[slice(None) if faces is None else faces] += (x, y, z)
        return self

    def turn(self, degrees, axis=1):
        a = np.radians(degrees)
        i, j = [(1, 2), (2, 0), (0, 1)][axis]
        for rows in (self.points, self.normals):
            u, v = rows[..., i].copy(), rows[..., j].copy()
            rows[..., i], rows[..., j] = u * np.cos(a) - v * np.sin(a), u * np.sin(a) + v * np.cos(a)
        return self

    def cover(self, texture, faces=None, size=1.0):
        """Wraps faces in another texture, laid on from the side that they look to."""
        faces = np.ones(len(self.points), bool) if faces is None else faces
        for i in np.flatnonzero(faces):
            p = self.points[i]
            n = np.abs(np.cross(p[1] - p[0], p[2] - p[0]))
            u, v = [(2, 1), (0, 2), (0, 1)][int(n.argmax())]
            place = np.stack([p[:, u], -p[:, v]], -1) / size + 0.5
            place = place - np.floor(place.min(0) + 1e-6)
            self.uvs[i] = place / max(1.0, place.max())
            self.textures[i] = texture
        return self

    def tint(self, colour, faces=None):
        self.tints[slice(None) if faces is None else faces] *= colour
        return self

    def add(self, other):
        for name in ("points", "normals", "uvs", "textures", "tints"):
            setattr(self, name, np.concatenate([getattr(self, name), getattr(other, name)]))
        return self


def log(length, radius, x, y, z, seed):
    """A short piece of a branch, bark around and wood at its ends."""
    item, sides, rng = Item.__new__(Item), 7, np.random.default_rng(seed)
    points, normals, uvs, textures = [], [], [], []
    ring = [(np.cos(a), np.sin(a)) for a in 2 * np.pi * np.arange(sides + 1) / sides]
    wide = radius * (1 + 0.14 * rng.uniform(-1, 1, sides))
    wide = [*wide, wide[0]]
    thin = rng.uniform(0.78, 0.95)
    start = rng.uniform(0, 0.4)
    for k in range(sides):
        a, b = k, k + 1
        quad = [(ring[i][0] * wide[i] * f, h, ring[i][1] * wide[i] * f) for i, h, f in ((a, 0, 1), (b, 0, 1), (b, length, thin), (a, length, thin))]
        way = [(ring[i][0], 0, ring[i][1]) for i in (a, b, b, a)]
        place = [(start + i / sides * 0.5, v) for i, v in ((a, 1), (b, 1), (b, 0), (a, 0))]
        for t in ((0, 2, 1), (0, 3, 2)):
            points.append([quad[i] for i in t]); normals.append([way[i] for i in t]); uvs.append([place[i] for i in t]); textures.append("bark")
        for h, f, up in ((0, 1, -1), (length, thin, 1)):
            t = [(0, h, 0), (ring[a][0] * wide[a] * f, h, ring[a][1] * wide[a] * f), (ring[b][0] * wide[b] * f, h, ring[b][1] * wide[b] * f)]
            t = t if up < 0 else [t[0], t[2], t[1]]
            points.append(t); normals.append([(0, up, 0)] * 3); textures.append("planks")
            uvs.append([(0.4 + p[0] * 0.5, 0.4 + p[2] * 0.5) for p in t])
    item.points, item.normals, item.uvs = (np.array(v, float) for v in (points, normals, uvs))
    item.textures, item.tints = np.array(textures, object), np.ones((len(points), 3))
    item.tint(np.full(3, rng.uniform(0.8, 1.0)))
    item.turn(rng.uniform(-3, 3), 0).turn(rng.uniform(-3, 3), 2)
    return item.move(x, y, z)


# --- The items, level by level -----------------------------------------------
# Stone at levels 1 and 2, iron at 3 and 4, steel at 5 and 6, as in data/items.json.

STONE, IRON, STEEL, BRASS = ("blocks", (0.86, 0.84, 0.78)), ("steel", (0.60, 0.57, 0.55)), ("steel", (1.0, 1.0, 1.0)), ("brass", (1.0, 0.92, 0.75))
HEADS = [STONE, STONE, IRON, IRON, STEEL, STEEL]


def dress(item, head, level):
    """Gives the part that hits the material of its level."""
    texture, tint = HEADS[level - 1]
    return item.cover(texture, head, 1.1).tint(tint, head)


def axe(art, level):
    if level < 5:
        item = Item(art, "tool_axe", "weapons")
        head = item.where(1.38, 9) & (item.points[..., 0].max(1) > 0.07)
        size = [0.85, 0.95, 1.0, 1.25][level - 1]
        item.scale(size, size, [1.5, 1.5, 1, 1.1][level - 1], head, (0, 1.6, 0))
        return dress(item, head, level)
    item = Item(art, "maur_2h_axe", "weapons")
    if level == 6:
        head = item.where(0.9, 9) & (np.abs(item.points[..., 2]).max(1) > 0.12)
        other = Item(art, "maur_2h_axe", "weapons").turn(180)
        for name in ("points", "normals", "uvs", "textures", "tints"):
            setattr(other, name, getattr(other, name)[head])
        item.add(other)
        shaft = item.where(-0.3, 0.3)
        item.cover("brass", shaft, 1)
    item.turn(90 if item.points[..., 2].max() > 0.3 else -90) if level == 5 else item.turn(90)
    return item.scale(0.85, 0.85, 0.85)


def hammer(art, level):
    item = Item(art, "tool_hammer", "weapons")
    size = [0.74, 0.8, 0.8, 0.88, 0.92, 0.95][level - 1]
    head = item.where(0.2, 9) & (np.abs(item.points[..., 2]).max(1) > 0.12)
    dress(item, head, level)
    middle = item.points[head].reshape(-1, 3).mean(0)
    item.scale(0.72, 0.66, 0.62, head, (0, middle[1], 0))  # a hammer for one hand
    return item.scale(size, size, size)


def pickaxe(art, level):
    item = Item(art, "tool_pick", "weapons")
    head = item.where(1.36, 9) & (np.abs(item.points[..., 0]).max(1) > 0.08)
    size = [0.8, 0.88, 1.0, 1.08, 1.08, 1.15][level - 1]
    item.scale(size, size, [1.6, 1.6, 1, 1.15, 1.1, 1.2][level - 1], head, (0, 1.5, 0))
    return dress(item, head, level).scale(0.95, 0.95, 0.95)


def farm_tool(art, level):
    item = Item(art, "tool_hoe" if level in (1, 2, 3, 5) else "tool_hoe2", "weapons")
    head = item.where(1.85, 9)
    size = [0.9, 1.0, 1.0, 1.05, 1.08, 1.15][level - 1]
    item.scale(size, 1, size, head)
    return dress(item, head, level).scale(0.92, 0.92, 0.92)


def lance(art, level):
    item = Item(art, ["weap_spear_b", "weap_spear_b", "weap_spear_b", "weap_spear_a", "weap_spear_e", "weap_spear_ball_a"][level - 1], "weapons")
    head = item.where(1.95, 9)
    size = [0.8, 0.95, 1, 1.1, 1.15, 1.2][level - 1]
    item.scale(1, size, size, head, (0, 1.9, 0))
    dress(item, head, level)
    long = [0.78, 0.84, 0.9, 1.0, 1.0, 1.05][level - 1]
    return item.scale(1, long, 1)


def small_spear(art, level):
    return lance(art, level).scale(0.9, 0.72, 0.8)


def sword(art, level):
    item = Item(art, ["weap_xiphos_c", "weap_xiphos_c", "weap_xiphos_c", "weap_csword_c", "weap_xiphos_a", "weap_csword_b"][level - 1], "weapons")
    if level < 3:
        item.cover("planks", None, 1.4).tint((1.0, 0.86, 0.7))
    return item.scale(1, [0.85, 0.85, 0.88, 0.95, 1.05, 1.02][level - 1], 1)


def bow(art, level):
    item = Item(art, *[("weapons/bow_bamboo", "bamboo"), ("weapons/bow_bamboo", "bamboo"), ("weapons/bow_greek", "bow"), ("weapons/bow_recurve_pers", "bow"),
                       ("weapons/bow_bamboo", "bamboo"), ("weapons/bow_long_indian", "bamboo")][level - 1])
    size = [0.68, 0.68, 0.85, 0.95, 0.88, 0.95][level - 1]
    if level < 3:
        item.tint((0.62, 0.5, 0.42))
    return item.scale(size, size, size)


def shield(art, level):
    if level < 3:
        item, r = Item(art, "shield/pelte_02_front", "wood_shield"), 1.25
    elif level == 3:
        return Item(art, "shield/round_large_boss", "painted_shield").scale(0.85, 0.85, 0.85)
    elif level == 4:
        item, r = Item(art, "shield/round_noboss_f", "small_bronze").cover("steel", None, 2.0), 0.95
    else:
        item, r = Item(art, "shield/aspis_01_front", "team_shield" if level == 5 else "bronze").scale(1, 1, 0.85), 0.85
    inside = Item(art, "shield/round_s_b", "shield_back")
    wide = np.ptp(item.points[..., 0]) / np.ptp(inside.points[..., 0])
    item.add(inside.scale(wide, wide, 1).tint((0.75, 0.7, 0.65)))
    return item.scale(r, r, 1)


def bag(art, level):
    """On the back. The barrow and the cart are shown as bigger baskets."""
    size = [0.8, 0.72, 0.82, 0.92, 1.0, 1.08][level - 1]
    item = Item(art, "special/luggage_female_back", "basket")
    if level in (2, 3, 4):
        item.cover("leather", None, 1.3)
    return on_back(item.scale(size, size, size))


def on_back(item):
    """From the place on the back in 0 A.D. to the citizens' bone of that name."""
    return item.turn(-9, 0).move(0, -0.02, 0.0)


def load_wood(art, level):
    """A few split branches on the shoulder, as large as 0 A.D.'s planks."""
    middle = Item(art, "shuttle_wood", "planks").points.reshape(-1, 3)
    low, high = middle.min(0), middle.max(0)
    x, z = (low[0] + high[0]) / 2, (low[2] + high[2]) / 2
    item = None
    for n, (dx, dz, r, long, up) in enumerate(((-0.13, -0.08, 0.105, 1.7, 0.05), (0.1, -0.1, 0.095, 1.6, 0.0), (-0.02, 0.09, 0.1, 1.75, 0.1), (0.17, 0.06, 0.075, 1.5, 0.15), (-0.2, 0.09, 0.07, 1.45, 0.12))):
        piece = log(long, r, x + dx, low[1] + up, z + dz, n + 3)
        item = item.add(piece) if item else piece
    return item


def load_stone(art, level):
    return Item(art, "special/stone_block", "blocks").cover("blocks", None, 1.3).scale(0.62, 0.62, 0.62, None, (0.25, 0, 0.1))


def load_iron(art, level):
    return Item(art, "special/metal_block", "blocks").cover("blocks", None, 1.1).tint((0.62, 0.42, 0.34)).scale(0.58, 0.58, 0.58, None, (0.25, 0, 0.1))


def load_food(art, level):
    return on_back(Item(art, "special/luggage_female_back", "basket").scale(0.85, 0.85, 0.85))


def berry_basket(art, level):
    return Item(art, "berry_basket", "berries").scale(0.8, 0.8, 0.8)


def arrow(art, level):
    """Flies with its point ahead."""
    return Item(art, "weap_arrow_front", "weapons").turn(-90, 0).scale(1.6, 1.6, 1.2)


def knife(art, level):
    return Item(art, "weapons/dagger_01", "weapons").scale(0.9, 0.9, 0.9)


ITEMS = {"axe": (axe, 6), "hammer": (hammer, 6), "pickaxe": (pickaxe, 6), "farm_tool": (farm_tool, 6), "lance": (lance, 6), "sword": (sword, 6), "bow": (bow, 6),
         "shield": (shield, 6), "small_spear": (small_spear, 6), "bag": (bag, 6),
         "load_wood": (load_wood, 1), "load_stone": (load_stone, 1), "load_iron": (load_iron, 1), "load_food": (load_food, 1), "berry_basket": (berry_basket, 1),
         "arrow": (arrow, 1), "knife": (knife, 1)}


# --- Output ------------------------------------------------------------------

def rows_of(item, places):
    uvs = item.uvs.copy()
    for i, name in enumerate(item.textures):
        x, y, w, h, part = places[name]
        if tuple(part) != (0, 0, 1, 1) and name in ("bow", "bamboo"):  # models made for the whole picture
            uvs[i] = (uvs[i] - np.floor(uvs[i].mean(0)) - part[:2]) / np.subtract(part[2:], part[:2])
        elif name not in ("bow", "bamboo"):
            uvs[i] = uvs[i] - np.floor(uvs[i].mean(0))
        uvs[i] = np.clip(uvs[i], 0, 1) * (w, h) + (x, y)
    normals = item.normals / np.maximum(np.linalg.norm(item.normals, axis=-1, keepdims=True), 1e-9)
    tints = np.repeat(np.clip(item.tints, 0, 1)[:, None], 3, 1)
    # The front turns from +Z to -Z, which is forward in Godot.
    rows = np.concatenate([item.points * (-1, 1, -1), normals * (-1, 1, -1), uvs, tints, np.ones((len(uvs), 3, 1))], -1).reshape(-1, 12)
    unique, order = np.unique(rows.round(4), axis=0, return_inverse=True)
    return unique.astype(np.float32), order.reshape(-1).astype(np.uint32)


def export(levels, path, places):
    blob, views, accessors, meshes = bytearray(), [], [], []

    def store(data, kind, component, target, **more):
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": data.nbytes, "target": target})
        blob.extend(data.tobytes() + b"\0" * (-data.nbytes % 4))
        accessors.append({"bufferView": len(views) - 1, "componentType": component, "count": len(data), "type": kind, **more})
        return len(accessors) - 1
    for number, item in enumerate(levels, 1):
        rows, order = rows_of(item, places)
        points = rows[:, 0:3]
        meshes.append({"name": f"level_{number}", "primitives": [{"material": 0, "attributes": {
            "POSITION": store(points, "VEC3", 5126, 34962, min=points.min(0).tolist(), max=points.max(0).tolist()),
            "NORMAL": store(rows[:, 3:6], "VEC3", 5126, 34962), "TEXCOORD_0": store(rows[:, 6:8], "VEC2", 5126, 34962),
            "COLOR_0": store((rows[:, 8:12] * 255 + 0.5).astype(np.uint8), "VEC4", 5121, 34962, normalized=True)},
            "indices": store(order, "SCALAR", 5125, 34963)}]})
    document = {"asset": {"version": "2.0", "generator": "Tiny-ad build_items.py", "copyright": "Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/, changed for Tiny-ad"},
                "scene": 0, "scenes": [{"nodes": list(range(len(meshes)))}], "nodes": [{"name": m["name"], "mesh": i} for i, m in enumerate(meshes)],
                "meshes": meshes, "materials": [{"name": "items"}], "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
    text = json.dumps(document, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(blob)) + struct.pack("<I4s", len(text), b"JSON") + text
                     + struct.pack("<I4s", len(blob), b"BIN\0") + bytes(blob))


def main():
    art, folder = Path(sys.argv[1]), Path(sys.argv[2])
    sheet, places = make_sheet(art)
    sheet.save(folder / "items.png")
    for kind, (make, count) in ITEMS.items():
        levels = [make(art, level) for level in range(1, count + 1)]
        export(levels, folder / "items" / f"{kind}.glb", places)
        print(f"{kind}: " + ", ".join(str(len(item.points)) for item in levels) + " triangles")


if __name__ == "__main__":
    main()
