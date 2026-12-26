#!/usr/bin/env python3
"""Convert the wild animals of 0 A.D. for the game.

Usage: python3 tools/build_animals.py ART_DIR assets/animals

ART_DIR is 0 A.D.'s public/art folder. Writes for each animal KIND.glb, with its body and its
movements, and its coats as KIND_1.png and so on. The game puts a coat on, so the .glb has none.
The antlers of the deer always wear the first one.
Prints how far an animal comes in one round of a movement, for "steps" in data/animals.json.
Needs Pillow.

The models, movements and textures are by Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/
"""
import sys
from pathlib import Path

from PIL import Image

from actor_to_glb import Glb, Mesh, compiled, inverse_matrix, local_pose, read_animation, read_skeleton

# clips: name in the game: (file, seconds for one round). They are those of 0 A.D.'s actors, at the same pace.
# steps: the bone that touches the ground, to measure how far one round goes.
ANIMALS = {
    "hare": {
        "mesh": "skeletal/rabbit_01", "skeleton": "deer", "foot": "l_finger",
        "coats": ["animal_rabbit_01.png", "animal_rabbit_02.png", "animal_rabbit_03.png", "animal_rabbit_04.png"],
        "clips": {"idle-loop": ("rabbit_idle_01", 1.6), "graze-loop": ("rabbit_idle_03", 1.6), "walk-loop": ("rabbit_walk", 0.93),
                  "run-loop": ("rabbit_walk", 0.93), "death": ("rabbit_death", 0.8)}},
    "deer": {
        "mesh": "skeletal/deer_mesh", "skeleton": "deer", "foot": "l_finger",
        "coats": ["animal_deer_01.png", "animal_deer_02.png", "animal_deer_03.png"], "antlers": "props/deer_antlers",
        "clips": {"idle-loop": ("deer_idle_01", 3.2), "graze-loop": ("deer_idle_04", 3.2), "walk-loop": ("deer_walk_01", 1.0),
                  "run-loop": ("deer_run_01", 1.43), "death": ("deer_death_01", 0.9)}},
    "sheep": {
        "mesh": "skeletal/sheep", "skeleton": "sheep", "foot": "Hand_Left",
        "coats": ["animal_sheep_no_player_color_a.dds"],
        "clips": {"idle-loop": ("sheep_idle_01", 2.4), "graze-loop": ("sheep_idle_02", 1.6), "walk-loop": ("sheep_walk", 0.73),
                  "run-loop": ("sheep_run", 0.33), "death": ("sheep_death", 0.9)}},
}


def measure(frames, foot):
    """How far the ground goes back below a foot that stands on it, in one round."""
    places = [frame[foot][0] for frame in frames]
    low = min(p[1] for p in places)
    high = max(p[1] for p in places)
    back = [a[2] - b[2] for a, b in zip(places, places[1:] + places[:1]) if a[1] < low + 0.3 * (high - low) and a[2] > b[2]]
    return sum(back) / max(len(back), 1) * len(frames)


def convert(art, folder, kind, animal):
    names, parents = read_skeleton(art, animal["skeleton"])
    body = Mesh(compiled(art / "meshes" / f"{animal['mesh']}.dae", "pmd").read_bytes())
    glb = Glb()
    material = glb.add("materials", {"name": "coat", "pbrMetallicRoughness": {"metallicFactor": 0, "roughnessFactor": 1}})
    root = glb.node(kind)
    joints = []
    for name, parent, pose in zip(names, parents, local_pose(body.bones, parents)):
        joints.append(glb.node(name, root if parent is None else joints[parent], pose))
    skin = glb.add("skins", {"joints": joints, "skeleton": root, "inverseBindMatrices": glb.accessor(
        [inverse_matrix(bone) for bone in body.bones], "MAT4")})
    glb.node("body", root, mesh=glb.mesh("body", body, material, True), skin=skin)
    if "antlers" in animal:
        place, bone = body.points["antler"]
        antlers = Mesh(compiled(art / "meshes" / f"{animal['antlers']}.dae", "pmd").read_bytes())
        glb.node("antlers", joints[bone], place, mesh=glb.mesh("antlers", antlers, material, False))
    for name, (file, seconds) in animal["clips"].items():
        _, frames = read_animation(compiled(art / "animation/quadraped" / f"{file}.dae", "psa").read_bytes())
        loops = name.endswith("-loop")
        glb.animation(name, seconds / (len(frames) - (0 if loops else 1)), frames, parents, joints)
        if name in ("walk-loop", "run-loop"):
            print(f"{kind} {name}: {measure(frames, names.index(animal['foot'])):.2f} units a round")
    glb.save(folder / f"{kind}.glb", root)
    for number, coat in enumerate(animal["coats"], 1):
        image = Image.open(compiled(art / "textures/skins/skeletal" / coat, "dds"))
        image.convert("RGBA").convert("RGB").save(folder / f"{kind}_{number}.png")


def main():
    art, folder = Path(sys.argv[1]), Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    for kind, animal in ANIMALS.items():
        convert(art, folder, kind, animal)


if __name__ == "__main__":
    main()
