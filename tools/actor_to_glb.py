#!/usr/bin/env python3
"""Convert a 0 A.D. actor (a unit with its skeleton, equipment and animations) to .glb.

Usage:
  python3 actor_to_glb.py ART_DIR ACTOR OUTPUT.glb [--skeleton biped]
      [--variant NAME ...] [--animation NAME=FILE[@SPEED] ...]

ART_DIR is 0 A.D.'s public/art folder and ACTOR is a path below art/actors.
FILE is a path below art/animation and SPEED a playback multiplier. End NAME
with "-loop" to make Godot loop the animation.

Where an actor offers a choice (faces, tunics, shields), the most frequent
variant is used unless --variant names another.

Needs Pillow. Only colour textures are converted, not normal or specular maps.
Materials whose name starts with "team_" keep the player colour mask in their
alpha channel (0 = fully tinted with the player's colour).
"""
import argparse
import io
import json
import struct
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image

NO_BONE = 255


# --- 0 A.D. files -----------------------------------------------------------

class Actor:
    def __init__(self):
        self.mesh = None
        self.textures = {}
        self.props = {}
        self.color = None
        self.material = ""


def apply_variant(art, variant, actor):
    if variant.get("file"):
        apply_variant(art, ET.parse(art / "variants" / variant.get("file")).getroot(), actor)
    if variant.findtext("mesh"):
        actor.mesh = variant.findtext("mesh").strip()
    if variant.findtext("color"):
        actor.color = [int(c) / 255 for c in variant.findtext("color").split()]
    for texture in variant.iterfind("textures/texture"):
        actor.textures[texture.get("name")] = texture.get("file")
    for prop in variant.iterfind("props/prop"):
        actor.props[prop.get("attachpoint")] = prop.get("actor")


def load_actor(art, path, picks):
    root = ET.parse(art / "actors" / path).getroot()
    if root.tag == "qualitylevels":
        root = root.findall("actor")[-1]  # the last level is the best quality
    actor = Actor()
    actor.material = (root.findtext("material") or "").strip()
    for group in root.iterfind("group"):
        variants = group.findall("variant")
        if variants:
            chosen = next((v for v in variants if v.get("name") in picks), None)
            if chosen is None:
                chosen = max(variants, key=lambda v: float(v.get("frequency", 0)))
            apply_variant(art, chosen, actor)
    return actor


def compiled(path, suffix):
    """Released games store "x.dae" as "x.dae.cached.pmd", and so on."""
    for candidate in (path.with_name(f"{path.name}.cached.{suffix}"), path):
        if candidate.exists():
            return candidate
    raise FileNotFoundError(path)


class Mesh:
    def __init__(self, data):
        magic, version, _size, count = struct.unpack_from("<4sIII", data)
        if magic != b"PSMD" or version not in (3, 4):
            raise ValueError(f"unsupported mesh: magic {magic!r}, version {version}")
        offset, uv_sets = 16, 1
        if version >= 4:
            uv_sets, = struct.unpack_from("<I", data, offset)
            offset += 4
        self.vertices, self.joints, self.weights = [], [], []
        for _ in range(count):
            self.vertices.append(struct.unpack_from("<8f", data, offset))
            blend = struct.unpack_from("<4B4f", data, offset + 24 + 8 * uv_sets)
            pairs = [(b, w) if b != NO_BONE and w > 0 else (0, 0.0) for b, w in zip(blend[:4], blend[4:])]
            total = sum(w for _, w in pairs)
            self.joints.append([b for b, _ in pairs])
            self.weights.append([w / total if total else 0.0 for _, w in pairs])
            offset += 44 + 8 * uv_sets
        faces, = struct.unpack_from("<I", data, offset)
        self.indices = struct.unpack_from(f"<{faces * 3}H", data, offset + 4)
        offset += 4 + faces * 6
        bones, = struct.unpack_from("<I", data, offset)
        self.bones = [read_transform(data, offset + 4 + i * 28) for i in range(bones)]
        offset += 4 + bones * 28
        self.points = {}
        points, = struct.unpack_from("<I", data, offset)
        offset += 4
        for _ in range(points):
            length, = struct.unpack_from("<I", data, offset)
            name = data[offset + 4:offset + 4 + length].decode()
            offset += 4 + length
            # When a name repeats, the later point is the dedicated bone.
            self.points[name] = (read_transform(data, offset), data[offset + 28])
            offset += 29


def read_animation(data):
    magic, _version, _size, name_length = struct.unpack_from("<4sIII", data)
    if magic != b"PSSA":
        raise ValueError(f"unsupported animation: magic {magic!r}")
    offset = 16 + name_length
    frame_ms, bones, frames = struct.unpack_from("<fII", data, offset)
    offset += 12
    return frame_ms / 1000, [
        [read_transform(data, offset + (f * bones + b) * 28) for b in range(bones)] for f in range(frames)]


