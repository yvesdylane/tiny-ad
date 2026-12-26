#!/usr/bin/env python3
"""Give the citizens the movements of 0 A.D.'s people.

Usage: python3 tools/borrow_movements.py ART_DIR men|women CITIZENS.glb

ART_DIR is 0 A.D.'s public/art folder. All animations in CITIZENS.glb are replaced
by the ones listed in MOVEMENTS, fitted to the citizens' own skeleton: each of their
bones turns the way the matching bone in 0 A.D. does, and their feet keep the same
height above the ground. Needs only NumPy.

The movements are by Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/
"""
import json
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from actor_to_glb import Mesh, compiled, multiply, read_animation, read_skeleton, rotate

BONES = {  # of a citizen: the bone in 0 A.D., and the bones at the ends of the limb
    "root": None, "pelvis": "hip", "spine_01": "spine", "spine_03": "chest", "Head": "head",
    "upperarm": "arm", "lowerarm": "forearm", "hand": "hand", "thigh": "thigh", "calf": "leg", "foot": "foot"}
LIMBS = {"upperarm": "lowerarm", "lowerarm": "hand", "thigh": "calf", "calf": "foot"}

# name: (file for men, file for women or None for the same, seconds for one round or None for
# the original pace, bones in 0 A.D. that hold what our right and left hand hold).
# In 0 A.D. an axe is held by the left hand, but here every tool belongs to the right one.
R, L = "weapon_R", "weapon_L"
MOVEMENTS = {
    "idle-loop": ("citizen/idle_relax_m", "citizen/idle_relax_f", 5.0, R, L),
    "walk-loop": ("citizen/walk_relax_m", "citizen/walk_relax_f", None, R, L),
    "run-loop": ("citizen/jog_m", "citizen/jog_f", None, R, L),
    "death": ("infantry/death_a", None, None, R, L),
    # With a tool or a weapon in the hands.
    "idle_axe-loop": ("gatherer/idle_axe_01", None, 4.0, L, R),
    "walk_axe-loop": ("gatherer/walk_axe", None, None, L, R),
    "idle_pickaxe-loop": ("gatherer/idle_axe_01", None, 4.0, L, R),
    "walk_pickaxe-loop": ("gatherer/walk_pickaxe", None, None, R, L),
    "idle_farm_tool-loop": ("gatherer/idle_hoe_01", None, 4.0, R, L),
    "walk_farm_tool-loop": ("gatherer/walk_hoe", None, None, R, L),
    "idle_lance-loop": ("infantry/spearman/idle_relax", None, 5.0, R, L),
    "walk_lance-loop": ("infantry/spearman/walk_relax", None, None, R, L),
    "idle_sword-loop": ("infantry/swordsman/idle_relax_shield_01", None, 5.0, R, L),
    "walk_sword-loop": ("infantry/swordsman/walk_relax_shield", None, None, R, L),
    "idle_shield-loop": ("infantry/spearman/idle_relax_shield_01", None, 5.0, R, "shield"),
    "walk_shield-loop": ("infantry/spearman/walk_relax_shield", None, None, R, "shield"),
    "idle_bow-loop": ("infantry/archer/idle_relax_01", None, 5.0, R, "weapon_bow"),
    "walk_bow-loop": ("infantry/archer/walk_relax", None, None, R, "weapon_bow"),
    # With a load.
    "idle_wood-loop": ("gatherer/idle_carry_wood_m", "gatherer/idle_carry_wood_f", 5.0, R, L),
    "walk_wood-loop": ("gatherer/carry_wood_m", "gatherer/carry_wood_f", None, R, L),
    "idle_food-loop": ("gatherer/idle_carry_grain_m", "gatherer/idle_carry_grain_f", 5.0, R, L),
    "walk_food-loop": ("gatherer/carry_grain_m", "gatherer/carry_grain_f", None, R, L),
    "idle_stone-loop": ("gatherer/idle_carry_ore_m", "gatherer/idle_carry_ore_f", 5.0, R, L),
    "walk_stone-loop": ("gatherer/carry_ore_m", "gatherer/carry_ore_f", None, R, L),
    # Work.
    "chop-loop": ("gatherer/gather_wood", None, 1.9, L, R),
    "mine-loop": ("gatherer/gather_mine", None, 1.95, R, L),
    "farm-loop": ("gatherer/farming", None, None, R, L),
    "pick_berries-loop": ("gatherer/gather_fruit_m", "gatherer/gather_fruit_m", None, R, L),
    "cut_meat-loop": ("gatherer/gather_meat", None, None, R, L),
    "build-loop": ("citizen/build", None, None, R, L),
    "forge-loop": ("citizen/build", None, 1.1, R, L),
    "pray-loop": ("citizen/pray", None, 5.0, R, L),
    # Weapons.
    "stab-loop": ("infantry/spearman/attack_melee_01", None, 1.9, R, L),
    "strike-loop": ("infantry/swordsman/attack_melee_shield_01", None, 1.4, R, L),
    "swing_axe-loop": ("infantry/swordsman/attack_melee_2h_01", None, 1.7, R, L),
    "bash-loop": ("infantry/spearman/attack_melee_smallshield", None, 1.9, R, "shield"),
    "shoot-loop": ("infantry/archer/attack_ranged", None, 2.4, R, "weapon_bow"),
    "quarrel-loop": ("infantry/capturing_a", None, None, R, L),
}
STEP = 1 / 15  # seconds between two poses: half of what 0 A.D. stores, blended in between
WALKING_SPEED = 5.0  # units per second for most people, see data/economy.json


