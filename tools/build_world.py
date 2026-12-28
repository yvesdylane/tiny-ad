"""Build every building, defence and natural object of the game world.

Usage: blender -b --factory-startup --python-exit-code 1 -P tools/build_world.py -- assets/world [NAME ...]

Writes one .glb per building type with a mesh per upgrade level (level_1,
level_2, ...) and one per plant or rock type with a mesh per variant. To add a
level to a building, append a function to its list in BUILDINGS; the game counts
them. What people hold comes from build_items.py.
"""
import math
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from world_kit import UP, WHITE, Model, export
from world_parts import *

BUILDINGS, NATURE = {}, {}


def building(function):
    """Collect functions named like house_1, house_2 as the levels of a house."""
    BUILDINGS.setdefault(function.__name__.rsplit("_", 1)[0], []).append(function)
    return function


def nature(function):
    NATURE.setdefault(function.__name__.rsplit("_", 1)[0], []).append(function)
    return function


# --- Camp: where people live before there is a town centre. Plot 7 x 7 m -----------

@building
def camp_1(m):
    fire(m, 0, 0.9, 0.62)
    log_seat(m, -1.45, 1.1, 1.4, 80)
    log_seat(m, 1.45, 1.1, 1.4, -80)
    tent(m, -1.75, -1.7, 1.9, 2.4, 1.65, 22)
    tent(m, 1.75, -1.7, 1.9, 2.4, 1.65, -22, team=False)
    log_pile(m, 2.75, 0.5, 1.2, 2, 0.12, 90)
    crate(m, -2.75, 0.35, s=0.55, turn=12)
    sack(m, -2.7, 1.1)
    m.tube((0.75, 0, 2.1), (0.75, 0.42, 2.1), 0.22, 0.2, 7, "bark", caps="b")  # a block to hammer on
    m.box(0.75, 0.42, 2.1, 0.24, 0.12, 0.2, "rock", taper=0.02)


# --- Town centre: a chief's hut, a timber hall, a stone town hall. Plot 14 x 14 m -----------

@building
def town_centre_1(m):
    with m.at(0, 0, -1.6):
        w, d, h = 5.4, 3.8, 1.75
        m.box(0, 0, 0, w, h, d, "plaster", tint=MUD)
        m.box(0, 0, 0, w + 0.08, 0.7, d + 0.08, "wattle", skip="ud")
        gable_wall(m, w, d, h, 2.1, "wattle")
        gable_roof(m, w, d, h, 2.1, "thatch", over=0.5, side=0.45, thick=0.24)
        for turn, width in around(m, w, d):
            for x in ([-width / 2, width / 2, -width / 6, width / 6] if turn in (0, 180) else [-width / 5, width / 5]):
                m.tube((x, 0, 0.05), (x, h, 0.05), 0.1, 0.09, 6)
        with m.at(0, 0, d / 2):
            door(m, 0, 1.05, 1.6, step=False)
            shield(m, -1.35, 1.12, 0.1)
            shield(m, 1.35, 1.12, 0.1)
        for s in (-1, 1):  # crossed rafters over each end
            for t in (-1, 1):
                m.beam((s * 3.12, 3.55, t * 0.45), (s * 3.12, 4.75, -t * 0.35), 0.09, 0.14)
    fire(m, 0, 2.9, 0.6)
    log_seat(m, -1.5, 3.1, 1.5, 78)
    log_seat(m, 1.5, 3.1, 1.5, -78)
    log_seat(m, 0, 4.5, 1.5)
    flag(m, 3.6, 0, 1.4, 4.2, 1.15)
    log_pile(m, -4.1, -1.8, 1.7, 2, 0.13, 90)
    sack(m, 3.35, -0.9)
    sack(m, 3.75, -1.4, turn=40)
    barrel(m, 3.4, -2.0)
    crate(m, -3.9, 0.4, s=0.6, turn=20)


@building
def town_centre_2(m):
    w, d, h, base = 8.4, 5.2, 2.7, 0.55
    with m.at(0, 0, -1.4):
        m.box(0, 0, 0, w + 0.3, base, d + 0.3, "rubble", top="cobble")
        m.box(0, base, 0, w, h, d, "plaster")
        gable_wall(m, w, d, base + h, 3.0, "planks", along=UP)
        gable_roof(m, w, d, base + h, 3.0, "shingles", over=0.55, side=0.45, thick=0.14)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                if turn == 0:
                    frame(m, width, h, [-2.75, -1.1, 1.1, 2.75])
                    window(m, -1.95, 1.42, 0.7, 0.8, shutters=False)
                    window(m, 1.95, 1.42, 0.7, 0.8, shutters=False)
                else:
                    frame(m, width, h, [-width / 6, width / 6])
                    window(m, 0, 1.45, 0.62, 0.72, shutters=False)
        # Entrance porch with its own gable
        with m.at(0, 0, d / 2 + 0.75, turn=90):
            m.box(0, 0, 0, 1.7, base, 2.5, "rubble", top="planks")
            gable_roof(m, 1.5, 2.3, base + 2.35, 1.15, "shingles", over=0.3, side=0.28, thick=0.12)
            m.poly([(-0.75, base + 2.35, -1.15), (-0.75, base + 2.35, 1.15), (-0.75, base + 3.5, 0)], "planks", UP)
        for s in (-1, 1):
            m.beam((s * 1.05, base, d / 2 + 1.45), (s * 1.05, base + 2.4, d / 2 + 1.45), 0.2)
            m.beam((s * 1.05, base + 1.6, d / 2 + 1.45), (s * 0.35, base + 2.3, d / 2 + 1.45), 0.12)
            m.beam((s * 1.05, base + 2.35, d / 2), (s * 1.05, base + 2.35, d / 2 + 1.6), 0.18)
        with m.at(0, 0, d / 2):
            with m.at(0, base, 0):
                door(m, 0, 1.4, 2.1, step=False, double=True)
            with m.at(0, 0, 1.6):
                steps(m, 1.9, 3, base / 3)
            banner(m, -3.45, base + 2.45, 0.72, 1.8)
            banner(m, 3.45, base + 2.45, 0.72, 1.8)
        # Bell turret
        with m.at(-2.2, base + h + 2.2, 0):
            m.box(0, 0, 0, 1.25, 1.1, 1.25, "planks", along=UP)
            for a in (-1, 1):
                for b in (-1, 1):
                    m.beam((a * 0.55, 1.0, b * 0.55), (a * 0.55, 2.0, b * 0.55), 0.13, ends=False)
            m.tube((0, 1.25, 0), (0, 1.62, 0), 0.3, 0.14, 8, "gold")
            hip_roof(m, 1.25, 1.25, 2.0, 1.35, "shingles", over=0.22)
            flag(m, 0, 3.4, 0, 1.3, 0.75)
        chimney(m, 2.6, -1.0, base + h + 1.2, 2.2, 0.72)
    well(m, 4.6, 3.6)
    bench(m, -3.2, 2.1, 1.6)
    barrel(m, -4.7, 1.6)
    barrel(m, -5.15, 1.15)
    crate(m, 5.0, -0.6, s=0.7, turn=12)
    sack(m, 4.95, 0.35)


@building
def town_centre_3(m):
    m.box(0, 0, 0, 13.6, 0.3, 12.8, "ashlar", top="cobble", tint=PALE)
    w, d, h, base = 9.0, 6.0, 5.4, 0.9
    with m.at(0.9, 0.3, -1.6):
        m.box(0, 0, 0, w + 0.4, base, d + 0.4, "ashlar", tint=PALE)
        m.box(0, base, 0, w, h, d, "rubble")
        quoins(m, w, d, h, y=base)
        m.box(0, base + 2.65, 0, w + 0.16, 0.2, d + 0.16, "ashlar", skip="", tint=PALE)
        m.box(0, base + 2.85, 0, w + 0.06, h - 2.85, d + 0.06, "plaster", skip="ud", tint=CREAM)
        m.box(0, base + h - 0.34, 0, w + 0.12, 0.18, d + 0.12, "cloth", skip="ud", team=True)
        m.box(0, base + h - 0.16, 0, w + 0.18, 0.14, d + 0.18, "ashlar", skip="", tint=PALE)
        gable_wall(m, w, d, base + h, 2.9, "plaster", CREAM)
        gable_roof(m, w, d, base + h, 2.9, "tiles", over=0.45, side=0.35, thick=0.14)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                if turn == 0:
                    for x in (-3.3, 0, 3.3):
                        arch(m, x, 3.35, 0.85, 1.5, "dark", 0.15, 0.13)
                    for x in (-3.3, 3.3):
                        arch(m, x, 0.95, 0.75, 1.25, "dark", 0.15, 0.13)
                elif turn == 180:
                    for x in (-3, -1, 1, 3):
                        arch(m, x, 3.35, 0.75, 1.4, "dark", 0.14, 0.13, sides=6)
                else:
                    for x in (-1.5, 1.5):
                        arch(m, x, 3.35, 0.75, 1.4, "dark", 0.14, 0.13, sides=6)
                    with m.at(0, h, 0):
                        m.tube((0, 1.05, 0), (0, 1.05, 0.1), 0.42, sides=10, mat="ashlar", caps="b", tint=PALE)
                        m.disc((0, 1.05, 0.12), (0, 0, 1), 0.3, 10, "dark")
        # Columned porch with a balcony
        with m.at(0, 0, d / 2):
            m.box(0, 0, 1.2, 5.4, base, 2.4, "ashlar", tint=PALE)
            for x in (-2.3, -0.85, 0.85, 2.3):
                column(m, x, 1.95, base, 2.55, 0.23)
            m.box(0, base + 2.55, 1.2, 5.3, 0.34, 2.4, "ashlar", skip="", tint=PALE)
            m.box(0, base + 2.63, 1.2, 5.36, 0.16, 2.46, "cloth", skip="ud", team=True)
            with m.at(0, base + 2.89, 1.2):
                for x in np.linspace(-2.5, 2.5, 13):
                    m.box(x, 0, 1.05, 0.14, 0.5, 0.14, "ashlar", skip="ud", tint=PALE)
                for s in (-1, 1):
                    for z in (-0.7, -0.2, 0.3):
                        m.box(s * 2.5, 0, z + 0.2, 0.14, 0.5, 0.14, "ashlar", skip="ud", tint=PALE)
                    m.box(s * 2.5, 0.5, 0, 0.24, 0.12, 2.34, "ashlar", skip="", tint=PALE)
                m.box(0, 0.5, 1.05, 5.24, 0.12, 0.24, "ashlar", skip="", tint=PALE)
            with m.at(0, base, 0):
                arch(m, 0, 0, 1.5, 2.3, "planks", 0.2, 0.12, bars=True)
            with m.at(0, 0, 2.4):
                steps(m, 3.4, 5, base / 5)
            banner(m, -3.9, base + 4.9, 0.62, 2.0, 0.16)
            banner(m, 3.9, base + 4.9, 0.62, 2.0, 0.16)
        chimney(m, 2.8, -1.4, base + h + 1.2, 2.2, 0.75, "ashlar")
    # Clock-less watch tower on the corner
    with m.at(-4.7, 0.3, 0.2):
        s, t = 3.2, 9.6
        m.box(0, 0, 0, s + 0.4, 0.9, s + 0.4, "ashlar", taper=0.12, tint=PALE)
        m.box(0, 0.9, 0, s, t - 0.9, s, "rubble")
        quoins(m, s, s, t - 0.9, y=0.9)
        for y in (3.55, 6.6):
            m.box(0, y, 0, s + 0.18, 0.18, s + 0.18, "ashlar", skip="", tint=PALE)
        for turn, width in around(m, s, s):
            slit(m, 0, 2.1, 0.9)
            slit(m, 0, 4.6, 0.9)
            for x in (-0.6, 0.6):
                arch(m, x, 7.3, 0.7, 1.5, "dark", 0.14, 0.12, sides=6)
            if turn in (0, 270):
                banner(m, 0, 6.45, 0.8, 2.4, 0.16)
        m.box(0, t - 0.3, 0, s + 0.12, 0.18, s + 0.12, "cloth", skip="ud", team=True)
        m.box(0, t - 0.12, 0, s + 0.18, 0.12, s + 0.18, "ashlar", skip="", tint=PALE)
        hip_roof(m, s, s, t + 0.1, 2.7, "tiles", over=0.4)
        flag(m, 0, t + 2.8, 0, 1.7, 1.0)
    with m.at(4.9, 0.3, 4.3):
        well(m, 0, 0, "tiles")
    with m.at(0, 0.3, 0):
        bench(m, -2.9, 5.0, 1.5)
        barrel(m, 5.9, 0.4)
        barrel(m, 6.0, 1.0)


# --- House: wattle hut, timber cottage, two-storey town house. Plot 6 x 6 m ------------------

@building
def house_1(m):
    w, d, h = 3.7, 3.0, 1.7
    with m.at(0, 0, -0.3):
        m.box(0, 0, 0, w, h, d, "wattle")
        m.box(0, 0, 0, w + 0.05, 0.5, d + 0.05, "plaster", skip="ud", tint=MUD)
        gable_wall(m, w, d, h, 1.5, "wattle")
        gable_roof(m, w, d, h, 1.5, "thatch", over=0.4, side=0.35, thick=0.22)
        for turn, width in around(m, w, d):
            for s in (-1, 1):
                m.tube((s * width / 2, 0, 0.03), (s * width / 2, h, 0.03), 0.085, 0.075, 6)
        with m.at(0, 0, d / 2):
            door(m, 0.35, 0.85, 1.5, step=False)
            m.box(-0.95, 0.7, 0, 0.5, 0.4, 0.06, "dark", skip="bd")
    log_pile(m, -2.3, -0.4, 1.1, 2, 0.1, 90)
    sack(m, 1.5, 1.7, s=0.42)


@building
def house_2(m):
    w, d, h, base = 4.6, 3.6, 2.2, 0.4
    with m.at(0, 0, -0.3):
        m.box(0, 0, 0, w + 0.2, base, d + 0.2, "rubble", top="cobble")
        m.box(0, base, 0, w, h, d, "plaster")
        gable_wall(m, w, d, base + h, 1.95, "plaster")
        gable_roof(m, w, d, base + h, 1.95, "thatch", over=0.42, side=0.35, thick=0.24, tint=PALE)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                frame(m, width, h, [-0.7, 0.7] if turn in (0, 180) else [0], size=0.15)
                if turn in (90, 270):
                    m.beam((0, h, 0.03), (0, h + 1.8, 0.03), 0.14, 0.1, ends=False)
                    window(m, -0.85, 1.25, 0.5, 0.55, shutters=False)
        with m.at(0, base, d / 2):
            door(m, 0, 0.95, 1.8, step=False)
            window(m, -1.45, 1.2, 0.55, 0.6, shutters=False)
            window(m, 1.45, 1.2, 0.55, 0.6, shutters=False)
        with m.at(0, 0, d / 2 + 0.1):
            steps(m, 1.2, 2, base / 2, 0.26)
        chimney(m, w / 2 + 0.25, -0.5, 0, 4.4, 0.62)
    barrel(m, -2.0, 1.95, r=0.22, h=0.62)
    log_pile(m, -2.65, -0.5, 1.4, 3, 0.09, 90)


@building
def house_3(m):
    w, d, low, high = 4.8, 4.0, 2.4, 2.2
    with m.at(0, 0, -0.4):
        m.box(0, 0, 0, w, low, d, "rubble")
        quoins(m, w, d, low, 0.3)
        for x in np.linspace(-w / 2 + 0.2, w / 2 - 0.2, 8):
            m.beam((x, low + 0.02, -d / 2 - 0.3), (x, low + 0.02, d / 2 + 0.3), 0.15)
        W, D, top = w + 0.55, d + 0.55, low + 0.08 + high
        m.box(0, low + 0.08, 0, W, high, D, "plaster", skip="", tint=CREAM)
        gable_wall(m, W, D, top, 2.1, "plaster", CREAM)
        gable_roof(m, W, D, top, 2.1, "tiles", over=0.35, side=0.3)
        for turn, width in around(m, W, D):
            with m.at(0, low + 0.08, 0):
                frame(m, width, high, [-0.75, 0.75], size=0.15)
                if turn in (0, 180):
                    for x in (-1.72, 0, 1.72):
                        window(m, x, 1.18, 0.55, 0.68, shutters=False)
                else:
                    window(m, 0, 1.18, 0.6, 0.68, shutters=False)
                    m.beam((0, high, 0.03), (0, high + 1.9, 0.03), 0.14, 0.1, ends=False)
                    m.beam((-1.2, high + 0.85, 0.04), (1.2, high + 0.85, 0.04), 0.1, 0.14, ends=False)
        with m.at(0, 0, d / 2):
            arch(m, -0.9, 0, 1.0, 2.05, "planks", 0.17, 0.1, bars=True, sides=6)
            window(m, 1.05, 0.95, 0.85, 0.8, team=True)
            m.box(1.05, 0.66, 0.2, 1.2, 0.2, 0.26, "planks")  # flower box
            for x in (0.68, 0.98, 1.3):
                m.leaf_card([(x - 0.16, 0.84, 0.34), (x + 0.16, 0.84, 0.34), (x + 0.16, 1.12, 0.3), (x - 0.16, 1.12, 0.3)], "berry")
        chimney(m, 1.4, -0.8, top + 0.7, 1.9, 0.6)
    barrel(m, 2.35, 2.1, r=0.24, h=0.66)
    bench(m, 0.95, 2.3, 1.2)


# --- Farm: hay shed, barn, stone farmstead. Plot 8 x 7 m --------------------------------------

@building
def farm_1(m):
    w, d = 4.0, 2.8
    with m.at(-0.8, 0, -0.8):
        for x in (-w / 2, 0, w / 2):
            for z in (-d / 2, d / 2):
                m.tube((x, 0, z), (x, 1.9, z), 0.09, 0.08, 6)
        m.box(0, 0, -d / 2, w, 1.15, 0.1, "wattle", skip="d")
        m.box(-w / 2, 0, 0, 0.1, 1.15, d, "wattle", skip="d")
        for z in (-d / 2, d / 2):
            m.beam((-w / 2 - 0.2, 1.9, z), (w / 2 + 0.2, 1.9, z), 0.13)
        gable_roof(m, w, d, 1.9, 1.3, "thatch", over=0.4, side=0.35, thick=0.22)
        for x, y in ((-1.3, 0), (-0.35, 0), (-0.8, 0.46)):
            bale(m, x, -0.6, y)
        sack(m, 1.1, -0.5)
        sack(m, 1.5, -0.1, turn=30)
        crate(m, 1.0, 0.6, s=0.5)
    haystack(m, 2.7, -1.5, 0.85, 1.6)
    fence(m, [(-3.3, 1.6), (-3.3, 2.7), (3.2, 2.7), (3.2, 0.6)], h=0.8)


@building
def farm_2(m):
    w, d, h, base = 5.6, 4.0, 2.3, 0.35
    with m.at(-0.6, 0, -0.9):
        m.box(0, 0, 0, w + 0.2, base, d + 0.2, "rubble")
        m.box(0, base, 0, w, h, d, "planks", along=UP)
        gable_wall(m, w, d, base + h, 2.5, "planks", along=UP)
        gable_roof(m, w, d, base + h, 2.5, "thatch", over=0.45, side=0.4, thick=0.24)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                frame(m, width, h, [-1.05, 1.05] if turn in (0, 180) else [0], braces=False, size=0.18)
                if turn in (90, 270):  # loft hatch
                    m.box(0, h + 0.5, 0, 0.8, 0.9, 0.06, "dark", skip="bd")
                    m.beam((0, h + 1.65, -0.2), (0, h + 1.65, 0.75), 0.14)
        with m.at(0, 0, d / 2):
            m.poly([(-1, 0.05, 0.05), (1, 0.05, 0.05), (1, 2.35, 0.05), (-1, 2.35, 0.05)], "dark")
            for s in (-1, 1):  # open barn doors
                with m.at(s * 1.0, 0.05, 0.08, turn=-s * 25):
                    m.box(s * 0.5, 0, 0, 1.0, 2.25, 0.08, "planks", skip="d", along=UP, tint=PALE)
                    m.beam((s * 0.06, 0.15, 0.06), (s * 0.94, 2.1, 0.06), 0.06, 0.13, ends=False)
            m.beam((-1.2, 2.42, 0.08), (1.2, 2.42, 0.08), 0.2)
            bale(m, -0.3, 0.55, 0.05, 15)
    bale(m, 2.2, 1.9)
    bale(m, 2.4, 1.95, 0.46, 12)
    haystack(m, 3.15, -1.8, 0.9, 1.9)
    fence(m, [(-3.7, 1.6), (-3.7, 3.0), (-1.7, 3.0)], h=0.9)
    fence(m, [(0.9, 3.0), (3.7, 3.0), (3.7, 0.2)], h=0.9)
    barrel(m, -3.1, 1.75)


