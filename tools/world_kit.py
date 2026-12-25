"""Geometry for buildings and nature, on top of the strips painted by world_textures.py.

Models are built in metres, Y up, with the front towards +Z. export() scales them
to the citizens' size and turns the front to -Z, which is forward in Godot.
A model has at most two surfaces: "structures" and "foliage". Vertex colours
hold a tint and baked soft shadows; their alpha is 0 where the team colour goes.

Runs inside Blender, which is only used for its ray casting.
"""
import json
import math
import struct
from contextlib import contextmanager

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

from world_textures import LEAF_CELLS, LEAF_SIZE, PER_METRE, SIZE, STRIPS, WIDTH, strip_rows

CITIZEN_SCALE = 2.45  # game units per metre: a citizen is 4.36 units tall
ROWS = strip_rows()
UP = np.array([0.0, 1.0, 0.0])
WHITE = (1, 1, 1)


def unit(v):
    v = np.asarray(v, float)
    return v / (np.linalg.norm(v) or 1)


def clip(points, axis, limit, keep_above):
    """Cut a flat polygon [(u, v), ...] at a line."""
    out = []
    for a, b in zip(points, points[1:] + points[:1]):
        da, db = a[axis] - limit, b[axis] - limit
        if not keep_above:
            da, db = -da, -db
        if da >= -1e-9:
            out.append(a)
        if (da > 1e-9 and db < -1e-9) or (da < -1e-9 and db > 1e-9):
            t = da / (da - db)
            out.append(tuple(x + (y - x) * t for x, y in zip(a, b)))
    return out