def conjugate(q):
    return (-q[0], -q[1], -q[2], q[3])


def between(a, b):
    """The shortest turn from one direction to another."""
    a, b = np.array(a) / np.linalg.norm(a), np.array(b) / np.linalg.norm(b)
    q = np.array([*np.cross(a, b), 1 + a @ b])
    return tuple(float(c) for c in q / np.linalg.norm(q))


def blend(a, b, t):
    q = np.array(a) + (np.array(b) * (1 if np.dot(a, b) >= 0 else -1) - np.array(a)) * t
    return tuple(float(c) for c in q / np.linalg.norm(q))


def resample(frames, frame_time, seconds, loops):
    """Poses at an even pace; the last one of a loop is the first one again."""
    if loops:
        frames = frames + frames[:1]
    original = (len(frames) - 1) * frame_time
    count = max(4, round((seconds or original) / STEP))
    result = []
    for i in range(count + 1):
        place = i / count * (len(frames) - 1)
        low = min(int(place), len(frames) - 2)
        t = place - low
        result.append([(tuple(x + (y - x) * t for x, y in zip(a[0], b[0])), blend(a[1], b[1], t)) for a, b in zip(frames[low], frames[low + 1])])
    return result, (seconds or original)


class Fit:
    def __init__(self, art, mesh, names, parents, places):
        self.names, self.parents, self.places = names, parents, places  # of the citizen, at rest
        theirs, _ = read_skeleton(art, "biped")
        self.their = {name: i for i, name in enumerate(theirs)}
        self.their_rest = Mesh(compiled(art / "meshes" / mesh, "pmd").read_bytes()).bones
        self.straighten = {}
        for name in names:
            base, _, side = name.rpartition("_")
            if base in LIMBS:
                ours = np.subtract(places[f"{LIMBS[base]}_{side}"], places[name])
                a, b = (self.their_rest[self.their[f"{BONES[b]}_{side.upper()}"]][0] for b in (base, LIMBS[base]))
                self.straighten[name] = between(ours, np.subtract(b, a))

    def source(self, name):
        base, _, side = name.rpartition("_")
        if side in ("l", "r") and base in BONES:
            return self.their[f"{BONES[base]}_{side.upper()}"]
        return self.their[BONES[name]] if BONES.get(name) else None

    def pose(self, frame, right, left):
        """Turns and places of the bones on the ground, not relative to each other."""
        turns, places = {}, {}
        for name, parent in zip(self.names, self.parents):
            source = self.source(name)
            if source is not None:
                turns[name] = multiply(frame[source][1], conjugate(self.their_rest[source][1]))
                if name in self.straighten:
                    turns[name] = multiply(turns[name], self.straighten[name])
            else:
                turns[name] = turns[parent] if parent else (0.0, 0.0, 0.0, 1.0)
            if parent is None:
                places[name] = np.zeros(3)
            else:
                places[name] = places[parent] + rotate(turns[parent], np.subtract(self.places[name], self.places[parent]))
        # The whole body moves so that the lower foot is as high above its place at rest as theirs.
        size = self.places["pelvis"][1] / self.their_rest[self.their["hip"]][0][1]
        moved = np.subtract(frame[self.their["hip"]][0], self.their_rest[self.their["hip"]][0]) * size
        lift = min(frame[self.their[f"foot_{s}"]][0][1] - self.their_rest[self.their[f"foot_{s}"]][0][1] for s in "LR") * size
        moved[1] = lift - min(places[f"foot_{s}"][1] - self.places[f"foot_{s}"][1] for s in "lr")
        if frame[self.their["hip"]][0][1] < 1.0:  # lying or sitting: the feet say nothing
            moved[1] = (frame[self.their["hip"]][0][1] - 0.02) * size - places["pelvis"][1]
        for name in places:
            if name != "root":
                places[name] = places[name] + moved
        # What the hands hold keeps its own place, as in 0 A.D. where hands slide along a shaft.
        for grip, bone, holder in (("grip_r", right, None), ("grip_l", left, None)):
            held = self.their[bone]
            owner = "L" if bone in (L, "shield", "weapon_bow") else "R"
            hand, their_hand = f"hand_{owner.lower()}", self.their[f"hand_{owner}"]
            turns[grip] = frame[held][1]  # props hang on the bone itself, however it is turned at rest
            places[grip] = places[hand] + np.subtract(frame[held][0], frame[their_hand][0]) * 0.8
        return turns, places