@building
def farm_3(m):
    w, d, h = 6.0, 4.2, 2.7
    with m.at(-0.7, 0, -1.0):
        m.box(0, 0, 0, w, h, d, "rubble")
        quoins(m, w, d, h)
        gable_wall(m, w, d, h, 2.5, "planks", along=UP)
        gable_roof(m, w, d, h, 2.5, "tiles", over=0.42, side=0.4)
        with m.at(0, 0, d / 2):
            arch(m, 0, 0, 2.1, 2.45, "planks", 0.24, 0.12, bars=True)
            for x in (-2.15, 2.15):
                window(m, x, 1.15, 0.6, 0.65, team=True)
        for turn, width in around(m, w, d):
            if turn in (90, 270):
                m.box(0, h + 0.5, 0, 0.9, 1.0, 0.06, "dark", skip="bd")
                m.beam((-0.65, h + 0.45, 0.06), (0.65, h + 0.45, 0.06), 0.12)
                m.beam((0, h + 1.8, -0.2), (0, h + 1.8, 0.8), 0.15)
                m.beam((0, h + 1.8, 0.7), (0, h + 0.9, 0.7), 0.03, tint=DARK)
                window(m, 0, 1.15, 0.6, 0.65, shutters=False)
    # Round grain tower
    with m.at(3.15, 0, -0.95):
        m.tube((0, 0, 0), (0, 4.3, 0), 1.0, 0.96, 12, "plaster", around=True, tint=CREAM)
        m.tube((0, 0, 0), (0, 0.6, 0), 1.06, 1.04, 12, "rubble", around=True)
        m.tube((0, 3.95, 0), (0, 4.15, 0), 1.0, 1.0, 12, "cloth", team=True)
        cone_roof(m, 0.96, 4.3, 1.4, "tiles", 12, 0.25)
        with m.at(0, 0, 0.98):
            m.box(0, 2.3, 0, 0.5, 0.6, 0.08, "planks", skip="bd", along=UP)
        ladder(m, (0, 0, 1.75), (0, 2.4, 1.1), 0.4)
    for x, y, t in ((1.9, 0, 0), (2.9, 0, 5), (2.35, 0.46, -8)):
        bale(m, x, 1.4, y, t)
    for s in (-1, 1):
        m.box(s * 1.5 - 0.7, 0, 3.0, 0.4, 1.15, 0.4, "ashlar", tint=PALE)
    m.box(-3.05, 0, 3.0, 1.35, 0.75, 0.3, "rubble", top="ashlar")
    m.box(2.45, 0, 3.0, 2.9, 0.75, 0.3, "rubble", top="ashlar")
    m.box(-3.6, 0, 1.95, 0.3, 0.75, 1.9, "rubble", top="ashlar")
    m.box(3.8, 0, 1.6, 0.3, 0.75, 3.0, "rubble", top="ashlar")
    barrel(m, -3.1, 1.6)


# --- Field: hand-dug beds, a fenced wheat field, a walled field with vegetables. Plot 10 x 8 m ----

def crop_rows(m, x0, x1, zs, cell, h, step=0.9, y=0.1, tint=WHITE, bow=0.1):
    for z in zs:
        count = max(1, round((x1 - x0) / step))
        for k in range(count):
            a, b = x0 + (x1 - x0) * k / count, x0 + (x1 - x0) * (k + 1) / count
            bend = m.vary(0.4, 1.6) * bow * m.rng.choice((-1, 1))  # leaning crops show from above
            lean, tall, shade = m.vary(-0.08, 0.08), h * m.vary(0.86, 1.1), m.vary(0.86, 1.06)
            if m.vary(0, 1) > 0.5:
                a, b = b, a
            m.leaf_card([(a, y, z + lean), (b, y, z - lean), (b, y + tall, z - lean + bend), (a, y + tall, z + lean + bend)], cell,
                        tuple(c * shade for c in tint), [(0, 1, 0.25)] * 4, [0.55, 0.55, 1.05, 1.05])


def heads(m, x0, x1, zs, cell, size=0.42, step=0.55, y=0.12):
    for z in zs:
        for k in range(round((x1 - x0) / step)):
            x, r = x0 + (k + 0.5) * step, size * m.vary(0.8, 1.1) / 2
            for low, high, turn in ((0.0, 0.2, 0.3), (0.12, 0.2, 1.1)):
                points = [(x + math.cos(turn + q * math.pi / 2) * r * 1.4, y + low + (high - low) * (q % 2), z - math.sin(turn + q * math.pi / 2) * r * 1.4)
                          for q in range(4)]
                m.leaf_card(points, cell, normals=[(0, 1, 0)] * 4)


def soil_bed(m, x, z, w, d, h=0.12):
    m.box(x, 0, z, w, h, d, "soil", taper=0.1)


def scarecrow(m, x, z, team=True):
    with m.at(x, 0.05, z, turn=10):
        m.beam((0, 0, 0), (0, 1.75, 0), 0.07)
        m.beam((-0.65, 1.35, 0), (0.65, 1.35, 0), 0.06)
        m.tube((0, 0.75, 0), (0, 1.42, 0), 0.26, 0.15, 6, "cloth", team=team)
        for s in (-1, 1):
            m.tube((s * 0.12, 1.35, 0), (s * 0.55, 1.33, 0), 0.1, 0.09, 5, "cloth", team=team)
        m.tube((0, 1.45, 0), (0, 1.72, 0), 0.13, 0.12, 6, "hay", caps="b")
        m.tube((0, 1.7, 0), (0, 1.95, 0), 0.27, 0.02, 7, "thatch", around=True)


@building
def field_1(m):
    for k, z in enumerate((-2.1, -0.7, 0.7, 2.1)):
        w = 6.4 - 0.5 * (k % 2)
        soil_bed(m, 0.2 * (k % 2), z, w, 1.1)
        crop_rows(m, -w / 2 + 0.4, w / 2 - 0.4, (z - 0.2, z + 0.2), "young", 0.55, 0.5)
    fence(m, [(-3.9, 3.1), (-3.9, -3.1)], h=0.7, rails=1)
    sack(m, 3.9, 2.4, s=0.42)
    m.tube((3.75, 0, 1.3), (3.75, 0.34, 1.3), 0.2, 0.24, 8, "planks")


@building
def field_2(m):
    soil_bed(m, 0, 0, 9.2, 7.2)
    crop_rows(m, -4.3, 4.3, np.linspace(-3.2, 3.2, 13), "wheat", 1.05, 1.0, 0.1, bow=0.4)
    e, f = 4.85, 3.85
    fence(m, [(0.9, f), (e, f), (e, -f), (-e, -f), (-e, f), (-0.9, f)], h=0.85)
    scarecrow(m, 1.6, 0.3)


@building
def field_3(m):
    e, f = 4.75, 3.75
    for x, z, w, d in ((0, -f, 9.8, 0.3), (-e, 0, 0.3, 7.5), (e, 0, 0.3, 7.5), (-2.95, f, 3.9, 0.3), (2.95, f, 3.9, 0.3)):
        m.box(x, 0, z, w, 0.62, d, "rubble", top="ashlar")
    for s in (-1, 1):
        m.box(s * 1.0, 0, f, 0.42, 1.0, 0.42, "ashlar", tint=PALE)
    m.poly([(-0.55, 0.05, f), (0.55, 0.05, f), (0.55, 0.05, -f), (-0.55, 0.05, -f)], "cobble")
    soil_bed(m, -2.6, -1.8, 3.9, 3.4)
    soil_bed(m, -2.6, 1.85, 3.9, 3.3)
    soil_bed(m, 2.6, 0.03, 3.9, 7.0)
    crop_rows(m, 0.85, 4.35, np.linspace(-3.1, 3.1, 14), "wheat", 1.15, 0.9, bow=0.4)
    heads(m, -4.35, -0.95, (-3.0, -2.35, -1.7, -1.05, -0.5), "cabbage", 0.5, 0.57)
    crop_rows(m, -4.35, -0.9, np.linspace(0.6, 3.1, 6), "leek", 0.75, 0.7)
    scarecrow(m, -2.4, 0.03)
    # Water basin with a channel
    m.box(0, 0, -3.0, 1.3, 0.55, 0.9, "ashlar", tint=PALE)
    m.poly([(-0.5, 0.56, -2.7), (0.5, 0.56, -2.7), (0.5, 0.56, -3.3), (-0.5, 0.56, -3.3)], "cloth", tint=(0.2, 0.36, 0.42))


# --- Storehouse: open shelter, raised granary, stone warehouse. Plot 7 x 7 m ----------------------

@building
def storehouse_1(m):
    w, d = 4.2, 2.6
    for x in (-w / 2, 0, w / 2):
        m.tube((x, 0, -d / 2), (x, 2.4, -d / 2), 0.09, 0.08, 6)
        m.tube((x, 0, d / 2), (x, 1.85, d / 2), 0.09, 0.08, 6)
    m.box(0, 0, -d / 2, w, 1.7, 0.1, "wattle", skip="d")
    m.beam((-w / 2 - 0.15, 1.85, d / 2), (w / 2 + 0.15, 1.85, d / 2), 0.13)
    with m.at(0, 0, -d / 2):
        lean_to(m, w, d, 2.45, 1.9, "thatch", 0.4, 0.2)
    log_pile(m, -1.1, -0.6, 1.5, 3, 0.13)
    crate(m, 0.6, -0.6, s=0.65)
    crate(m, 0.65, -0.62, 0.6, 0.5, 20)
    sack(m, 1.4, -0.7)
    sack(m, 1.55, -0.1, turn=60)
    barrel(m, 1.1, 0.4)
    for x, z in ((-2.7, 1.3), (-2.3, 1.65), (-2.75, 1.8)):
        rock(m, x, z, 0.3)
    m.box(-2.6, 0, 0.3, 0.55, 0.3, 0.8, "ashlar", tint=OLD)


@building
def storehouse_2(m):
    w, d, base, h = 4.8, 3.8, 0.75, 2.2
    with m.at(0, 0, -0.5):
        for x in (-1.9, 0, 1.9):
            for z in (-1.4, 1.4):
                m.tube((x, 0, z), (x, 0.55, z), 0.24, 0.17, 7, "rubble", around=True)
                m.tube((x, 0.55, z), (x, 0.66, z), 0.33, 0.33, 7, "ashlar", around=True, caps="b")
        m.box(0, 0.64, 0, w + 0.15, 0.16, d + 0.15, "timber", skip="")
        m.box(0, base, 0, w, h, d, "planks")
        gable_wall(m, w, d, base + h, 1.9, "planks", along=UP)
        gable_roof(m, w, d, base + h, 1.9, "shingles", over=0.45, side=0.4)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                frame(m, width, h, [-0.85, 0.85] if turn in (0, 180) else [0], braces=turn in (0, 180), size=0.17, rail=0)
        with m.at(0, base, d / 2):
            door(m, 0, 1.3, 1.8, step=False, double=True)
            m.box(0, -0.12, 0.65, 2.2, 0.12, 1.25, "planks", skip="")
            shield(m, 1.62, 1.25, 0.1, 0.3)
        with m.at(0, 0, d / 2 + 1.25):
            steps(m, 1.4, 3, 0.21, 0.28, "timber")
    log_pile(m, -2.95, -0.2, 2.2, 3, 0.13, 90)
    crate(m, 2.1, 2.3, s=0.65, turn=8)
    crate(m, 2.8, 2.0, s=0.55, turn=-15)
    barrel(m, 2.9, 1.1)
    sack(m, -1.9, 2.4)
    sack(m, -2.35, 2.1, turn=50)


@building
def storehouse_3(m):
    w, d, h = 5.8, 4.8, 3.9
    with m.at(0, 0, -0.6):
        m.box(0, 0, 0, w + 0.25, 0.45, d + 0.25, "ashlar", tint=PALE)
        m.box(0, 0.45, 0, w, h - 0.45, d, "rubble")
        quoins(m, w, d, h - 0.45, y=0.45)
        for x in (-w / 2 + 0.05, w / 2 - 0.05):
            for z in (-1, 1):
                m.box(x, 0, z * 1.3, 0.6, 2.7, 0.55, "ashlar", taper=0.06, tint=PALE)
        m.box(0, h - 0.3, 0, w + 0.12, 0.18, d + 0.12, "cloth", skip="ud", team=True)
        gable_wall(m, w, d, h, 2.3, "rubble")
        gable_roof(m, w, d, h, 2.3, "tiles", over=0.42, side=0.35)
        with m.at(0, 0, d / 2):
            arch(m, -1.2, 0.02, 1.7, 2.5, "planks", 0.22, 0.13, bars=True)
            arch(m, 1.5, 1.35, 0.7, 1.0, "dark", 0.14, 0.12, sides=6)
            # Hoist over a loading door
            m.box(1.5, 2.65, 0, 0.9, 1.0, 0.07, "planks", skip="bd", along=UP)
            m.beam((1.5, 4.05, -0.1), (1.5, 4.05, 1.4), 0.17)
            m.beam((1.5, 3.4, 0.05), (1.5, 4.0, 0.9), 0.1)
            m.tube((1.42, 3.88, 1.2), (1.58, 3.88, 1.2), 0.15, sides=8, mat="timber", caps="ab")
            m.beam((1.5, 3.8, 1.33), (1.5, 1.6, 1.33), 0.035, tint=DARK)
            crate(m, 1.5, 1.33, 1.05, 0.6, 15)
    log_pile(m, -2.4, 2.75, 1.9, 3, 0.13)
    crate(m, 0.55, 2.7, s=0.6)
    barrel(m, 3.2, 1.9)
    barrel(m, 3.25, 1.3)
    sack(m, 2.7, 2.6)
    sack(m, 3.05, 2.9, turn=30)


# --- Woodcutter: lean-to, workshop, sawmill. Plot 8 x 7 m -----------------------------------------

def chopping_block(m, x, z):
    with m.at(x, 0, z):
        m.tube((0, 0, 0), (0, 0.5, 0), 0.32, 0.29, 8, "bark", caps="b")
        with m.at(0.02, 0.48, 0, roll=-38):
            m.beam((0, 0.05, 0), (0, 0.85, 0), 0.05, tint=PALE)
            m.box(0.05, -0.02, 0, 0.26, 0.18, 0.05, "iron", skip="", tint=(1.4, 1.4, 1.4))


def sawhorse(m, x, z, turn=0):
    with m.at(x, 0, z, turn=turn):
        for s in (-0.6, 0.6):
            for t in (-1, 1):
                m.beam((s, 0, t * 0.4), (s, 1.0, -t * 0.22), 0.09)
        m.tube((-1.15, 0.86, 0), (1.15, 0.86, 0), 0.17, sides=7, caps="ab")


@building
def woodcutter_1(m):
    with m.at(-0.5, 0, -1.8):
        w, d = 3.2, 2.2
        for x in (-w / 2, w / 2):
            m.tube((x, 0, 0), (x, 2.2, 0), 0.09, sides=6)
            m.tube((x, 0, d), (x, 1.6, d), 0.09, sides=6)
        m.box(0, 0, 0, w, 1.4, 0.1, "wattle", skip="d")
        lean_to(m, w, d, 2.25, 1.65, "bark", 0.35, 0.12)
        log_pile(m, -0.4, 0.9, 1.8, 3, 0.12)
    log_pile(m, 2.4, -0.7, 2.8, 3, 0.19, 90)
    chopping_block(m, -0.3, 1.7)
    for x, z, t in ((0.5, 1.9, 20), (-0.95, 2.2, 70), (0.35, 2.5, -40)):
        with m.at(x, 0, z, turn=t):
            m.tube((-0.22, 0.09, 0), (0.22, 0.09, 0), 0.1, sides=5, caps="ab")


@building
def woodcutter_2(m):
    w, d, h = 3.8, 3.2, 2.1
    with m.at(-1.2, 0, -1.0):
        m.box(0, 0, 0, w + 0.15, 0.3, d + 0.15, "rubble")
        m.box(0, 0.3, 0, w, h, d, "planks")
        gable_wall(m, w, d, h + 0.3, 1.6, "planks", along=UP)
        gable_roof(m, w, d, h + 0.3, 1.6, "shingles", over=0.4, side=0.35)
        for turn, width in around(m, w, d):
            with m.at(0, 0.3, 0):
                frame(m, width, h, [], braces=False, size=0.18, rail=0)
        with m.at(0, 0.3, d / 2):
            door(m, -0.7, 0.95, 1.75, step=False)
            window(m, 0.85, 0.95, 0.6, 0.6)
        with m.at(w / 2, 0, 0, turn=90):  # side roof for the logs
            lean_to(m, 2.8, 1.9, 2.1, 1.6, "shingles", 0.25)
            for x in (-1.3, 1.3):
                m.beam((x, 0, 1.8), (x, 1.65, 1.8), 0.13)
            log_pile(m, 0, 0.85, 2.2, 3, 0.15)
    sawhorse(m, 0.3, 2.0, 8)
    chopping_block(m, -1.9, 1.9)
    log_pile(m, 3.1, 1.2, 2.6, 3, 0.19, 90)


@building
def woodcutter_3(m):
    w, d, h = 6.2, 3.6, 2.7
    with m.at(-0.4, 0, -1.2):
        m.box(0, 0, 0, w + 0.3, 0.25, d + 0.3, "ashlar", top="planks", tint=PALE)
        m.box(-w / 2 + 1.0, 0.25, 0, 2.0, h - 0.25, d, "rubble")
        for x in (-0.85, 1.1, w / 2 - 0.15):
            for z in (-d / 2 + 0.15, d / 2 - 0.15):
                m.box(x, 0.25, z, 0.42, 0.7, 0.42, "ashlar", tint=PALE)
                m.beam((x, 0.95, z), (x, h, z), 0.24, ends=False)
                for s in (-1, 1):
                    if -0.85 < x + s < w / 2:
                        m.beam((x, h - 0.75, z), (x + s * 0.7, h - 0.08, z), 0.13, ends=False)
        for z in (-d / 2 + 0.15, d / 2 - 0.15):
            m.beam((-w / 2 + 2, h - 0.1, z), (w / 2 + 0.1, h - 0.1, z), 0.24)
        gable_wall(m, w, d, h, 1.9, "planks", along=UP)
        gable_roof(m, w, d, h, 1.9, "tiles", over=0.45, side=0.35)
        with m.at(-w / 2 + 1.0, 0.25, d / 2):
            arch(m, 0, 0, 0.95, 1.95, "planks", 0.15, 0.1, bars=True, sides=6)
        # Saw bench with a long log and an upright frame saw
        for x in (0.1, 2.3):
            m.beam((x, 0.65, -0.55), (x, 0.65, 0.55), 0.16)
            for z in (-0.45, 0.45):
                m.beam((x, 0.25, z), (x, 0.65, z), 0.15)
        m.tube((-0.5, 0.95, 0), (2.85, 0.95, 0), 0.24, sides=8, caps="ab")
        for z in (-0.5, 0.5):
            m.beam((1.2, 0.25, z), (1.2, 2.5, z), 0.13)
        m.beam((1.2, 2.2, -0.6), (1.2, 2.2, 0.6), 0.14)
        m.box(1.2, 0.5, 0, 0.16, 1.7, 0.03, "iron", skip="d", tint=(1.5, 1.5, 1.5))
        with m.at(0.9, h - 0.35, d / 2 - 0.02):
            banner(m, 1.1, 0.1, 0.5, 1.0, 0.0)
    log_pile(m, -2.6, 2.2, 2.6, 4, 0.19)
    for k in range(5):  # sawn boards
        m.box(1.6, 0.05 + 0.13 * k, 2.2, 2.4, 0.08, 0.75 - 0.03 * k, "planks", skip="", tint=(1.25, 1.2, 1.1))
    sawhorse(m, 3.45, 0.7, 80)


# --- Blacksmith: open forge, timber smithy, stone smithy. Plot 7 x 7 m ----------------------------

def anvil(m, x, z, turn=0):
    with m.at(x, 0, z, turn=turn):
        m.tube((0, 0, 0), (0, 0.5, 0), 0.24, 0.22, 7, "bark", caps="b")
        m.box(0, 0.5, 0, 0.26, 0.14, 0.18, "iron")
        m.box(0, 0.64, 0, 0.5, 0.13, 0.22, "iron", tint=(1.5, 1.5, 1.5))
        m.tube((0.25, 0.71, 0), (0.48, 0.73, 0), 0.075, 0.01, 6, "iron", tint=(1.5, 1.5, 1.5))


