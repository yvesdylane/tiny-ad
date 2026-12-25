#pragma once

#include "models/world_model.h"

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>

namespace godot {

class Town;

/// A building that the player holds in the hand, to choose where it goes and which way it faces.
class Placement {
public:
	Placement(Town *town, const String &kind);
	~Placement();
	Placement(const Placement &) = delete;
	Placement &operator=(const Placement &) = delete;

	void move(const Vector3 &place);
	void turn(float angle);
	/// Turns the front door towards this point.
	void face(const Vector3 &point);

	const String &get_kind() const { return kind; }
	Vector3 get_place() const { return ghost->get_position(); }
	float get_turn() const { return ghost->get_rotation().y; }
	bool is_free() const { return free; }

private:
	Ref<StandardMaterial3D> add_mesh(const Ref<Mesh> &mesh, const Color &color, float height);
	void update();

	Town *town;
	String kind;
	Building *ghost;
	Ref<StandardMaterial3D> floor;
	bool free = true;
};

} // namespace godot
