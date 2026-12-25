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

	static void free_library();

protected:
	void _notification(int what);
	static void _bind_methods();

	virtual String get_folder() const { return ""; }
	const LocalVector<Ref<Mesh>> &get_meshes() const;
	void set_number(int value);
	void show_model();
	void show_team();

	String kind;
	int number = 1;

private:
	static HashMap<String, LocalVector<Ref<Mesh>>> library;
	static HashMap<Ref<Mesh>, PackedVector3Array> faces; // three corners for each triangle

	Color team_color = Color(0.1, 0.25, 0.75);
	MeshInstance3D *model = nullptr;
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

protected:
	static void _bind_methods();
	String get_folder() const override { return "buildings"; }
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