class Model:
    def __init__(self, seed=1):
        self.rng = np.random.default_rng(seed)
        self.matrix = np.eye(4)
        self.faces = {"structures": [], "foliage": []}  # triangles: positions, uvs, normals, colour, polygon number
        self.polygon = 0
        self.flames = []  # where fires burn: position and size. The game draws them, see shaders/fire.gdshader
        self.repeats = 0  # length of a wall piece, whose neighbours also cast soft shadows on it

    # --- Placing ---

    @contextmanager
    def at(self, x=0, y=0, z=0, turn=0, tilt=0, roll=0, size=1):
        """Everything inside is moved, and turned by degrees around Y, then X and Z."""
        saved = self.matrix
        a, b, c = (math.radians(v) for v in (turn, tilt, roll))
        ry = np.array([[math.cos(a), 0, math.sin(a)], [0, 1, 0], [-math.sin(a), 0, math.cos(a)]])
        rx = np.array([[1, 0, 0], [0, math.cos(b), -math.sin(b)], [0, math.sin(b), math.cos(b)]])
        rz = np.array([[math.cos(c), -math.sin(c), 0], [math.sin(c), math.cos(c), 0], [0, 0, 1]])
        move = np.eye(4)
        move[:3, :3] = ry @ rx @ rz * size
        move[:3, 3] = (x, y, z)
        self.matrix = saved @ move
        yield self
        self.matrix = saved

    def flame(self, x, y, z, size):
        """A fire that burns here, with flames about size metres high."""
        self.flames.append(((self.matrix @ (x, y, z, 1))[:3], size))

    def vary(self, low, high):
        return float(self.rng.uniform(low, high))

    # --- Faces ---

    def add(self, surface, points, uvs, normals, colours):
        m = self.matrix
        turn = m[:3, :3] / np.linalg.norm(m[:3, 0])
        p = [m[:3, :3] @ np.asarray(q, float) + m[:3, 3] for q in points]
        n = [turn @ np.asarray(q, float) for q in normals]
        for i in range(1, len(p) - 1):
            pick = (0, i, i + 1)
            if np.linalg.norm(np.cross(p[i] - p[0], p[i + 1] - p[0])) < 1e-7:
                continue
            self.faces[surface].append(([p[k] for k in pick], [uvs[k] for k in pick], [n[k] for k in pick],
                                        [colours[k] for k in pick], self.polygon))
        self.polygon += 1

    def poly(self, points, mat, along=None, tint=WHITE, team=False, normal_at=None, shift=None, cell=2.6, origin=None):
        """A flat convex polygon, counter-clockwise from outside. The strip's length follows `along`
        (sideways by default). It is cut wherever the strip has to start again."""
        points = [np.asarray(p, float) for p in points]
        n = np.zeros(3)
        for a, b in zip(points, points[1:] + points[:1]):
            n += np.cross(a, b)
        n = unit(n)
        if along is not None:
            u = np.asarray(along, float)
        else:
            u = np.cross(UP, n) if abs(n[1]) < 0.98 else np.array([1.0, 0, 0])
        u = unit(u - n * np.dot(u, n))
        v = np.cross(n, u)
        start = points[0] if origin is None else np.asarray(origin, float)
        flat = [(np.dot(p - start, u), np.dot(p - start, v)) for p in points]
        low_u, low_v = min(p[0] for p in flat), min(p[1] for p in flat)
        flat = [(a - low_u, b - low_v) for a, b in flat]
        base = start + u * low_u + v * low_v
        if shift is None:
            shift = self.vary(0, WIDTH)
        y0, pixels = ROWS[mat]
        height = STRIPS[mat]
        wide, tall = max(p[0] for p in flat), max(p[1] for p in flat)
        for row in range(max(1, math.ceil(tall / height - 1e-4))):
            band = flat
            if tall > height + 1e-4:
                band = clip(clip(flat, 1, row * height, True), 1, (row + 1) * height, False)
            columns = max(1, math.ceil(wide / cell - 1e-4))
            for column in range(columns):
                piece = band
                if columns > 1:
                    piece = clip(clip(band, 0, column * wide / columns, True), 0, (column + 1) * wide / columns, False)
                if len(piece) < 3:
                    continue
                world = [base + u * a + v * b for a, b in piece]
                uvs = [((a + shift) / WIDTH, (y0 + pixels * (1 - np.clip((b - row * height) / height, 0, 1))) / SIZE)
                       for a, b in piece]
                normals = [normal_at(p) if normal_at else n for p in world]
                self.add("structures", world, uvs, normals, [(*tint, 0.0 if team else 1.0)] * len(piece))

    def box(self, x, y, z, w, h, d, mat, top=None, skip="d", along=None, tint=WHITE, team=False, taper=0):
        """x and z are the centre and y the bottom. skip leaves out faces: front back left right up down.
        taper pulls the top in on every side."""
        x0, x1, z0, z1, y1 = x - w / 2, x + w / 2, z - d / 2, z + d / 2, y + h
        a0, a1, c0, c1 = x0 + taper, x1 - taper, z0 + taper, z1 - taper
        sides = {
            "f": [(x0, y, z1), (x1, y, z1), (a1, y1, c1), (a0, y1, c1)],
            "b": [(x1, y, z0), (x0, y, z0), (a0, y1, c0), (a1, y1, c0)],
            "r": [(x1, y, z1), (x1, y, z0), (a1, y1, c0), (a1, y1, c1)],
            "l": [(x0, y, z0), (x0, y, z1), (a0, y1, c1), (a0, y1, c0)],
            "u": [(a0, y1, c1), (a1, y1, c1), (a1, y1, c0), (a0, y1, c0)],
            "d": [(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)],
        }
        for key, points in sides.items():
            if key not in skip:
                self.poly(points, (top or mat) if key == "u" else mat, None if key in "ud" else along, tint, team)

    def beam(self, a, b, w=0.16, h=None, mat="timber", tint=WHITE, ends=True, team=False):
        """A squared timber from a to b."""
        a, b, h = np.asarray(a, float), np.asarray(b, float), h or w
        axis = unit(b - a)
        side = unit(np.cross(axis, UP)) if abs(axis[1]) < 0.95 else np.array([1.0, 0, 0])
        lift = np.cross(side, axis)
        corners = [side * w / 2 * i + lift * h / 2 * j for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for p, q in zip(corners, corners[1:] + corners[:1]):
            face = [a + p, a + q, b + q, b + p]
            if np.dot(np.cross(face[1] - face[0], face[3] - face[0]), p + q) < 0:
                face.reverse()
            self.poly(face, mat, axis, tint, team, cell=4)
        if ends:
            for end, way in ((a, -axis), (b, axis)):
                face = [end + c for c in corners]
                if np.dot(np.cross(face[1] - face[0], face[2] - face[1]), way) < 0:
                    face.reverse()
                self.poly(face, mat, side, tint, team)

    def tube(self, a, b, ra, rb=None, sides=8, mat="bark", around=False, caps="", tint=WHITE, team=False, cell=4, turn=0.0):
        """A round post, or a round wall if the strip should run around it. caps: a and/or b."""
        rb = ra if rb is None else rb
        a, b = np.asarray(a, float), np.asarray(b, float)
        axis = unit(b - a)
        side = unit(np.cross(axis, UP)) if abs(axis[1]) < 0.95 else np.array([1.0, 0, 0])
        front = np.cross(side, axis)
        slope = (ra - rb) / (np.linalg.norm(b - a) or 1)
        spokes = [side * math.cos(t) + front * math.sin(t)
                  for t in (2 * math.pi * (k + turn) / sides for k in range(sides))]
        step = 2 * max(ra, rb) * math.sin(math.pi / sides)
        shift = self.vary(0, WIDTH)

        def outward(p):
            rel = p - a
            rel = rel - axis * np.dot(rel, axis)
            return unit(unit(rel) + axis * slope) if np.linalg.norm(rel) > 1e-6 else axis

        for k in range(sides):
            p, q = spokes[k], spokes[(k + 1) % sides]
            face = [a + p * ra, a + q * ra, b + q * rb, b + p * rb]
            order = 1
            if np.dot(np.cross(q - p, axis), p + q) < 0:
                face, order = [face[1], face[0], face[3], face[2]], -1
            if rb < 1e-6:
                face = face[:3]
            elif ra < 1e-6:
                face = face[1:]
            self.poly(face, mat, None if around else axis, tint, team, outward, shift + order * step * k if around else shift, cell)
        for key, centre, radius, way in (("a", a, ra, -axis), ("b", b, rb, axis)):
            if key in caps:
                self.disc(centre, way, radius, sides, "log_end" if mat == "bark" else mat, tint, spokes=spokes)

    def disc(self, centre, way, radius, sides, mat, tint=WHITE, team=False, spokes=None):
        """A flat round face. log_end shows its growth rings."""
        way = unit(way)
        if spokes is None:
            side = unit(np.cross(UP, way)) if abs(way[1]) < 0.95 else np.array([1.0, 0, 0])
            lift = np.cross(way, side)
            spokes = [side * math.cos(t) + lift * math.sin(t) for t in (2 * math.pi * k / sides for k in range(sides))]
        ring = [np.asarray(centre, float) + s * radius for s in spokes]
        if np.dot(np.cross(ring[1] - ring[0], ring[2] - ring[1]), way) < 0:
            ring.reverse()
            spokes = spokes[::-1]
        if mat != "log_end":
            return self.poly(ring, mat, spokes[0], tint, team)
        y0, pixels = ROWS[mat]
        ends = round(WIDTH / STRIPS[mat])
        slot = int(self.rng.integers(ends))
        uvs = [((slot + 0.5 + 0.46 * math.cos(t)) / ends, (y0 + pixels * (0.5 + 0.46 * math.sin(t))) / SIZE)
               for t in (2 * math.pi * k / len(ring) for k in range(len(ring)))]
        self.add("structures", ring, uvs, [way] * len(ring), [(*tint, 1.0)] * len(ring))

    def leaf_card(self, points, cell, tint=WHITE, normals=None, shades=None):
        """A leaf picture on four points: bottom left, bottom right, top right, top left."""
        x, y, w, h = LEAF_CELLS[cell]
        x, y, w, h = (x + 1) / LEAF_SIZE, (y + 1) / LEAF_SIZE, (w - 2) / LEAF_SIZE, (h - 2) / LEAF_SIZE
        uvs = [(x, y + h), (x + w, y + h), (x + w, y), (x, y)]
        p = [np.asarray(q, float) for q in points]
        n = normals or [unit(np.cross(p[1] - p[0], p[3] - p[0]))] * 4
        shades = shades or [1] * 4
        self.add("foliage", p, uvs, n, [(*(np.array(tint) * s), 1.0) for s in shades])

    def trunk(self, path, radii, sides=6, tint=WHITE):
        """A bent trunk in the foliage texture, so that a tree is one surface."""
        x, y, w, h = LEAF_CELLS["bark"]
        rings = []
        for i, (centre, r) in enumerate(zip(path, radii)):
            centre = np.asarray(centre, float)
            axis = unit(np.asarray(path[min(i + 1, len(path) - 1)], float) - np.asarray(path[max(i - 1, 0)], float))
            side = unit(np.cross(axis, (0, 0, 1)))
            front = np.cross(side, axis)
            rings.append([(centre + r * (side * math.cos(t) + front * math.sin(t)), side * math.cos(t) + front * math.sin(t))
                          for t in (2 * math.pi * k / sides for k in range(sides + 1))])
        length = 0
        for low, high, a, b in zip(rings, rings[1:], path, path[1:]):
            step = float(np.linalg.norm(np.asarray(b, float) - np.asarray(a, float))) * 0.25
            for k in range(sides):
                v0, v1 = ((y + 3 + (h - 6) * t / sides) / LEAF_SIZE for t in (k, k + 1))
                quad = [low[k], low[k + 1], high[k + 1], high[k]]
                uvs = [(length, v0), (length, v1), (length + step, v1), (length + step, v0)]
                if np.dot(np.cross(quad[1][0] - quad[0][0], quad[3][0] - quad[0][0]), quad[0][1]) < 0:
                    quad.reverse()
                    uvs.reverse()
                self.add("foliage", [q[0] for q in quad], uvs, [q[1] for q in quad], [(*tint, 1.0)] * 4)
            length += step

    # --- Finishing ---

    def triangles(self):
        return sum(len(f) for f in self.faces.values())

    def soft_shadows(self, reach=2.2, rays=40, darkest=0.42):
        """Darken corners, eaves and the foot of walls (0 A.D. uses ambient occlusion textures for this)."""
        steps = (-self.repeats, 0, self.repeats) if self.repeats else (0,)
        # The ends of a wall piece touch those of the next one, so they cast no shadow.
        solids = [f[0] for f in self.faces["structures"] if not self.repeats or any(abs(abs(p[0]) - self.repeats / 2) > 1e-4 for p in f[0])]
        blockers = [Vector((p[0] + step, p[1], p[2])) for step in steps for points in solids for p in points]
        solid = BVHTree.FromPolygons(blockers, [(i, i + 1, i + 2) for i in range(0, len(blockers), 3)]) if blockers else None
        directions = []
        for k in range(rays):  # evenly spread, more of them straight ahead
            r, t = math.sqrt((k + 0.5) / rays), k * 2.399963
            directions.append((r * math.cos(t), r * math.sin(t), math.sqrt(max(0, 1 - r * r))))
        known = {}

        def openness(p, n):
            key = (*(round(float(c), 3) for c in p), *(round(float(c), 2) for c in n))
            if key in known:
                return known[key]
            n = Vector(n).normalized()
            side = n.orthogonal().normalized()
            lift = n.cross(side)
            start = Vector(p) + n * 0.02
            free, buried = 0.0, 0
            for a, b, c in directions:
                way = side * a + lift * b + n * c
                hit = solid.ray_cast(start, way, reach) if solid else (None,)
                far = hit[3] if hit[0] is not None else reach
                if hit[0] is not None and hit[1].dot(way) > 0 and hit[3] < 0.5:
                    buried += 1
                if way.y < -1e-4 and start.y / -way.y < far:
                    far = max(0, start.y) / -way.y
                    free += 0.25 + 0.75 * far / reach  # the ground reflects some light
                else:
                    free += (far / reach) ** 0.7
            known[key] = None if buried > rays * 0.4 else free / rays
            return known[key]

        groups = {}
        for face in self.faces["structures"]:
            groups.setdefault(face[4], []).append(face)
        for group in groups.values():
            values = [[openness(p, n) for p, n in zip(f[0], f[2])] for f in group]
            seen = [v for row in values for v in row if v is not None]
            middle = sum(seen) / len(seen) if seen else 0.6
            for face, row in zip(group, values):
                for k, v in enumerate(row):
                    v = middle if v is None else v
                    s = darkest + (1 - darkest) * min(1.0, v * 1.08)
                    r, g, b, a = face[3][k]
                    face[3][k] = (r * s, g * s, b * s, a)


def surface_arrays(faces):
    index, rows, order = {}, [], []
    for points, uvs, normals, colours, _ in faces:
        for p, t, n, c in zip(points, uvs, normals, colours):
            p, n = p * CITIZEN_SCALE, unit(n)
            row = (-p[0], p[1], -p[2], -n[0], n[1], -n[2], *t, *c)
            key = tuple(round(float(v), 4) for v in row)
            if key not in index:
                index[key] = len(rows)
                rows.append(key)
            order.append(index[key])
    return np.array(rows, np.float32), np.array(order, np.uint32)


def export(models, path, credit):
    """Write {name: Model} as one .glb, a mesh per model."""
    blob, views, accessors, meshes, nodes, roots = bytearray(), [], [], [], [], []
    materials = [{"name": "structures"}, {"name": "foliage", "alphaMode": "MASK", "doubleSided": True}]

    def store(data, kind, component, target, normalized=False, limits=False):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": data.nbytes, "target": target})
        blob.extend(data.tobytes())
        entry = {"bufferView": len(views) - 1, "componentType": component, "count": len(data), "type": kind}
        if normalized:
            entry["normalized"] = True
        if limits:
            entry["min"], entry["max"] = data.min(0).tolist(), data.max(0).tolist()
        accessors.append(entry)
        return len(accessors) - 1

    for name, model in models.items():
        primitives = []
        for number, surface in enumerate(("structures", "foliage")):
            if not model.faces[surface]:
                continue
            rows, order = surface_arrays(model.faces[surface])
            colour = (np.clip(rows[:, 8:12], 0, 1) * 255 + 0.5).astype(np.uint8)
            primitives.append({"material": number, "attributes": {
                "POSITION": store(rows[:, 0:3], "VEC3", 5126, 34962, limits=True),
                "NORMAL": store(rows[:, 3:6], "VEC3", 5126, 34962),
                "TEXCOORD_0": store(rows[:, 6:8], "VEC2", 5126, 34962),
                "COLOR_0": store(colour, "VEC4", 5121, 34962, True),
            }, "indices": store(order, "SCALAR", 5125, 34963)})
        meshes.append({"name": name, "primitives": primitives})
        nodes.append({"name": name, "mesh": len(meshes) - 1})
        roots.append(len(nodes) - 1)
        if model.flames:
            nodes[-1]["children"] = list(range(len(nodes), len(nodes) + len(model.flames)))
        for number, ((x, y, z), size) in enumerate(model.flames, 1):
            nodes.append({"name": f"{name}_flame_{number}", "scale": [size * CITIZEN_SCALE] * 3,
                          "translation": [float(v) * CITIZEN_SCALE for v in (-x, y, -z)]})
    while len(blob) % 4:
        blob.append(0)
    document = {"asset": {"version": "2.0", "generator": "Tiny-ad world_kit.py", "copyright": credit}, "scene": 0,
                "scenes": [{"nodes": roots}], "nodes": nodes, "meshes": meshes, "materials": materials,
                "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
    text = json.dumps(document, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(blob)) + struct.pack("<I4s", len(text), b"JSON")
                     + text + struct.pack("<I4s", len(blob), b"BIN\0") + blob)