def reach(fit, turns, places, side, target):
    """Bends an arm so that its grip comes to the target."""
    upper, lower, hand, grip = (f"{b}_{side}" for b in ("upperarm", "lowerarm", "hand", "grip"))
    to_grip = rotate(turns[hand], np.subtract(fit.places[grip], fit.places[hand]))
    goal = np.array(target) - to_grip
    a, b = (np.linalg.norm(np.subtract(fit.places[y], fit.places[x])) for x, y in ((upper, lower), (lower, hand)))
    start = places[upper]
    way = goal - start
    distance = min(float(np.linalg.norm(way)), (a + b) * 0.995)
    way = way / np.linalg.norm(way)
    bend = places[lower] - start
    bend = bend - way * (bend @ way)
    bend = bend / (np.linalg.norm(bend) or 1)
    along = (a * a - b * b + distance * distance) / (2 * distance)
    elbow = start + way * along + bend * np.sqrt(max(a * a - along * along, 0))
    end = start + way * distance
    for bone, old, new in ((upper, places[lower] - start, elbow - start), (lower, places[hand] - places[lower], end - elbow)):
        turns[bone] = multiply(between(old, new), turns[bone])
    places[lower], places[hand] = elbow, end


TWO_HANDS = ("chop", "mine", "farm", "swing_axe", "walk_axe", "idle_axe", "idle_pickaxe", "walk_pickaxe", "walk_farm_tool", "idle_farm_tool")


def fit_clip(fit, name, files, art, woman):
    file, for_women, seconds, right, left = files
    loops = name.endswith("-loop")
    frame_time, frames = read_animation(compiled(art / "animation/biped" / f"{for_women if woman and for_women else file}.dae", "psa").read_bytes())
    frames, seconds = resample(frames, frame_time, seconds, loops)
    if name.startswith("walk"):  # one round takes as long as the feet need at the usual speed
        feet = [np.array([f[fit.their[f"foot_{s}"]][0] for f in frames]) for s in "LR"]
        steps = sum(np.ptp(foot[:, 2]) for foot in feet)
        rounds = max(1, round(sum(np.sum((np.diff(np.sign(foot[:, 2] - foot[:, 2].mean())) > 0)) for foot in feet) / 2))
        seconds = 2 * steps / 2 * rounds * 0.92 / WALKING_SPEED * 1.15
        keep = max(8, round(seconds / STEP))
        picks = np.linspace(0, len(frames) - 1, keep + 1).round().astype(int)
        frames = [frames[i] for i in picks]
    poses = []
    for frame in frames:
        turns, places = fit.pose(frame, right, left)
        if name.removesuffix("-loop") in TWO_HANDS:
            # The other hand lies on the shaft where theirs does, measured along it.
            tool = fit.their[right]
            other = "l" if right == R else "r"
            shaft = rotate(turns["grip_r"], (0, 1, 0))
            theirs = np.subtract(frame[fit.their[f"hand_{other.upper()}"]][0], frame[tool][0])
            fingers = rotate(frame[fit.their[f"hand_{other.upper()}"]][1], rotate(conjugate(fit.their_rest[fit.their[f"hand_{other.upper()}"]][1]), (0, -0.2, 0.04)))
            along = float((theirs + fingers) @ np.array(shaft)) * 0.9
            off = np.linalg.norm(theirs + fingers - np.array(shaft) * float((theirs + fingers) @ np.array(shaft)))
            if off < 0.45:
                keep_grip = places["grip_r"].copy()
                grip = f"grip_{other}"
                saved = (turns[grip], places[grip])
                reach(fit, turns, places, other, keep_grip + np.array(shaft) * along)
                turns[grip], places[grip] = saved
        poses.append((turns, places))
    return seconds, poses


def local(fit, turns, places):
    result = []
    for name, parent in zip(fit.names, fit.parents):
        if parent is None:
            result.append((places[name], turns[name]))
        else:
            back = conjugate(turns[parent])
            result.append((rotate(back, places[name] - places[parent]), multiply(back, turns[name])))
    return result


