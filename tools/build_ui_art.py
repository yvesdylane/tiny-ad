#!/usr/bin/env python3
"""Make the interface pictures and the ground from 0 A.D.'s artwork.

Usage: python3 tools/build_ui_art.py /path/to/0ad/public      (from the project folder)

Writes assets/ui (icons, items, panel, buttons, session, cursors), assets/ground, and the CREDITS.md of all.
Needs Python with Pillow. assets/ui/buildings.jpg and the three views are not made here.
"""
import json
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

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
ICONS |= {name: "icons/" + file for name, file in {
    "patrol": "patrol", "guard": "add-guard", "stop": "stop", "back_to_work": "back-to-work"}.items()}
ICONS |= {name: "icons/" + file for name, file in {
    "formation_none": "formations/null", "formation_line": "formations/line-closed", "formation_wall": "formations/testudo",
    "formation_loose": "formations/scatter", "formation_march": "formations/column-closed", "stance_violent": "stances/violent",
    "stance_aggressive": "stances/aggressive", "stance_defensive": "stances/defensive", "stance_standground": "stances/standground",
    "stance_passive": "stances/passive"}.items()}
ITEMS = {  # the pictures of low, medium and high items. The game's list is ITEM_ORDER in ui_kit.cpp.
    "axe": ["wood_axe", "wood_axe", "battle_axe"], "hammer": ["repair"] * 3, "pickaxe": ["mining_pickax"] * 3,
    "farm_tool": ["sickle_2", "sickle_2", "plow"], "lance": ["spear"] * 3, "sword": ["sword"] * 3,
    "bow": [((120, 78, 40), (150, 150, 150), 13), ((140, 74, 34), (190, 196, 200), 17), ((92, 44, 28), (230, 236, 240), 22)],
    "shield": ["shields_generic_wood", "shields_generic_bronze", "shields_generic_silver"],
    "bag": ["gather_basket_empty", "grain_bag", "wheelbarrow_empty"],
    "armour": ["armor_leather", "armor_chain", "armor_plates_iron"]}
SESSION = {  # the pictures of the panels while playing, each in its own file: file below ui
    "line_horizontal": "global/border/line_horiz", "line_vertical": "global/border/line_vert",
    "stone": "global/tile/stone_background", "menu_button": "global/button/button_stone_unselected",
    "menu_button_over": "global/button/button_stone_selected", "ribbon": "session/ribbon_bg", "panels": "session/hud_panels",
    "shade": "session/panel_shader", "shade_edge": "session/panel_shader_bottom_edge",
    "bar_light": "session/bar_lighting_horizontal", "bar_light_vertical": "session/bar_lighting_vertical",
    "map_ring": "session/minimap_circle_modern", "map_background": "session/icons/bkg/background_circle_athen",
    "idle": "session/minimap-idle", "idle_over": "session/minimap-idle-highlight", "idle_off": "session/minimap-idle-disabled",
    "flare": "session/minimap-player-flare", "flare_over": "session/minimap-player-flare-highlight",
    "diplomacy": "session/minimap-diplomacy-off", "emblem_over": "session/portraits/emblems/states/hover",
    "button": "session/icons/bkg/portrait_black", "production": "session/icons/production", "corners": "session/icons/corners",
    "upgrade": "session/icons/upgrade", "groups": "session/icons/groups", "cancel": "session/icons/cancel", "kill": "session/icons/kill_small",
    "garrison": "session/icons/garrison", "garrison_out": "session/icons/garrison-out", "remove_guard": "session/icons/remove-guard",
    "focus": "session/icons/focus-rally", "repair": "session/icons/repair", "promote": "session/icons/promote",
    "manual": "session/icons/encyclopaedia", "settings": "session/icons/match-settings", "time": "session/icons/resources/time_small",
    "tree": "session/portraits/gaia/flora_tree_generic", "bush": "session/portraits/gaia/flora_bush_berry",
    "stone_deposit": "session/portraits/gaia/geology_stone", "iron_deposit": "session/portraits/gaia/geology_metal",
    "hare": "session/portraits/gaia/fauna_rabbit", "deer": "session/portraits/gaia/fauna_deer", "sheep": "session/portraits/gaia/fauna_sheep",
    "goat": "session/portraits/gaia/fauna_goat", "pig": "session/portraits/gaia/fauna_pig", "cow": "session/portraits/gaia/fauna_cow",
    "battering_ram": "session/portraits/units/athen/siege_ram", "bolt_shooter": "session/portraits/units/hele/siege_oxybeles",
    "siege_tower": "session/portraits/units/hele/siege_tower", "stone_thrower": "session/portraits/units/hele/siege_lithobolos",
    "horse": "session/portraits/gaia/fauna_horse", "boar": "session/portraits/gaia/fauna_boar", "aurochs": "session/portraits/gaia/fauna_auroch",
    "bear": "session/portraits/gaia/fauna_bear_brown", "wolf": "session/portraits/gaia/fauna_wolf"}
