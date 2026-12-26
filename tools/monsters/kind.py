"""What belongs to every monster, and small shapes that several have."""
import math
from dataclasses import dataclass, field

import numpy as np

from .rig import Rig
from .shape import Shape, unit, vec


@dataclass
class Kind:
    shape: Shape
    rig: Rig
    clips: dict  # name: (seconds, how to pose it)
    rounds: dict = field(default_factory=dict)  # how far it comes in one round of a movement, in the units of the sketch
    size: float = 2.5  # how much larger than the sketch, 2.5 is right beside a citizen
    triangles: int = 2600
    cell: float = .012  # how fine the shapes are measured
    picture: int = 512
    scales: float = 0
    grain: float = 1  # more for finer hair
    shrink: float = 1  # for the large ones: measured and painted as if they were so much smaller


def eye(s, centre, r, colour="#1a120c", lid=None):
    if lid:
        s.ell(vec(*centre) + vec(-r * .1, r * .35, 0), (r * 1.9, r * 1.25, r * .9), lid, r * .8)
    s.ell(centre, (r, r, r), colour, 0)


def toes(s, place, colour):
    x, y, z = place
    for t in (-.022, 0, .022):
        s.cap((x, y, z + t * .6), .012, (x + .065, y - .012, z + t * 1.6), .006, colour, .008)


def paw(s, place, r, colour):
    x, y, z = place
    s.ell((x + r * .7, r * .72, z), (r * 1.7, r * .8, r * 1.15), colour, r * .8, .02)
    for t in (-.62, 0, .62):
        s.ell((x + r * 2.0, r * .5, z + t * r), (r * .62, r * .46, r * .36), colour, r * .15)
        s.cap((x + r * 2.4, r * .5, z + t * r), r * .13, (x + r * 2.95, r * .18, z + t * r), r * .04, "#2a221a", .002)


def feather(s, root, way, length, number, colour, other="#59402a", end="#3a281c"):
    """Flat, a bit lower than the one before, so that they lie over each other."""
    way = unit(way)
    side = unit(np.cross(way, vec(0, 1, 0))) * .078
    root = root - vec(0, .006 * (number % 2), 0)
    a, b = root + way * length * .84, root + way * length
    tone = other if number % 2 else colour
    s.tri(root + side * .6, root - side * .6, a + side, .012, tone, .006, .12, way)
    s.tri(root - side * .6, a + side, a - side, .012, tone, .006, .12, way)
    s.tri(a + side, a - side, b, .012, end, .006, .08, way)
