#!/usr/bin/env python3
"""Write the scenes that show the world models.

Usage: python3 tools/build_demo_scenes.py      (from the project folder)

  scenes/tests/world_catalogue.tscn   every building at every level, and all of nature
  scenes/starts/village_0.tscn       only five citizens around a camp fire
  scenes/starts/hall.tscn            five citizens and a town centre
  scenes/starts/hall_farm.tscn       the same with a farm and its field
  scenes/starts/village_1.tscn       five citizens and level 1 buildings, for older stories
  scenes/starts/village_2.tscn       a grown village with level 2 buildings and a palisade
  scenes/starts/village_3.tscn       a walled town with level 3 buildings, for older stories
"""
import math
import random

M = 2.45  # game units per metre, as in world_kit.py
WALL = 6 * M  # length of one piece of wall
NATURE = {"oak": 3, "pine": 3, "olive": 2, "young_tree": 1, "berry_bush": 2, "tree_stump": 2, "grass": 1, "rock": 2,
          "stone_deposit": 2, "iron_deposit": 2}
HAIR = {"man": ["short", "swept", "messy", "tied", "receding", "shoulder"],
        "woman": ["long", "ponytail", "bun", "bob", "braid", "crown"]}
CLOTHES = [(0.72, 0.6, 0.42), (0.5, 0.55, 0.34), (0.62, 0.38, 0.28), (0.52, 0.5, 0.5), (0.7, 0.55, 0.3), (0.42, 0.5, 0.52)]

HEAD = """[gd_scene format=3]

[sub_resource type="Environment" id="Environment"]
background_mode = 1
background_color = Color(0.62, 0.72, 0.8, 1)
ambient_light_source = 2
ambient_light_color = Color(0.78, 0.84, 1, 1)
ambient_light_energy = 0.32

[sub_resource type="StandardMaterial3D" id="GroundMaterial"]
albedo_color = Color(0.4, 0.45, 0.26, 1)

[sub_resource type="PlaneMesh" id="Ground"]
size = Vector2(900, 900)
material = SubResource("GroundMaterial")

[node name="{name}" type="Node3D"]

[node name="WorldEnvironment" type="WorldEnvironment" parent="."]
environment = SubResource("Environment")

[node name="Sun" type="DirectionalLight3D" parent="."]
rotation_degrees = Vector3(-48, 150, 0)
light_color = Color(1, 0.95, 0.86, 1)
light_energy = 0.52
shadow_enabled = true
directional_shadow_max_distance = {shadow}

[node name="Ground" type="MeshInstance3D" parent="."]
mesh = SubResource("Ground")

[node name="Camera3D" type="Camera3D" parent="."]
position = Vector3({camera})
rotation_degrees = Vector3({pitch}, 180, 0)
fov = 38.0
current = true
"""