def read_skeleton(art, name):
    """Bone names and parent indices, in the order the compiled files use."""
    names, parents = [], []

    def walk(node, parent):
        for bone in node.findall("bone"):
            names.append(bone.get("name"))
            parents.append(parent)
            walk(bone, len(names) - 1)

    walk(ET.parse(art / "skeletons" / f"{name}.xml").getroot().find("standard_skeleton"), None)
    return names, parents


# --- Transforms: (translation, rotation as x y z w) --------------------------

def read_transform(data, offset):
    # 0 A.D. is left-handed and glTF right-handed, so everything is mirrored in Z.
    x, y, z, qx, qy, qz, qw = struct.unpack_from("<7f", data, offset)
    length = (qx * qx + qy * qy + qz * qz + qw * qw) ** 0.5
    return (x, y, -z), (-qx / length, -qy / length, qz / length, qw / length)


def multiply(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def rotate(q, v):
    return multiply(multiply(q, (*v, 0.0)), (-q[0], -q[1], -q[2], q[3]))[:3]


def relative_to(parent, child):
    inverse = (-parent[1][0], -parent[1][1], -parent[1][2], parent[1][3])
    return rotate(inverse, [c - p for c, p in zip(child[0], parent[0])]), multiply(inverse, child[1])


def local_pose(pose, parents):
    return [pose[i] if p is None else relative_to(pose[p], pose[i]) for i, p in enumerate(parents)]


def inverse_matrix(transform):
    translation, (x, y, z, w) = transform
    inverse = (-x, -y, -z, w)
    columns = [rotate(inverse, axis) for axis in ((1, 0, 0), (0, 1, 0), (0, 0, 1))]
    moved = rotate(inverse, [-t for t in translation])
    return [v for column in columns for v in (*column, 0.0)] + [*moved, 1.0]


# --- glTF -------------------------------------------------------------------

class Glb:
    def __init__(self):
        self.binary = bytearray()
        self.materials = {}
        self.credit = "Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/"
        self.doc = {key: [] for key in ("nodes", "meshes", "materials", "textures", "images",
                                        "skins", "animations", "accessors", "bufferViews")}

    def add(self, key, value):
        self.doc[key].append(value)
        return len(self.doc[key]) - 1

    def view(self, chunk):
        index = self.add("bufferViews", {"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(chunk)})
        self.binary.extend(chunk + b"\0" * (-len(chunk) % 4))
        return index

    def accessor(self, rows, kind, code="f", bounds=False):
        flat = [v for row in rows for v in row]
        accessor = {"bufferView": self.view(struct.pack(f"<{len(flat)}{code}", *flat)),
                    "componentType": {"f": 5126, "H": 5123, "B": 5121}[code], "count": len(rows), "type": kind}
        if bounds:
            packed = [struct.unpack(f"<{len(r)}f", struct.pack(f"<{len(r)}f", *r)) for r in rows]
            accessor["min"] = [min(c) for c in zip(*packed)]
            accessor["max"] = [max(c) for c in zip(*packed)]
        return self.add("accessors", accessor)

    def material(self, art, actor):
        texture = actor.textures["baseTex"]
        team = actor.material.startswith("player_")
        tint = actor.color if actor.material.startswith("objectcolor") else None
        key = (texture, team, tuple(tint or ()))
        if key in self.materials:
            return self.materials[key]
        image = Image.open(compiled(art / "textures/skins" / texture, "dds")).convert("RGBA")
        if tint:
            # The game's shader: colour *= mix(object colour, white, alpha).
            r, g, b, a = image.split()
            shade = [Image.composite(c, c.point(lambda v, t=t: round(v * t)), a) for c, t in zip((r, g, b), tint)]
            image = Image.merge("RGB", shade)
        elif not team and not actor.material.startswith("basic_trans"):
            image = image.convert("RGB")
        png = io.BytesIO()
        image.save(png, "PNG")
        stem = Path(texture).name.split(".")[0]
        source = self.add("images", {"name": stem, "bufferView": self.view(png.getvalue()), "mimeType": "image/png"})
        material = {"name": ("team_" if team else "") + stem, "pbrMetallicRoughness": {
            "baseColorTexture": {"index": self.add("textures", {"source": source, "sampler": 0})},
            "metallicFactor": 0, "roughnessFactor": 1}}
        if actor.material.startswith("basic_trans"):
            material["alphaMode"] = "MASK"
        self.materials[key] = self.add("materials", material)
        return self.materials[key]

    def mesh(self, name, mesh, material, skinned):
        attributes = {
            "POSITION": self.accessor([(v[0], v[1], -v[2]) for v in mesh.vertices], "VEC3", bounds=True),
            "NORMAL": self.accessor([(v[3], v[4], -v[5]) for v in mesh.vertices], "VEC3"),
            "TEXCOORD_0": self.accessor([(v[6], 1 - v[7]) for v in mesh.vertices], "VEC2")}
        if getattr(mesh, "colors", None):
            attributes["COLOR_0"] = self.accessor(mesh.colors, "VEC4")
        if skinned:
            attributes["JOINTS_0"] = self.accessor(mesh.joints, "VEC4", "B")
            attributes["WEIGHTS_0"] = self.accessor(mesh.weights, "VEC4")
        return self.add("meshes", {"name": name, "primitives": [{
            "attributes": attributes, "material": material,
            "indices": self.accessor([(i,) for i in mesh.indices], "SCALAR", "H")}]})

    def node(self, name, parent=None, transform=None, **extra):
        node = {"name": name, **extra}
        if transform:
            node["translation"], node["rotation"] = map(list, transform)
        index = self.add("nodes", node)
        if parent is not None:
            self.doc["nodes"][parent].setdefault("children", []).append(index)
        return index

    def animation(self, name, frame_time, frames, parents, joints):
        # The game blends the last frame back into the first when it loops.
        if name.endswith("-loop"):
            frames = frames + frames[:1]
        self.local_animation(name, frame_time, [local_pose(frame, parents) for frame in frames], joints)

    def local_animation(self, name, frame_time, poses, joints):
        """poses hold each bone's transform relative to its parent."""
        times = self.accessor([(i * frame_time,) for i in range(len(poses))], "SCALAR", bounds=True)
        samplers, channels = [], []
        for bone, joint in enumerate(joints):
            rotations = []
            for pose in poses:
                q = pose[bone][1]
                if rotations and sum(a * b for a, b in zip(q, rotations[-1])) < 0:
                    q = tuple(-c for c in q)
                rotations.append(q)
            for path, rows, kind in (("translation", [p[bone][0] for p in poses], "VEC3"),
                                     ("rotation", rotations, "VEC4")):
                channels.append({"sampler": len(samplers), "target": {"node": joint, "path": path}})
                samplers.append({"input": times, "output": self.accessor(rows, kind)})
        self.add("animations", {"name": name, "samplers": samplers, "channels": channels})

    def save(self, path, root):
        doc = {key: value for key, value in self.doc.items() if value}
        doc.update({
            "asset": {"version": "2.0", "generator": "actor_to_glb.py",
                      "copyright": self.credit},
            "scene": 0, "scenes": [{"nodes": [root]}],
            "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}],
            "buffers": [{"byteLength": len(self.binary)}]})
        text = json.dumps(doc, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(self.binary))
                         + struct.pack("<I4s", len(text), b"JSON") + text
                         + struct.pack("<I4s", len(self.binary), b"BIN\0") + bytes(self.binary))


def add_props(glb, art, actor, mesh, parent, joints, picks):
    for point, path in actor.props.items():
        if not path:
            continue
        found = mesh.points.get(point) if mesh else None
        if found is None:
            if point != "root":
                print(f"  skipped {path}: no attach point {point!r}")
                continue
            found = (None, NO_BONE)
        transform, bone = found
        prop = load_actor(art, path, picks)
        target = joints[bone] if joints and bone != NO_BONE else parent
        name = Path(path).stem
        if prop.mesh:
            prop_mesh = Mesh(compiled(art / "meshes" / prop.mesh, "pmd").read_bytes())
            node = glb.node(name, target, transform,
                            mesh=glb.mesh(name, prop_mesh, glb.material(art, prop), False))
        else:
            prop_mesh, node = None, glb.node(name, target, transform)
        print(f"  {point}: {path}")
        add_props(glb, art, prop, prop_mesh, node, None, picks)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("art", type=Path)
    parser.add_argument("actor")
    parser.add_argument("output", type=Path)
    parser.add_argument("--skeleton", default="biped")
    parser.add_argument("--variant", action="append", default=[])
    parser.add_argument("--animation", action="append", default=[])
    args = parser.parse_args()

    names, parents = read_skeleton(args.art, args.skeleton)
    actor = load_actor(args.art, args.actor, args.variant)
    body = Mesh(compiled(args.art / "meshes" / actor.mesh, "pmd").read_bytes())
    if len(body.bones) != len(names):
        parser.error(f"the mesh has {len(body.bones)} bones but skeleton {args.skeleton!r} has {len(names)}")

    glb = Glb()
    print(args.actor)
    root = glb.node(args.output.stem)
    joints = []
    for name, parent, pose in zip(names, parents, local_pose(body.bones, parents)):
        joints.append(glb.node(name, root if parent is None else joints[parent], pose))
    skin = glb.add("skins", {"joints": joints, "skeleton": root, "inverseBindMatrices": glb.accessor(
        [inverse_matrix(bone) for bone in body.bones], "MAT4")})
    glb.node("body", root, mesh=glb.mesh("body", body, glb.material(args.art, actor), True), skin=skin)
    add_props(glb, args.art, actor, body, root, joints, args.variant)

    for spec in args.animation:
        name, _, file = spec.partition("=")
        file, _, speed = file.partition("@")
        frame_time, frames = read_animation(compiled(args.art / "animation" / file, "psa").read_bytes())
        if len(frames[0]) != len(names):
            parser.error(f"{file} does not fit skeleton {args.skeleton!r}")
        glb.animation(name, frame_time / float(speed or 1), frames, parents, joints)
        print(f"  animation {name}: {len(frames)} frames")
    glb.save(args.output, root)
    print(f"wrote {args.output}")


if __name__ == "__main__":
    main()