def forge(m, x, z, mat="rubble", stack=2.6, turn=0):
    with m.at(x, 0, z, turn=turn):
        m.box(0, 0, 0, 1.4, 0.8, 1.1, mat)
        m.box(0, 0.8, 0.05, 0.95, 0.06, 0.65, "ember")
        for s in (-1, 1):
            m.box(s * 0.6, 0.8, -0.05, 0.2, 0.65, 0.95, mat)
        m.box(0, 1.45, -0.05, 1.45, 0.65, 1.0, mat, taper=0.3, skip="")
        m.box(0, 2.1, -0.05, 0.75, stack, 0.42, mat, top="dark")


@building
def blacksmith_1(m):
    w, d = 3.4, 2.8
    with m.at(-0.3, 0, -0.6):
        for x in (-w / 2, w / 2):
            for z in (-d / 2, d / 2):
                m.tube((x, 0, z), (x, 2.05, z), 0.1, 0.09, 6)
        for z in (-d / 2, d / 2):
            m.beam((-w / 2 - 0.2, 2.05, z), (w / 2 + 0.2, 2.05, z), 0.14)
        m.box(0, 0, -d / 2, w, 1.3, 0.1, "wattle", skip="d")
        gable_roof(m, w, d, 2.05, 1.15, "thatch", over=0.4, side=0.35, thick=0.2)
        m.box(-0.8, 0, -0.55, 1.2, 0.62, 0.95, "rubble")
        m.box(-0.8, 0.62, -0.55, 0.75, 0.07, 0.55, "ember")
        m.flame(-0.8, 0.66, -0.5, 0.5)
        m.box(-0.8, 0.62, -0.92, 1.0, 0.45, 0.22, "rubble")
        anvil(m, 0.55, 0.3, 20)
    m.tube((1.9, 0, 0.9), (1.9, 0.5, 0.9), 0.3, 0.33, 8, "planks", tint=PALE)
    for k, (x, z) in enumerate(((2.0, -0.6), (2.35, -0.25), (2.3, -0.9))):
        rock(m, x, z, 0.3, mat="ore")
    log_pile(m, -2.7, -0.4, 1.2, 2, 0.11, 90)


@building
def blacksmith_2(m):
    w, d, h = 4.8, 3.6, 2.3
    with m.at(0, 0, -0.8):
        m.box(0, 0, 0, w + 0.2, 0.25, d + 0.2, "rubble", top="cobble")
        m.box(-w / 4 - 0.1, 0.25, 0, w / 2 - 0.2, h, d, "plaster")
        m.box(w / 4, 0.25, -d / 2 + 0.1, w / 2, h, 0.2, "planks", along=UP)
        gable_wall(m, w, d, h + 0.25, 1.8, "planks", along=UP)
        gable_roof(m, w, d, h + 0.25, 1.8, "shingles", over=0.42, side=0.35)
        with m.at(-w / 4 - 0.1, 0.25, d / 2):
            frame(m, w / 2 - 0.2, h, [], rail=0, size=0.17)
            door(m, 0, 0.95, 1.8, step=False)
        with m.at(-w / 2, 0.25, 0, turn=270):
            frame(m, d, h, [0], size=0.17)
        for z in (d / 2 - 0.1, 0):
            m.beam((w / 2 - 0.1, 0.25, z), (w / 2 - 0.1, h + 0.25, z), 0.2, ends=False)
        m.beam((0, h + 0.15, d / 2 - 0.1), (w / 2 + 0.1, h + 0.15, d / 2 - 0.1), 0.2)
        with m.at(1.3, 0.2, -0.95):
            forge(m, 0, 0, stack=3.4)
        with m.at(0, 0.25, 0):
            anvil(m, 1.1, 0.75, 15)
        with m.at(-w / 4 - 0.1, 0.25, d / 2):
            shield(m, 0.78, 1.45, 0.1, 0.24)
    m.box(2.9, 0, 0.3, 0.6, 0.5, 1.4, "planks", tint=PALE)
    m.poly([(2.68, 0.51, 0.92), (3.12, 0.51, 0.92), (3.12, 0.51, -0.32), (2.68, 0.51, -0.32)], "cloth", tint=(0.2, 0.36, 0.42))
    rack(m, -2.0, 1.9, 0, 1.3, 4)
    barrel(m, 2.6, 1.7)
    for x, z in ((0.6, 2.1), (1.0, 2.35), (1.05, 1.95)):
        rock(m, x, z, 0.28, mat="ore")


@building
def blacksmith_3(m):
    w, d, h = 5.6, 4.0, 2.9
    with m.at(0, 0, -0.9):
        m.box(0, 0, 0, w + 0.3, 0.3, d + 0.3, "ashlar", top="cobble", tint=PALE)
        m.box(-w / 2 + 1.25, 0.3, 0, 2.5, h - 0.3, d, "rubble")
        m.box(1.25, 0.3, -d / 2 + 0.2, w / 2 + 0.3, h - 0.3, 0.4, "rubble")
        m.box(w / 2 - 0.2, 0.3, -1.0, 0.4, h - 0.3, 2.0, "rubble")
        for x in (w / 2 - 0.25, 0.1):
            m.box(x, 0.3, d / 2 - 0.25, 0.5, h - 0.9, 0.5, "ashlar", tint=PALE)
        m.box(1.35, h - 0.6, d / 2 - 0.25, w / 2 + 0.1, 0.6, 0.46, "ashlar", skip="", tint=PALE)
        gable_wall(m, w, d, h, 2.0, "rubble")
        gable_roof(m, w, d, h, 2.0, "tiles", over=0.42, side=0.35)
        with m.at(-w / 2 + 1.25, 0.3, d / 2):
            arch(m, 0, 0, 1.0, 1.95, "planks", 0.17, 0.1, bars=True, sides=6)
        with m.at(1.35, 0, d / 2):
            shield(m, 0, h - 0.3, 0.06, 0.26)
        with m.at(-w / 2, 0.3, 0, turn=270):
            arch(m, 0, 0.9, 0.7, 1.1, "dark", 0.14, 0.1, sides=6)
        with m.at(1.3, 0.25, -1.1):
            forge(m, 0, 0, "rubble", 0.6)
        m.box(1.3, h, -1.15, 1.05, 3.3, 0.95, "rubble")
        m.box(1.3, h + 3.3, -1.15, 1.2, 0.18, 1.1, "ashlar", skip="", tint=PALE)
        m.box(1.3, h + 3.48, -1.15, 0.7, 0.3, 0.6, "tiles", top="ember")
        with m.at(0, 0.3, 0):
            anvil(m, 1.2, 0.75, 15)
    with m.at(2.0, 0, 2.1):
        m.box(0, 0, 0, 1.5, 0.55, 0.65, "ashlar", tint=PALE)
        m.poly([(-0.62, 0.56, 0.2), (0.62, 0.56, 0.2), (0.62, 0.56, -0.2), (-0.62, 0.56, -0.2)], "cloth", tint=(0.2, 0.36, 0.42))
    rack(m, -1.6, 1.9, 0, 1.9, 6)
    barrel(m, -2.95, 1.75)
    crate(m, 3.15, 1.2, s=0.55, turn=10)


# --- Barracks and training ground. Plot 12 x 11 m --------------------------------------------------

@building
def barracks_1(m):
    tent(m, -2.6, -2.4, 2.6, 3.2, 2.1, 12)
    tent(m, 1.0, -2.9, 2.6, 3.2, 2.1, -6)
    fire(m, -0.8, 0.8, 0.45)
    log_seat(m, -2.0, 1.1, 1.2, 80)
    dummy(m, 2.9, 1.9, -15)
    dummy(m, 1.4, 2.7, 5)
    rack(m, 3.9, -0.7, -80, 1.6, 4)
    with m.at(0, 0, -5.0):
        palisade(m, -5.0, 5.0, 1.9, 0.13)
    with m.at(-5.0, 0, -2.6, turn=90):
        palisade(m, -2.4, 2.4, 1.9, 0.13)
    flag(m, -4.0, 0, 1.6, 3.8)


@building
def barracks_2(m):
    w, d, h, base = 8.4, 3.8, 2.4, 0.4
    with m.at(0, 0, -3.0):
        m.box(0, 0, 0, w + 0.25, base, d + 0.25, "rubble")
        m.box(0, base, 0, w, h, d, "planks", along=UP)
        gable_wall(m, w, d, base + h, 2.0, "planks", along=UP)
        gable_roof(m, w, d, base + h, 2.0, "shingles", over=0.45, side=0.4)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                frame(m, width, h, [-2.6, -0.95, 0.95, 2.6] if turn in (0, 180) else [0], size=0.19, rail=0.0)
        with m.at(0, base, d / 2):
            door(m, 0, 1.4, 1.95, step=False, double=True)
            for x in (-1.8, 1.8):
                window(m, x, 1.05, 0.6, 0.65, shutters=False)
            for x in (-3.4, 3.4):
                shield(m, x, 1.35, 0.1, 0.4)
        with m.at(0, 0, d / 2 + 0.12):
            steps(m, 1.9, 2, base / 2)
    for s in (-1, 1):
        flag(m, s * 1.5, 0, -0.4, 4.2, 0.9)
        fence(m, [(s * 1.5, 5.0), (s * 5.6, 5.0), (s * 5.6, -1.2)], h=1.0)
    dummy(m, -3.9, 1.6, 20)
    dummy(m, -3.0, 3.4, 10)
    dummy(m, -4.5, 3.6, 35)
    rack(m, 4.6, 0.4, -60, 1.8, 5)
    target(m, 4.3, 3.0, -75)
    barrel(m, 2.6, -0.4)


@building
def barracks_3(m):
    m.box(0, 0, 0, 12, 0.18, 10.8, "ashlar", top="cobble", tint=PALE)
    w, d, h = 8.6, 4.2, 4.5
    with m.at(0, 0.18, -2.9):
        m.box(0, 0, 0, w + 0.3, 0.6, d + 0.3, "ashlar", taper=0.08, tint=PALE)
        m.box(0, 0.6, 0, w, h - 0.6, d, "rubble")
        m.box(0, 2.5, 0, w + 0.14, 0.17, d + 0.14, "ashlar", skip="", tint=PALE)
        m.box(0, h - 0.3, 0, w + 0.1, 0.17, d + 0.1, "cloth", skip="ud", team=True)
        gable_wall(m, w, d, h, 2.0, "rubble")
        gable_roof(m, w, d, h, 2.0, "tiles", over=0.4, side=0.1)
        with m.at(0, 0, d / 2):
            arch(m, 0, 0.05, 1.7, 2.35, "planks", 0.24, 0.14, bars=True)
            for x in (-2.3, 2.3):
                slit(m, x, 1.1, 0.9)
            for x in (-2.4, -0.8, 0.8, 2.4):
                arch(m, x, 2.95, 0.6, 1.05, "dark", 0.13, 0.12, sides=6)
        for s in (-1, 1):  # corner towers
            with m.at(s * (w / 2 + 0.2), 0, d / 2 - 0.5):
                t = 6.2
                m.box(0, 0, 0, 2.5, 0.7, 2.5, "ashlar", taper=0.1, tint=PALE)
                m.box(0, 0.7, 0, 2.25, t - 0.7, 2.25, "rubble")
                quoins(m, 2.25, 2.25, t - 0.7, 0.3, y=0.7)
                for turn, width in around(m, 2.25, 2.25):
                    corbels(m, 2.25, t, 4)
                    slit(m, 0, 1.6, 0.9)
                    if turn == 0:
                        banner(m, 0, 5.4, 0.75, 2.2, 0.14)
                m.box(0, t, 0, 2.8, 0.2, 2.8, "ashlar", skip="", tint=PALE)
                battlements(m, 2.8, 2.8, t + 0.2)
                flag(m, 0, t + 0.2, 0, 2.6, 0.9)
    for s in (-1, 1):
        m.box(s * 5.75, 0.18, 2.2, 0.4, 1.3, 6.2, "rubble", top="ashlar")
        m.box(s * 3.75, 0.18, 5.15, 4.3, 1.3, 0.4, "rubble", top="ashlar")
        m.box(s * 1.45, 0.18, 5.15, 0.6, 1.9, 0.6, "ashlar", tint=PALE)
        m.box(s * 1.45, 2.08, 5.15, 0.72, 0.14, 0.72, "ashlar", skip="", tint=PALE)
    with m.at(0, 0.18, 0):
        dummy(m, -3.9, 1.6, 20)
        dummy(m, -2.7, 3.2, 10)
        dummy(m, -4.4, 3.5, 35)
        rack(m, 4.9, 1.3, -80, 2.0, 6)
        target(m, 4.6, 3.7, -75)


# --- Archery range. Plot 7 x 12 m; targets at the back ----------------------------------------------

@building
def archery_range_1(m):
    target(m, -1.4, -4.4)
    target(m, 1.4, -4.4)
    fence(m, [(-3.0, -5.2), (-3.0, 2.0)], h=0.8, rails=1)
    fence(m, [(3.0, -5.2), (3.0, 2.0)], h=0.8, rails=1)
    m.beam((-1.9, 0.05, 2.0), (1.9, 0.05, 2.0), 0.12)
    tent(m, -1.5, 4.0, 2.0, 2.2, 1.7, 0)
    barrel(m, 1.2, 3.6, r=0.2, h=0.6)
    for k in range(5):
        m.tube((1.15 + 0.03 * k, 0.4, 3.6), (1.0 + 0.1 * k, 1.05, 3.55 + 0.05 * (k % 2)), 0.015, sides=3, mat="timber", tint=PALE)
    flag(m, 2.4, 0, 3.6, 3.2, 0.8)


def shooting_stand(m, mat, stone):
    w, d, h = 6.2, 2.8, 2.6
    with m.at(0, 0, 3.6):
        m.box(0, 0, 0, w + 0.2, 0.25, d + 0.2, "ashlar" if stone else "rubble", top="cobble" if stone else "planks", tint=PALE)
        for x in (-w / 2 + 0.15, -1.05, 1.05, w / 2 - 0.15):
            if stone:
                column(m, x, -d / 2 + 0.2, 0.25, h - 0.25, 0.19, 8)
            else:
                m.beam((x, 0.25, -d / 2 + 0.15), (x, h, -d / 2 + 0.15), 0.19, ends=False)
                for s in (-1, 1):
                    if abs(x + s * 0.6) < w / 2:
                        m.beam((x, h - 0.7, -d / 2 + 0.15), (x + s * 0.6, h - 0.08, -d / 2 + 0.15), 0.11, ends=False)
        m.beam((-w / 2, h - 0.08, -d / 2 + 0.18), (w / 2, h - 0.08, -d / 2 + 0.18), 0.22)
        if stone:
            m.box(0, 0.25, d / 2 - 0.2, w, h - 0.25, 0.4, "rubble")
            for s in (-1, 1):
                m.box(s * (w / 2 - 0.2), 0.25, 0.35, 0.4, h - 0.25, d - 0.7, "rubble")
        else:
            m.box(0, 0.25, d / 2 - 0.05, w, h - 0.25, 0.1, "planks", along=UP)
        with m.at(0, 0, d / 2):
            if stone:
                arch(m, 0, 0.25, 1.1, 2.0, "planks", 0.17, 0.1, bars=True, sides=6)
                for x in (-2.0, 2.0):
                    banner(m, x, 2.3, 0.6, 1.4, 0.12)
            else:
                door(m, 0, 1.0, 1.9, 0.25, step=False)
                shield(m, -1.8, 1.5, 0.1, 0.36)
                shield(m, 1.8, 1.5, 0.1, 0.36)
        gable_wall(m, w, d, h, 1.3, "rubble" if stone else "planks", along=None if stone else UP)
        gable_roof(m, w, d, h, 1.3, mat, over=0.35, side=0.3)
        for x in (-2, 0, 2):
            m.box(x, 0.25, -0.75, 1.5, 0.75, 0.12, "planks", top="timber")


@building
def archery_range_2(m):
    shooting_stand(m, "shingles", False)
    for x in (-2.1, 0, 2.1):
        target(m, x, -4.3)
    for s in (-1, 1):
        fence(m, [(s * 3.3, -5.4), (s * 3.3, 2.0)], h=0.9)
    for x in np.linspace(-2.6, 2.6, 5):
        bale(m, x, -5.3, 0, 0, 1.04)
        bale(m, x, -5.3, 0.46, 0, 1.04)


@building
def archery_range_3(m):
    shooting_stand(m, "tiles", True)
    for x in (-2.1, 0, 2.1):
        target(m, x, -4.0, r=0.62)
    m.box(0, 0, -5.4, 7.4, 2.3, 0.5, "rubble", top="ashlar")
    battlements(m, 7.4, 0.5, 2.3, sides="f")
    for s in (-1, 1):
        m.box(s * 3.5, 0, -1.6, 0.4, 0.95, 7.4, "rubble", top="ashlar")
        m.box(s * 3.5, 0, -5.3, 0.9, 3.3, 0.9, "ashlar", tint=PALE)
        m.tube((s * 3.5, 3.3, -5.3), (s * 3.5, 4.1, -5.3), 0.66, 0, 4, "tiles", around=True, turn=0.5)
        with m.at(s * 1.05, 0, -5.15):
            banner(m, 0, 2.2, 0.55, 1.3, 0.06)


# --- Stable. Plot 9 x 8 m --------------------------------------------------------------------------

def trough(m, x, z, turn=0, hay=True):
    with m.at(x, 0, z, turn=turn):
        m.box(0, 0.25, 0, 1.6, 0.35, 0.5, "planks", skip="", tint=PALE)
        for s in (-1, 1):
            m.beam((s * 0.65, 0, -0.2), (s * 0.65, 0.3, -0.2), 0.09)
            m.beam((s * 0.65, 0, 0.2), (s * 0.65, 0.3, 0.2), 0.09)
        m.box(0, 0.58, 0, 1.45, 0.1, 0.38, "hay" if hay else "cloth", tint=WHITE if hay else (0.2, 0.36, 0.42))


@building
def stable_1(m):
    w, d = 4.6, 2.4
    with m.at(0, 0, -2.0):
        for x in (-w / 2, 0, w / 2):
            m.tube((x, 0, -d / 2), (x, 2.6, -d / 2), 0.1, sides=6)
            m.tube((x, 0, d / 2), (x, 2.2, d / 2), 0.1, sides=6)
            m.beam((x, 0.75, -d / 2), (x, 0.75, d / 2), 0.08)
            m.beam((x, 1.2, -d / 2), (x, 1.2, d / 2), 0.08)
        m.box(0, 0, -d / 2, w, 1.6, 0.1, "wattle", skip="d")
        with m.at(0, 0, -d / 2):
            lean_to(m, w, d, 2.65, 2.2, "thatch", 0.35, 0.2)
        trough(m, -1.15, -0.7)
        trough(m, 1.15, -0.7)
    fence(m, [(1.3, 3.0), (3.9, 3.0), (3.9, -3.2), (2.6, -3.2)], h=1.05)
    fence(m, [(-2.6, -3.2), (-3.9, -3.2), (-3.9, 3.0), (-1.2, 3.0)], h=1.05)
    haystack(m, -2.8, 1.2, 0.7, 1.3)


def stall_front(m, w, h, count, stone):
    for k in range(count):
        x = -w / 2 + (k + 0.5) * w / count
        s = w / count
        if stone:
            arch(m, x, 0, s * 0.62, h * 0.86, "dark", 0.19, 0.11, sides=6)
        else:
            m.poly([(x - s * 0.36, 0, 0.03), (x + s * 0.36, 0, 0.03), (x + s * 0.36, h * 0.86, 0.03), (x - s * 0.36, h * 0.86, 0.03)], "dark")
        m.box(x, 0.05, 0.06, s * (0.6 if stone else 0.7), 1.1, 0.08, "planks", skip="bd", along=UP, tint=PALE)
        m.beam((x - s * 0.33, 0.2, 0.15), (x + s * 0.33, 1.0, 0.15), 0.05, 0.11, ends=False)


@building
def stable_2(m):
    w, d, h = 7.0, 3.4, 2.4
    with m.at(0, 0, -2.0):
        m.box(0, 0, 0, w, h, d, "planks", along=UP)
        m.box(0, 0, 0, w + 0.1, 0.35, d + 0.1, "rubble", skip="f")
        gable_wall(m, w, d, h, 1.9, "planks", along=UP)
        gable_roof(m, w, d, h, 1.9, "thatch", over=0.6, side=0.4, thick=0.24)
        for turn, width in around(m, w, d):
            frame(m, width, h, [-w / 6, w / 6] if turn in (0, 180) else [0], braces=False, size=0.2, rail=0, sill=turn != 0)
            if turn == 0:
                stall_front(m, w, h, 3, False)
            elif turn != 180:
                m.box(0, h + 0.4, 0, 0.8, 0.8, 0.06, "dark", skip="bd")
    trough(m, -3.6, 1.0, 90)
    trough(m, 3.4, 1.4, 90, False)
    bale(m, 1.9, 0.6)
    bale(m, 2.0, 0.6, 0.46, 10)
    fence(m, [(1.3, 3.5), (4.3, 3.5), (4.3, -0.3)], h=1.1)
    fence(m, [(-4.3, -0.3), (-4.3, 3.5), (-1.3, 3.5)], h=1.1)


