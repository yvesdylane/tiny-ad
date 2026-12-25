#pragma once

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/templates/local_vector.hpp>

namespace godot {

/// Shows one numbered mesh of a file made by tools/build_world.py. Meshes and
/// materials are shared, so a hundred trees cost no more memory than one. Each team has a material.
class WorldModel : public Node3D {
	GDCLASS(WorldModel, Node3D)

public:
	/// The file name below assets/world/buildings or assets/world/nature.
	void set_kind(const String &value);
	String get_kind() const { return kind; }
	void set_team_color(const Color &value);
	Color get_team_color() const { return team_color; }

	/// The box around the model, in its own space.
	AABB get_bounds() const;
	/// How far along a line the model is hit, or below 0. The line is given in the space of the town.
	float find_hit(const Vector3 &from, const Vector3 &way) const;
	/// Whether its fires burn, if it has any.
	void set_lit(bool value);

	static void free_library();

protected:
	void _notification(int what);
	static void _bind_methods();

	virtual String get_folder() const { return ""; }
	virtual String get_file() const { return kind; }
	const LocalVector<Ref<Mesh>> &get_meshes() const;
	void set_number(int value);
	void show_model();
	void show_team();

	String kind;
	int number = 1;

private:
	static HashMap<String, LocalVector<Ref<Mesh>>> library;
	static HashMap<Ref<Mesh>, PackedVector3Array> faces; // three corners for each triangle
	static HashMap<Ref<Mesh>, LocalVector<Transform3D>> flames; // where fires burn, for the meshes that have any

	Color team_color = Color(0.1, 0.25, 0.75);
	MeshInstance3D *model = nullptr;
	LocalVector<MeshInstance3D *> fires;
	bool lit = true;
};

/// A building or a piece of wall. Raise its level to upgrade it.
class Building : public WorldModel {
	GDCLASS(Building, WorldModel)

public:
	Building() { kind = "town_centre"; }
	void set_level(int value) { set_number(value); }
	int get_level() const { return number; }
	/// How many levels this kind of building has.
	int get_level_count() const { return get_meshes().size(); }

	/// Walls and gates can be a bit longer or shorter, to fit in a line. Very short walls have a model of their own.
	static constexpr float WALL_LENGTH = 14.7;
	bool is_wall() const { return kind == "wall" || kind == "gate"; }
	void set_length(float value);
	float get_length() const { return length; }
	bool is_short() const { return kind == "wall" && length < WALL_LENGTH * 0.75; }
	/// How much of it stands above the ground, from 0 to 1.
	void set_rise(float value);

protected:
	static void _bind_methods();
	String get_folder() const override { return "buildings"; }
	String get_file() const override { return is_short() ? String("wall_short") : kind; }

private:
	float length = WALL_LENGTH, rise = 1;
};

/// A tree, bush, rock or deposit. Variants are different shapes of the same thing.
class NatureObject : public WorldModel {
	GDCLASS(NatureObject, WorldModel)

public:
	NatureObject() { kind = "oak"; }
	void set_variant(int value) { set_number(value); }
	int get_variant() const { return number; }
	int get_variant_count() const { return get_meshes().size(); }

protected:
	static void _bind_methods();
	String get_folder() const override { return "nature"; }
};

/// A tool, weapon or bag. Its origin is where the hand holds it, see Citizen::equip().
class ItemModel : public WorldModel {
	GDCLASS(ItemModel, WorldModel)

public:
	ItemModel() { kind = "axe"; }
	void set_level(int value) { set_number(value); }
	int get_level() const { return number; }

protected:
	static void _bind_methods();
	String get_folder() const override { return "items"; }
};

} // namespace godot
