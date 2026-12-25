"""Shared steps for building original units in Blender.

A build script models Parts, then calls build() or build_light() to unwrap them
into one texture, paint it, and export a .glb. build() uses 0 A.D.'s skeleton and
animations. build_light() uses the script's own, and merges each outfit into a
single skinned mesh so that a unit costs one draw call.

Everything is modelled in glTF axes: Y up, facing +Z, the soldier's left is +X.
Gear is modelled around its own attach point, like 0 A.D.'s props, so each
piece can be hidden or swapped separately.
"""
import io
import math
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Vector
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from actor_to_glb import Glb, Mesh, compiled, inverse_matrix, local_pose, read_animation, read_skeleton, relative_to

TEXTURE_SIZE = 1024
UNPAINTED = 0.735  # how the grey (0.5, 0.5, 0.5) of a material that is painted later is stored
MATERIALS = {}  # filled by the build script, see make_material()
MATERIAL_NAMES = []
TINTS = {}  # material: which instance colour tints it, as an RGBA vertex colour


def set_materials(materials):
    """name: (dark colour, light colour, noise scale per axis, edge highlight, team colour)"""
    MATERIALS.update(materials)
    MATERIAL_NAMES.extend(materials)


# --- Geometry ----------------------------------------------------------------

class Part:
    """A mesh under construction. bone is None for the skinned body."""

    def __init__(self, name, bone=None, pivot=None):
        self.name, self.bone, self.pivot = name, bone, pivot
        self.bake_at = None  # moves the part while painting, away from its neighbours
        self.verts, self.weights, self.faces, self.materials = [], [], [], []
        self.decals = set()  # flat faces laid on a surface, which keep their direction
        self.planar = set()  # faces unwrapped straight from the front, so they can be painted

    def vert(self, position, weights=None):
        self.verts.append(tuple(position))
        self.weights.append(weights or {})
        return len(self.verts) - 1

    def face(self, indices, material):
        self.faces.append(tuple(indices))
        self.materials.append(MATERIAL_NAMES.index(material))

    def decal(self, indices, material):
        self.decals.add(len(self.faces))
        self.face(indices, material)

    def loft(self, rings, materials, weights=None, caps=(True, True)):
        """Join rings of equal length. materials has one name per gap."""
        weights = weights or [None] * len(rings)
        if isinstance(materials, str):
            materials = [materials] * (len(rings) - 1)
        rows = []
        for ring, weight in zip(rings, weights):
            rows.append([self.vert(p, weight(p) if callable(weight) else weight) for p in ring])
        count = len(rows[0])
        for low, high, material in zip(rows, rows[1:], materials):
            for i in range(count):
                j = (i + 1) % count
                self.face((low[i], low[j], high[j], high[i]), material)
        for row, material, wanted, ring in ((rows[0], materials[0], caps[0], 0), (rows[-1], materials[-1], caps[1], -1)):
            if wanted:
                centre = self.vert(np.mean(rings[ring], axis=0), self.weights[row[0]])
                for i in range(count):
                    self.face((row[i], row[(i + 1) % count], centre), material)

    def cone(self, path, radii, sides, material, weights=None, reference=None):
        """A tapering tube along path, ending in a point."""
        rings = tube(path[:-1], radii, sides, path[-1], reference)
        rows = [[self.vert(p, weights) for p in ring] for ring in rings]
        tip = self.vert(path[-1], weights)
        for low, high in zip(rows, rows[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                self.face((low[i], low[j], high[j], high[i]), material)
        for i in range(sides):
            self.face((rows[-1][i], rows[-1][(i + 1) % sides], tip), material)
        self.face(rows[0], material)


def tube(path, radii, sides, after=None, reference=None):
    """Rings around path. A radius may be a number or (across, front-to-back).
    Give a reference direction the path never follows if the path bends a lot.
    """
    points = [Vector(p) for p in path]
    follow = points + [Vector(after)] if after is not None else points
    rings = []
    for i, (centre, radius) in enumerate(zip(points, radii)):
        axis = (follow[min(i + 1, len(follow) - 1)] - follow[max(i - 1, 0)]).normalized()
        side = Vector(reference or ((0, 0, 1) if abs(axis.z) < 0.9 else (0, 1, 0)))
        across = axis.cross(side).normalized()
        depth = across.cross(axis).normalized()
        ra, rd = radius if isinstance(radius, tuple) else (radius, radius)
        rings.append([centre + across * ra * math.cos(a) + depth * rd * math.sin(a)
                      for a in (2 * math.pi * k / sides for k in range(sides))])
    return rings


def oval(y, width, front, back, z=0.0, sides=12, x=0.0):
    ring = []
    for k in range(sides):
        a = 2 * math.pi * k / sides
        depth = front if math.sin(a) > 0 else back
        ring.append((x + width * math.cos(a), y, z + depth * math.sin(a)))
    return ring


def mix(**bones):
    total = sum(bones.values())
    return {name: value / total for name, value in bones.items()}


# --- Texture -----------------------------------------------------------------

def make_material(name):
    dark, light, scale, edge, team = MATERIALS[name]
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    tree = material.node_tree
    nodes, link = tree.nodes, tree.links.new
    nodes.clear()

    def node(kind, **values):
        result = nodes.new(kind)
        for key, value in values.items():
            result.inputs[key].default_value = value
        return result

    def math_node(operation, a, b):
        result = nodes.new("ShaderNodeMath")
        result.operation, result.use_clamp = operation, operation != "MULTIPLY"
        for socket, value in zip(result.inputs, (a, b)):
            if isinstance(value, (int, float)):
                socket.default_value = value
            else:
                link(value, socket)
        return result.outputs[0]

    geometry = nodes.new("ShaderNodeNewGeometry")
    mapping = node("ShaderNodeMapping", Scale=scale)
    link(geometry.outputs["Position"], mapping.inputs["Vector"])
    noise = node("ShaderNodeTexNoise", Scale=1.0, Detail=5.0, Roughness=0.6)
    link(mapping.outputs[0], noise.inputs["Vector"])
    spread = nodes.new("ShaderNodeMapRange")
    spread.inputs["From Min"].default_value, spread.inputs["From Max"].default_value = 0.3, 0.7
    link(noise.outputs[0], spread.inputs["Value"])
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (*dark, 1), (*light, 1)
    link(spread.outputs[0], ramp.inputs[0])

    # Shadow in the creases and a worn highlight on edges, painted into the texture.
    occlusion = node("ShaderNodeAmbientOcclusion", Distance=0.35)
    occlusion.samples = 16
    shade = math_node("ADD", math_node("MULTIPLY", occlusion.outputs["AO"], 0.75), 0.25)
    bevel = node("ShaderNodeBevel", Radius=0.025)
    bevel.samples = 8
    dot = nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    link(bevel.outputs[0], dot.inputs[0])
    link(geometry.outputs["Normal"], dot.inputs[1])
    worn = math_node("MULTIPLY", math_node("SUBTRACT", 1.0, dot.outputs["Value"]), edge * 4)
    bright = nodes.new("ShaderNodeMath")
    bright.operation = "ADD"
    link(worn, bright.inputs[0])
    link(shade if edge > 0 else math_node("ADD", 1.0, 0.0), bright.inputs[1])
    scaled = nodes.new("ShaderNodeVectorMath")
    scaled.operation = "SCALE"
    link(ramp.outputs[0], scaled.inputs[0])
    link(bright.outputs[0], scaled.inputs["Scale"])
    emission = nodes.new("ShaderNodeEmission")
    emission.name = "colour"
    link(scaled.outputs[0], emission.inputs[0])
    mask = nodes.new("ShaderNodeEmission")
    mask.name = "mask"
    mask.inputs[0].default_value = (0, 0, 0, 1) if team else (1, 1, 1, 1)
    output = nodes.new("ShaderNodeOutputMaterial")
    link(emission.outputs[0], output.inputs[0])
    target = nodes.new("ShaderNodeTexImage")
    target.name = "target"
    nodes.active = target
    return material


def assemble(parts):
    """One Blender object holding every part in its place, so they shade each other."""
    verts, faces, materials, owners, offsets = [], [], [], [], []
    for number, part in enumerate(parts):
        offsets.append(len(verts))
        # Held gear is moved aside so that hands leave no shadow on it.
        shift = part.bake_at or part.pivot or ({"shield": (4, 0, 0), "weapon_R": (-4, 0, 0)}.get(part.bone, (0, 0, 0)))
        verts += [tuple(c + d for c, d in zip(v, shift)) for v in part.verts]
        faces += [tuple(i + offsets[-1] for i in face) for face in part.faces]
        materials += part.materials
        owners += [number] * len(part.faces)
    mesh = bpy.data.meshes.new("unit")
    mesh.from_pydata(verts, [], faces)
    for name in MATERIAL_NAMES:
        mesh.materials.append(make_material(name))
    mesh.polygons.foreach_set("material_index", materials)
    owner = mesh.attributes.new("part", "INT", "FACE")
    owner.data.foreach_set("value", owners)
    decal = mesh.attributes.new("decal", "BOOLEAN", "FACE")
    decal.data.foreach_set("value", [i in part.decals for part in parts for i in range(len(part.faces))])
    planar = mesh.attributes.new("planar", "BOOLEAN", "FACE")
    planar.data.foreach_set("value", [i in part.planar for part in parts for i in range(len(part.faces))])
    obj = bpy.data.objects.new("unit", mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    return obj, offsets


def unwrap(obj, head_parts, by_material=False, planar_detail=0.0):
    """by_material keeps materials on separate islands, so their borders stay crisp.
    planar_detail is the texture scale of planar faces against the rest.
    """
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(obj.data)
    decal = bm.faces.layers.bool["decal"]
    for face in bm.faces:
        face.select_set(not face[decal])
    bmesh.update_edit_mesh(obj.data)
    bpy.ops.mesh.normals_make_consistent(inside=False)
    for index in (range(len(obj.data.materials)) if by_material else [None]):
        for face in bm.faces:
            face.select_set(index is None or face.material_index == index)
        bmesh.update_edit_mesh(obj.data)
        if any(face.select for face in bm.faces):
            bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.0)
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    # The face gets extra texture detail.
    mesh = obj.data
    uv, owner = mesh.uv_layers.active.data, mesh.attributes["part"].data
    for polygon in mesh.polygons:
        if owner[polygon.index].value in head_parts:
            for loop in polygon.loop_indices:
                uv[loop].uv = uv[loop].uv * 1.8
    if planar_detail:
        planar = mesh.attributes["planar"].data
        flat = area = 0.0
        for polygon in mesh.polygons:
            if not planar[polygon.index].value:
                corners = [uv[loop].uv for loop in polygon.loop_indices]
                flat += abs(sum(a.x * b.y - b.x * a.y for a, b in zip(corners, corners[1:] + corners[:1]))) / 2
                area += polygon.area
        scale = planar_detail * math.sqrt(flat / area)
        for polygon in mesh.polygons:
            if planar[polygon.index].value:
                for loop in polygon.loop_indices:
                    position = mesh.vertices[mesh.loops[loop].vertex_index].co
                    uv[loop].uv = (position.x * scale, position.y * scale)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin=0.004)
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    mesh.set_sharp_from_angle(angle=math.radians(48))
    if "hair" in MATERIAL_NAMES:  # hair is soft: no hard edges between its strands
        sharp = mesh.attributes["sharp_edge"].data
        for polygon in mesh.polygons:
            if polygon.material_index == MATERIAL_NAMES.index("hair"):
                for loop in polygon.loop_indices:
                    sharp[mesh.loops[loop].edge_index].value = False


class Surface:
    """What each used pixel of the texture shows: part, material, position and normal."""


def survey(obj, parts, offsets):
    """Work out the surface behind every pixel. pixels are the rows and columns in use."""
    mesh, size = obj.data, TEXTURE_SIZE
    mesh.calc_loop_triangles()
    uv, owner, normals = mesh.uv_layers.active.data, mesh.attributes["part"].data, mesh.corner_normals
    found = []
    for triangle in mesh.loop_triangles:
        part = owner[triangle.polygon_index].value
        corners = np.array([(uv[loop].uv.x * size - .5, (1 - uv[loop].uv.y) * size - .5) for loop in triangle.loops])
        low, high = np.floor(corners.min(0)).astype(int), np.ceil(corners.max(0)).astype(int) + 1
        columns, rows = (axis.ravel() for axis in np.meshgrid(np.arange(low[0], high[0]), np.arange(low[1], high[1])))
        edges = np.column_stack([corners, np.ones(3)])
        if abs(np.linalg.det(edges)) < 1e-9:
            continue
        share = np.column_stack([columns, rows, np.ones(len(rows))]) @ np.linalg.inv(edges)
        # Take in pixels which the triangle only touches, or thin ones would be missed.
        used = (share > -.7 / max(np.ptp(corners, axis=0).max(), 1)).all(1) & (rows >= 0) & (rows < size) & (columns >= 0) & (columns < size)
        share = np.clip(share[used], 0, 1)
        share /= share.sum(1, keepdims=True)
        places = np.array([parts[part].verts[mesh.loops[loop].vertex_index - offsets[part]] for loop in triangle.loops])
        turns = np.array([normals[loop].vector for loop in triangle.loops])
        count = len(share)
        found.append((rows[used] * size + columns[used], share @ places, share @ turns, np.full(count, part), np.full(count, mesh.polygons[triangle.polygon_index].material_index)))
    pixels, position, normal, part, material = (np.concatenate(column) for column in zip(*found))
    pixels, first = np.unique(pixels, return_index=True)
    surface = Surface()
    surface.pixels = np.divmod(pixels, size)
    surface.position, surface.normal = position[first].astype(np.float32), normal[first].astype(np.float32)
    surface.normal /= np.maximum(np.linalg.norm(surface.normal, axis=1, keepdims=True), 1e-6)
    surface.part, surface.material = part[first], np.array(MATERIAL_NAMES)[material[first]]
    return surface


def spread(layers, used, distance=8):
    """Carry the colours past the edge of each island, so that no seam shows from afar."""
    for _ in range(distance):
        total, count = np.zeros_like(layers), np.zeros(used.shape, dtype=np.float32)
        for axis, way in ((0, 1), (0, -1), (1, 1), (1, -1)):
            near = np.roll(used, way, axis)
            total += np.roll(layers, way, axis) * near[:, :, None]
            count += near
        new = ~used & (count > 0)
        layers[new] = total[new] / count[new][:, None]
        used = used | new


def bake(obj, paint=None, parts=(), offsets=()):
    """paint(light, surface) may choose the colours. It gets the creases and edges baked here,
    as a brightness for each used pixel, and returns colours and alpha."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device, scene.cycles.samples = "CPU", 24
    scene.cycles.use_denoising = False
    layers = {}
    for name in ("colour",) if paint else ("colour", "mask"):
        image = bpy.data.images.new(name, TEXTURE_SIZE, TEXTURE_SIZE, alpha=False)
        image.colorspace_settings.name = "sRGB" if name == "colour" else "Non-Color"
        for material in obj.data.materials:
            nodes = material.node_tree.nodes
            nodes["target"].image = image
            nodes.active = nodes["target"]
            output = next(n for n in nodes if n.type == "OUTPUT_MATERIAL")
            material.node_tree.links.new(nodes[name].outputs[0], output.inputs[0])
        bpy.ops.object.bake(type="EMIT", margin=6, use_clear=True)
        pixels = np.empty(TEXTURE_SIZE * TEXTURE_SIZE * 4, dtype=np.float32)
        image.pixels.foreach_get(pixels)
        layers[name] = pixels.reshape(TEXTURE_SIZE, TEXTURE_SIZE, 4)[::-1]
    if paint:
        surface = survey(obj, parts, offsets)
        result, used = np.zeros((TEXTURE_SIZE, TEXTURE_SIZE, 4), dtype=np.float32), np.zeros((TEXTURE_SIZE, TEXTURE_SIZE), dtype=bool)
        result[:, :, 3] = 1
        colours, alpha = paint(layers["colour"][surface.pixels][:, 0] / UNPAINTED, surface)
        result[surface.pixels], used[surface.pixels] = np.column_stack([colours, alpha]), True
        spread(result, used)
    else:
        result = np.dstack([layers["colour"][:, :, :3], layers["mask"][:, :, :1]])
    return Image.fromarray((np.clip(result, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")


# --- Export ------------------------------------------------------------------

class Export:
    """The fields Glb.mesh() reads, in 0 A.D.'s mirrored axes."""


def extract(obj, number, part, offset, bone_index):
    mesh, result, seen = obj.data, Export(), {}
    result.vertices, result.indices, result.joints, result.weights, result.colors = [], [], [], [], []
    mesh.calc_loop_triangles()
    uv, owner, normals = mesh.uv_layers.active.data, mesh.attributes["part"].data, mesh.corner_normals
    for triangle in mesh.loop_triangles:
        if owner[triangle.polygon_index].value != number:
            continue
        tint = TINTS.get(MATERIAL_NAMES[mesh.polygons[triangle.polygon_index].material_index], (0, 0, 0, 0))
        for loop in triangle.loops:
            vertex = mesh.loops[loop].vertex_index - offset
            normal, coords = normals[loop].vector, uv[loop].uv
            key = (vertex, *(round(c, 4) for c in (*normal, *coords)), *tint)
            if key not in seen:
                seen[key] = len(result.vertices)
                if TINTS:
                    result.colors.append(tint)
                x, y, z = part.verts[vertex]
                result.vertices.append((x, y, -z, normal.x, normal.y, -normal.z, coords.x, coords.y))
                weights = sorted(part.weights[vertex].items(), key=lambda w: -w[1])[:4]
                total = sum(w for _, w in weights) or 1
                pad = 4 - len(weights)
                result.joints.append([bone_index[b] for b, _ in weights] + [0] * pad)
                result.weights.append([w / total for _, w in weights] + [0.0] * pad)
            result.indices.append(seen[key])
    return result


def build(name, parts, animations, detailed=(), skeleton_mesh="skeletal/new/m_tunic_short.dae"):
    """detailed names the parts that get extra texture space, such as the head."""
    art, output = (Path(a) for a in sys.argv[sys.argv.index("--") + 1:])
    names, parents = read_skeleton(art, "biped")
    pose = Mesh(compiled(art / "meshes" / skeleton_mesh, "pmd").read_bytes()).bones
    bone_index = {bone: i for i, bone in enumerate(names)}

    bpy.ops.wm.read_factory_settings(use_empty=True)
    obj, offsets = assemble(parts)
    unwrap(obj, {i for i, p in enumerate(parts) if p.name in detailed})
    texture = bake(obj)

    glb = Glb()
    glb.credit = (f"{name}: original model for Tiny-ad. Skeleton and animations: "
                  "Wildfire Games, CC BY-SA 3.0, http://www.wildfiregames.com/")
    png = io.BytesIO()
    texture.save(png, "PNG")
    image = glb.add("images", {"name": name, "bufferView": glb.view(png.getvalue()), "mimeType": "image/png"})
    material = glb.add("materials", {"name": "team_" + name, "pbrMetallicRoughness": {
        "baseColorTexture": {"index": glb.add("textures", {"source": image, "sampler": 0})},
        "metallicFactor": 0, "roughnessFactor": 1}})

    root = glb.node(output.stem)
    joints = []
    for bone, parent, local in zip(names, parents, local_pose(pose, parents)):
        joints.append(glb.node(bone, root if parent is None else joints[parent], local))
    skin = glb.add("skins", {"joints": joints, "skeleton": root, "inverseBindMatrices": glb.accessor(
        [inverse_matrix(bone) for bone in pose], "MAT4")})
    total = 0
    for number, part in enumerate(parts):
        data = extract(obj, number, part, offsets[number], bone_index)
        total += len(data.indices) // 3
        print(f"  {part.name}: {len(data.indices) // 3} triangles")
        mesh = glb.mesh(part.name, data, material, part.bone is None)
        if part.bone is None:
            glb.node(part.name, root, mesh=mesh, skin=skin)
        else:
            bone = bone_index[part.bone]
            place = relative_to(pose[bone], (part.pivot, (0, 0, 0, 1))) if part.pivot else ((0, 0, 0), (0, 0, 0, 1))
            glb.node(part.name, joints[bone], place, mesh=mesh)
    for clip, (file, speed) in animations.items():
        frame_time, frames = read_animation(compiled(art / "animation" / file, "psa").read_bytes())
        glb.animation(clip, frame_time / speed, frames, parents, joints)
    glb.save(output, root)
    print(f"wrote {output}: {total} triangles")


# --- Light units: own skeleton, own animations, one mesh per outfit ----------

def outlined(data, thickness, uv):
    """Add an inside-out dark shell, which shows only as an outline."""
    normals = {}
    for x, y, z, nx, ny, nz, *_ in data.vertices:
        key = (round(x, 4), round(y, 4), round(z, 4))
        normals[key] = normals.get(key, Vector()) + Vector((nx, ny, nz))
    index, base = {}, len(data.vertices)
    for i, (x, y, z, *_) in enumerate(data.vertices[:base]):
        key = (round(x, 4), round(y, 4), round(z, 4), tuple(data.joints[i]))
        if key not in index:
            n = normals[key[:3]].normalized()
            index[key] = len(data.vertices)
            data.vertices.append((x + n.x * thickness, y + n.y * thickness, z + n.z * thickness, n.x, n.y, n.z, *uv))
            data.joints.append(data.joints[i])
            data.weights.append(data.weights[i])
        index[i] = index[key]
    faces = [data.indices[i:i + 3] for i in range(0, len(data.indices), 3)]
    for a, b, c in faces:
        data.indices += [index[a], index[c], index[b]]


def merge(pieces):
    """pieces: (extracted data, part, bone index). Rigid gear moves into place."""
    result = Export()
    result.vertices, result.indices, result.joints, result.weights, result.colors = [], [], [], [], []
    for data, part, bone in pieces:
        base, (px, py, pz) = len(result.vertices), part.pivot or (0, 0, 0)
        result.vertices += [(v[0] + px, v[1] + py, v[2] - pz, *v[3:]) for v in data.vertices]
        result.joints += data.joints if bone is None else [[bone, 0, 0, 0]] * len(data.vertices)
        result.weights += data.weights if bone is None else [[1.0, 0.0, 0.0, 0.0]] * len(data.vertices)
        result.colors += data.colors
        result.indices += [i + base for i in data.indices]
    return result


def simplified(data, triangles, bones):
    """A reduced copy for units that are small on screen."""
    welded, order = {}, []
    for i, v in enumerate(data.vertices):
        key = (*(round(c, 4) for c in v[:3]), tuple(data.joints[i]))
        welded.setdefault(key, len(welded))
        order.append(welded[key])
    faces = [data.indices[i:i + 3] for i in range(0, len(data.indices), 3)]
    faces = [f for f in faces if len({order[i] for i in f}) == 3]
    mesh = bpy.data.meshes.new("far")
    mesh.from_pydata([(x, y, -z) for x, y, z, _ in welded], [], [[order[i] for i in f] for f in faces])
    layer = mesh.uv_layers.new().data
    for polygon, face in zip(mesh.polygons, faces):
        for loop, i in zip(polygon.loop_indices, face):
            layer[loop].uv = data.vertices[i][6:8]
    if data.colors:
        tint = mesh.color_attributes.new("tint", "FLOAT_COLOR", "CORNER").data
        for polygon, face in zip(mesh.polygons, faces):
            for loop, i in zip(polygon.loop_indices, face):
                tint[loop].color = data.colors[i]
    obj = bpy.data.objects.new("far", mesh)
    bpy.context.collection.objects.link(obj)
    groups = [obj.vertex_groups.new(name=bone) for bone in bones]
    done = set()
    for i, target in enumerate(order):
        if target not in done:
            done.add(target)
            for joint, weight in zip(data.joints[i], data.weights[i]):
                if weight:
                    groups[joint].add([target], weight, "ADD")
    modifier = obj.modifiers.new("decimate", "DECIMATE")
    modifier.ratio = triangles / len(faces)
    small = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    small.polygons.foreach_set("use_smooth", [True] * len(small.polygons))
    small.calc_loop_triangles()

    result, seen = Export(), {}
    result.vertices, result.indices, result.joints, result.weights, result.colors = [], [], [], [], []
    uv = small.uv_layers.active.data
    tint = small.color_attributes["tint"].data if data.colors else None
    for triangle in small.loop_triangles:
        if tint:  # blended by the reduction, so take the strongest colour of the triangle
            total = np.sum([tint[loop].color for loop in triangle.loops], axis=0)
            color = tuple(float(i == int(np.argmax(total)) and total[i] > 0.75) for i in range(4))
        for loop in triangle.loops:
            index = small.loops[loop].vertex_index
            key = (index, *(round(c, 3) for c in uv[loop].uv), *(color if tint else ()))
            if key not in seen:
                seen[key] = len(result.vertices)
                if tint:
                    result.colors.append(color)
                vertex = small.vertices[index]
                (x, y, z), (nx, ny, nz) = vertex.co, vertex.normal
                result.vertices.append((x, y, -z, nx, ny, -nz, *uv[loop].uv))
                weights = sorted(((g.group, g.weight) for g in vertex.groups), key=lambda g: -g[1])[:4]
                total, pad = sum(w for _, w in weights), 4 - len(weights)
                result.joints.append([g for g, _ in weights] + [0] * pad)
                result.weights.append([w / total for _, w in weights] + [0.0] * pad)
            result.indices.append(seen[key])
    return result


def build_light(name, parts, skeleton, clips, outfits, detailed=(), outline=0.0, ink="ink", far_triangles=0, paint=None, planar_detail=0.0):
    """skeleton: (bone, parent, position at rest); bones have no rotation at rest.
    clips: name -> (seconds, function from 0..1 to {bone: (degrees xyz, offset xyz)}).
    outfits: mesh name -> part names. ink names the part whose texture colours the outline.
    far_triangles adds a reduced "<outfit>_far" mesh to show from a distance. It is
    a number, or a function from the outfit's name and triangle count to one.
    paint and planar_detail: see bake() and unwrap().
    """
    output = Path(sys.argv[sys.argv.index("--") + 1])
    names = [bone for bone, _, _ in skeleton]
    bone_index = {bone: i for i, bone in enumerate(names)}
    parents = [None if parent is None else bone_index[parent] for _, parent, _ in skeleton]
    still = (0.0, 0.0, 0.0, 1.0)
    pose = [(position, still) for _, _, position in skeleton]
    rest = local_pose(pose, parents)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    obj, offsets = assemble(parts)
    unwrap(obj, {i for i, p in enumerate(parts) if p.name in detailed}, by_material=bool(TINTS), planar_detail=planar_detail)
    texture = bake(obj, paint, parts, offsets)
    by_name = {part.name: (extract(obj, i, part, offsets[i], bone_index), part, bone_index.get(part.bone))
               for i, part in enumerate(parts)}
    if outline:
        ink_data = by_name[ink][0]
        ink_uv = [float(c) for c in np.mean([ink_data.vertices[i][6:8] for i in ink_data.indices[:3]], axis=0)]

    glb = Glb()
    glb.credit = f"{name}: original model and animations for Tiny-ad"
    png = io.BytesIO()
    texture.save(png, "PNG")
    image = glb.add("images", {"name": name, "bufferView": glb.view(png.getvalue()), "mimeType": "image/png"})
    material = glb.add("materials", {"name": "team_" + name, "pbrMetallicRoughness": {
        "baseColorTexture": {"index": glb.add("textures", {"source": image, "sampler": 0})},
        "metallicFactor": 0, "roughnessFactor": 1}})
    root = glb.node(output.stem)
    joints = []
    for bone, parent, local in zip(names, parents, rest):
        joints.append(glb.node(bone, root if parent is None else joints[parent], local))
    skin = glb.add("skins", {"joints": joints, "skeleton": joints[0], "inverseBindMatrices": glb.accessor(
        [inverse_matrix(bone) for bone in pose], "MAT4")})
    for outfit, wanted in outfits.items():
        data = merge([by_name[part] for part in wanted])
        model = len(data.indices) // 3
        if far_triangles:
            far = simplified(data, far_triangles(outfit, model) if callable(far_triangles) else far_triangles, names)
            glb.node(outfit + "_far", root, mesh=glb.mesh(outfit + "_far", far, material, True), skin=skin)
            print(f"  {outfit}_far: {len(far.indices) // 3} triangles, {len(far.vertices)} vertices")
        if outline:
            outlined(data, outline, ink_uv)
        glb.node(outfit, root, mesh=glb.mesh(outfit, data, material, True), skin=skin)
        print(f"  {outfit}: {model} triangles, {len(data.indices) // 3} with outline, {len(data.vertices)} vertices")

    for clip, (seconds, motion) in clips.items():
        steps = max(2, round(seconds * 20))
        frames = []
        for step in range(steps + 1):
            moves, frame = motion(step / steps), []
            for i, bone in enumerate(names):
                angles, offset = moves.get(bone, ((0, 0, 0), (0, 0, 0)))
                turn = Euler([math.radians(a) for a in angles], "XYZ").to_quaternion()
                frame.append((tuple(r + o for r, o in zip(rest[i][0], offset)), (turn.x, turn.y, turn.z, turn.w)))
            frames.append(frame)
        glb.local_animation(clip, seconds / steps, frames, joints)
    glb.save(output, root)
    print(f"wrote {output}")