@building
def stable_3(m):
    w, d, h = 7.6, 3.6, 2.7
    with m.at(0, 0, -2.1):
        m.box(0, 0, 0, w, h, d, "rubble")
        quoins(m, w, d, h)
        m.box(0, h, 0, w + 0.1, 1.1, d + 0.1, "plaster", skip="", tint=CREAM)
        for turn, width in around(m, w + 0.1, d + 0.1):
            with m.at(0, h, 0):
                frame(m, width, 1.1, [-w / 4, 0, w / 4] if turn in (0, 180) else [0], size=0.15, rail=0)
        with m.at(0, 0, d / 2):
            stall_front(m, w, h, 4, True)
        gable_wall(m, w + 0.1, d + 0.1, h + 1.1, 1.9, "plaster", CREAM)
        gable_roof(m, w + 0.1, d + 0.1, h + 1.1, 1.9, "tiles", over=0.42, side=0.35)
        with m.at(0, h + 1.1, d / 2 + 0.1):  # loft dormer
            m.box(0, 0, -0.55, 1.3, 1.0, 1.2, "planks", along=UP)
            m.box(0, 0.12, 0.05, 0.85, 0.8, 0.04, "dark", skip="bd")
            with m.at(0, 0, -0.75, turn=90):
                gable_roof(m, 1.6, 1.3, 1.0, 0.6, "tiles", over=0.22, side=0.12, thick=0.09)
                m.poly([(-0.8, 1.0, -0.65), (-0.8, 1.0, 0.65), (-0.8, 1.6, 0)], "planks", UP)
            m.beam((0, 1.15, 0), (0, 1.15, 0.8), 0.12)
        for x in (-1.9, 1.9):
            with m.at(x, 0, d / 2 + 0.05):
                banner(m, 0, 2.62, 0.4, 1.3, 0.1)
    for s in (-1, 1):
        m.box(s * 4.35, 0, 1.6, 0.35, 1.0, 4.4, "rubble", top="ashlar")
        m.box(s * 2.9, 0, 3.75, 2.7, 1.0, 0.35, "rubble", top="ashlar")
        m.box(s * 1.45, 0, 3.75, 0.5, 1.5, 0.5, "ashlar", tint=PALE)
    trough(m, -3.6, 1.6, 90)
    with m.at(2.9, 0, 2.6):
        m.box(0, 0, 0, 1.6, 0.55, 0.7, "ashlar", tint=PALE)
        m.poly([(-0.66, 0.56, 0.22), (0.66, 0.56, 0.22), (0.66, 0.56, -0.22), (-0.66, 0.56, -0.22)], "cloth", tint=(0.2, 0.36, 0.42))
    bale(m, 3.5, 0.5, 0, 80)


# --- Temple: shrine, chapel, columned temple. Plot 9 x 12 m ------------------------------------------

@building
def temple_1(m):
    for k in range(9):
        a = math.pi * (0.5 + (k - 4) * 0.205) + math.pi
        x, z, tall = math.cos(a) * 2.9, math.sin(a) * 2.9 - 0.2, 1.1 + 0.9 * (1 - abs(k - 4) / 4)
        with m.at(x, 0, z, turn=-math.degrees(a) + 90, tilt=m.vary(-5, 5), roll=m.vary(-4, 4)):
            m.box(0, -0.1, 0, 0.72, tall + 0.1, 0.42, "rock", taper=0.09)
    with m.at(0, 0, -1.0):
        m.tube((0, 0, 0), (0, 0.22, 0), 1.35, 1.25, 10, "rubble", around=True, caps="b")
        for x in (-0.8, 0.8):
            for z in (-0.6, 0.6):
                m.tube((x, 0.2, z), (x, 2.1, z), 0.09, 0.08, 6)
        hip_roof(m, 1.6, 1.2, 2.1, 1.1, "thatch", over=0.35, thick=0.18)
        m.box(0, 0.22, 0, 0.55, 1.05, 0.4, "rock", taper=0.06)
        m.tube((0, 1.27, 0), (0, 1.62, 0), 0.2, 0.0, 6, "gold")
    m.box(0, 0, 0.9, 1.3, 0.62, 0.7, "rubble")
    m.box(0, 0.62, 0.9, 1.5, 0.13, 0.85, "ashlar", skip="", tint=PALE)
    m.box(0, 0.755, 0.9, 0.42, 0.02, 0.87, "cloth", skip="d", team=True)
    m.tube((0, 0.77, 0.9), (0, 0.9, 0.9), 0.12, 0.2, 8, "gold")
    m.tube((0, 0.88, 0.9), (0, 1.12, 0.9), 0.14, 0, 5, "ember")
    for s in (-1, 1):
        m.beam((s * 1.7, 0, 1.9), (s * 1.7, 2.3, 1.9), 0.11)
        m.beam((s * 1.7, 2.25, 1.9), (s * 1.7, 2.25, 2.5), 0.07)
        with m.at(s * 1.7, 0, 2.2, turn=90):
            banner(m, 0, 2.2, 0.45, 1.3, 0.0, pole=False)


@building
def temple_2(m):
    w, d, h, base = 4.6, 7.0, 3.0, 0.5
    with m.at(0, 0, -0.9):
        m.box(0, 0, 0, w + 0.3, base, d + 0.3, "rubble", top="ashlar")
        m.box(0, base, 0, w, h, d, "plaster", tint=CREAM)
        with m.at(0, 0, 0, turn=90):
            gable_wall(m, d, w, base + h, 3.1, "plaster", CREAM)
            gable_roof(m, d, w, base + h, 3.1, "shingles", over=0.4, side=0.35, thick=0.14)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                if turn in (90, 270):
                    frame(m, width, h, [-1.75, 0, 1.75], braces=False, rail=0, size=0.2)
                    for x in (-2.6, -0.87, 0.87, 2.6):
                        arch(m, x, 0.9, 0.6, 1.5, "dark", 0.1, 0.09, "timber", WHITE, sides=6)
                else:
                    frame(m, width, h, [], braces=False, rail=0, size=0.2)
                    m.beam((0, h, 0.03), (0, h + 2.9, 0.03), 0.16, 0.1, ends=False)
                    for s in (-1, 1):
                        m.beam((s * 1.5, h, 0.03), (0, h + 1.6, 0.03), 0.1, 0.16, ends=False)
                if turn == 0:
                    arch(m, 0, 0, 1.3, 2.3, "planks", 0.16, 0.12, "timber", WHITE, bars=True)
                    for x in (-1.55, 1.55):
                        banner(m, x, 2.6, 0.5, 1.6)
        with m.at(0, 0, d / 2 + 0.15):
            steps(m, 2.0, 3, base / 3)
        with m.at(0, base + h + 1.9, d / 2 - 1.0):  # belfry
            m.box(0, 0, 0, 1.5, 1.6, 1.5, "shingles")
            for a in (-1, 1):
                for b in (-1, 1):
                    m.beam((a * 0.66, 1.5, b * 0.66), (a * 0.66, 2.7, b * 0.66), 0.15, ends=False)
            m.tube((0, 1.85, 0), (0, 2.35, 0), 0.36, 0.16, 8, "gold")
            hip_roof(m, 1.5, 1.5, 2.7, 2.4, "shingles", over=0.25)
            m.tube((0, 5.1, 0), (0, 5.6, 0), 0.1, 0, 6, "gold")
    m.box(-2.6, 0, 3.9, 0.5, 1.0, 0.35, "rock", taper=0.06)
    bench(m, 2.7, 3.6, 1.3, 90)


@building
def temple_3(m):
    W, D = 7.6, 11.0
    for k in range(3):
        m.box(0, 0.26 * k, 0, W + 0.9 - 0.6 * k, 0.26, D + 0.9 - 0.6 * k, "ashlar", tint=PALE)
    base, h = 0.78, 3.9
    m.box(0, base, -0.7, W - 2.6, h, D - 4.0, "ashlar", tint=CREAM)
    for x in np.linspace(-W / 2 + 0.55, W / 2 - 0.55, 4):
        for z in (D / 2 - 0.55, -D / 2 + 0.55):
            column(m, x, z, base, h, 0.33, 9)
    for z in np.linspace(-D / 2 + 0.55, D / 2 - 0.55, 6)[1:-1]:
        for s in (-1, 1):
            column(m, s * (W / 2 - 0.55), z, base, h, 0.33, 9)
    top = base + h
    m.box(0, top, 0, W, 0.38, D, "ashlar", skip="", tint=PALE)
    m.box(0, top + 0.38, 0, W - 0.06, 0.42, D - 0.06, "cloth", skip="ud", team=True)
    for turn, width in around(m, W - 0.06, D - 0.06):  # pale panels between the painted ones
        count = 9 if turn in (0, 180) else 13
        for k in range(count):
            m.box(-width / 2 + (k + 0.5) * width / count, top + 0.38, 0, width / count * 0.42, 0.42, 0.06, "ashlar", skip="bud", tint=PALE)
        if turn == 0:
            for k in range(1, count):
                m.disc((-width / 2 + k * width / count, top + 0.59, 0.03), (0, 0, 1), 0.12, 7, "gold")
    m.box(0, top + 0.8, 0, W + 0.35, 0.16, D + 0.35, "ashlar", skip="", tint=PALE)
    y, rise = top + 0.96, 1.75
    with m.at(0, 0, 0, turn=90):
        gable_wall(m, D - 0.5, W, y, rise, "cloth")
        gable_roof(m, D, W, y, rise, "tiles", over=0.25, side=0.15, boards=False)
    for turn in (0, 180):
        with m.at(0, 0, 0, turn=turn), m.at(0, y, D / 2 - 0.25):
            m.poly([(-W / 2 + 0.75, 0.12, 0.01), (W / 2 - 0.75, 0.12, 0.01), (0, rise - 0.2, 0.01)], "cloth", team=True)
            m.tube((0, 0.62, 0.0), (0, 0.62, 0.08), 0.42, sides=12, mat="gold", caps="b")
            for k in range(8):
                a = k * math.pi / 4
                m.beam((math.cos(a) * 0.45, 0.62 + math.sin(a) * 0.45, 0.03), (math.cos(a) * 0.64, 0.62 + math.sin(a) * 0.64, 0.03), 0.05, mat="gold")
            for s in (-1, 1):
                m.beam((s * (W / 2 + 0.1), 0.06, 0.35), (0, rise + 0.1, 0.35), 0.2, 0.2, "ashlar", PALE)
            m.tube((0, rise + 0.1, 0.35), (0, rise + 0.9, 0.35), 0.22, 0, 6, "gold")
    with m.at(0, base, -0.7 + (D - 4.0) / 2):
        door(m, 0, 1.7, 2.9, step=False, trim="ashlar", double=True)
        for x in (-1.75, 1.75):
            banner(m, x, 3.3, 0.6, 2.0)
    with m.at(0, 0, D / 2 + 0.45):
        for s in (-1, 1):
            m.tube((s * 2.6, 0, 0.7), (s * 2.6, 0.9, 0.7), 0.16, 0.1, 8, "ashlar", tint=PALE)
            m.tube((s * 2.6, 0.9, 0.7), (s * 2.6, 1.15, 0.7), 0.14, 0.36, 8, "gold")
            m.tube((s * 2.6, 1.1, 0.7), (s * 2.6, 1.2, 0.7), 0.3, 0.1, 6, "ember", caps="b")
            m.flame(s * 2.6, 1.13, 0.7, 0.75)


# --- School, where scholars study. Plot 8 x 8 m -------------------------------------------------------

@building
def school_1(m):
    w, d = 3.8, 3.0
    with m.at(0, 0, -0.8):
        for x in (-w / 2, w / 2):
            for z in (-d / 2, d / 2):
                m.tube((x, 0, z), (x, 2.0, z), 0.1, 0.09, 6)
        m.box(0, 0, -d / 2, w, 1.5, 0.1, "wattle", skip="d")
        hip_roof(m, w, d, 2.0, 1.5, "thatch", over=0.4, thick=0.22)
        m.box(0, 0.7, -d / 2 + 0.12, 1.5, 0.75, 0.05, "planks", skip="b")
        m.box(0, 0, -0.55, 1.1, 0.7, 0.5, "timber", top="planks")
        m.tube((-0.2, 0.74, -0.55), (0.2, 0.74, -0.55), 0.05, sides=6, mat="cloth", caps="ab", tint=(0.9, 0.82, 0.64))
    log_seat(m, -1.0, 1.6, 1.4, 10)
    log_seat(m, 1.0, 1.6, 1.4, -10)
    log_seat(m, 0, 2.5, 1.6)
    flag(m, 2.6, 0, 1.4, 3.0, 0.75)


def reading_desk(m, x, z, turn=0):
    with m.at(x, 0, z, turn=turn):
        m.box(0, 0, 0, 0.7, 0.75, 0.4, "timber")
        with m.at(0, 0.78, 0, tilt=18):
            m.box(0, 0, 0, 0.9, 0.05, 0.6, "planks", skip="")
            m.box(0, 0.05, 0, 0.55, 0.05, 0.38, "cloth", tint=(0.93, 0.86, 0.7))


@building
def school_2(m):
    w, d, h, base = 5.4, 3.8, 2.6, 0.4
    with m.at(0, 0, -0.8):
        m.box(0, 0, 0, w + 0.2, base, d + 0.2, "rubble")
        m.box(0, base, 0, w, h, d, "plaster", tint=CREAM)
        hip_roof(m, w, d, base + h, 2.0, "shingles", over=0.5)
        for turn, width in around(m, w, d):
            with m.at(0, base, 0):
                frame(m, width, h, [-0.8, 0.8] if turn in (0, 180) else [0], size=0.16, rail=0.36)
                for x in ((-1.72, 1.72) if turn in (0, 180) else (-0.95, 0.95)):
                    window(m, x, 1.12, 0.75, 1.0, shutters=False)
                if turn == 0:
                    door(m, 0, 1.05, 2.0, step=False)
        with m.at(0, 0, d / 2 + 0.1):
            steps(m, 1.4, 2, base / 2, 0.28)
        with m.at(0, base + h + 1.9, 0):
            m.tube((0, 0, 0), (0, 0.9, 0), 0.42, 0.42, 8, "planks")
            m.tube((0, 0.9, 0), (0, 1.7, 0), 0.62, 0, 8, "shingles", around=True)
            m.tube((0, 1.7, 0), (0, 2.0, 0), 0.07, 0, 5, "gold")
    bench(m, -1.7, 2.2, 1.5)
    reading_desk(m, 2.0, 2.4, -20)
    flag(m, 3.2, 0, 1.6, 3.6, 0.8)


@building
def school_3(m):
    m.box(0, 0, 0, 8.0, 0.25, 7.8, "ashlar", top="cobble", tint=PALE)
    w, d, h = 6.6, 4.0, 3.3
    with m.at(0, 0.25, -1.6):
        m.box(0, 0, 0, w, h, d, "ashlar", tint=CREAM)
        m.box(0, h - 0.4, 0, w + 0.08, 0.2, d + 0.08, "cloth", skip="ud", team=True)
        m.box(0, h - 0.2, 0, w + 0.2, 0.18, d + 0.2, "ashlar", skip="", tint=PALE)
        hip_roof(m, w, d, h, 1.5, "tiles", over=0.4)
        for turn, width in around(m, w, d):
            if turn != 0:
                for x in ((-2.2, -0.75, 0.75, 2.2) if turn == 180 else (-1.0, 1.0)):
                    arch(m, x, 0.9, 0.7, 1.6, "dark", 0.14, 0.1, sides=6)
        # Drum and dome where the scholars watch the stars
        with m.at(0, h + 0.7, 0):
            m.tube((0, 0, 0), (0, 1.75, 0), 1.45, 1.45, 14, "plaster", around=True, tint=CREAM)
            m.tube((0, 1.6, 0), (0, 1.78, 0), 1.55, 1.55, 14, "cloth", team=True)
            for k in range(7):
                with m.at(0, 0.55, 0, turn=k * 360 / 7), m.at(0, 0, 1.42):
                    arch(m, 0, 0, 0.42, 0.9, "dark", 0.09, 0.08, sides=6)
            rows = [(1.55, 1.78), (1.42, 2.3), (1.12, 2.78), (0.65, 3.12), (0.12, 3.25)]
            for (r0, y0), (r1, y1) in zip(rows, rows[1:]):
                m.tube((0, y0, 0), (0, y1, 0), r0, r1, 14, "tiles", around=True)
            m.tube((0, 3.2, 0), (0, 3.45, 0), 0.16, 0.1, 6, "ashlar")
            m.tube((0, 3.45, 0), (0, 4.0, 0), 0.12, 0, 6, "gold")
        with m.at(0, 0, d / 2):  # colonnade
            for x in np.linspace(-w / 2 + 0.3, w / 2 - 0.3, 6):
                column(m, x, 1.4, 0, 2.5, 0.19, 8)
            m.box(0, 2.5, 1.4, w, 0.24, 0.5, "ashlar", skip="", tint=PALE)
            with m.at(0, 0, 0):
                lean_to(m, w - 0.1, 1.5, 3.05, 2.74, "tiles", 0.25, 0.08)
            arch(m, 0, 0, 1.2, 2.2, "planks", 0.17, 0.1, bars=True)
            for x in (-2.0, 2.0):
                arch(m, x, 0.8, 0.8, 1.35, "dark", 0.13, 0.1, sides=6)
    with m.at(0, 0.25, 0):
        bench(m, -2.6, 2.7, 1.5)
        reading_desk(m, 2.3, 2.7, -20)
        with m.at(0, 0, 3.0):  # sundial
            m.tube((0, 0, 0), (0, 0.8, 0), 0.2, 0.16, 8, "ashlar", tint=PALE)
            m.tube((0, 0.8, 0), (0, 0.88, 0), 0.36, 0.36, 10, "ashlar", caps="b", tint=PALE)
            m.beam((0, 0.88, -0.12), (0, 1.2, 0.14), 0.04, mat="gold")


# --- Watchtower. Plot 4 x 4 m ----------------------------------------------------------------------

@building
def watchtower_1(m):
    s, y = 1.0, 3.6
    for a in (-1, 1):
        for b in (-1, 1):
            m.tube((a * (s + 0.3), 0, b * (s + 0.3)), (a * s * 0.86, y + 2.0, b * s * 0.86), 0.12, 0.09, 6)
    for low, high, q0, q1 in ((0.4, 1.8, 1.24, 1.12), (2.0, 3.4, 1.1, 1.0)):
        for turn in (0, 90, 180, 270):
            with m.at(turn=turn):
                m.beam((-q0, low, q0), (q1, high, q1), 0.09)
                m.beam((q0, low, q0 + 0.03), (-q1, high, q1 + 0.03), 0.09)
    m.box(0, y, 0, 2.6, 0.14, 2.6, "planks", skip="")
    for turn in (0, 90, 180, 270):
        with m.at(turn=turn):
            m.box(0, y + 0.14, 1.22, 2.5, 0.85, 0.07, "wattle", skip="d")
    hip_roof(m, 2.1, 2.1, y + 2.0, 1.0, "thatch", over=0.4, thick=0.18)
    ladder(m, (0.3, 0, 2.25), (0.3, y + 0.3, 1.35), 0.5)
    flag(m, 0, y + 3.0, 0, 1.2, 0.75)


@building
def watchtower_2(m):
    s, base, y = 2.5, 1.6, 5.0
    m.box(0, 0, 0, s + 0.5, base, s + 0.5, "rubble", taper=0.12, top="ashlar")
    m.box(0, base, 0, s, y - base, s, "planks", along=UP)
    for turn, width in around(m, s, s):
        with m.at(0, base, 0):
            frame(m, width, y - base, [], rail=0.5, size=0.2)
        slit(m, 0, base + 2.1, 0.7)
        if turn == 0:
            m.beam((0, base - 0.02, 0), (0, base - 0.02, 0.9), 0.9, 0.1, "planks")
            door(m, 0, 0.9, 1.7, base, step=False)
            shield(m, 0, y - 0.45, 0.1, 0.32)
    for x in (-1.4, -0.5, 0.5, 1.4):
        m.beam((x, y + 0.02, -1.8), (x, y + 0.02, 1.8), 0.16)
    S = s + 1.0
    m.box(0, y + 0.08, 0, S, 0.12, S, "planks", skip="")
    for turn, width in around(m, S, S):
        m.box(0, y + 0.2, -0.05, S, 0.95, 0.1, "planks", skip="d", along=UP)
        for x in (-S / 2 + 0.1, S / 2 - 0.1):
            m.beam((x, y + 0.2, -0.1), (x, y + 2.2, -0.1), 0.16, ends=False)
    hip_roof(m, S, S, y + 2.15, 1.9, "shingles", over=0.35)
    ladder(m, (0.0, 0, 2.6), (0.0, base + 0.1, 1.95), 0.6)
    flag(m, 0, y + 4.1, 0, 1.4, 0.85)


