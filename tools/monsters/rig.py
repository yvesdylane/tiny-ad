"""Bones for the shapes, and the movements they make.

A pose is made of turns, in the same axes as the shape: pitch lifts what points forward, yaw turns it
to the right and roll tips it over. `reach` puts a foot or a hand somewhere and bends the limb for it.
"""
import math
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent.parent))
from actor_to_glb import Glb  # noqa: E402

from .shape import turned, unit, vec  # noqa: E402

TO_GAME = np.array([[0, 0, -1], [0, 1, 0], [1, 0, 0]], float)  # the game's models look along +Z
FPS = 20


def quaternion(m):
    """(x, y, z, w) of a turn."""
    w = math.sqrt(max(0, 1 + m[0][0] + m[1][1] + m[2][2])) / 2
    if w > .1:
        return ((m[2][1] - m[1][2]) / (4 * w), (m[0][2] - m[2][0]) / (4 * w), (m[1][0] - m[0][1]) / (4 * w), w)
    i = max(range(3), key=lambda k: m[k][k])
    j, k = (i + 1) % 3, (i + 2) % 3
    size = math.sqrt(max(1e-12, 1 + m[i][i] - m[j][j] - m[k][k])) * 2
    q = [0, 0, 0, (m[k][j] - m[j][k]) / size]
    q[i], q[j], q[k] = size / 4, (m[j][i] + m[i][j]) / size, (m[k][i] + m[i][k]) / size
    return tuple(q)


class Bone:
    def __init__(self, name, parent, head, tail, width, limb):
        self.name, self.parent, self.head, self.tail, self.width, self.limb = name, parent, vec(*head), vec(*tail), width, limb


class Rig:
    def __init__(self):
        self.bones = []
        self.numbers = {}

    def bone(self, name, parent, head, tail, width, limb="body"):
        """`limb` is that of the shapes it moves. Several can share one, as the parts of a leg do."""
        self.numbers[name] = len(self.bones)
        self.bones.append(Bone(name, self.numbers.get(parent, -1), head, tail, width, limb))

    def pair(self, name, parent, head, tail, width, limb):
        """The same on the right and on the left. A * in the parent's name becomes R or L too."""
        for side, sign in (("R", 1), ("L", -1)):
            flip = vec(1, 1, sign)
            self.bone(name + side, parent.replace("*", side), vec(*head) * flip, vec(*tail) * flip, width, limb.replace("*", side))

    def line(self, name, parent, points, width, limb):
        """Several bones in a row, such as a tail: name1, name2 and so on."""
        for i in range(len(points) - 1):
            self.bone(f"{name}{i + 1}", f"{name}{i}" if i else parent, points[i], points[i + 1], width, limb)

    def weights(self, points, limbs):
        """Which bones move each point: up to 4, those near it, of its own limb
        and, close to the joint, the one that the limb hangs on."""
        far = np.full((len(points), len(self.bones)), 99.)
        for i, bone in enumerate(self.bones):
            here = limbs == bone.limb
            for other in self.bones:
                if other.parent == i and other.limb != bone.limb:
                    here = here | ((limbs == other.limb) & (np.linalg.norm(points - other.head, axis=1) < 2 * other.width))
            way = bone.tail - bone.head
            share = np.clip((points[here] - bone.head) @ way / (way @ way), 0, 1)
            far[here, i] = np.linalg.norm(points[here] - bone.head - share[:, None] * way, axis=1) / bone.width
        close = np.exp(-3.2 * (far - far.min(1)[:, None]))
        order = np.argsort(-close, 1)[:, :4]
        best = np.take_along_axis(close, order, 1)
        best[best < .04] = 0
        return order, best / best.sum(1)[:, None]