CURSORS = {  # over a resource, in the game: file below cursors
    "wood": "action-gather-tree", "stone": "action-gather-rock", "iron": "action-gather-ore",
    "fruit": "action-gather-fruit", "farm": "action-gather-grain", "meat": "action-gather-meat"}
GROUND = {"grass": "aegean_anatolia/grass_01", "grass_green": "aegean_anatolia/grass_03", "dirt": "aegean_anatolia/dirt_01"}

used = []


def load(name):
    path = next(SOURCE.glob(name + ".*.dds"), SOURCE / (name + ".png"))
    used.append(str(path.relative_to(SOURCE)).split(".cached")[0])
    return Image.open(path).convert("RGBA")


def icons():
    rows = -(-(len(ICONS) + 1) // COLUMNS)
    sheet = Image.new("RGBA", (COLUMNS * CELL, rows * CELL))
    for i, file in enumerate(ICONS.values()):
        sheet.paste(load("ui/session/" + file).resize((CELL, CELL), Image.LANCZOS), (i % COLUMNS * CELL, i // COLUMNS * CELL))
    place = list(ICONS).index("sword")
    sword = sheet.crop((place % COLUMNS * CELL, place // COLUMNS * CELL, (place % COLUMNS + 1) * CELL, (place // COLUMNS + 1) * CELL))
    sheet.paste(crossed(sword), (len(ICONS) % COLUMNS * CELL, len(ICONS) // COLUMNS * CELL))
    sheet.save("assets/ui/icons.png")
    Path("assets/ui/icons.json").write_text(json.dumps({name: i for i, name in enumerate([*ICONS, "attack"])}, indent="\t") + "\n")


def crossed(sword):
    """Two swords for the order to attack, cut out of the picture of one."""
    mask = Image.new("L", (CELL * 4, CELL * 4))
    draw = ImageDraw.Draw(mask)
    along, across = (.7071, -.7071), (.7071, .7071)
    for start, end, wide in ((0, 40, 9), (24, 50, 15), (46, 126, 8.5), (126, 146, 4)):  # handle, guard, blade, tip; from the lower left
        corners = [(14 + along[0] * a + across[0] * w, 116 + along[1] * a + across[1] * w) for a, w in ((start, -wide), (end, -wide), (end, wide), (start, wide))]
        draw.polygon([(x * 4, y * 4) for x, y in corners], fill=255)
    light = sword.convert("L").point(lambda v: max(0, min(255, (v - 46) * 9))).filter(ImageFilter.MaxFilter(3))
    mask = Image.composite(light, Image.new("L", light.size), mask.resize(light.size, Image.LANCZOS)).filter(ImageFilter.GaussianBlur(.6))
    one = sword.copy()
    one.putalpha(mask)
    return Image.alpha_composite(one.transpose(Image.FLIP_LEFT_RIGHT), one)


def on_dark(image, shadow):
    """A cut-out picture on the same dark ground as 0 A.D.'s portraits."""
    ground = Image.new("RGBA", (CELL, CELL))
    for y in range(CELL):
        for x in range(CELL):
            d = min(math.hypot(x - 64, y - 60) / 90, 1)
            ground.putpixel((x, y), tuple(int(a * (1 - d) + b * d) for a, b in zip((66, 78, 82), (14, 20, 24))) + (255,))
    dark = Image.new("RGBA", (CELL, CELL))
    dark.paste((0, 0, 0, 170), shadow, image.split()[3])
    ground.alpha_composite(dark.filter(ImageFilter.GaussianBlur(3)))
    ground.alpha_composite(image)
    return ground


def bow(wood, tip, wide):
    """0 A.D. has no picture of a bow alone, so this one is drawn."""
    image = Image.new("RGBA", (512, 512))
    draw = ImageDraw.Draw(image)
    points = [(170 + 190 * math.sin(math.pi * t / 60) ** .8 - (26 * math.cos(math.pi * t / 30) if wide > 20 else 0), 60 + t / 60 * 392)
              for t in range(61)]
    light = tuple(min(255, c + 60) for c in wood)
    for color, size, aside in ((wood, 1, 0), (light, .3, .3)):
        for t, (x, y) in enumerate(points):
            r = wide * size * (.45 + .55 * math.sin(math.pi * t / 60))
            draw.ellipse((x - r + wide * aside, y - r, x + r + wide * aside, y + r), fill=color)
    draw.line([points[0], (110, 256), points[-1]], fill=(226, 216, 190), width=6)
    draw.rectangle((346, 226, 384, 286), fill=(92, 52, 28))
    draw.line((110, 256, 440, 256), fill=(196, 150, 88), width=11)
    draw.polygon([(436, 232), (496, 256), (436, 280), (450, 256)], fill=tip)
    for s in (-1, 1):
        draw.polygon([(112, 256), (96, 256 + s * 26), (150, 256 + s * 26), (172, 256)], fill=(150, 70, 60))
    small = image.rotate(38, center=(256, 256), resample=Image.BICUBIC).resize((118, 118), Image.LANCZOS)
    image = Image.new("RGBA", (CELL, CELL))
    image.paste(small, (5, 5))
    return on_dark(image, (3, 4))


def items():
    sheet = Image.new("RGB", (3 * CELL, len(ITEMS) * CELL))
    for row, pictures in enumerate(ITEMS.values()):
        for column, picture in enumerate(pictures):
            if isinstance(picture, tuple):
                image = bow(*picture)
            elif picture == "repair":
                image = on_dark(load("ui/session/icons/repair").resize((CELL, CELL), Image.LANCZOS), (3, 4))
            else:
                image = load("ui/session/portraits/technologies/" + picture).resize((CELL, CELL), Image.LANCZOS)
            sheet.paste(image.convert("RGB"), (column * CELL, row * CELL))
    sheet.save("assets/ui/items.jpg", quality=90)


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


def session():
    Path("assets/ui/session").mkdir(exist_ok=True)
    for name, file in SESSION.items():
        load("ui/" + file).save(f"assets/ui/session/{name}.png")


def cursors():
    Path("assets/ui/cursors").mkdir(exist_ok=True)
    for name, file in CURSORS.items():
        load("cursors/" + file).save(f"assets/ui/cursors/{name}.png")


def credits(folder, what, extra=""):
    files = "\n".join(f"- art/textures/{name}" for name in dict.fromkeys(used))
    Path(folder, "CREDITS.md").write_text(f"""# {what}

From 0 A.D. by Wildfire Games (https://www.wildfiregames.com/), under the licence Creative Commons Attribution-ShareAlike 3.0 (https://creativecommons.org/licenses/by-sa/3.0/). Changed by tools/build_ui_art.py: resized, combined into sheets and given frames. The changed files are under the same licence. Whoever passes them on must keep this credit and this licence.

Files used:

{files}
{extra}""")
    used.clear()


icons()
items()
panel()
brown_button()
gold_button()
session()
cursors()
credits("assets/ui", "Interface pictures", """
The bows in items.jpg are drawn by the same tool.

buildings.jpg, view_camp.jpg, view_hall.jpg, view_farm.jpg, view_village.jpg and view_town.jpg show the game's own models, on ground from 0 A.D. (see assets/ground/CREDITS.md).

# Fonts

Alegreya Sans by Juan Pablo del Peral, Huerta Tipografica, and Cinzel by Natanael Gama, both from https://github.com/google/fonts, under the SIL Open Font License 1.1. The licence texts are next to the fonts, in the folder fonts.
""")
for name, file in GROUND.items():
    load("terrain/types/" + file).convert("RGB").resize((1024, 1024), Image.LANCZOS).save(f"assets/ground/{name}.jpg", quality=90)
credits("assets/ground", "Ground")