class Scene:
    def __init__(self, name, camera, pitch, seed=5, shadow=320):
        self.name, self.random, self.count = name, random.Random(seed), {}
        self.text = [HEAD.format(name=name, camera=", ".join(map(str, camera)), pitch=pitch, shadow=shadow)]
        self.taken = []  # x, z, radius

    def node(self, title, kind, x, z, turn, lines, y=0):
        number = self.count[title] = self.count.get(title, 0) + 1
        self.text.append(f'[node name="{title}{number}" type="{kind}" parent="."]\n'
                         f'position = Vector3({x:.2f}, {y:.2f}, {z:.2f})\nrotation_degrees = Vector3(0, {turn:.0f}, 0)\n' + "\n".join(lines) + "\n")

    def building(self, kind, level, x, z, turn=0, radius=11):
        self.taken.append((x, z, radius))
        title = "".join(word.capitalize() for word in kind.split("_"))
        self.node(title, "Building", x, z, turn, [f'kind = "{kind}"', f"level = {level}"])

    def nature(self, kind, x, z, variant=None, turn=None, radius=3):
        self.taken.append((x, z, radius))
        title = "".join(word.capitalize() for word in kind.split("_"))
        self.node(title, "NatureObject", x, z, self.random.uniform(0, 360) if turn is None else turn,
                  [f'kind = "{kind}"', f"variant = {variant or self.random.randint(1, NATURE[kind])}"])

    def citizen(self, x, z, turn=None, animation="idle"):
        r = self.random
        sex = r.choice(["man", "woman"])
        colour = ", ".join(map(str, r.choice(CLOTHES)))
        self.node("Citizen", "Citizen", x, z, r.uniform(0, 360) if turn is None else turn, [
            f'sex = "{sex}"', f'build = "{r.choice(["average", "tall", "stout", "strong", "small"])}"',
            f'hairstyle = "{r.choice(HAIR[sex])}"', f'hair_color = "{r.choice(["black", "brown", "yellow", "gray"])}"',
            f'skin_color = "{r.choice(["pale", "light", "tan", "brown", "dark"])}"', f"clothes_color = Color({colour}, 1)",
            f'animation = "{animation}"'])

    def label(self, text, x, z, size=5.0):
        self.node("Label", "Label3D", x, z, 180, [f'text = "{text}"', f"pixel_size = {size / 100}", "font_size = 64",
                                                  "outline_size = 16", "billboard = 1", "no_depth_test = true"], y=5)

    def free(self, x, z, radius):
        return all(math.hypot(x - a, z - b) > radius + r for a, b, r in self.taken)

    def scatter(self, kinds, count, inner, outer, centre=(0, 0), radius=3.0):
        """Plants between two distances from the centre, wherever there is room."""
        for _ in range(count):
            for _ in range(30):
                a, d = self.random.uniform(0, 2 * math.pi), math.sqrt(self.random.uniform(inner ** 2, outer ** 2))
                x, z = centre[0] + math.cos(a) * d * 1.25, centre[1] + math.sin(a) * d
                if self.free(x, z, radius):
                    self.nature(self.random.choice(kinds), x, z, radius=radius)
                    break

    def people(self, count, reach, centre=(0, 0)):
        for _ in range(count):
            for _ in range(40):
                x, z = centre[0] + self.random.uniform(-reach, reach) * 1.2, centre[1] + self.random.uniform(-reach, reach)
                if self.free(x, z, 1.0):
                    self.citizen(x, z, animation=self.random.choice(["idle", "walk", "walk", "build"]))
                    self.taken.append((x, z, 1.5))
                    break

    def walls(self, level, wide, deep, z0=0):
        """A rectangle of walls. wide and deep count wall pieces; the gate is in the middle of the front."""
        w, d = wide * WALL / 2, deep * WALL / 2
        for k in range(wide):
            x = -w + (k + 0.5) * WALL
            self.building("gate" if k == wide // 2 else "wall", level, x, z0 - d, 0, 6)
            self.building("wall", level, x, z0 + d, 180, 6)
        for k in range(deep):
            z = z0 - d + (k + 0.5) * WALL
            self.building("wall", level, w, z, -90, 6)
            self.building("wall", level, -w, z, 90, 6)
        for x in (-w, w):
            for z in (z0 - d, z0 + d):
                self.building("wall_tower", level, x, z, 0 if z < z0 else 180, 6)

    def save(self):
        path = f"scenes/{'tests' if self.name == 'world_catalogue' else 'starts'}/{self.name}.tscn"
        with open(path, "w") as file:
            file.write("\n".join(self.text))
        print(path, sum(self.count.values()), "objects")


def catalogue():
    s = Scene("world_catalogue", (0, 205, -225), -44, shadow=700)
    columns = (["field", "house", "farm", "storehouse", "woodcutter", "blacksmith", "school", "town_centre"],
               ["wall", "gate", "wall_tower", "watchtower", "archery_range", "stable", "barracks", "temple"])
    size = {"town_centre": 40, "barracks": 36, "temple": 32, "archery_range": 34, "field": 28, "farm": 26, "stable": 27}
    for column in range(2):
        z = -60.0
        for kind in columns[column]:
            step = size.get(kind, 23)
            z += step / 2
            for level in (1, 2, 3):
                x = (75 if column == 0 else -75) + (2 - level) * max(step, 24)
                s.building(kind, level, x, z)
            s.label(kind.replace("_", " ").capitalize(), 75 + 64 if column == 0 else -75 - 78, z, 8)
            z += step / 2 + 3
    z = -84
    x = 124
    for kind, variants in NATURE.items():
        for variant in range(1, variants + 1):
            s.nature(kind, x, z, variant, 0)
            x -= 12.5
    for k in range(6):
        s.citizen(12 - k * 5, -64, 0)
    s.save()


def village_0():
    s = Scene("village_0", (4, 40, -66), -33, seed=8)
    s.building("camp", 1, 0, 0, 0, 10)
    for x, z, turn in ((-3.2, -5.6, 320), (3.4, -5.4, 40), (5.5, -9, 60), (-7.5, -8.5, 300), (0.5, -10.5, 5)):
        s.citizen(x, z, turn)
        s.taken.append((x, z, 2))
    s.taken.append((0, -32, 25))  # room for the town centre
    for x, z in ((18, 12), (22, 9), (17, 7), (23, 14)):
        s.nature("berry_bush", x, z)
    s.nature("stone_deposit", -28, 12, 1, radius=7)
    s.nature("iron_deposit", -44, 36, 1, radius=7)
    s.scatter(["oak", "oak", "pine", "young_tree"], 75, 27, 105, (0, 6), 3.4)
    s.scatter(["tree_stump", "rock"], 6, 25, 60, (0, 6))
    s.scatter(["grass"], 90, 10, 85, (0, 0), 0.8)
    s.save()


def hall(name, farm):
    s = Scene(name, (6, 58, -88), -34, seed=11)
    s.building("town_centre", 1, 0, 4, 0, 15)
    if farm:
        s.building("farm", 1, -27, 8, 0, 12)
        s.building("field", 1, -27, -14, 0, 13)
    s.taken += [(-27, 8, 12), (-27, -14, 13)]  # so that both have the same land
    for x, z, turn, action in ((4, -14, 160, "idle"), (-6, -13, 200, "idle"), (-12, -18, 220, "idle"), (10, -20, 140, "idle"), (1, -21, 180, "idle")):
        s.citizen(x, z, turn, action)
        s.taken.append((x, z, 2))
    s.taken += [(0, z, 6) for z in range(-105, -20, 8)]  # the road
    for x, z in ((20, -34), (25, -36), (17, -38), (23, -31)):
        s.nature("berry_bush", x, z)
    s.nature("stone_deposit", -30, 34, 1, radius=7)
    s.nature("iron_deposit", 34, 32, 1, radius=7)
    s.scatter(["oak", "oak", "pine", "young_tree"], 70, 36, 105, (0, 10), 3.4)
    s.scatter(["tree_stump", "rock"], 8, 30, 52, (0, 10))
    s.scatter(["grass"], 90, 10, 85, (0, 0), 0.8)
    s.save()


def village_1():
    s = Scene("village_1", (6, 58, -88), -34)
    s.building("town_centre", 1, 0, 4, 0, 15)
    s.building("house", 1, 26, 10, 25, 8)
    s.building("house", 1, -24, 16, -20, 8)
    s.building("storehouse", 1, 24, -12, 60, 8)
    s.building("field", 1, -27, -12, 0, 12)
    s.building("woodcutter", 1, 46, 2, 20, 10)
    for x, z, turn, action in ((4, -14, 160, "idle"), (-6, -13, 200, "idle"), (-27, -10, 90, "build"), (44, -7, 0, "build"), (16, -18, 100, "walk")):
        s.citizen(x, z, turn, action)
        s.taken.append((x, z, 2))
    for x, z in ((20, -34), (25, -36), (17, -38)):
        s.nature("berry_bush", x, z)
    s.nature("stone_deposit", -52, 18, 1, radius=7)
    s.nature("iron_deposit", -46, 34, 1, radius=7)
    s.scatter(["oak", "oak", "pine", "young_tree"], 60, 48, 105, (0, 10), 3.4)
    s.scatter(["tree_stump", "rock"], 9, 30, 60, (0, 10))
    s.scatter(["grass"], 90, 10, 85, (0, 0), 0.8)
    s.save()


def village_2():
    s = Scene("village_2", (6, 92, -128), -37)
    s.walls(1, 11, 7, 6)
    s.building("town_centre", 2, 0, 14, 0, 18)
    for x, z, turn in ((-31, 24, 35), (-29, 42, 20), (-10, 45, 0), (10, 45, 0), (29, 42, -20), (31, 25, -35)):
        s.building("house", 2, x, z, turn, 9)
    s.building("storehouse", 2, -29, 2, 30, 10)
    s.building("blacksmith", 2, 29, 4, -30, 10)
    s.building("barracks", 2, 57, 35, -20, 17)
    s.building("temple", 2, -55, 34, 25, 16)
    s.building("school", 2, 55, 6, -40, 11)
    s.building("farm", 2, -57, 5, 25, 12)
    s.building("field", 2, -58, -20, 0, 14)
    s.building("field", 2, -31, -24, 0, 13)
    s.building("woodcutter", 2, 58, -22, -10, 12)
    s.building("watchtower", 2, 24, -30, 0, 7)
    s.building("stable", 1, 38, -18, -15, 11)
    s.taken += [(0, z, 7) for z in range(-60, 0, 8)]
    s.people(28, 40, (0, 4))
    s.scatter(["oak", "olive", "young_tree"], 14, 10, 50, (0, 6), 4)
    s.scatter(["oak", "oak", "pine", "pine", "young_tree"], 110, 84, 165, (0, 25), 3.4)
    s.scatter(["stone_deposit", "iron_deposit", "rock", "berry_bush"], 14, 78, 105, (0, 6), 6)
    s.scatter(["grass"], 120, 5, 110, (0, 0), 0.8)
    s.save()


def village_3():
    s = Scene("village_3", (8, 128, -176), -38, shadow=420)
    s.walls(3, 15, 10, 10)
    s.building("town_centre", 3, 0, 18, 0, 22)
    s.building("temple", 3, -42, 26, 0, 18)
    s.building("school", 3, 40, 26, 0, 13)
    for k in range(8):
        s.building("house", 3, -56 + k * 16, 68, 0, 8)
    for x, z, turn in ((-26, 50, 0), (-9, 50, 0), (9, 50, 0), (26, 50, 0), (-66, 8, 90), (-66, 25, 90), (-66, 42, 90)):
        s.building("house", 3, x, z, turn, 8)
    s.building("barracks", 3, 82, 48, 0, 19)
    s.building("archery_range", 3, 86, 6, 0, 18)
    s.building("stable", 3, 84, -34, 0, 14)
    s.building("blacksmith", 3, 58, -8, 0, 10)
    s.building("storehouse", 3, 30, -14, 0, 11)
    s.building("woodcutter", 3, 56, -38, 0, 12)
    s.building("farm", 3, -38, -14, 0, 12)
    s.building("field", 3, -34, -40, 0, 14)
    s.building("field", 3, -62, -40, 0, 14)
    s.building("field", 3, -90, -40, 0, 14)
    s.building("field", 2, -92, -14, 0, 14)
    s.building("farm", 3, -66, -14, 0, 12)
    s.building("watchtower", 3, 20, -48, 0, 7)
    s.building("watchtower", 3, -14, -48, 0, 7)
    s.building("temple", 2, -94, 50, 40, 14)
    s.taken += [(0, z, 7) for z in range(-90, 0, 8)]
    s.people(70, 62, (0, 6))
    s.scatter(["oak", "olive", "olive", "young_tree"], 36, 20, 72, (0, 10), 4)
    s.scatter(["oak", "oak", "pine", "pine", "olive"], 190, 120, 230, (0, 40), 3.6)
    s.scatter(["stone_deposit", "iron_deposit", "rock", "berry_bush"], 18, 105, 135, (0, 10), 6)
    s.scatter(["grass"], 140, 5, 150, (0, 0), 0.8)
    s.save()


catalogue()
village_0()
hall("hall", False)
hall("hall_farm", True)
village_1()
village_2()
village_3()
