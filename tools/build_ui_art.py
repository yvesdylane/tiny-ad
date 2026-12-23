#!/usr/bin/env python3
"""Make the interface pictures and the ground from 0 A.D.'s artwork.

Usage: python3 tools/build_ui_art.py /path/to/0ad/public      (from the project folder)

Writes assets/ui (icons, panel, buttons), assets/ground, and the CREDITS.md of both.
Needs Python with Pillow. assets/ui/buildings.jpg and the two views are not made here.
"""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw

SOURCE = Path(sys.argv[1]) / "art/textures"
CELL, COLUMNS = 128, 8

ICONS = {  # name in the game: file below ui/session
    "food": "icons/resources/food", "wood": "icons/resources/wood", "stone": "icons/resources/stone",
    "iron": "icons/resources/metal", "people": "icons/resources/population", "morale": "icons/victory",
    "skull": "icons/defeat", "emblem": "portraits/emblems/emblem_athenians", "lock": "icons/lock_locked",
    "advance": "icons/promote", "hammer": "icons/repair", "grain": "portraits/structures/field",
    "pray": "portraits/structures/temple",
}
ICONS |= {name: "portraits/technologies/" + file for name, file in {
    "axe": "wood_axe", "harvest": "grain_harvesting", "arrow": "arrow", "pickaxe": "mining_pickax", "build": "wooden_buildings",
    "spear": "spear", "scroll": "sibylline_books", "anvil": "anvil", "laurel": "laurel_wreath", "scales": "scales",
    "basket": "gather_basket_empty", "feast": "cornucopia", "heart": "bandage", "fist": "clenched_fist",
    "boots": "leather_boots", "shield": "shields_generic_bronze", "calipers": "calipers", "sword": "sword", "plough": "plow",
    "crop_rotation": "crop_rotation", "saw": "wood_saw_two_man", "spear_wall": "sarissas", "target": "archery_tradition",
    "mining": "mining_metal", "wheelbarrow": "wheelbarrow_empty", "leather": "armor_leather", "steel_axe": "wood_axe_02",
    "arrows": "arrow_accuracy", "healing": "asclepius_rod"}.items()}
GROUND = {"grass": "aegean_anatolia/grass_01", "grass_green": "aegean_anatolia/grass_03", "dirt": "aegean_anatolia/dirt_01"}

used = []


def load(name):
    path = next(SOURCE.glob(name + ".*.dds"))
    used.append(str(path.relative_to(SOURCE)).split(".cached")[0])
    return Image.open(path).convert("RGBA")


def icons():
    rows = -(-len(ICONS) // COLUMNS)
    sheet = Image.new("RGBA", (COLUMNS * CELL, rows * CELL))
    for i, file in enumerate(ICONS.values()):
        sheet.paste(load("ui/session/" + file).resize((CELL, CELL), Image.LANCZOS), (i % COLUMNS * CELL, i // COLUMNS * CELL))
    sheet.save("assets/ui/icons.png")
    Path("assets/ui/icons.json").write_text(json.dumps({name: i for i, name in enumerate(ICONS)}, indent="\t") + "\n")


def panel():
    """The dark stone of the panels, with 0 A.D.'s thin gold line around it."""
    image = load("ui/session/hud_panels").convert("RGB")
    w, h = image.size
    for inset, color in ((0, "#0B0906"), (1, "#5E4F2B"), (2, "#A88A45"), (3, "#5E4F2B"), (4, "#0B0906"), (5, "#17130C")):
        for box in ((inset, inset, w - inset, inset + 1), (inset, h - inset - 1, w - inset, h - inset),
                    (inset, inset, inset + 1, h - inset), (w - inset - 1, inset, w - inset, h - inset)):
            image.paste(color, box)
    image.save("assets/ui/panel.png")


def brown_button():
    piece = lambda name: load("ui/global/button/button_brown/base/" + name)
    image = piece("center")
    w, h = image.size
    for name, at in (("top_edge", (0, 0)), ("bottom_edge", (0, h - 8)), ("left_edge", (0, 0)), ("right_edge", (w - 8, 0)),
                     ("top_left_corner", (0, 0)), ("top_right_corner", (w - 8, 0)), ("bottom_left_corner", (0, h - 8)),
                     ("bottom_right_corner", (w - 8, h - 8))):
        image.alpha_composite(piece(name), at)
    ImageDraw.Draw(image).rectangle((5, 5, w - 6, h - 6), outline="black", width=3)
    image.convert("RGB").save("assets/ui/button_brown.png")


def gold_button():
    image = load("ui/global/button/button_stone_selected")
    w, h = image.size
    image.alpha_composite(load("ui/global/button/button_stone_selected_left_trim"), (0, 0))
    image.alpha_composite(load("ui/global/button/button_stone_selected_right_trim"), (w - 32, 0))
    image = image.crop((0, 2, w, h - 2)).convert("RGB")
    w, h = image.size
    for inset, color in ((0, "#A88A45"), (1, "#1A1208")):
        frame = Image.new("RGB", (w - 2 * inset, h - 2 * inset), color)
        inner = image.crop((inset + 1, inset + 1, w - inset - 1, h - inset - 1))
        frame.paste(inner, (1, 1))
        image.paste(frame, (inset, inset))
    image.save("assets/ui/button_gold.png")


def credits(folder, what, extra=""):
    files = "\n".join(f"- art/textures/{name}" for name in dict.fromkeys(used))
    Path(folder, "CREDITS.md").write_text(f"""# {what}

From 0 A.D. by Wildfire Games (https://www.wildfiregames.com/), under the licence Creative Commons Attribution-ShareAlike 3.0 (https://creativecommons.org/licenses/by-sa/3.0/). Changed by tools/build_ui_art.py: resized, combined into sheets and given frames. The changed files are under the same licence. Whoever passes them on must keep this credit and this licence.

Files used:

{files}
{extra}""")
    used.clear()


icons()
panel()
brown_button()
gold_button()
credits("assets/ui", "Interface pictures", """
buildings.jpg, view_village.jpg and view_town.jpg show the game's own models, on ground from 0 A.D. (see assets/ground/CREDITS.md).

# Fonts

Alegreya Sans by Juan Pablo del Peral, Huerta Tipografica, and Cinzel by Natanael Gama, both from https://github.com/google/fonts, under the SIL Open Font License 1.1. The licence texts are next to the fonts, in the folder fonts.
""")
for name, file in GROUND.items():
    load("terrain/types/" + file).convert("RGB").resize((1024, 1024), Image.LANCZOS).save(f"assets/ground/{name}.jpg", quality=90)
credits("assets/ground", "Ground")