@building
def watchtower_3(m):
    r, y = 1.75, 7.4
    m.tube((0, 0, 0), (0, 1.1, 0), r + 0.35, r + 0.08, 14, "ashlar", around=True, tint=PALE)
    m.tube((0, 1.1, 0), (0, y, 0), r + 0.02, r - 0.08, 14, "rubble", around=True)
    for q in (3.9, 6.3):
        m.tube((0, q, 0), (0, q + 0.17, 0), r + 0.07, r + 0.07, 14, "ashlar", around=True, tint=PALE)
    for turn in range(0, 360, 90):
        with m.at(turn=turn), m.at(0, 0, r - 0.05):
            slit(m, 0, 2.3 if turn else 4.4, 0.95)
            if turn == 180:
                banner(m, 0, 6.15, 0.75, 1.9, 0.12)
            elif turn:
                slit(m, 0, 4.7, 0.95)
    with m.at(0, 0, r + 0.02):
        arch(m, 0, 0, 1.0, 2.0, "planks", 0.2, 0.2, bars=True, sides=6)
        shield(m, 0, 2.95, 0.05, 0.42)
    m.tube((0, y - 0.45, 0), (0, y, 0), r - 0.05, r + 0.45, 14, "ashlar", around=True, tint=PALE)
    m.tube((0, y, 0), (0, y + 0.5, 0), r + 0.45, r + 0.45, 14, "ashlar", around=True, caps="b")
    for k in range(12):
        with m.at(turn=k * 30 + 15), m.at(0, y + 0.5, r + 0.3):
            m.box(0, 0, 0, 0.62, 0.65, 0.3, "ashlar")
    m.tube((0, y + 0.5, 0), (0, y + 2.1, 0), r - 0.35, r - 0.35, 12, "plaster", around=True, tint=CREAM)
    for k in range(6):
        with m.at(0, y + 0.95, 0, turn=k * 60), m.at(0, 0, r - 0.4):
            arch(m, 0, 0, 0.45, 0.85, "dark", 0.09, 0.08, sides=6)
    cone_roof(m, r - 0.35, y + 2.1, 2.6, "tiles", 14, 0.45)
    flag(m, 0, y + 4.7, 0, 1.5, 0.95)


# --- Bolt tower: a low, thick tower that carries a great bow. Plot 5 x 5 m ----------------------------

def great_bow(m, size=1.0):
    """A bolt shooter that looks to the front. The bolt lies on its rail."""
    k = size
    m.tube((0, 0, 0), (0, 0.85 * k, 0), 0.2 * k, 0.16 * k, 8, "timber", around=True)
    for turn in (45, 135, 225, 315):
        with m.at(turn=turn):
            m.beam((0, 0.06 * k, 0.75 * k), (0, 0.6 * k, 0.1 * k), 0.12 * k)
    m.beam((0, 0.95 * k, -1.3 * k), (0, 1.1 * k, 1.35 * k), 0.24 * k, 0.2 * k, "timber")
    for s in (-1, 1):
        m.box(s * 0.36 * k, 0.75 * k, 0.75 * k, 0.24 * k, 0.75 * k, 0.24 * k, "iron", skip="")
        m.beam((s * 0.4 * k, 1.13 * k, 0.8 * k), (s * 1.45 * k, 1.13 * k, 0.35 * k), 0.13 * k, 0.16 * k, "timber")
        m.tube((s * 1.42 * k, 1.13 * k, 0.36 * k), (0, 1.13 * k, -0.75 * k), 0.025 * k, sides=4)
        m.tube((s * 0.12 * k, 0.95 * k, -1.2 * k), (s * 0.45 * k, 0.95 * k, -1.2 * k), 0.05 * k, sides=5)
    m.tube((0, 1.17 * k, -0.75 * k), (0, 1.27 * k, 1.7 * k), 0.05 * k, sides=5)
    m.tube((0, 1.27 * k, 1.7 * k), (0, 1.29 * k, 2.05 * k), 0.12 * k, 0.01, 5, "iron")


@building
def bolt_tower_1(m):
    s, y = 3.7, 4.6
    m.box(0, 0, 0, s + 0.5, 1.0, s + 0.5, "ashlar", taper=0.12, tint=PALE)
    m.box(0, 1.0, 0, s, y - 1.0, s, "rubble")
    quoins(m, s, s, y - 1.0, y=1.0)
    for turn, width in around(m, s, s):
        corbels(m, s, y, 6)
        if turn:
            slit(m, 0, 2.2, 0.95)
        else:
            m.box(0, 0, 0.12, 1.5, 2.4, 0.34, "ashlar", tint=PALE)
            with m.at(0, 0, 0.29):
                arch(m, 0, 0, 1.0, 2.0, "planks", 0.18, 0.12, bars=True, sides=6)
            shield(m, 0, 3.4, 0.08, 0.5)
    m.box(0, y, 0, s + 0.6, 0.2, s + 0.6, "ashlar", skip="", top="planks", tint=PALE)
    for turn, width in around(m, s + 0.6, s + 0.6):
        m.box(0, y + 0.2, -0.12, s + 0.6, 0.4, 0.24, "ashlar", skip="d")
        for side in (-1, 1):
            m.box(side * 1.85, y + 0.6, -0.12, 0.5, 0.4, 0.24, "ashlar", skip="d")
    with m.at(0, y + 0.2, 0):
        great_bow(m, 1.25)
    flag(m, -1.85, y + 0.6, -1.85, 2.4, 0.9)


# --- Stone thrower tower: as the bolt tower, with an engine for stones on it. Plot 5 x 5 m --------------

@building
def stone_tower_1(m):
    s, y = 3.9, 3.9
    m.box(0, 0, 0, s + 0.6, 1.1, s + 0.6, "ashlar", taper=0.12, tint=PALE)
    m.box(0, 1.1, 0, s, y - 1.1, s, "ashlar")
    quoins(m, s, s, y - 1.1, y=1.1)
    for turn, width in around(m, s, s):
        corbels(m, s, y, 6)
        if turn:
            slit(m, 0, 2.0, 0.95)
        else:
            m.box(0, 0, 0.12, 1.5, 2.4, 0.34, "rubble")
            with m.at(0, 0, 0.29):
                arch(m, 0, 0, 1.0, 2.0, "planks", 0.18, 0.12, bars=True, sides=6)
    m.box(0, y, 0, s + 0.8, 0.2, s + 0.8, "ashlar", skip="", top="planks", tint=PALE)
    for turn, width in around(m, s + 0.8, s + 0.8):
        m.box(0, y + 0.2, -0.12, s + 0.8, 0.35, 0.24, "ashlar", skip="d")
        for side in (-1, 1):
            m.box(side * 1.95, y + 0.55, -0.12, 0.55, 0.4, 0.24, "ashlar", skip="d")
    with m.at(0, y + 0.2, 0):
        stone_engine(m)
    for x, z in ((-1.6, -1.2), (-1.25, -1.6), (-1.7, -1.65)):
        m.tube((x, y + 0.2, z), (x, y + 0.55, z), 0.2, 0.13, 7, "rubble")
    flag(m, 1.95, y + 0.55, -1.95, 2.4, 0.9)


def stone_engine(m):
    """An arm with a sling between two trestles, thrown by a heavy box. It looks to the front."""
    for s in (-1, 1):
        m.beam((s * 0.7, 0.1, -1.4), (s * 0.7, 0.1, 1.4), 0.2)
        for z in (-0.95, 0.95):
            m.beam((s * 0.7, 0.15, z), (s * 0.55, 2.0, 0.1), 0.15)
    for z in (-1.3, 1.3):
        m.beam((-0.8, 0.12, z), (0.8, 0.12, z), 0.16)
    m.tube((-0.75, 2.0, 0.1), (0.75, 2.0, 0.1), 0.09, sides=6)
    m.beam((0, 2.35, 0.75), (0, 0.75, -2.0), 0.18, 0.2, "timber")
    m.box(0, 1.35, 0.85, 0.85, 0.85, 0.65, "planks", skip="")
    for y in (1.45, 1.95):
        m.box(0, y, 0.85, 0.89, 0.09, 0.69, "iron", skip="")
    m.tube((0, 0.62, -1.95), (0, 0.9, -1.95), 0.17, 0.1, 7, "rubble")


# --- Market: stalls around a square, then with a hall behind it. Plot 12 x 10.5 m --------------------------

FRUIT = [(0.85, 0.2, 0.12), (0.9, 0.6, 0.14), (0.45, 0.6, 0.2), (0.55, 0.18, 0.3), (0.93, 0.8, 0.35)]


def basket(m, x, z, y=0, r=0.24, tint=None):
    """Full of something round."""
    with m.at(x, y, z):
        m.tube((0, 0, 0), (0, r * 0.85, 0), r * 0.78, r, 9, "wattle", around=True)
        m.disc((0, r * 0.7, 0), (0, 1, 0), r * 0.95, 9, "dark")
        for k in range(7):
            a, q = k * 2 * math.pi / 6, r * 0.55 if k < 6 else 0
            shade = m.vary(0.85, 1.1)
            colour = tuple(c * shade for c in (tint or FRUIT[0]))
            with m.at(math.cos(a) * q, r * (0.66 if k < 6 else 0.86), math.sin(a) * q):
                m.tube((0, 0, 0), (0, r * 0.2, 0), r * 0.2, r * 0.27, 6, "cloth", tint=colour)
                m.tube((0, r * 0.2, 0), (0, r * 0.42, 0), r * 0.27, r * 0.08, 6, "cloth", caps="b", tint=colour)


def jar(m, x, z, y=0, h=0.6, tint=(0.95, 0.72, 0.52)):
    with m.at(x, y, z):
        for (a, r), (b, s) in zip(((0, 0.3), (0.45, 0.62), (0.75, 0.5), (0.86, 0.24)), ((0.45, 0.62), (0.75, 0.5), (0.86, 0.24), (1, 0.32))):
            m.tube((0, a * h, 0), (0, b * h, 0), r * h * 0.55, s * h * 0.55, 8, "plaster", around=True, tint=tint)
        m.disc((0, h * 0.97, 0), (0, 1, 0), h * 0.15, 8, "dark")


def goods(m, w, y, kind):
    """What lies on a counter of this width."""
    if kind == "fruit":
        for k in range(4):
            basket(m, -w / 2 + (k + 0.5) * w / 4, 0, y, 0.22, FRUIT[k])
    elif kind == "jars":
        for k in range(5):
            jar(m, -w / 2 + (k + 0.5) * w / 5, m.vary(-0.08, 0.08), y, m.vary(0.38, 0.55), (0.95, 0.72 - 0.06 * (k % 3), 0.52 - 0.05 * (k % 2)))
    elif kind == "cloth":
        for k, tint in enumerate(((0.62, 0.16, 0.14), (0.86, 0.68, 0.3), (0.24, 0.36, 0.55), (0.42, 0.5, 0.26))):
            x = -w / 2 + (k + 0.5) * w / 4
            for row in range(1 + k % 2):
                m.tube((x - 0.02 * row, y + 0.09 + 0.16 * row, -0.26), (x - 0.02 * row, y + 0.09 + 0.16 * row, 0.26), 0.09, sides=8, mat="cloth", caps="ab", tint=tuple(c * (1 - 0.12 * row) for c in tint))
    else:  # iron and leather
        for k in range(3):
            m.box(-w / 2 + 0.3 + k * 0.26, y, 0, 0.18, 0.09, 0.42, "iron", taper=0.03)
        m.box(-w / 2 + 0.43, y + 0.09, 0, 0.18, 0.09, 0.42, "iron", taper=0.03)
        for k in range(3):
            m.box(w / 4, y + 0.06 * k, 0, 0.62 - 0.05 * k, 0.05, 0.46, "cloth", skip="", tint=(0.5 - 0.05 * k, 0.32, 0.2))


def stall(m, x, z, turn, kind, w=2.5, posts=True):
    """A counter under striped cloth. It looks to the front."""
    with m.at(x, 0, z, turn=turn):
        with m.at(0, 0, -0.75):
            awning(m, w + 0.3, 1.6, 2.25, 1.85, 6)
            for s in (-1, 1):
                if posts:
                    m.beam((s * (w / 2 + 0.09), 0, 0.05), (s * (w / 2 + 0.09), 2.27, 0.05), 0.1, ends=False)
            m.beam((-w / 2 - 0.15, 2.24, 0.03), (w / 2 + 0.15, 2.24, 0.03), 0.09)
        for s in (-1, 1):
            m.box(s * (w / 2 - 0.15), 0, 0.3, 0.12, 0.72, 0.55, "timber")
        m.box(0, 0.12, 0.42, w - 0.4, 0.5, 0.05, "planks", tint=OLD)
        m.box(0, 0.72, 0.3, w, 0.08, 0.75, "planks", skip="", tint=PALE)
        with m.at(0, 0, 0.3):
            goods(m, w - 0.2, 0.8, kind)


def scales(m, x, z, y=0, h=1.5, turn=0):
    """The great balance that everything is weighed on."""
    with m.at(x, y, z, turn=turn):
        m.tube((0, 0, 0), (0, 0.12, 0), 0.34, 0.3, 8, "ashlar", around=True, caps="b", tint=PALE)
        m.beam((0, 0.1, 0), (0, h, 0), 0.1)
        m.beam((-0.62, h - 0.05, 0), (0.62, h - 0.13, 0), 0.07, 0.09)
        for s, top in ((-1, h - 0.05), (1, h - 0.13)):
            for a in (0.4, 2.5, 4.6):
                m.tube((s * 0.6, top, 0), (s * 0.6 + math.cos(a) * 0.24, top - 0.6, math.sin(a) * 0.24), 0.012, sides=3, mat="iron")
            m.tube((s * 0.6, top - 0.68, 0), (s * 0.6, top - 0.6, 0), 0.14, 0.27, 9, "gold", caps="a")
            m.disc((s * 0.6, top - 0.62, 0), (0, 1, 0), 0.25, 9, "gold", OLD)


def hand_cart(m, x, z, turn=0):
    with m.at(x, 0, z, turn=turn):
        m.box(0, 0.55, 0, 1.0, 0.08, 1.7, "planks", skip="", tint=PALE)
        for s in (-1, 1):
            m.box(s * 0.48, 0.63, 0, 0.06, 0.32, 1.7, "planks", tint=OLD)
            cart_wheel(m, s * 0.62, 0.48, -0.15, 0.48)
            m.beam((s * 0.38, 0.58, 0.8), (s * 0.34, 0.8, 2.0), 0.07)
        m.beam((-0.38, 0.8, 1.95), (0.38, 0.8, 1.95), 0.06)
        for q, s in ((-0.5, 0.55), (0.05, 0.5), (0.5, 0.45)):
            sack(m, 0.12 * (1 if q > 0 else -1), q, 0.63, s)


@building
def market_1(m):
    stall(m, -2.9, -2.6, 14, "fruit")
    stall(m, 0.4, -3.1, 0, "jars")
    stall(m, 3.6, -1.9, -38, "cloth")
    scales(m, 0.3, 0.3)
    hand_cart(m, -3.8, 1.7, 62)
    for x, z in ((2.4, 1.9), (2.9, 2.3), (2.3, 2.5)):
        sack(m, x, z, turn=x * 40)
    crate(m, 3.6, 1.5, s=0.65, turn=15)
    barrel(m, 4.4, 0.9)
    jar(m, -1.6, -1.2, h=0.8)
    basket(m, -1.0, 2.6, r=0.32, tint=FRUIT[1])
    basket(m, -0.3, 2.9, r=0.28, tint=FRUIT[2])
    flag(m, -5.0, 0, -2.2, 3.7, 0.9)


@building
def market_2(m):
    w, d, h = 9.6, 3.4, 2.7
    m.box(0, -0.06, 0.2, 11.0, 0.12, 9.6, "cobble", tint=OLD)
    with m.at(0, 0.06, -2.9):  # an open hall with a counter behind each arch
        m.box(0, 0, 0, w + 0.4, 0.22, d + 0.4, "rubble", top="planks")
        m.box(0, 0.22, -d / 2 + 0.12, w, h - 0.22, 0.24, "plaster", skip="d")
        for s in (-1, 1):
            m.box(s * (w / 2 - 0.12), 0.22, 0, 0.24, h - 0.22, d, "plaster", skip="d")
            with m.at(s * w / 2, 0.22, 0, turn=s * 90):
                frame(m, d, h - 0.22, [0], size=0.17)
        for k in range(5):
            x = -w / 2 + 0.12 + k * (w - 0.24) / 4
            m.beam((x, 0.22, d / 2 - 0.12), (x, h, d / 2 - 0.12), 0.24, ends=False)
            for s in (-1, 1):
                if abs(x + s) < w / 2:
                    m.beam((x, h - 0.75, d / 2 - 0.12), (x + s * 0.7, h - 0.08, d / 2 - 0.12), 0.13, ends=False)
        m.beam((-w / 2 - 0.05, h - 0.1, d / 2 - 0.12), (w / 2 + 0.05, h - 0.1, d / 2 - 0.12), 0.24)
        gable_wall(m, w, d, h, 1.7, "planks", along=UP)
        gable_roof(m, w, d, h, 1.7, "shingles", over=0.45, side=0.35)
        for k, kind in enumerate(("cloth", "iron", "jars", "fruit")):
            x = -w / 2 + 0.12 + (k + 0.5) * (w - 0.24) / 4
            m.box(x, 0.22, 0.95, 1.8, 0.75, 0.6, "planks", tint=PALE)
            with m.at(x, 0.22, 0.95):
                goods(m, 1.7, 0.75, kind)
    stall(m, -3.9, 1.5, 52, "fruit")
    stall(m, 4.0, 1.5, -52, "cloth")
    scales(m, 0, 0.9, 0.06, 1.7)
    hand_cart(m, 1.3, 3.5, -70)
    for x, z in ((-1.7, 3.6), (-2.2, 3.9), (-1.6, 4.1)):
        sack(m, x, z, 0.06, turn=x * 40)
    barrel(m, 5.0, -0.5, 0.06)
    crate(m, -5.0, -0.5, 0.06, 0.65, 12)
    flag(m, -5.2, 0, 3.9, 4.0, 0.95)


@building
def market_3(m):
    w, d, h = 10.2, 3.6, 3.3
    m.box(0, -0.06, 0.1, 11.6, 0.18, 10.2, "ashlar", top="cobble", tint=PALE)
    with m.at(0, 0.12, -3.0):  # a stone hall with a row of columns
        m.box(0, 0, 0.15, w + 0.5, 0.25, d + 0.9, "ashlar", tint=PALE)
        with m.at(0, 0, d / 2 + 0.6):
            m.box(0, 0, 0.12, w + 0.5, 0.12, 0.3, "ashlar", skip="bd", tint=PALE)
        m.box(0, 0.25, -d / 2 + 0.2, w, h - 0.25, 0.4, "ashlar", skip="d", tint=CREAM)
        for s in (-1, 1):
            m.box(s * (w / 2 - 0.2), 0.25, 0, 0.4, h - 0.25, d, "ashlar", skip="d", tint=CREAM)
            with m.at(s * w / 2, 0.25, 0, turn=s * 90):
                arch(m, 0, 0.9, 0.8, 1.6, "dark", 0.15, 0.08, sides=6)
        for k in range(6):
            column(m, -w / 2 + 0.3 + k * (w - 0.6) / 5, d / 2 - 0.2, 0.25, h - 0.65, 0.23, 10)
        m.box(0, h - 0.4, d / 2 - 0.2, w, 0.4, 0.55, "ashlar", skip="", tint=PALE)
        m.box(0, h - 0.28, d / 2 + 0.09, w * 0.98, 0.16, 0.03, "cloth", skip="b", team=True)
        gable_wall(m, w, d, h, 1.6, "ashlar", CREAM)
        gable_roof(m, w, d, h, 1.6, "tiles", over=0.45, side=0.3)
        for k, kind in enumerate(("iron", "cloth", "fruit", "jars", "iron")):
            x = -w / 2 + 0.3 + (k + 0.5) * (w - 0.6) / 5
            m.box(x, 0.25, 0.7, 1.45, 0.78, 0.6, "ashlar", tint=PALE)
            with m.at(x, 0.25, 0.7):
                goods(m, 1.35, 0.78, kind)
    for s, kinds in ((-1, ("fruit", "cloth")), (1, ("jars", "iron"))):
        for k, kind in enumerate(kinds):
            with m.at(0, 0.12, 0):
                stall(m, s * 4.5, 0.75 + k * 2.9, -s * 90, kind, 2.4)
    with m.at(0, 0.12, 1.4):  # the scales, on steps
        m.tube((0, 0, 0), (0, 0.18, 0), 1.15, 1.15, 10, "ashlar", around=True, caps="b", tint=PALE)
        m.tube((0, 0.18, 0), (0, 0.36, 0), 0.8, 0.8, 10, "ashlar", around=True, caps="b", tint=PALE)
        scales(m, 0, 0, 0.36, 1.9)
    hand_cart(m, -1.6, 4.0, 78)
    for x, z in ((1.5, 3.9), (2.0, 4.2), (1.4, 4.5)):
        sack(m, x, z, 0.12, turn=x * 40)
    flag(m, -5.4, 0.1, 4.8, 4.6, 1.05)
    flag(m, 5.4, 0.1, 4.8, 4.6, 1.05)