MOVING = ("pelvis", "grip_l", "grip_r")  # the other bones only turn


class File:
    """A .glb whose animations are thrown away and made anew."""

    def __init__(self, path):
        data = path.read_bytes()
        length, = struct.unpack_from("<I", data, 12)
        self.doc = json.loads(data[20:20 + length])
        old = data[28 + length:]
        used = [p for m in self.doc["meshes"] for p in m["primitives"]]
        wanted = {i for p in used for i in (*p["attributes"].values(), p["indices"])} | {s["inverseBindMatrices"] for s in self.doc["skins"]}
        accessors, views = self.doc["accessors"], self.doc["bufferViews"]
        self.doc["accessors"], self.doc["bufferViews"], self.doc["animations"] = [], [], []
        self.binary = bytearray()

        def move_view(number):
            view = views[number]
            return self.view(old[view.get("byteOffset", 0):view.get("byteOffset", 0) + view["byteLength"]])
        moved = {}
        for number in sorted(wanted):
            accessor = {**accessors[number], "bufferView": move_view(accessors[number]["bufferView"])}
            self.doc["accessors"].append(accessor)
            moved[number] = len(self.doc["accessors"]) - 1
        for p in used:
            p["attributes"] = {key: moved[i] for key, i in p["attributes"].items()}
            p["indices"] = moved[p["indices"]]
        for skin in self.doc["skins"]:
            skin["inverseBindMatrices"] = moved[skin["inverseBindMatrices"]]
        for image in self.doc["images"]:
            image["bufferView"] = move_view(image["bufferView"])

    def view(self, chunk):
        self.doc["bufferViews"].append({"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(chunk)})
        self.binary.extend(chunk + b"\0" * (-len(chunk) % 4))
        return len(self.doc["bufferViews"]) - 1

    def numbers(self, rows, kind, bounds=False):
        rows = np.array(rows, np.float32).reshape(len(rows), -1)
        accessor = {"bufferView": self.view(rows.tobytes()), "componentType": 5126, "count": len(rows), "type": kind}
        if bounds:
            accessor["min"], accessor["max"] = rows.min(0).tolist(), rows.max(0).tolist()
        self.doc["accessors"].append(accessor)
        return len(self.doc["accessors"]) - 1

    def animation(self, name, seconds, poses, names, joints):
        times = self.numbers(np.linspace(0, seconds, len(poses)), "SCALAR", True)
        samplers, channels = [], []

        def track(joint, path, rows, kind):
            channels.append({"sampler": len(samplers), "target": {"node": joint, "path": path}})
            samplers.append({"input": times, "output": self.numbers(rows, kind)})
        for number, (bone, joint) in enumerate(zip(names, joints)):
            if bone in ("root", "back", "belt"):
                continue
            turns = []
            for pose in poses:
                q = np.array(pose[number][1])
                turns.append(-q if turns and q @ turns[-1] < 0 else q)
            track(joint, "rotation", turns, "VEC4")
            if bone in MOVING:
                track(joint, "translation", [pose[number][0] for pose in poses], "VEC3")
        self.doc["animations"].append({"name": name, "samplers": samplers, "channels": channels})

    def save(self, path):
        self.doc["buffers"] = [{"byteLength": len(self.binary)}]
        text = json.dumps(self.doc, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(self.binary)) + struct.pack("<I4s", len(text), b"JSON") + text
                         + struct.pack("<I4s", len(self.binary), b"BIN\0") + bytes(self.binary))


def main():
    art, who, path = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
    file = File(path)
    nodes, joints = file.doc["nodes"], file.doc["skins"][0]["joints"]
    names = [nodes[j]["name"] for j in joints]
    parent_of = {child: j for j in joints for child in nodes[j].get("children", [])}
    parents = [nodes[parent_of[j]]["name"] if j in parent_of else None for j in joints]
    places = {}
    for joint, name, parent in zip(joints, names, parents):
        step = nodes[joint].get("translation", (0, 0, 0))
        places[name] = tuple(np.add(places[parent], step)) if parent else tuple(step)
    fit = Fit(art, "skeletal/new/f_dress.dae" if who == "women" else "skeletal/new/m_tunic_short.dae", names, parents, places)
    for name, files in MOVEMENTS.items():
        seconds, poses = fit_clip(fit, name, files, art, who == "women")
        file.animation(name, seconds, [local(fit, *pose) for pose in poses], names, joints)
        print(f"  {name}: {seconds:.2f} s, {len(poses)} poses")
    file.doc["asset"]["copyright"] = "Models: original work for Tiny-ad. Movements: Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/"
    file.save(path)
    print(f"wrote {path}")


if __name__ == "__main__":
    main()
