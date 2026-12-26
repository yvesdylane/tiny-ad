#!/usr/bin/env python3
"""Convert the siege machines of 0 A.D. for the game.

Usage: python3 tools/build_machines.py ART_DIR assets/machines

ART_DIR is 0 A.D.'s public/art folder. Writes KIND.glb for each machine with its movements, and
KIND_packed.glb for one that is taken apart and carried on a wagon while it moves. Their pictures
become .png files beside them. In a picture whose name begins with "team_", holes show the colour
of the player. Prints how far a machine comes in one round of its wheels, for data/buildings.json.
Needs Pillow.

The models, movements and textures are by Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/
"""
import sys
from pathlib import Path

from PIL import Image

from actor_to_glb import Glb, Mesh, compiled, inverse_matrix, local_pose, read_animation, read_skeleton

# clips: name in the game: (file, seconds for one round).
MACHINES = {
    "bolt_shooter": {
        "mesh": "props/siege_artillery/oxybeles_01", "skeleton": "oxybeles", "picture": "props/siege_artillery_01.png",
        "clips": {"idle-loop": ("siege_artillery/oxybeles_idle_01", 1), "attack": ("siege_artillery/oxybeles_attack_ranged_01", 6)}},
    "bolt_shooter_packed": {
        "mesh": "props/special/wagon_two_wheel_empty", "skeleton": "vehicle_two_wheel", "picture": "props/wooden_wagon.png",
        "wheels": "l_wheel", "cargo": ("props/special/hele_spear_packed", "structural/hele_siege.dds"),
        "clips": {"walk-loop": ("wagon_two_wheel_empty_move", 2)}},
    "battering_ram": {
        "mesh": "structural/spart_siege_ram", "skeleton": "six_wheeler", "picture": "structural/spart_siege_ram.png", "wheels": "l_mid",
        "clips": {"idle-loop": ("spart_siege_ram_idle", 1), "walk-loop": ("spart_siege_ram_move", 2), "attack": ("spart_siege_ram_attack", 1.5)}},
    "stone_thrower": {
        "mesh": "props/siege_artillery/lithobolos_med_01", "skeleton": "lithobolos_light", "picture": "props/siege_artillery_01.png",
        "clips": {"idle-loop": ("siege_artillery/lithobolos_med_idle_01", 1), "attack": ("siege_artillery/lithobolos_med_attack_ranged_01", 7)}},
    "stone_thrower_packed": {
        "mesh": "props/special/wagon_four_wheel_empty", "skeleton": "vehicle_four_wheel", "picture": "props/wooden_wagon.png",
        "wheels": "WheelLeftBack", "cargo": ("props/special/hele_rock_packed", "structural/hele_siege.dds"),
        "clips": {"walk-loop": ("wagon_four_wheel_empty_move", 2)}},
    "siege_tower": {
        "mesh": "structural/hele_siege_tower", "skeleton": "vehicle_six_wheel", "picture": "structural/hele_siege_tower.dds", "team": True,
        "wheels": "l_mid",
        "clips": {"idle-loop": ("hele_siege_tower_idle", 1), "walk-loop": ("hele_siege_tower_move", 2)}},
}


def make_material(glb, art, folder, picture, team=False):
    stem = ("team_" if team else "") + Path(picture).name.split(".")[0]
    image = Image.open(compiled(art / "textures/skins" / picture, "dds")).convert("RGBA")
    (image if team else image.convert("RGB")).save(folder / f"{stem}.png")
    source = glb.add("images", {"name": stem, "uri": f"{stem}.png"})
    return glb.add("materials", {"name": stem, "pbrMetallicRoughness": {
        "baseColorTexture": {"index": glb.add("textures", {"source": source, "sampler": 0})}, "metallicFactor": 0, "roughnessFactor": 1}})


def read_mesh(art, name):
    return Mesh(compiled(art / "meshes" / f"{name}.dae", "pmd").read_bytes())


def convert(art, folder, kind, machine):
    names, parents = read_skeleton(art, machine["skeleton"])
    body = read_mesh(art, machine["mesh"])
    if len(body.bones) != len(names):
        raise ValueError(f"{kind}: the mesh has {len(body.bones)} bones, the skeleton {len(names)}")
    glb = Glb()
    root = glb.node(kind)
    joints = []
    for name, parent, pose in zip(names, parents, local_pose(body.bones, parents)):
        joints.append(glb.node(name, root if parent is None else joints[parent], pose))
    skin = glb.add("skins", {"joints": joints, "skeleton": root, "inverseBindMatrices": glb.accessor(
        [inverse_matrix(bone) for bone in body.bones], "MAT4")})
    glb.node("body", root, mesh=glb.mesh("body", body, make_material(glb, art, folder, machine["picture"], machine.get("team")), True), skin=skin)
    if "cargo" in machine:
        file, picture = machine["cargo"]
        place, bone = body.points["cargo"]
        glb.node("cargo", root if bone == 255 else joints[bone], place, mesh=glb.mesh("cargo", read_mesh(art, file), make_material(glb, art, folder, picture), False))
    for name, (file, seconds) in machine["clips"].items():
        _, frames = read_animation(compiled(art / "animation/mechanical" / f"{file}.dae", "psa").read_bytes())
        glb.animation(name, seconds / max(len(frames) - (0 if name.endswith("-loop") else 1), 1), frames, parents, joints)
    for axis, letter in enumerate("xyz"):
        side = [v[axis] for v in body.vertices]
        print(f"{kind}: {letter} from {min(side):.1f} to {max(side):.1f}")
    if "wheels" in machine:
        height = body.bones[names.index(machine["wheels"])][0][1]
        print(f"{kind}: {2 * 3.1416 * height:.2f} units a round. Points: {', '.join(f'{n} {tuple(round(c, 1) for c in p[0][0])}' for n, p in body.points.items())}")
    else:
        print(f"{kind}: points: {', '.join(f'{n} {tuple(round(c, 1) for c in p[0][0])}' for n, p in body.points.items())}")
    glb.save(folder / f"{kind}.glb", root)


def main():
    art, folder = Path(sys.argv[1]), Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    for kind, machine in MACHINES.items():
        convert(art, folder, kind, machine)


if __name__ == "__main__":
    main()
