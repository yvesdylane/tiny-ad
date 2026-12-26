#!/usr/bin/env python3
"""Make the models of our own monsters, for those that 0 A.D. does not have.

Usage: python3 tools/build_monsters.py assets/animals [KIND ...]

Writes for each monster KIND.glb, with its body and its movements, and its coat as KIND_1.png.
Also the places where they live and what their skills leave on others, as NAME.glb and NAME.png.
What they look like and how they move is in tools/monsters/. Prints how far one comes in
one round of a movement, for "steps" in data/creatures.json.
Needs numpy, scipy, scikit-image, fast-simplification, xatlas and Pillow.
"""
import sys
from pathlib import Path

from monsters import lairs
from monsters.areas import AREAS
from monsters.beasts import BEASTS
from monsters.bosses import BOSSES
from monsters.peoples import PEOPLES
from monsters.rig import save
from monsters.shape import bake, unfold
from monsters.towns import TOWNS

KINDS = {**BEASTS, **PEOPLES, **BOSSES}
THINGS = {**lairs.LAIRS, **AREAS, **TOWNS}


def build(folder, name):
    kind = KINDS[name]()
    kind.shape.shrink(kind.shrink)
    points, faces, normals, field = kind.shape.mesh(kind.triangles, kind.cell)
    points, faces, normals, places = unfold(points, faces, normals, kind.picture)
    weights = kind.rig.weights(points / kind.shrink, kind.shape.limbs_at(points))
    bake(kind.shape, points, faces, normals, places, field, kind.picture, kind.scales, len(name), kind.grain).save(folder / f"{name}_1.png")
    save(folder / f"{name}.glb", name, kind.rig, kind.size, points / kind.shrink, faces, normals, places, weights, kind.clips)
    print(f"{name}: {len(faces)} triangles, {len(kind.rig.bones)} bones, steps " +
          ", ".join(f"{move} {far * kind.size:.2f}" for move, far in kind.rounds.items()))


def main():
    folder = Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for name in sys.argv[2:] or [*KINDS, *THINGS]:
        if name in KINDS:
            build(folder, name)
        else:
            lairs.build(folder, THINGS[name])


if __name__ == "__main__":
    main()
