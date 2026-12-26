"""Bodies made of simple shapes that melt together, turned into a mesh with a painted skin.

x is forward, y is up and z is to the right, as in the sketches. Lengths are those of the sketches
too, where a citizen is 1.72 tall.
"""
import math

import fast_simplification
import numpy as np
import xatlas
from PIL import Image
from scipy import ndimage
from skimage import measure

CAPSULE, ELLIPSOID, TRIANGLE, CUT, BOX = range(5)


def vec(*values):
    return np.array(values, float)


def unit(a):
    return a / (np.linalg.norm(a) + 1e-12)


def rgb(colour):
    return np.array([int(colour[i:i + 2], 16) / 255 for i in (1, 3, 5)]) if isinstance(colour, str) else np.array(colour, float)


def turned(yaw=0, pitch=0, roll=0):
    """Pitch lifts x towards y, yaw turns x towards z, roll is about x. In degrees."""
    y, p, r = map(math.radians, (yaw, pitch, roll))
    a = np.array([[math.cos(y), 0, -math.sin(y)], [0, 1, 0], [math.sin(y), 0, math.cos(y)]])
    b = np.array([[math.cos(p), -math.sin(p), 0], [math.sin(p), math.cos(p), 0], [0, 0, 1]])
    c = np.array([[1, 0, 0], [0, math.cos(r), -math.sin(r)], [0, math.sin(r), math.cos(r)]])
    return a @ b @ c


class Part:
    """One shape. `limb` says which bones may move it, `soft` how far it melts into the others."""

    def __init__(self, kind, a, b, c, r1, r2, axes, soft, fur, colour, flow, limb):
        self.kind, self.a, self.b, self.c, self.r1, self.r2 = kind, vec(*a), vec(*b), vec(*c), r1, r2
        self.axes, self.soft, self.fur, self.colour, self.flow, self.limb = np.array(axes, float), soft, fur, rgb(colour), unit(vec(*flow)), limb

    def box(self):
        if self.kind in (CAPSULE, TRIANGLE):
            ends = [(self.a, self.r1), (self.b, self.r2 if self.kind == CAPSULE else self.r1)] + ([(self.c, self.r1)] if self.kind == TRIANGLE else [])
            return np.min([p - r for p, r in ends], 0), np.max([p + r for p, r in ends], 0)
        reach = np.sqrt(((self.axes * self.b) ** 2).sum(1)) if self.kind != BOX else np.abs(self.axes * self.b).sum(1)
        return self.a - reach, self.a + reach

    def distance(self, p):
        """From the points p, an array of (..., 3), to the surface. Below 0 inside."""
        if self.kind == CAPSULE:
            way, here = self.b - self.a, p - self.a
            size = way @ way
            share = np.clip(here @ way / size, 0, 1) if size > 1e-12 else np.zeros(p.shape[:-1])
            return np.linalg.norm(here - share[..., None] * way, axis=-1) - (self.r1 + (self.r2 - self.r1) * share)
        if self.kind == TRIANGLE:
            return self.from_triangle(p) - self.r1
        here = (p - self.a) @ self.axes
        if self.kind == BOX:
            out = np.abs(here) - self.b + self.r1
            return np.linalg.norm(np.maximum(out, 0), axis=-1) + np.minimum(out.max(-1), 0) - self.r1
        near, steep = np.linalg.norm(here / self.b, axis=-1), np.linalg.norm(here / self.b ** 2, axis=-1)
        return np.where(steep < 1e-9, -self.b.min(), near * (near - 1) / np.maximum(steep, 1e-9))

    def from_triangle(self, p):
        a, b, c = self.a, self.b, self.c
        flat = np.cross(b - a, a - c)
        edges = [(b - a, p - a), (c - b, p - b), (a - c, p - c)]
        inside = sum(np.sign(here @ np.cross(way, flat)) for way, here in edges) >= 2
        nearest = np.min([np.linalg.norm(way * np.clip(here @ way / (way @ way), 0, 1)[..., None] - here, axis=-1) for way, here in edges], 0)
        return np.where(inside, np.abs((p - a) @ flat) / (np.linalg.norm(flat) + 1e-12), nearest)