class Pose:
    def __init__(self, rig):
        self.rig = rig
        self.turns = [np.eye(3) for _ in rig.bones]
        self.offset = np.zeros(3)

    def move(self, x=0, y=0, z=0):
        self.offset = self.offset + (x, y, z)

    def turn(self, name, yaw=0, pitch=0, roll=0):
        i = self.rig.numbers[name]
        self.turns[i] = self.turns[i] @ turned(yaw, pitch, roll)

    def turn_row(self, name, yaw=0, pitch=0, roll=0):
        """Bends a row of bones, the same everywhere."""
        i = 1
        while f"{name}{i}" in self.rig.numbers:
            self.turn(f"{name}{i}", yaw, pitch, roll)
            i += 1

    def world(self, i):
        """How a bone is turned, and where it begins."""
        bone = self.rig.bones[i]
        if bone.parent < 0:
            return self.turns[i], bone.head + self.offset
        turn, place = self.world(bone.parent)
        return turn @ self.turns[i], place + turn @ (bone.head - self.rig.bones[bone.parent].head)

    def point(self, name, yaw=0, pitch=0, roll=0):
        """Turns a bone as it should be in the world, whatever carries it. For what a hand holds."""
        i = self.rig.numbers[name]
        self.turns[i] = self.world(self.rig.bones[i].parent)[0].T @ turned(yaw, pitch, roll)

    def aim(self, name, way, share=1.):
        """Turns a bone in the world so that it points more or less this way."""
        i = self.rig.numbers[name]
        carried = self.world(self.rig.bones[i].parent)[0]
        rest = unit(self.rig.bones[i].tail - self.rig.bones[i].head)
        now = carried @ rest
        goal = unit(now * (1 - share) + unit(np.asarray(way, float)) * share)
        axis = np.cross(now, goal)
        cross = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
        turn = np.eye(3) + cross + cross @ cross / max(1 + now @ goal, .01)
        self.turns[i] = carried.T @ turn @ carried

    def lay(self, name, out, share, ground):
        """Lets a neck or a tail sink to the ground and lie there, off to the side `out`. It bends little where it begins."""
        out = unit(vec(*out))
        i = 1
        while f"{name}{i}" in self.rig.numbers:
            bone = self.rig.bones[self.rig.numbers[f"{name}{i}"]]
            long_ = np.linalg.norm(bone.tail - bone.head)
            down = min(max((self.place(f"{name}{i}", False)[1] - ground) / long_, -.5), .9)
            self.aim(f"{name}{i}", out * math.sqrt(1 - down * down) - vec(0, down, 0), share * min(.35 + .3 * i, 1))
            i += 1

    def place(self, name, tail=True):
        i = self.rig.numbers[name]
        turn, head = self.world(i)
        bone = self.rig.bones[i]
        return head + turn @ (bone.tail - bone.head) if tail else head

    def reach(self, upper, lower, goal, end=None):
        """Puts the end of `lower` at the goal. The knee bends the way it does at rest.
        `end` is a foot or a hand after it, which keeps its direction in the world."""
        i, j = self.rig.numbers[upper], self.rig.numbers[lower]
        a, b = self.rig.bones[i], self.rig.bones[j]
        body, hip = self.world(a.parent)
        hip = hip + body @ (a.head - self.rig.bones[a.parent].head)
        long_, short = np.linalg.norm(b.head - a.head), np.linalg.norm(b.tail - b.head)
        way = np.asarray(goal, float) - hip
        far = min(max(np.linalg.norm(way), abs(long_ - short) + .001), (long_ + short) * .999)
        way = unit(way)
        rest = unit(b.tail - a.head)
        bend = (b.head - a.head) - rest * ((b.head - a.head) @ rest)
        side = body @ unit(np.cross(rest, unit(bend)))  # the axis of the knee
        side = unit(side - way * (side @ way))
        out = np.cross(side, way)
        along = (long_ ** 2 + far ** 2 - short ** 2) / (2 * far)
        knee = way * along + out * math.sqrt(max(long_ ** 2 - along ** 2, 0))
        axis = unit(np.cross(rest, unit(bend)))

        def frame(line, about):
            line = unit(line)
            about = unit(about - line * (about @ line))
            return np.stack([line, about, np.cross(line, about)], 1)
        turn_a = frame(knee, side) @ frame(b.head - a.head, axis).T
        turn_b = frame(way * far - knee, side) @ frame(b.tail - b.head, axis).T
        self.turns[i], self.turns[j] = body.T @ turn_a, turn_a.T @ turn_b
        if end:
            self.turns[self.rig.numbers[end]] = turn_b.T

    def local(self, scale):
        """Each bone's place and turn in its parent, for the game."""
        found = []
        for i, bone in enumerate(self.rig.bones):
            place = bone.head - self.rig.bones[bone.parent].head if bone.parent >= 0 else bone.head + self.offset
            found.append((tuple(TO_GAME @ place * scale), quaternion(TO_GAME @ self.turns[i] @ TO_GAME.T)))
        return found


def save(path, kind, rig, scale, points, faces, normals, places, weights, clips):
    """clips: name: (seconds, a function that makes the pose at a time from 0 to 1)."""
    glb = Glb()
    glb.credit = "Tiny-ad"
    material = glb.add("materials", {"name": "coat", "pbrMetallicRoughness": {"metallicFactor": 0, "roughnessFactor": 1}})
    root = glb.node(kind)
    joints = []
    for bone, pose in zip(rig.bones, Pose(rig).local(scale)):
        joints.append(glb.node(bone.name, joints[bone.parent] if bone.parent >= 0 else root, pose))
    heads = [TO_GAME @ bone.head * scale for bone in rig.bones]
    skin = glb.add("skins", {"joints": joints, "skeleton": root, "inverseBindMatrices": glb.accessor(
        [(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, *-head, 1) for head in heads], "MAT4")})
    order, share = weights
    mesh = glb.add("meshes", {"name": "body", "primitives": [{
        "attributes": {"POSITION": glb.accessor((points @ TO_GAME.T * scale).tolist(), "VEC3", bounds=True),
                       "NORMAL": glb.accessor((normals @ TO_GAME.T).tolist(), "VEC3"),
                       "TEXCOORD_0": glb.accessor(places.tolist(), "VEC2"),
                       "JOINTS_0": glb.accessor(order.tolist(), "VEC4", "B"),
                       "WEIGHTS_0": glb.accessor(share.tolist(), "VEC4")},
        "indices": glb.accessor([(int(i),) for i in faces.ravel()], "SCALAR", "H"), "material": material}]})
    glb.node("body", root, mesh=mesh, skin=skin)
    for name, (seconds, make) in clips.items():
        count = max(round(seconds * FPS), 4)
        poses = []
        for i in range(count + 1):
            pose = Pose(rig)
            make(pose, i / count)
            poses.append(pose.local(scale))
        glb.local_animation(name, seconds / count, poses, joints)
    glb.save(path, root)