# --- Siege workshop: a hall that is open in front, with a machine being built. Plot 14 x 12 m ----------

def cart_wheel(m, x, y, z, r=0.5):
    """Stands along Z."""
    m.tube((x - 0.07, y, z), (x + 0.07, y, z), r, sides=12, mat="timber", around=True, caps="ab")
    m.tube((x - 0.13, y, z), (x + 0.13, y, z), r * 0.28, sides=8, mat="iron", caps="ab")


def unfinished_machine(m, wheels=4):
    """The frame of a machine on its wheels, with some of its posts."""
    for s in (-1, 1):
        m.beam((s * 0.75, 0.55, -1.7), (s * 0.75, 0.55, 1.7), 0.2)
        for k in range(wheels // 2):
            cart_wheel(m, s * 0.98, 0.5, -1.15 + 2.3 * k)
    for z in (-1.5, -0.5, 0.5, 1.5):
        m.beam((-0.95, 0.68, z), (0.95, 0.68, z), 0.16)
    for s, z, h in ((-1, -1.5, 2.3), (1, -1.5, 2.3), (-1, 0.5, 2.3), (1, 0.5, 1.7)):
        m.beam((s * 0.75, 0.6, z), (s * 0.75, h, z), 0.15)
    m.beam((-0.75, 2.3, -1.6), (-0.75, 2.3, 0.6), 0.15)
    m.beam((-0.85, 2.3, -1.5), (0.85, 2.3, -1.5), 0.15)
    m.beam((0.75, 0.7, 0.4), (0.75, 2.2, -1.4), 0.1)


def boards(m, x, z, count, turn=0):
    with m.at(x, 0, z, turn=turn):
        for k in range(count):
            m.box(0, 0.05 + 0.13 * k, 0, 2.6, 0.08, 0.8 - 0.03 * k, "planks", skip="", tint=(1.25, 1.2, 1.1))


def workshop_yard(m, better):
    with m.at(1.1, 0, 2.9, turn=68):
        unfinished_machine(m)
    sawhorse(m, -2.6, 2.6, 12)
    boards(m, -4.9, 3.6, 3 + better, 80)
    log_pile(m, 5.6, 1.4, 2.8, 3 + (better > 1), 0.19, 90)
    for k in range(1 + better):  # wheels that wait for their machine
        with m.at(-3.6 + k * 0.32, 0, 0.5 + k * 0.05, turn=74, roll=0):
            cart_wheel(m, 0, 0.55, 0, 0.55)


@building
def siege_workshop_1(m):
    w, d = 10.4, 4.2
    with m.at(0, 0, -3.2):
        for x in (-w / 2, -w / 6, w / 6, w / 2):
            m.tube((x, 0, -d / 2), (x, 2.7, -d / 2), 0.13, sides=6)
            m.tube((x, 0, d / 2), (x, 2.7, d / 2), 0.13, sides=6)
        m.box(0, 0, -d / 2, w, 2.3, 0.12, "wattle", skip="d")
        for s in (-1, 1):
            m.box(s * w / 2, 0, -0.5, 0.12, 2.3, d - 1.0, "wattle", skip="d")
            m.beam((-w / 2 - 0.2, 2.7, s * d / 2), (w / 2 + 0.2, 2.7, s * d / 2), 0.2)
        gable_wall(m, w, d, 2.7, 1.7, "wattle")
        gable_roof(m, w, d, 2.7, 1.7, "thatch", over=0.5, side=0.4)
        with m.at(-2.9, 0, 0.1, turn=180):
            great_bow(m, 0.95)
        boards(m, 0.6, -0.9, 4)
        chopping_block(m, 1.2, 1.0)
        crate(m, 3.4, -1.0, s=0.8, turn=10)
        crate(m, 4.3, -0.7, s=0.6, turn=-14)
    workshop_yard(m, 0)
    flag(m, -5.6, 0, -0.6, 3.6, 0.9)


@building
def siege_workshop_2(m):
    w, d, h = 11.0, 4.6, 3.1
    with m.at(0, 0, -3.1):
        m.box(0, 0, 0, w + 0.3, 0.25, d + 0.3, "rubble", top="planks")
        m.box(0, 0.25, -d / 2 + 0.1, w, h - 0.25, 0.2, "planks", skip="d")
        for s in (-1, 1):
            m.box(s * (w / 2 - 0.1), 0.25, 0, 0.2, h - 0.25, d, "planks", skip="d")
        for x in (-w / 2 + 0.15, -w / 6, w / 6, w / 2 - 0.15):
            m.box(x, 0.25, d / 2 - 0.15, 0.45, 0.7, 0.45, "rubble")
            m.beam((x, 0.95, d / 2 - 0.15), (x, h, d / 2 - 0.15), 0.26, ends=False)
            for s in (-1, 1):
                if abs(x + s) < w / 2:
                    m.beam((x, h - 0.85, d / 2 - 0.15), (x + s * 0.8, h - 0.08, d / 2 - 0.15), 0.14, ends=False)
        m.beam((-w / 2 - 0.1, h - 0.1, d / 2 - 0.15), (w / 2 + 0.1, h - 0.1, d / 2 - 0.15), 0.26)
        gable_wall(m, w, d, h, 1.9, "planks", along=UP)
        gable_roof(m, w, d, h, 1.9, "shingles", over=0.5, side=0.4)
        with m.at(-3.4, 0.25, 0.0, turn=180):
            great_bow(m, 1.05)
        with m.at(0, 0.25, 0):
            boards(m, 0.2, -1.0, 5)
            anvil(m, 0.4, 0.9, 20)
            crate(m, 3.4, -1.0, s=0.9, turn=10)
            crate(m, 4.4, -0.6, s=0.7, turn=-14)
    workshop_yard(m, 1)
    with m.at(0, h - 0.35, -3.1 + d / 2 + 0.02):
        shield(m, 0, 0.1, 0.1, 0.5)
    flag(m, -5.9, 0, -0.4, 4.2, 1.0)


@building
def siege_workshop_3(m):
    w, d, h = 11.4, 4.8, 3.6
    with m.at(0, 0, -3.1):
        m.box(0, 0, 0, w + 0.4, 0.3, d + 0.4, "ashlar", top="planks", tint=PALE)
        m.box(0, 0.3, -d / 2 + 0.2, w, h - 0.3, 0.4, "rubble", skip="d")
        for s in (-1, 1):
            m.box(s * (w / 2 - 0.2), 0.3, 0, 0.4, h - 0.3, d, "rubble", skip="d")
        for x in (-w / 2 + 0.3, -w / 6, w / 6, w / 2 - 0.3):
            m.box(x, 0.3, d / 2 - 0.25, 0.6, h - 1.0, 0.6, "ashlar", tint=PALE)
            m.box(x, h - 0.7, d / 2 - 0.25, 0.8, 0.2, 0.8, "ashlar", skip="", tint=PALE)
        m.box(0, h - 0.5, d / 2 - 0.25, w, 0.5, 0.45, "timber", skip="")
        gable_wall(m, w, d, h, 2.1, "rubble")
        gable_roof(m, w, d, h, 2.1, "tiles", over=0.5, side=0.4)
        with m.at(-3.6, 0.3, 0.0, turn=180):
            great_bow(m, 1.15)
        with m.at(0, 0.3, 0):
            boards(m, 0.2, -1.0, 6)
            anvil(m, 0.4, 0.9, 20)
            crate(m, 3.4, -1.0, s=1.0, turn=10)
            crate(m, 4.4, -0.6, s=0.7, turn=-14)
        for x in (-w / 3, w / 3):
            with m.at(x, h - 0.75, d / 2 + 0.02):
                banner(m, 0, 0.1, 0.6, 1.1, 0.0)
    workshop_yard(m, 2)
    # A crane that lifts the heavy parts
    m.beam((4.0, 0, 3.4), (4.0, 4.6, 3.4), 0.26)
    m.beam((4.3, 4.5, 3.6), (1.3, 5.0, 2.9), 0.2)
    m.beam((4.0, 3.0, 3.4), (2.6, 4.7, 3.2), 0.14)
    for a in (-1, 1):
        m.beam((4.0 + a * 0.9, 0.05, 3.4), (4.0, 1.1, 3.4), 0.14)
    m.tube((1.4, 4.95, 2.92), (1.4, 2.6, 2.92), 0.03, sides=4)
    m.box(1.4, 2.35, 2.92, 1.5, 0.2, 0.2, "timber", skip="")
    shield(m, 0, h + 0.55, -3.1 + d / 2 + 0.1, 0.55)
    flag(m, -6.0, 0, -0.3, 4.8, 1.1)


# --- Fortress: a keep behind strong walls with four towers. Plot 15 x 14 m -----------------------------

@building
def fortress_1(m):
    w, d, h = 11.6, 10.4, 4.6
    m.box(0, 0, 0, w + 1.8, 0.2, d + 1.8, "ashlar", top="cobble", tint=PALE)
    with m.at(0, 0.2, 0):
        for turn, width in around(m, w, d):  # the walls, with a walk behind the battlements
            with m.at(0, 0, -0.6):
                m.box(0, 0, 0, width, 0.7, 1.4, "ashlar", tint=PALE)
                if turn:
                    m.box(0, 0.7, 0, width, h - 0.7, 1.2, "rubble", top="cobble")
                    for x in (-2.6, 0, 2.6):
                        with m.at(x, 0, 0.6):
                            slit(m, 0, 2.0, 0.95)
                else:
                    for s in (-1, 1):
                        m.box(s * (width / 4 + 0.65), 0.7, 0, width / 2 - 1.3, h - 0.7, 1.2, "rubble", top="cobble")
                for x in range(int(width / 1.0)):
                    m.box(-width / 2 + 0.5 + x, h, 0.48, 0.58, 0.62, 0.24, "ashlar", skip="d")
        with m.at(0, 0, d / 2 - 0.6):  # the gatehouse
            m.box(0, 0, 0, 4.2, 5.8, 2.2, "rubble")
            quoins(m, 4.2, 2.2, 5.0, 0.3, y=0.7)
            m.box(0, 5.8, 0, 4.7, 0.2, 2.7, "ashlar", skip="", top="cobble", tint=PALE)
            battlements(m, 4.7, 2.7, 6.0)
            with m.at(0, 0, 1.1):
                arch(m, 0, 0, 2.0, 3.0, "planks", 0.28, 0.2, bars=True)
                shield(m, 0, 4.4, 0.08, 0.6)
                for s in (-1, 1):
                    banner(m, s * 1.55, 5.2, 0.75, 2.4, 0.1)
        for sx in (-1, 1):  # round towers on the corners
            for sz in (-1, 1):
                with m.at(sx * w / 2, 0, sz * d / 2):
                    r, t = 1.6, 6.6
                    m.tube((0, 0, 0), (0, 1.0, 0), r + 0.3, r + 0.06, 12, "ashlar", around=True, tint=PALE)
                    m.tube((0, 1.0, 0), (0, t, 0), r, r - 0.06, 12, "rubble", around=True)
                    m.tube((0, t - 0.4, 0), (0, t, 0), r - 0.05, r + 0.35, 12, "ashlar", around=True, tint=PALE)
                    m.tube((0, t, 0), (0, t + 0.45, 0), r + 0.35, r + 0.35, 12, "ashlar", around=True, caps="b")
                    for k in range(10):
                        with m.at(turn=k * 36), m.at(0, t + 0.45, r + 0.2):
                            m.box(0, 0, 0, 0.58, 0.6, 0.28, "ashlar")
                    for turn in (0, 90, 180, 270):
                        with m.at(turn=turn), m.at(0, 0, r - 0.05):
                            slit(m, 0, 3.6, 0.95)
                    if sz < 0:
                        cone_roof(m, r - 0.1, t + 0.45, 2.6, "tiles", 12, 0.3)
                    flag(m, 0, t + (3.0 if sz < 0 else 0.45), 0, 1.6, 0.95)
        with m.at(0, 0, -1.7):  # the keep
            k, y = 5.2, 9.4
            m.box(0, 0, 0, k, y, k, "rubble")
            quoins(m, k, k, y - 0.7, y=0.7)
            for q in (4.9, 7.4):
                m.box(0, q, 0, k + 0.16, 0.18, k + 0.16, "ashlar", skip="", tint=PALE)
            for turn, width in around(m, k, k):
                corbels(m, k, y, 8)
                for x in (-1.4, 0, 1.4):
                    arch(m, x, 5.7, 0.55, 1.1, "dark", 0.12, 0.12, sides=6)
                    slit(m, x, 7.9, 0.8)
                if turn in (0, 180):
                    banner(m, 0, 9.1, 0.0 + 1.0, 1.5, 0.14)
            m.box(0, y, 0, k + 0.6, 0.2, k + 0.6, "ashlar", skip="", top="cobble", tint=PALE)
            battlements(m, k + 0.6, k + 0.6, y + 0.2)
            hip_roof(m, k - 1.3, k - 1.3, y + 0.9, 2.2, "tiles", over=0.3)
            m.box(0, y + 0.2, 0, k - 1.3, 0.7, k - 1.3, "plaster", tint=CREAM)
            flag(m, 0, y + 2.9, 0, 2.6, 1.3)


# --- Walls: pieces 6 m or 3 m long that join end to end. The game stretches them a little to fit a line, --
# --- and puts a post on corners and open ends -------------------------------------------------------------

def course(m, w, y, h, low, high, mat, z=0, top=None, tint=WHITE):
    """A layer of a wall, low metres thick at its foot and high at its top. Its ends stay upright, so pieces join."""
    x, a, b, y1 = w / 2, low / 2, high / 2, y + h
    m.poly([(-x, y, z + a), (x, y, z + a), (x, y1, z + b), (-x, y1, z + b)], mat, tint=tint)
    m.poly([(x, y, z - a), (-x, y, z - a), (-x, y1, z - b), (x, y1, z - b)], mat, tint=tint)
    m.poly([(x, y, z + a), (x, y, z - a), (x, y1, z - b), (x, y1, z + b)], mat, tint=tint)
    m.poly([(-x, y, z - a), (-x, y, z + a), (-x, y1, z + b), (-x, y1, z - b)], mat, tint=tint)
    m.poly([(-x, y1, z + b), (x, y1, z + b), (x, y1, z - b), (-x, y1, z - b)], top or mat, tint=tint)


def palisade_wall(m, w):
    """Thick logs, with a ledge behind them to stand on."""
    m.repeats = w
    palisade(m, -w / 2, w / 2, 2.9, 0.21)
    for y in (0.75, 2.05):
        m.beam((-w / 2, y, -0.24), (w / 2, y, -0.24), 0.12, 0.16)
    m.box(0, 1.35, -0.68, w, 0.1, 0.8, "planks", skip="")
    m.beam((-w / 2, 1.27, -0.98), (w / 2, 1.27, -0.98), 0.12, 0.16)
    for k in range(round(w / 1.5)):
        x = -w / 2 + 0.75 + k * 1.5
        m.tube((x, 0, -0.98), (x, 1.3, -0.98), 0.09, sides=6)
        m.beam((x, 0.35, -0.98), (x, 1.28, -0.3), 0.1, ends=False)


def rubble_wall(m, w):
    """Rough stone with buttresses, a plank walk and a parapet."""
    m.repeats = w
    course(m, w, 0, 0.5, 1.9, 1.84, "rubble", tint=DARK)
    course(m, w, 0.5, 2.1, 1.6, 1.44, "rubble")
    m.box(0, 2.6, 0, w, 0.16, 1.7, "ashlar", top="planks", skip="", tint=PALE)
    course(m, w, 2.76, 0.6, 0.4, 0.38, "rubble", z=0.6)
    for k in range(round(w / 1.5)):
        x = -w / 2 + 0.75 + k * 1.5
        m.box(x, 3.36, 0.6, 0.85, 0.5, 0.38, "rubble")
        m.box(x, 3.86, 0.6, 0.97, 0.1, 0.5, "ashlar", skip="", tint=PALE)
        m.beam((x, 2.7, -0.72), (x, 3.5, -0.72), 0.11)
    m.beam((-w / 2, 3.45, -0.72), (w / 2, 3.45, -0.72), 0.1, 0.13)
    for k in range(round(w / 3)):
        x = -w / 2 + 1.5 + k * 3
        for side, high in ((0, 2.1), (180, 1.6)):
            with m.at(x, 0, 0, turn=side), m.at(0, 0, 0.95):
                m.box(0, 0, 0, 0.75, high, 0.62, "rubble", taper=0.05)
                m.poly([(-0.37, high, 0.3), (0.37, high, 0.3), (0.37, high + 0.3, -0.25), (-0.37, high + 0.3, -0.25)], "ashlar", tint=PALE)
                for s in (-1, 1):
                    m.poly([(s * 0.37, high, 0.3), (s * 0.37, high, -0.25), (s * 0.37, high + 0.3, -0.25)][::s], "ashlar", tint=PALE)
        for s in (-1, 1):
            with m.at(0, 0, 0.77):
                slit(m, x + s * 0.95, 1.35, 0.75)


def ashlar_wall(m, w):
    m.repeats = w
    course(m, w, 0, 0.8, 2.1, 2.0, "ashlar", tint=PALE)
    m.box(0, 0.8, 0, w, 3.4, 1.7, "rubble")
    m.box(0, 2.6, 0, w, 0.17, 1.8, "ashlar", skip="", tint=PALE)
    with m.at(0, 0, 0.85):
        corbels(m, w, 4.2, round(w / 0.75))
        for k in range(round(w / 3)):
            slit(m, -w / 2 + 1.5 + k * 3, 1.3, 0.9)
        if w > 4:
            banner(m, 0, 3.75, 0.7, 1.7, 0.14)
    m.box(0, 4.2, 0.1, w, 0.2, 2.0, "ashlar", skip="", top="cobble", tint=PALE)
    for z, solid in ((0.95, True), (-0.75, False)):
        m.box(0, 4.4, z, w, 0.45, 0.3, "ashlar")
        if solid:
            for k in range(round(w)):
                m.box(-w / 2 + 0.5 + k, 4.85, z, 0.58, 0.62, 0.3, "ashlar")


@building
def wall_1(m):
    palisade_wall(m, 6)


@building
def wall_2(m):
    rubble_wall(m, 6)


@building
def wall_3(m):
    ashlar_wall(m, 6)


@building
def wall_short_1(m):
    palisade_wall(m, 3)


@building
def wall_short_2(m):
    rubble_wall(m, 3)


@building
def wall_short_3(m):
    ashlar_wall(m, 3)


@building
def wall_post_1(m):
    for k in range(7):
        a = 2 * math.pi * k / 7
        x, z = math.cos(a) * 0.46, math.sin(a) * 0.46
        m.tube((x, 0, z), (x, 2.9, z), 0.22, 0.2, 6, "bark")
        m.tube((x, 2.9, z), (x, 3.35, z), 0.2, 0, 6, "timber", tint=(1.5, 1.4, 1.25))
    for y in (0.9, 2.4):
        m.tube((0, y, 0), (0, y + 0.16, 0), 0.7, 0.7, 10, "thatch", around=True, tint=DARK)


def round_post(m, r, y, foot, foot_tint):
    """A small round tower, wide enough to hide the ends of walls that meet in it at any angle."""
    m.tube((0, 0, 0), (0, 0.6, 0), r + 0.14, r + 0.1, 12, foot, around=True, caps="b", tint=foot_tint)
    m.tube((0, 0.6, 0), (0, y, 0), r + 0.02, r - 0.04, 12, "rubble", around=True)
    m.tube((0, y, 0), (0, y + 0.18, 0), r + 0.14, r + 0.14, 12, "ashlar", around=True, caps="ab", tint=PALE)
    for k in range(6):
        with m.at(turn=k * 60), m.at(0, y + 0.18, r - 0.08):
            m.box(0, 0, 0, r * 0.62, 0.6, 0.34, "ashlar", tint=PALE)


@building
def wall_post_2(m):
    round_post(m, 1.12, 3.65, "rubble", DARK)


@building
def wall_post_3(m):
    round_post(m, 1.45, 5.0, "ashlar", PALE)


@building
def wall_tower_1(m):
    """Logs around a corner, with a covered platform on top to look out from."""
    s, y = 1.9, 3.7
    for k in range(9):
        a = 2 * math.pi * k / 9
        x, z = math.cos(a) * 0.62, math.sin(a) * 0.62
        m.tube((x, 0, z), (x, y, z), 0.22, 0.2, 6, "bark")
    for h in (1.0, 2.7):
        m.tube((0, h, 0), (0, h + 0.16, 0), 0.86, 0.86, 10, "thatch", around=True, tint=DARK)
    for turn, width in around(m, s, s):
        m.beam((0, y - 0.75, -s / 2 + 0.7), (0, y - 0.02, 0), 0.12, ends=False)
    m.box(0, y, 0, s + 0.3, 0.12, s + 0.3, "planks", skip="")
    for turn, width in around(m, s, s):
        m.box(0, y + 0.12, 0, width + 0.12, 0.75, 0.1, "planks", along=UP)
        for x in (-width / 2, width / 2):
            m.beam((x, y + 0.12, 0), (x, y + 1.95, 0), 0.14, ends=False)
    hip_roof(m, s, s, y + 1.9, 1.1, "thatch", over=0.35, thick=0.18)


@building
def wall_tower_2(m):
    s, y = 2.4, 4.0
    m.box(0, 0, 0, s + 0.4, y, s + 0.4, "rubble", taper=0.2)
    quoins(m, s + 0.05, s + 0.05, y - 1.2, y=1.2)
    for turn, width in around(m, s, s):
        slit(m, 0, 2.2, 0.8)
        for x in (-1.1, 1.1):
            m.beam((x, y, -0.1), (x, y + 2.1, -0.1), 0.18, ends=False)
        m.box(0, y, -0.1, s, 0.95, 0.12, "planks", skip="d", along=UP)
    hip_roof(m, s, s, y + 2.05, 1.6, "shingles", over=0.35)


@building
def wall_tower_3(m):
    s, y = 3.4, 6.2
    m.box(0, 0, 0, s + 0.4, 0.9, s + 0.4, "ashlar", taper=0.1, tint=PALE)
    m.box(0, 0.9, 0, s, y - 0.9, s, "rubble")
    quoins(m, s, s, y - 0.9, y=0.9)
    m.box(0, 4.2, 0, s + 0.16, 0.17, s + 0.16, "ashlar", skip="", tint=PALE)
    for turn, width in around(m, s, s):
        corbels(m, s, y, 6)
        slit(m, 0, 1.7, 0.95)
        shield(m, 0, 5.2, 0.08, 0.5)
    m.box(0, y, 0, s + 0.56, 0.2, s + 0.56, "ashlar", skip="", top="cobble", tint=PALE)
    battlements(m, s + 0.56, s + 0.56, y + 0.2)
    flag(m, 0, y + 0.2, 0, 3.0, 1.1)


def ladder(m, foot, y, z):
    """Leans on the inside of a wall, from foot metres behind its middle up to a height."""
    for x in (-0.24, 0.24):
        m.beam((x, 0, -foot), (x, y, -z), 0.07, 0.09)
    steps = round(y / 0.32)
    for k in range(1, steps):
        t = k / steps
        m.beam((-0.27, y * t, -foot + (foot - z) * t), (0.27, y * t, -foot + (foot - z) * t), 0.05, ends=False)


@building
def wall_ladder_1(m):
    ladder(m, 1.75, 2.0, 1.14)


@building
def wall_ladder_2(m):
    ladder(m, 1.8, 3.65, 0.92)


@building
def wall_ladder_3(m):
    ladder(m, 2.0, 5.2, 1.02)


def wooden_gate(m, angle):
    """Its two leaves are turned by an angle."""
    palisade(m, -3, -1.5, 2.7, 0.15)
    palisade(m, 1.5, 3, 2.7, 0.15)
    for s in (-1, 1):
        for y in (0.8, 1.9):
            m.tube((s * 3, y, -0.2), (s * 1.5, y, -0.2), 0.08, sides=5)
        m.tube((s * 1.45, 0, 0), (s * 1.45, 3.9, 0), 0.2, 0.17, 7, caps="b")
        with m.at(s * 1.25, 0.1, 0, turn=s * angle):
            m.box(-s * 0.6, 0, 0, 1.18, 2.4, 0.1, "planks", skip="", along=UP)
            m.beam((-s * 0.06, 0.2, 0.08), (-s * 1.14, 2.2, 0.08), 0.06, 0.14, ends=False)
            for y in (0.3, 2.05):
                m.box(-s * 0.6, y, 0.07, 1.16, 0.12, 0.05, "timber", skip="b")
    m.tube((-1.95, 3.4, 0), (1.95, 3.4, 0), 0.16, sides=7, caps="ab")
    m.box(0, 3.55, 0, 3.2, 0.1, 1.0, "planks", skip="")
    for s in (-1, 1):  # steps from the ledge of the wall up to the bridge
        for z in (-0.95, -0.4):
            m.beam((s * 3, 1.33, z), (s * 1.5, 3.56, z), 0.07, 0.16)
        for k in range(8):
            t = (k + 0.5) / 8
            m.box(s * (3 - 1.5 * t), 1.4 + 2.2 * t, -0.675, 0.24, 0.05, 0.6, "planks", skip="")
        m.tube((s * 2.3, 0, -0.95), (s * 2.3, 2.3, -0.95), 0.08, sides=6)
    shield(m, 0, 3.05, 0.2, 0.36)
    flag(m, 1.45, 3.9, 0, 1.3, 0.75)


def stone_gate(m, angle):
    for s in (-1, 1):
        m.box(s * 2.15, 0, 0, 1.7, 3.5, 1.9, "rubble", taper=0.08)
        with m.at(s * 2.15, 0, 0.93):
            banner(m, 0, 3.1, 0.6, 1.6, 0.06)
        with m.at(s * 1.3, 0.06, 0.1, turn=s * angle):
            m.box(-s * 0.62, 0, 0, 1.24, 2.75, 0.14, "planks", skip="", along=UP, tint=PALE)
            for y in (0.45, 1.35, 2.25):
                m.box(-s * 0.62, y, 0.08, 1.2, 0.1, 0.05, "iron", skip="b")
    m.beam((-3, 3.1, 0.75), (3, 3.1, 0.75), 0.3, 0.34)
    m.beam((-3, 3.1, -0.75), (3, 3.1, -0.75), 0.3, 0.34)
    m.box(0, 3.5, 0, 6.0, 0.14, 2.3, "planks", skip="")
    for turn, width in around(m, 5.6, 2.1):
        m.box(0, 3.64, -0.05, width, 0.95, 0.12, "planks", skip="d", along=UP)
        for x in ([-2.7, -0.9, 0.9, 2.7] if turn in (0, 180) else []):
            m.beam((x, 3.64, -0.05), (x, 5.5, -0.05), 0.17, ends=False)
    gable_wall(m, 5.6, 2.1, 5.45, 1.35, "planks", along=UP)
    gable_roof(m, 5.6, 2.1, 5.45, 1.35, "shingles", over=0.4, side=0.25)


def strong_gate(m, angle):
    for s in (-1, 1):
        with m.at(s * 2.2, 0, 0):
            w, d, y = 1.9, 3.0, 6.2
            m.box(0, 0, 0, w + 0.2, 0.9, d + 0.3, "ashlar", taper=0.08, tint=PALE)
            m.box(0, 0.9, 0, w, y - 0.9, d, "rubble")
            quoins(m, w, d, y - 0.9, 0.3, y=0.9)
            m.box(0, 4.2, 0, w + 0.14, 0.17, d + 0.14, "ashlar", skip="", tint=PALE)
            for turn, width in around(m, w, d):
                corbels(m, width, y, 3 if turn in (0, 180) else 5)
                if turn in (0, 180):
                    slit(m, 0, 1.4, 0.9)
                    banner(m, 0, 5.6, 0.75, 2.2, 0.16)
            m.box(0, y, 0, w + 0.56, 0.2, d + 0.56, "ashlar", skip="", tint=PALE)
            battlements(m, w + 0.56, d + 0.56, y + 0.2, merlon=0.5, gap=0.36)
            flag(m, 0, y + 0.2, 0, 2.6, 0.9)
    m.box(0, 3.1, 0, 2.6, 1.5, 1.9, "rubble", skip="")
    m.box(0, 4.6, 0, 2.6, 0.17, 2.1, "ashlar", skip="", tint=PALE)
    for turn in (0, 180):
        with m.at(turn=turn), m.at(0, 0, 0.95):
            arch(m, 0, 0, 2.05, 3.2, None, 0.26, 0.12)
            shield(m, 0, 3.95, 0.1, 0.42)
    with m.at(0, 4.77, 0.85):
        for x in (-0.95, 0, 0.95):
            m.box(x, 0, 0, 0.55, 0.62, 0.3, "ashlar")
    if angle == 0:
        m.poly([(a, b, 0.25) for a, b in reversed(arch_points(2.1, 3.25, 8))], "planks", UP)
        m.poly([(a, b, 0.05) for a, b in arch_points(2.1, 3.25, 8)], "planks", UP)
        for y in (0.5, 1.4, 2.2):
            m.box(0, y, 0.28, 2.0, 0.12, 0.06, "iron", skip="b")
        m.box(0, 0, 0.26, 0.05, 3.1, 0.03, "dark", skip="b")
        return
    for s in (-1, 1):
        with m.at(s * 1.02, 0, 0.1, turn=s * angle):
            m.box(-s * 0.5, 0, 0, 1.0, 2.6, 0.14, "planks", skip="", along=UP)
            for y in (0.5, 1.4, 2.2):
                m.box(-s * 0.5, y, 0.08, 0.96, 0.12, 0.05, "iron", skip="b")


@building
def gate_1(m):
    wooden_gate(m, 0)


@building
def gate_2(m):
    stone_gate(m, 0)


@building
def gate_3(m):
    strong_gate(m, 0)


@building
def gate_open_1(m):
    wooden_gate(m, 82)


@building
def gate_open_2(m):
    stone_gate(m, 82)


@building
def gate_open_3(m):
    strong_gate(m, 82)


# --- Animal pen: a yard with a shed and a trough. Plot 10 x 9 m -----------

def yard(m, stone=False):
    """The fence around the yard, with an opening in front."""
    corners = [(1.1, 4.1), (4.6, 4.1), (4.6, -4.1), (-4.6, -4.1), (-4.6, 4.1), (-1.1, 4.1)]
    if not stone:
        fence(m, corners, h=1.0)
        return
    for (x0, z0), (x1, z1) in zip(corners, corners[1:]):
        long = abs(x1 - x0) + abs(z1 - z0)
        m.box((x0 + x1) / 2, 0, (z0 + z1) / 2, abs(x1 - x0) + 0.36, 0.85, abs(z1 - z0) + 0.36, "rubble")
        m.box((x0 + x1) / 2, 0.85, (z0 + z1) / 2, abs(x1 - x0) + 0.46, 0.1, abs(z1 - z0) + 0.46, "ashlar", tint=PALE)
    for s in (-1, 1):
        m.box(s * 1.1, 0, 4.1, 0.5, 1.3, 0.5, "ashlar", tint=PALE)


def pen_leaf(m):
    """The gate of the yard, which stands open."""
    with m.at(1.1, 0, 4.1, turn=-70):
        for y in (0.3, 0.8):
            m.beam((0, y, 0), (-1.9, y, 0), 0.06, 0.12)
        m.beam((-0.05, 0.3, 0), (-1.85, 0.8, 0), 0.05, 0.1)
        for x in (-0.05, -1.85):
            m.beam((x, 0.15, 0), (x, 1.0, 0), 0.08)


@building
def animal_pen_1(m):
    w, d = 3.6, 2.2
    yard(m)
    pen_leaf(m)
    with m.at(-2.5, 0, -2.8):
        for x in (-w / 2, 0, w / 2):
            m.tube((x, 0, d / 2), (x, 1.75, d / 2), 0.08, sides=6)
            m.tube((x, 0, -d / 2), (x, 2.1, -d / 2), 0.08, sides=6)
        m.box(0, 0, -d / 2, w, 1.4, 0.1, "wattle", skip="d")
        for s in (-1, 1):
            m.box(s * w / 2, 0, 0, 0.1, 1.1, d, "wattle", skip="d")
        with m.at(0, 0, -d / 2):
            lean_to(m, w, d, 2.15, 1.75, "thatch", 0.3, 0.2)
        m.box(0, 0, 0, w - 0.3, 0.1, d - 0.3, "hay")
    trough(m, 3.0, -3.4)
    haystack(m, 3.6, -1.6, 0.6, 1.1)


@building
def animal_pen_2(m):
    w, d, h = 4.4, 2.6, 1.9
    yard(m)
    pen_leaf(m)
    with m.at(-2.1, 0, -2.6):
        m.box(0, 0, -d / 2, w, h, 0.12, "planks", skip="d", along=UP, tint=OLD)
        for s in (-1, 1):
            m.box(s * w / 2, 0, 0, 0.12, h, d, "planks", skip="d", along=UP, tint=OLD)
        for x in (-w / 2, -w / 6, w / 6, w / 2):
            m.beam((x, 0, d / 2), (x, h, d / 2), 0.15)
        m.beam((-w / 2, h, d / 2), (w / 2, h, d / 2), 0.15)
        for s in (-1, 1):
            gable = [(-d / 2, h, 0), (d / 2, h, 0), (0, h + 1.0, 0)]
            with m.at(s * w / 2, 0, 0, turn=s * 90):
                m.poly(gable, "planks", along=UP, tint=OLD)
                m.poly(gable[::-1], "planks", along=UP, tint=OLD)
        gable_roof(m, w, d, h, 1.0, "shingles", over=0.3, side=0.25, thick=0.12)
        m.box(0, 0, 0, w - 0.3, 0.1, d - 0.3, "hay")
    trough(m, 2.4, -3.5)
    trough(m, 4.0, -1.6, turn=90, hay=False)
    bale(m, 3.7, -3.5, turn=12)


@building
def animal_pen_3(m):
    w, d, h = 5.2, 2.8, 2.1
    yard(m, stone=True)
    pen_leaf(m)
    with m.at(-1.7, 0, -2.5):
        m.box(0, 0, -d / 2, w, h, 0.3, "rubble", skip="d")
        for s in (-1, 1):
            m.box(s * w / 2, 0, 0, 0.3, h, d, "rubble", skip="d")
            gable = [(-d / 2, h, 0.15), (d / 2, h, 0.15), (0, h + 1.2, 0.15)]
            with m.at(s * w / 2, 0, 0, turn=s * 90):
                m.poly(gable, "plaster")
                m.poly([(x, y, 0) for x, y, z in gable[::-1]], "plaster")
        for x in (-w / 6, w / 6):
            m.box(x, 0, d / 2, 0.36, h, 0.36, "ashlar", tint=PALE)
        for s in (-1, 1):
            m.box(s * w / 2, 0, d / 2, 0.4, h, 0.4, "ashlar", tint=PALE)
        m.beam((-w / 2, h, d / 2), (w / 2, h, d / 2), 0.2)
        gable_roof(m, w, d, h, 1.2, "tiles", over=0.3, side=0.3, thick=0.12)
        m.box(0, 0, 0, w - 0.4, 0.1, d - 0.4, "hay")
        with m.at(-w / 6 - 0.86, 0, d / 2 + 0.05):
            shield(m, 0.86, 1.5, 0.15, 0.28)
    trough(m, 2.4, -3.4)
    trough(m, 3.9, -1.4, turn=90, hay=False)
    trough(m, 3.9, 1.0, turn=90)
    bale(m, 3.7, -3.2, turn=8)


# --- Small fences: 6 m, or 3 m, as the walls ------------------------------------------------

def small_fence(m, w):
    m.repeats = w
    fence(m, [(-w / 2, 0), (w / 2, 0)], h=0.95, spacing=1.5)


@building
def fence_1(m):
    small_fence(m, 6)


@building
def fence_short_1(m):
    small_fence(m, 3)


def fence_with_gate(m, turn):
    """A fence with a gate of two leaves in the middle, turned this far."""
    fence(m, [(-3, 0), (-1.2, 0)], h=0.95, spacing=1.8)
    fence(m, [(1.2, 0), (3, 0)], h=0.95, spacing=1.8)
    for s in (-1, 1):
        m.tube((s * 1.2, 0, 0), (s * 1.2, 1.35, 0), 0.1, 0.09, 6, "bark", tint=OLD, caps="b")
        with m.at(s * 1.1, 0, 0, turn=s * turn):
            for y in (0.3, 0.78):
                m.beam((0, y, 0), (-s * 1.06, y, 0), 0.05, 0.11)
            m.beam((0, 0.3, 0), (-s * 1.04, 0.78, 0), 0.04, 0.09)
            for x in (0.03, 0.55, 1.05):
                m.beam((-s * x, 0.14, 0), (-s * x, 0.95, 0), 0.07)


@building
def fence_gate_1(m):
    fence_with_gate(m, 0)


@building
def fence_gate_open_1(m):
    fence_with_gate(m, 80)


# --- Decorations -----------------------------------------------------------------------------

def paving(m, w):
    """Flat stones in the ground, with round ends so that pieces join at any angle."""
    m.repeats = w
    m.box(0, -0.06, 0, w, 0.1, 1.7, "cobble", skip="d")
    for s in (-1, 1):
        m.disc((s * w / 2, 0.036, 0), (0, 1, 0), 1.0, 14, "cobble")
        m.box(0, -0.06, s * 0.92, w, 0.115, 0.17, "ashlar", skip="d", tint=PALE)


@building
def pavement_1(m):
    paving(m, 6)


@building
def pavement_short_1(m):
    paving(m, 3)


@building
def flag_1(m):
    m.tube((0, 0, 0), (0, 0.22, 0), 0.55, 0.52, 8, "ashlar", around=True, caps="b", tint=PALE)
    m.tube((0, 0.22, 0), (0, 0.5, 0), 0.32, 0.26, 8, "ashlar", around=True, caps="b")
    flag(m, 0, 0.4, 0, 4.4, 1.35)


@building
def fountain_1(m):
    water = (0.32, 0.62, 0.8)
    m.tube((0, 0, 0), (0, 0.14, 0), 2.15, 2.1, 12, "ashlar", around=True, caps="b", tint=PALE)
    m.tube((0, 0.14, 0), (0, 0.62, 0), 1.75, 1.75, 12, "ashlar", around=True)
    m.tube((0, 0.62, 0), (0, 0.74, 0), 1.86, 1.86, 12, "ashlar", around=True, tint=PALE)
    m.tube((0, 0.74, 0), (0, 0.7401, 0), 1.86, 1.5, 12, "ashlar", around=True, tint=PALE)
    m.tube((0, 0.55, 0), (0, 0.74, 0), 1.5, 1.5, 12, "ashlar", around=True)
    m.disc((0, 0.66, 0), (0, 1, 0), 1.52, 12, "cloth", tint=water)
    m.tube((0, 0.3, 0), (0, 0.95, 0), 0.34, 0.26, 8, "ashlar", around=True, tint=PALE)
    m.tube((0, 0.95, 0), (0, 1.5, 0), 0.2, 0.18, 8, "ashlar", around=True)
    m.tube((0, 1.5, 0), (0, 1.72, 0), 0.22, 0.86, 12, "ashlar", around=True, tint=PALE)
    m.tube((0, 1.72, 0), (0, 1.8, 0), 0.86, 0.86, 12, "ashlar", around=True, tint=PALE)
    m.disc((0, 1.78, 0), (0, 1, 0), 0.84, 12, "cloth", tint=water)
    m.tube((0, 1.7, 0), (0, 2.15, 0), 0.12, 0.09, 6, "ashlar", tint=PALE)
    m.tube((0, 2.15, 0), (0, 2.42, 0), 0.05, 0.16, 7, "gold", caps="b")
    for k in range(6):  # threads of water from the bowl to the basin
        a = 2 * math.pi * k / 6 + 0.3
        c, s = math.cos(a), math.sin(a)
        path = [(0.87, 1.76), (1.0, 1.62), (1.08, 1.25), (1.12, 0.66)]
        for (r0, y0), (r1, y1) in zip(path, path[1:]):
            m.tube((c * r0, y0, s * r0), (c * r1, y1, s * r1), 0.035, sides=4, mat="cloth", tint=(0.6, 0.85, 0.98))


@building
def decorative_tree_1(m):
    for k in range(9):
        a = 2 * math.pi * k / 9
        m.box(math.cos(a) * 0.62, -0.04, math.sin(a) * 0.62, 0.34, 0.24, 0.3, "ashlar", taper=0.04, tint=PALE)
    m.disc((0, 0.06, 0), (0, 1, 0), 0.6, 9, "soil")
    m.trunk([(0, -0.1, 0), (0, 0.5, 0), (0, 3.6, 0)], [0.13, 0.1, 0.03], 6)
    for k in range(9):  # a cypress: slim and high
        t = k / 8
        crown(m, 0, 0.95 + 3.0 * t, 0, 0.66 * (1 - 0.62 * t ** 1.6), "olive", 8, (0.72, 0.95, 0.7), flat=1.5)


# What the builders plant. Once it is planted, a plant from the list below grows in its place.

def planted(m, r):
    m.disc((0, 0.05, 0), (0, 1, 0), r, 9, "soil")
    m.tube((0, 0, 0), (0, 0.05, 0), r * 1.15, r, 9, "soil", around=True)


@building
def fruit_bush_1(m):
    planted(m, 0.9)
    berry_bush_2(m)


@building
def planted_tree_1(m):
    planted(m, 0.5)
    young_tree_1(m)
    m.tube((0.16, 0, 0), (0.16, 1.2, 0), 0.03, sides=5, mat="timber")


# --- Trees and plants ---------------------------------------------------------------------------------

def crown(m, x, y, z, r, cell, cards, tint=WHITE, flat=0.8):
    """Leaf cards spread over a ball, shaded from its middle: dark below and inside, light on top."""
    for k in range(cards):
        up = 1 - 2 * (k + 0.5) / cards
        a = k * 2.399963 + m.vary(-0.3, 0.3)
        side = math.sqrt(1 - up * up)
        out = np.array([math.cos(a) * side, up, math.sin(a) * side])
        centre = np.array([x, y, z]) + out * np.array([r, r * flat, r]) * 0.55
        facing = unit(out + np.array([m.vary(-0.5, 0.5), 0.35 + m.vary(-0.3, 0.3), m.vary(-0.5, 0.5)]))
        u = unit(np.cross(UP, facing))
        v = np.cross(facing, u)
        spin = m.vary(0, 6.28)
        u, v = u * math.cos(spin) + v * math.sin(spin), v * math.cos(spin) - u * math.sin(spin)
        s = r * m.vary(0.7, 0.88)
        points = [centre - u * s - v * s, centre + u * s - v * s, centre + u * s + v * s, centre - u * s + v * s]
        normals = [unit(unit(p - np.array([x, y - r * 0.4, z])) + UP * 0.25) for p in points]
        shades = [0.5 + 0.55 * float(np.clip((p[1] - y) / (r * flat) * 0.5 + 0.5, 0, 1)) for p in points]
        m.leaf_card(points, cell, tint, normals, shades)


def broadleaf(m, h, balls, cell, r, tint=WHITE, cards=9):
    bend = m.vary(-0.25, 0.25)
    m.trunk([(0, -0.1, 0), (0.03, 0.35, 0), (bend * 0.5, h * 0.5, 0.05), (bend, h, 0)], [r * 1.7, r, r * 0.8, r * 0.5], 6)
    for x, y, z, size in balls:
        m.trunk([(bend * 0.5, h * 0.55, 0.05), (x * 0.7, y - size * 0.3, z * 0.7)], [r * 0.5, r * 0.2], 4)
        crown(m, x, y, z, size, cell, cards, tuple(c * m.vary(0.9, 1.08) for c in tint))


@nature
def oak_1(m):
    broadleaf(m, 2.6, [(0, 4.3, 0, 1.75), (-1.2, 3.4, 0.3, 1.3), (1.2, 3.5, -0.2, 1.35), (0.1, 3.3, 1.2, 1.2), (-0.1, 3.4, -1.2, 1.2)], "oak", 0.24)


@nature
def oak_2(m):
    broadleaf(m, 3.2, [(0.1, 5.3, 0, 1.5), (-0.8, 4.2, 0.5, 1.4), (0.9, 4.0, 0.2, 1.35), (0, 4.1, -0.9, 1.3)], "oak", 0.21, (1.12, 1.0, 0.8))


@nature
def oak_3(m):
    broadleaf(m, 1.9, [(0, 3.2, 0, 1.35), (-0.8, 2.6, -0.3, 1.0), (0.8, 2.6, 0.4, 1.05)], "oak", 0.16, (0.85, 1.0, 0.8))


def conifer(m, h, spread, tiers, tint=WHITE):
    m.trunk([(0, -0.1, 0), (0, 0.4, 0), (0, h * 0.95, 0)], [h * 0.045, h * 0.03, 0.02], 6)
    for k in range(tiers):
        t = k / (tiers - 1)
        y, reach = h * (0.2 + 0.72 * t), spread * (1 - t) ** 0.8 + 0.28
        count = 6 if t < 0.5 else 5
        shade = 0.62 + 0.46 * t
        for j in range(count):
            a = 2 * math.pi * (j + 0.5 * (k % 2)) / count + m.vary(-0.15, 0.15)
            d, side = np.array([math.cos(a), 0, math.sin(a)]), np.array([-math.sin(a), 0, math.cos(a)])
            r, drop = reach * m.vary(0.9, 1.1), reach * m.vary(0.3, 0.45)
            wide = r * 0.62
            root, tip = np.array([0, y + 0.12 * r, 0]), np.array([0, y - drop, 0]) + d * r
            points = [root + side * wide, root - side * wide, tip - side * wide, tip + side * wide]
            # The picture's stem runs from its left edge to its right edge.
            order = [points[1], points[2], points[3], points[0]]
            normals = [unit(UP * 0.8 + d * q) for q in (0.2, 1.0, 1.0, 0.2)]
            m.leaf_card(order, "pine", tuple(c * m.vary(0.92, 1.06) for c in tint), normals,
                        [shade * q for q in (0.62, 1.12, 1.12, 0.62)])


@nature
def pine_1(m):
    conifer(m, 6.8, 1.9, 8)


@nature
def pine_2(m):
    conifer(m, 5.2, 1.6, 7, (0.92, 1.0, 0.9))


@nature
def pine_3(m):
    conifer(m, 3.4, 1.2, 5, (1.1, 1.1, 0.95))


@nature
def olive_1(m):
    m.trunk([(0, -0.1, 0), (0.05, 0.3, 0), (-0.15, 0.9, 0.05), (0.2, 1.6, 0)], [0.42, 0.26, 0.22, 0.13], 6)
    for x, y, z, r in ((0.2, 2.6, 0, 1.1), (-0.8, 2.15, 0.2, 0.9), (0.9, 2.1, -0.3, 0.85), (0.1, 2.1, 0.8, 0.8)):
        m.trunk([(0, 1.2, 0), (x * 0.7, y - 0.3, z * 0.7)], [0.12, 0.05], 4)
        crown(m, x, y, z, r, "olive", 8)


@nature
def olive_2(m):
    m.trunk([(0, -0.1, 0), (0, 0.3, 0), (0.2, 1.0, 0), (0, 1.8, 0.1)], [0.32, 0.2, 0.17, 0.1], 6)
    for x, y, z, r in ((0, 2.7, 0.1, 1.0), (0.6, 2.1, 0.3, 0.8), (-0.6, 2.2, -0.2, 0.8)):
        crown(m, x, y, z, r, "olive", 8)


@nature
def young_tree_1(m):
    m.trunk([(0, -0.05, 0), (0.03, 0.7, 0), (0, 1.3, 0)], [0.06, 0.045, 0.03], 5)
    crown(m, 0, 1.6, 0, 0.7, "oak", 7, (1.1, 1.1, 0.9))


@nature
def berry_bush_1(m):
    for x, z, r in ((0, 0, 0.75), (0.55, 0.25, 0.55), (-0.5, 0.2, 0.55)):
        crown(m, x, r * 0.72, z, r, "berry", 8, flat=0.85)


@nature
def berry_bush_2(m):
    for x, z, r in ((0.1, 0, 0.62), (-0.45, -0.1, 0.5)):
        crown(m, x, r * 0.72, z, r, "berry", 8, flat=0.85)


@nature
def tree_stump_1(m):
    m.tube((0, 0, 0), (0, 0.45, 0), 0.34, 0.24, 8, "bark", caps="b")
    for k in range(4):
        a = k * 1.6 + 0.3
        m.tube((math.cos(a) * 0.55, 0.0, math.sin(a) * 0.55), (math.cos(a) * 0.15, 0.25, math.sin(a) * 0.15), 0.05, 0.12, 5, "bark")


@nature
def tree_stump_2(m):
    m.tube((0, 0, 0), (0, 0.4, 0), 0.32, 0.24, 8, "bark", caps="b")
    with m.at(0.4, 0.2, 0.7, turn=12):
        m.tube((-1.6, 0, 0), (1.5, 0.02, 0), 0.23, 0.17, 7, "bark", caps="ab")
        m.tube((0.4, 0.1, 0), (0.65, 0.55, 0.1), 0.06, 0.04, 5, "bark", caps="b")


@nature
def grass_1(m):
    for k in range(3):
        a = k * math.pi / 3 + 0.2
        c, s = math.cos(a) * 0.45, math.sin(a) * 0.45
        m.leaf_card([(-c, 0, -s), (c, 0, s), (c, 0.55, s), (-c, 0.55, -s)], "grass", normals=[(0, 1, 0)] * 4, shades=[0.7, 0.7, 1.05, 1.05])


# --- Rocks and deposits ------------------------------------------------------------------------------------

@nature
def rock_1(m):
    rock(m, 0, 0, 0.7)
    rock(m, 0.75, 0.35, 0.35)


@nature
def rock_2(m):
    rock(m, 0, 0, 0.45)


@nature
def stone_deposit_1(m):
    pale = (1.0, 0.98, 0.93)
    for x, z, r, q in ((0, -0.3, 1.25, 1.05), (1.25, 0.2, 0.85, 0.8), (-1.2, 0.1, 0.9, 0.95), (0.4, 1.0, 0.65, 0.7), (-0.6, 1.1, 0.45, 0.7)):
        rock(m, x, z, r, squash=q, tint=pale, sides=6, rings=3)
    for x, z, t in ((1.3, 1.35, 15), (0.95, 1.7, -30), (-1.5, 1.3, 40)):
        with m.at(x, 0, z, turn=t):
            m.box(0, 0, 0, 0.5, 0.3, 0.36, "ashlar", tint=PALE)


@nature
def stone_deposit_2(m):
    pale = (1.0, 0.98, 0.93)
    for x, z, r, q in ((0.2, 0, 0.95, 0.9), (-0.85, 0.3, 0.65, 0.8), (0.7, 0.85, 0.45, 0.7)):
        rock(m, x, z, r, squash=q, tint=pale, sides=6, rings=3)


@nature
def iron_deposit_1(m):
    for x, z, r, q in ((0, -0.3, 1.2, 1.15), (1.15, 0.15, 0.85, 0.95), (-1.15, 0.2, 0.8, 0.85), (0.3, 1.0, 0.6, 0.75), (-0.7, 1.15, 0.4, 0.7)):
        rock(m, x, z, r, mat="ore", squash=q, sides=6, rings=3, tint=(1.15, 1.05, 1.0))


@nature
def iron_deposit_2(m):
    for x, z, r, q in ((0.2, 0, 0.9, 1.0), (-0.8, 0.3, 0.6, 0.85), (0.6, 0.85, 0.45, 0.7)):
        rock(m, x, z, r, mat="ore", squash=q, sides=6, rings=3, tint=(1.15, 1.05, 1.0))


# --- Ruins and books -------------------------------------------------------------------------

MOSS = (0.83, 0.86, 0.72)


def broken_wall(m, w, heights, z=0):
    """A wall whose top is broken off in steps."""
    part = w / len(heights)
    for i, h in enumerate(heights):
        m.box(-w / 2 + part * (i + 0.5), -0.1, z, part, h + 0.1, 0.5, "ashlar", tint=MOSS if i % 2 else (0.8, 0.8, 0.74))


def fallen_stones(m, places):
    for x, z, turn, size in places:
        with m.at(x, -0.05, z, turn=turn, tilt=m.vary(-12, 12), roll=m.vary(-12, 12)):
            m.box(0, 0, 0, 0.7 * size, 0.4 * size, 0.45 * size, "ashlar", skip="", tint=MOSS)


@nature
def ruin_1(m):
    """The corner of a temple that nobody knows any more."""
    m.box(0, -0.1, 0, 7.0, 0.32, 5.6, "ashlar", top="cobble", tint=MOSS)
    with m.at(0, 0.2, -2.4):
        broken_wall(m, 6.0, [2.7, 3.1, 2.2, 1.4, 0.8, 0.4])
    with m.at(-2.9, 0.2, -0.2, turn=90):
        broken_wall(m, 4.0, [0.5, 1.1, 1.9, 2.7])
    column(m, -1.2, 1.9, 0.2, 2.6, 0.24, 9)
    column(m, 2.6, 1.9, 0.2, 1.1, 0.24, 9)
    m.tube((1.1, 0.42, 0.8), (3.1, 0.42, -0.5), 0.23, 0.21, 9, "ashlar", around=True, caps="ab", tint=MOSS)
    fallen_stones(m, [(3.9, 1.9, 20, 1), (3.3, 3.2, 70, 0.8), (-3.9, 2.7, 10, 1), (1.8, -1.4, 40, 0.8), (-0.6, 3.3, 130, 0.7)])


@nature
def ruin_2(m):
    """A round tower that fell."""
    for k in range(11):
        a = math.radians(-60 + k * 27)
        h = (0.6, 1.3, 2.4, 3.4, 3.9, 3.5, 2.6, 1.9, 1.0, 0.6, 0.35)[k]
        with m.at(math.cos(a) * 2.6, 0, -math.sin(a) * 2.6, turn=math.degrees(a) + 90):
            m.box(0, -0.1, 0, 1.3, h + 0.1, 0.55, "rubble", tint=MOSS)
    m.disc((0, 0.05, 0), (0, 1, 0), 2.5, 12, "cobble", tint=MOSS)
    fallen_stones(m, [(2.4, 2.7, 20, 1.1), (3.5, 1.6, 75, 0.9), (1.2, 3.6, 110, 0.8), (0.6, 0.9, 40, 0.8), (-3.4, 2.8, 15, 1), (4.2, 3.0, 50, 0.6)])
    m.beam((-1.2, 0.1, 0.6), (0.9, 1.7, -1.5), 0.2)


def open_book(m, size=1.0):
    page = (0.97, 0.9, 0.72)
    for s in (-1, 1):
        with m.at(0, 0, 0, roll=s * 9):
            m.box(s * 0.24 * size, 0, 0, 0.5 * size, 0.04 * size, 0.62 * size, "cloth", skip="", tint=(0.5, 0.12, 0.08))
            m.box(s * 0.23 * size, 0.04 * size, 0, 0.44 * size, 0.07 * size, 0.55 * size, "cloth", tint=page)


@nature
def book_1(m):
    """An open book on a stone, big enough to be seen from above."""
    m.tube((0, -0.05, 0), (0, 0.16, 0), 0.62, 0.58, 8, "ashlar", around=True, caps="b", tint=PALE)
    m.box(0, 0.16, 0, 0.6, 0.62, 0.45, "ashlar", taper=0.05, tint=PALE)
    m.box(0, 0.78, 0, 0.95, 0.1, 0.75, "gold", skip="")
    with m.at(0, 0.9, 0, tilt=20):
        open_book(m, 1.15)


@nature
def carried_book_1(m):
    """Closed, in a hand."""
    m.box(0, -0.02, 0.08, 0.3, 0.09, 0.4, "cloth", skip="", tint=(0.5, 0.12, 0.08))
    m.box(0.02, 0.0, 0.08, 0.29, 0.05, 0.37, "cloth", skip="", tint=(0.97, 0.9, 0.72))


# --- What books open. Plots 10 x 9 m ---------------------------------------------------------

@building
def house_of_healing_1(m):
    m.box(0, 0, 0, 8.4, 0.2, 7.6, "ashlar", top="cobble", tint=PALE)
    w, d, h = 6.4, 3.6, 2.7
    with m.at(0, 0.2, -1.7):
        m.box(0, 0, 0, w, h, d, "plaster", tint=CREAM)
        gable_wall(m, w, d, h, 1.7, "plaster", CREAM)
        gable_roof(m, w, d, h, 1.7, "tiles", over=0.4, side=0.3)
        for turn, width in around(m, w, d):
            for x in ((-2.2, 2.2) if turn in (0, 180) else (-0.8, 0.8)):
                window(m, x, 1.0, 0.7, 1.0)
        with m.at(0, 0, d / 2):
            arch(m, 0, 0, 1.2, 2.1, "planks", 0.17, 0.1, bars=True)
            for x in (-2.9, -1.1, 1.1, 2.9):
                column(m, x, 1.5, 0, 2.05, 0.17, 8)
            m.box(0, 2.05, 1.5, 6.2, 0.2, 0.42, "ashlar", skip="", tint=PALE)
            lean_to(m, w, 1.7, 2.62, 2.25, "tiles", 0.2, 0.08)
    with m.at(0, 0.2, 0):
        for x in (-2.9, 2.9):  # beds of herbs
            m.box(x, 0, 2.4, 1.9, 0.3, 1.3, "timber", top="soil")
            for i in range(4):
                for k in range(3):
                    with m.at(x - 0.66 + i * 0.44, 0.28, 2.0 + k * 0.4, turn=m.vary(0, 180)):
                        crown(m, 0, 0.12, 0, 0.24, ("olive", "flower", "oak")[k], 5)
        bench(m, 0, 2.9, 1.5)
        m.tube((0, 0, 1.5), (0, 0.55, 1.5), 0.32, 0.36, 9, "ashlar", tint=PALE)
        m.disc((0, 0.5, 1.5), (0, 1, 0), 0.3, 9, "cloth", tint=(0.32, 0.62, 0.8))
        flag(m, 3.7, 0, 0.8, 3.6, 0.8)


@building
def library_1(m):
    m.box(0, 0, 0, 8.6, 0.25, 7.8, "ashlar", top="cobble", tint=PALE)
    w, d, h = 7.0, 4.2, 3.4
    with m.at(0, 0.25, -1.6):
        m.box(0, 0, 0, w, h, d, "ashlar", tint=CREAM)
        m.box(0, h - 0.4, 0, w + 0.08, 0.2, d + 0.08, "cloth", skip="ud", team=True)
        m.box(0, h - 0.2, 0, w + 0.24, 0.2, d + 0.24, "ashlar", skip="", tint=PALE)
        hip_roof(m, w, d, h, 1.6, "tiles", over=0.35)
        for turn, width in around(m, w, d):
            if turn != 0:
                for x in ((-2.4, -0.8, 0.8, 2.4) if turn == 180 else (-1.1, 1.1)):
                    arch(m, x, 1.0, 0.75, 1.7, "dark", 0.14, 0.1, sides=6)
        with m.at(0, 0, d / 2):  # the front of a temple, with four columns
            arch(m, 0, 0, 1.3, 2.3, "planks", 0.18, 0.1, bars=True)
            for x in (-2.5, 2.5):
                arch(m, x, 0.8, 0.8, 1.5, "dark", 0.13, 0.1, sides=6)
            for x in (-2.0, -0.95, 0.95, 2.0):
                column(m, x, 1.5, 0, 2.7, 0.21, 9)
            m.box(0, 2.7, 0.8, 4.8, 0.34, 1.9, "ashlar", skip="", tint=PALE)
            with m.at(0, 0, 0.8, turn=90):
                gable_wall(m, 1.9, 4.8, 3.04, 0.95, "ashlar", CREAM)
                gable_roof(m, 1.9, 4.8, 3.04, 0.95, "tiles", over=0.15, side=0.15, thick=0.1)
            with m.at(0, 3.32, 1.78, tilt=78):
                open_book(m, 0.75)
    with m.at(0, 0.25, 0):
        reading_desk(m, -3.0, 2.9, 25)
        reading_desk(m, 3.0, 2.9, -25)
        bench(m, -1.5, 3.2, 1.2)
        bench(m, 1.5, 3.2, 1.2)


# --- Output ------------------------------------------------------------------

def main():
    folder, *wanted = sys.argv[sys.argv.index("--") + 1:]
    credit = "Original work for Tiny-ad, made by tools/build_world.py"
    for group in ("buildings", "nature"):
        Path(folder, group).mkdir(exist_ok=True)
    for group, kinds in (("buildings", BUILDINGS), ("nature", NATURE)):
        for kind, functions in kinds.items():
            if wanted and kind not in wanted:
                continue
            models = {}
            for number, function in enumerate(functions, 1):
                model = Model(seed=number * 31 + len(kind))
                function(model)
                model.soft_shadows()
                models[("variant_" if group == "nature" else "level_") + str(number)] = model
            export(models, Path(folder) / group / f"{kind}.glb", credit)
            print(f"{kind}: " + ", ".join(str(model.triangles()) for model in models.values()) + " triangles")


main()