class Shape:
    def __init__(self):
        self.parts = []
        self.mirrored = False
        self.limb = "body"
        self.bare = set()  # the parts without scales, by number

    # The shapes. `limb` with a * at its end becomes R or L for the two sides.
    def _add(self, kind, a, b, c, r1, r2, axes, soft, fur, colour, flow):
        def name(side):
            return self.limb.replace("*", side)
        self.parts.append(Part(kind, a, b, c, r1, r2, axes, soft, fur, colour, flow, name("R")))
        if self.mirrored:
            flip = vec(1, 1, -1)
            self.parts.append(Part(kind, vec(*a) * flip, vec(*b) * flip if kind in (CAPSULE, TRIANGLE) else b, vec(*c) * flip,
                                   r1, r2, np.array(axes, float) * flip[:, None], soft, fur, colour, vec(*flow) * flip, name("L")))

    def cap(self, a, ra, b, rb, colour, soft=.03, fur=0, flow=None):
        self._add(CAPSULE, a, b, (0, 0, 0), ra, rb, np.eye(3), soft, fur, colour, flow if flow is not None else np.subtract(b, a) + 1e-6)

    def ell(self, centre, radii, colour, soft=.03, fur=0, yaw=0, pitch=0, roll=0, flow=None):
        axes = turned(yaw, pitch, roll)
        self._add(ELLIPSOID, centre, radii, (0, 0, 0), 0, 0, axes, soft, fur, colour, flow if flow is not None else axes[:, 0])

    def cut(self, centre, radii, colour, soft=.005, yaw=0, pitch=0, roll=0):
        axes = turned(yaw, pitch, roll)
        self._add(CUT, centre, radii, (0, 0, 0), 0, 0, axes, soft, 0, colour, axes[:, 0])

    def box(self, centre, half, colour, soft=0, round_=.005, fur=0, yaw=0, pitch=0, roll=0):
        axes = turned(yaw, pitch, roll)
        self._add(BOX, centre, half, (0, 0, 0), round_, 0, axes, soft, fur, colour, axes[:, 0])

    def tri(self, a, b, c, thick, colour, soft=.005, fur=0, flow=None):
        self._add(TRIANGLE, a, b, c, thick, 0, np.eye(3), soft, fur, colour, flow if flow is not None else np.subtract(b, a))

    def chain(self, points, colour, soft=.03, fur=0, steps=4, end_colour=None):
        """A smooth tube through points (x, y, z, radius)."""
        q = np.array(points, float)
        if len(q) > 2 and steps > 1:
            e = np.vstack([2 * q[0] - q[1], q, 2 * q[-1] - q[-2]])
            line = []
            for i in range(len(q) - 1):
                p0, p1, p2, p3 = e[i:i + 4]
                for t in np.arange(steps) / steps:
                    line.append(.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
            q = np.array(line + [q[-1]])
            q[:, 3] = np.maximum(q[:, 3], .002)
        for i in range(len(q) - 1):
            share = i / max(len(q) - 2, 1)
            tone = rgb(colour) * (1 - share) + rgb(end_colour) * share if end_colour else colour
            self.cap(q[i][:3], q[i][3], q[i + 1][:3], q[i + 1][3], tone, soft if i == 0 else min(soft, .12 * q[i][3]), fur)
        return q

    def both_sides(self):
        shape = self

        class Both:
            def __enter__(self):
                shape.mirrored = True

            def __exit__(self, *_):
                shape.mirrored = False
        return Both()

    def shrink(self, scale):
        """Everything in it, about the ground below its middle."""
        self.place(0, scale)
        for part in self.parts:
            part.soft *= scale

    def place(self, first, scale=1, move=(0, 0, 0), yaw=0, pitch=0):
        """Turns the parts since that number, makes them larger and moves them."""
        turn = turned(yaw, pitch)
        for part in self.parts[first:]:
            part.a = turn @ part.a * scale + move
            if part.kind in (CAPSULE, TRIANGLE):
                part.b, part.c = turn @ part.b * scale + move, turn @ part.c * scale + move
            else:
                part.b = part.b * scale
                part.axes = turn @ part.axes
            part.r1, part.r2, part.flow = part.r1 * scale, part.r2 * scale, turn @ part.flow

    def without_scales(self, first):
        """What was added since the part with this number is a thing, not a body."""
        self.bare.update(range(first, len(self.parts)))

    # From here on, the way to a mesh.
    def field(self, cell):
        """The distance to the surface on a grid, right where it is near 0."""
        boxes = [part.box() for part in self.parts if part.kind != CUT]
        low = np.min([b[0] for b in boxes], 0) - 4 * cell
        size = np.ceil((np.max([b[1] for b in boxes], 0) + 4 * cell - low) / cell).astype(int) + 1
        grid = np.full(size, 9., np.float32)
        for part in sorted(self.parts, key=lambda part: part.kind == CUT):
            a, b = part.box()
            room = part.soft + 5 * cell
            i, j = np.maximum(((a - room - low) / cell).astype(int), 0), np.minimum(((b + room - low) / cell).astype(int) + 2, size)
            where = tuple(slice(*ends) for ends in zip(i, j))
            points = np.stack(np.meshgrid(*[low[k] + cell * np.arange(i[k], j[k]) for k in range(3)], indexing="ij"), -1)
            old, new = grid[where], part.distance(points)
            if part.kind == CUT:
                soft = max(part.soft, 1e-4)
                melt = np.maximum(soft - np.abs(old + new), 0) / soft
                grid[where] = np.maximum(old, -new) + melt ** 2 * soft / 4
            else:
                melt = np.maximum(part.soft - np.abs(old - new), 0) / part.soft if part.soft > 0 else 0
                grid[where] = np.minimum(old, new) - melt ** 2 * part.soft / 4
        return grid, low

    def mesh(self, triangles, cell):
        grid, low = self.field(cell)
        points, faces, _, _ = measure.marching_cubes(grid, 0)
        faces = faces[:, ::-1] if self.is_inside_out(points, faces) else faces
        points = points * cell + low
        # Every loose bit keeps its share of the triangles.
        points, faces = fast_simplification.simplify(points.astype(np.float32), faces.astype(np.int32), target_count=triangles, agg=4)
        slopes = [ndimage.gaussian_filter(np.gradient(grid, axis=k), 1) for k in range(3)]
        normals = np.stack([ndimage.map_coordinates(slope, ((points - low) / cell).T, order=1) for slope in slopes], -1)
        normals /= np.linalg.norm(normals, axis=1)[:, None] + 1e-9
        return points.astype(float), faces, normals, (grid, low, cell)

    @staticmethod
    def is_inside_out(points, faces):
        a, b, c = (points[faces[:, i]] for i in range(3))
        return np.einsum("ij,ij->i", a, np.cross(b, c)).sum() < 0

    def distances(self, points):
        """From each point to each part. Holes only count at their walls."""
        found = np.full((len(points), len(self.parts)), 9., np.float32)
        for i, part in enumerate(self.parts):
            low, high = part.box()
            near = np.all((points > low - .15) & (points < high + .15), 1)
            if near.any():
                d = part.distance(points[near])
                found[near, i] = np.where(np.abs(d) < .008, -.05, 9) if part.kind == CUT else d
        return found

    def limbs_at(self, points):
        return np.array([part.limb for part in self.parts])[self.distances(points).argmin(1)]

    def paint(self, points, normals, field, scales, seed, grain):
        """The colour of the skin: every part's own, with hair or scales, and dark in the folds."""
        d = self.distances(points)
        order = d.argmin(1)
        nearest = d[np.arange(len(d)), order]
        soft = np.array([part.soft for part in self.parts])
        width = .22 * np.minimum(soft[None], soft[order][:, None]) + .004
        share = np.exp(-(d - nearest[:, None]) / width)
        share[share < 1e-3] = 0
        share /= share.sum(1)[:, None]
        colour = share @ np.array([part.colour for part in self.parts])
        fur = share @ np.array([part.fur for part in self.parts])
        flows = np.array([part.flow for part in self.parts])
        same = np.sign(np.einsum("ij,kj->ik", flows[order], flows))
        flow = np.einsum("ij,ij,jk->ik", share, np.where(same == 0, 1, same), flows)
        flow -= normals * np.einsum("ij,ij->i", flow, normals)[:, None]
        flow /= np.linalg.norm(flow, axis=1)[:, None] + 1e-6
        noise = Noise(seed)
        broad, small = noise.at(points * 5 * grain), noise.at(points * 17 * grain)
        colour = colour * (1 + .34 * (broad - .5) + .26 * (small - .5))[:, None]
        colour += (np.array([.05, .02, -.03]) * (noise.at(points * 3.1 + 9) - .5)[:, None])  # warmer here, cooler there
        # Hairs: fine noise, drawn out along the way they lie.
        length = np.clip(fur, 0, .12)
        hairs = np.mean([noise.at((points + flow * (length * t)[:, None]) * 95 * grain) for t in np.linspace(-.6, .6, 9)], 0)
        hairy = np.clip((fur - .008) / .025, 0, 1)  # bare skin only has a fine grain
        colour *= (1 + (.22 + .63 * hairy) * np.clip((hairs - .5) * (.8 + 1.8 * hairy), -.5, .5))[:, None]
        if scales:
            edge = noise.cells(points / scales)
            bare = np.clip(1 - fur / .02, 0, 1) * ~np.isin(order, list(self.bare))
            colour *= (1 - .42 * bare * np.clip(1 - edge * 3.2, 0, 1) + .12 * bare * np.clip(edge - .3, 0, 1))[:, None]
        # Light from above, and little of it in the folds.
        grid, low, cell = field
        open_ = np.ones(len(points))
        for i in range(1, 5):
            far = .03 * i
            open_ -= np.clip(far - ndimage.map_coordinates(grid, ((points + normals * far - low) / cell).T, order=1, mode="nearest"), 0, far) / far * .17
        colour *= (open_ * (.9 + .16 * normals[:, 1]))[:, None]
        return np.clip(colour, 0, 1)


class Noise:
    def __init__(self, seed):
        self.table = np.random.default_rng(seed).random((64, 64, 64)).astype(np.float32)

    def at(self, points):
        return ndimage.map_coordinates(self.table, np.mod(points, 64).T, order=1, mode="grid-wrap")

    def cells(self, points):
        """From the middle of a cell, where it is large, to its edge at 0."""
        base = np.floor(points)
        near = np.full((len(points), 2), 9.)
        for x in (-1, 0, 1):
            for y in (-1, 0, 1):
                for z in (-1, 0, 1):
                    cell = (base + (x, y, z)).astype(int)
                    i, j, k = cell.T % 63
                    jitter = np.stack([self.table[i, j, k], self.table[i + 1, j, k], self.table[i, j + 1, k]], -1)
                    far = np.linalg.norm(cell + .15 + .7 * jitter - points, axis=1)
                    near = np.sort(np.column_stack([near, far]), 1)[:, :2]
        return near[:, 1] - near[:, 0]


def unfold(points, faces, normals, size):
    """Lays the skin flat. Returns the mesh cut along its seams."""
    atlas = xatlas.Atlas()
    atlas.add_mesh(points.astype(np.float32), faces.astype(np.uint32), normals.astype(np.float32))
    options = xatlas.PackOptions()
    options.resolution, options.padding, options.bilinear = size, 3, True
    atlas.generate(pack_options=options)
    source, faces, places = atlas[0]
    return points[source], faces, normals[source], places


def bake(shape, points, faces, normals, places, field, size, scales, seed, grain):
    """Paints the picture that goes on the mesh. `grain` is larger for finer hair."""
    where, spots, ways = [], [], []
    for face in faces:
        flat = places[face] * size - .5
        low, high = np.floor(flat.min(0) - 1).astype(int), np.ceil(flat.max(0) + 1).astype(int) + 1
        u, v = np.meshgrid(np.arange(max(low[0], 0), min(high[0], size)), np.arange(max(low[1], 0), min(high[1], size)))
        (ax, ay), (bx, by), (cx, cy) = flat
        area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
        if abs(area) < 1e-9:
            continue
        b = ((u - ax) * (cy - ay) - (cx - ax) * (v - ay)) / area
        c = ((bx - ax) * (v - ay) - (u - ax) * (by - ay)) / area
        share = np.stack([1 - b - c, b, c], -1)
        inside = share.min(-1) > -.02
        share = share[inside]
        where.append(v[inside] * size + u[inside])
        spots.append(share @ points[face])
        ways.append(share @ normals[face])
    where, spots, ways = np.concatenate(where), np.concatenate(spots), np.concatenate(ways)
    where, first = np.unique(where, return_index=True)
    spots, ways = spots[first], ways[first]
    ways /= np.linalg.norm(ways, axis=1)[:, None] + 1e-9
    picture, known = np.zeros((size * size, 3)), np.zeros(size * size, bool)
    for part in np.array_split(np.arange(len(where)), max(len(where) // 60000, 1)):
        picture[where[part]] = shape.paint(spots[part], ways[part], field, scales, seed, grain)
    known[where] = True
    nearest = ndimage.distance_transform_edt(~known.reshape(size, size), return_distances=False, return_indices=True)
    picture = picture.reshape(size, size, 3)[tuple(nearest)]  # so that no seam shows from far away
    return Image.fromarray((picture * 255).round().astype(np.uint8))
