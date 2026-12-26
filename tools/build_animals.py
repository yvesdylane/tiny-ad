#!/usr/bin/env python3
"""Convert the wild animals of 0 A.D. for the game.

Usage: python3 tools/build_animals.py ART_DIR assets/animals [KIND ...]

ART_DIR is 0 A.D.'s public/art folder. Writes for each animal KIND.glb, with its body and its
movements, and its coats as KIND_1.png and so on. The game puts a coat on, so the .glb has none.
The antlers of the deer always wear the first one. The mane and tail of a horse have
KIND_hair_1.png and so on, one for each coat, with holes between the hairs.
Prints how far an animal comes in one round of a movement, for "steps" in data/creatures.json.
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
    "horse": {
        "mesh": "skeletal/horse_celtic", "skeleton": "horse", "foot": "l_hoof",
        "coats": ["horse_brown.png", "horse_tan.png", "horse_cherrybay.png", "horse_gray.png"],
        "hair": ["props/horse/hair_mane_01", "props/horse/hair_tail_01"],
        "hair_coats": ["hair_black.png", "hair_brown.png", "hair_black.png", "hair_gray.png"],
        "clips": {"idle-loop": ("horse_idle_02", 2.46), "graze-loop": ("horse_idle_01", 2.46), "walk-loop": ("horse_walk", 1.63),
                  "run-loop": ("horse_gallop", 0.5), "attack": ("horse_attack_01", 1.2), "death": ("horse_death_01", 1.9)}},
    "boar": {
        "mesh": "skeletal/animal_boar", "skeleton": "boar", "foot": "Boar_Front_Foot_Left",
        "coats": ["animal_boar_01.png"],
        "clips": {"idle-loop": ("animal_boar_idle_02", 6.3), "graze-loop": ("animal_boar_idle_01", 6.3), "walk-loop": ("animal_boar_walk_01", 1.0),
                  "run-loop": ("animal_boar_run_01", 0.5), "attack": ("animal_boar_attack_01", 0.6), "death": ("animal_boar_death_01", 1.2)}},
    "aurochs": {
        "mesh": "skeletal/auroch_a", "skeleton": "bovidae_skeleton", "foot": "Bovidae_FrontFoot_left",
        "coats": ["animal_cattle_black.png"],
        "clips": {"idle-loop": ("bovidae_idle_a", 3.3), "graze-loop": ("bovidae_feeding", 10), "walk-loop": ("bovidae_walk_relax", 2.27),
                  "run-loop": ("bovidae_run", 0.8), "attack": ("bovidae_attack", 1.2), "death": ("bovidae_death_a", 1.6)}},
    "bear": {
        "mesh": "skeletal/bear", "skeleton": "ursidae_armature", "foot": "Ursidae_Paw_L",
        "coats": ["animal_bear_brown.png", "animal_bear_black.png"],
        "clips": {"idle-loop": ("bear_idle_01", 2.46), "graze-loop": ("bear_idle_02", 3.3), "warn-loop": ("bear_attack_02", 1.97), "walk-loop": ("bear_walk", 1.3),
                  "run-loop": ("bear_run", 0.97), "attack": ("bear_attack_01", 0.97), "death": ("bear_death_01", 1.36)}},
    "wolf": {
        "mesh": "skeletal/wolf", "skeleton": "wolf", "foot": "FrontToe_L",
        "coats": ["animal_wolf_grey.png", "animal_wolf.png"],
        "clips": {"idle-loop": ("wolf_idle_03", 9.2), "graze-loop": ("wolf_idle_02", 5.9), "walk-loop": ("wolf_walk", 1.93),
                  "run-loop": ("wolf_run", 0.77), "attack": ("wolf_attack_01", 1.3), "death": ("wolf_death_01", 0.9)}},
    # Only in the animal pen, with the sheep
    "goat": {
        "mesh": "skeletal/goat", "skeleton": "goat", "foot": "foot_front_l",
        "coats": ["animal_goat_white.png", "animal_goat.png", "animal_goat_grey.png", "animal_goat_black.png"],
        "clips": {"idle-loop": ("goat_idle_01", 3.2), "graze-loop": ("goat_idle_02", 3.2), "walk-loop": ("goat_walk", 1.33), "death": ("goat_death", 0.9)}},
    "pig": {
        "mesh": "skeletal/pig", "skeleton": "boar", "foot": "Boar_Front_Foot_Left",
        "coats": ["animal_pig_01.png", "animal_pig_02.png", "animal_pig_03.png"],
        "clips": {"idle-loop": ("animal_pig_idle_01", 6.3), "graze-loop": ("animal_pig_feeding_01", 6.3), "walk-loop": ("animal_pig_walk_01", 1.0), "death": ("animal_pig_death_01", 1.2)}},
    "cow": {
        "mesh": "skeletal/cattle_female_a", "skeleton": "bovidae_skeleton", "foot": "Bovidae_FrontFoot_left",
        "coats": ["animal_cattle_black_and_white.png", "animal_cattle_beige.png", "animal_zebu_white_and_brown.png"],
        "clips": {"idle-loop": ("bovidae_idle_a", 3.3), "graze-loop": ("bovidae_feeding", 10), "walk-loop": ("bovidae_walk_relax", 2.27), "death": ("bovidae_death_a", 1.6)}},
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
    for number, hair in enumerate(animal.get("hair", []), 1):
        mesh = Mesh(compiled(art / "meshes" / f"{hair}.dae", "pmd").read_bytes())
        place, bone = body.points["hair"]
        moves = len(mesh.bones) == len(joints)  # it has the horse's bones, or hangs on one of them
        glb.node(f"hair_{number}", root if moves else joints[bone], None if moves else place,
                 mesh=glb.mesh(f"hair_{number}", mesh, material, moves), **({"skin": skin} if moves else {}))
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
    for number, coat in enumerate(animal.get("hair_coats", []), 1):
        Image.open(compiled(art / "textures/skins/props/horse" / coat, "dds")).convert("RGBA").save(folder / f"{kind}_hair_{number}.png")


def main():
    art, folder = Path(sys.argv[1]), Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    for kind in sys.argv[3:] or ANIMALS:
        convert(art, folder, kind, ANIMALS[kind])


if __name__ == "__main__":
    main()
