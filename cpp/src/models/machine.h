#pragma once

#include "models/world_model.h"

#include <godot_cpp/classes/animation_player.hpp>

namespace godot {

/// A siege machine, made by tools/build_machines.py. It counts as a building, but it can move.
/// One that is carried on a wagon has a second model for that.
class Machine : public Building {
	GDCLASS(Machine, Building)

public:
	/// Whether a kind of building is a machine.
	static bool is_machine(const String &kind);
	/// Shows it on its way, with its wheels turning for this many units a second. 0 when it stands.
	void set_speed(float units);
	bool is_moving() const { return speed > 0; }
	/// Loads its weapon again, in this many seconds.
	void load(double seconds);

protected:
	static void _bind_methods() {}
	void show_model() override;
	Ref<Mesh> get_solid_mesh() const override;

private:
	Node3D *add_model(const String &file, AnimationPlayer *&player);

	Node3D *standing = nullptr, *packed = nullptr;
	AnimationPlayer *stands = nullptr, *rolls = nullptr; // the same one without a wagon
	Ref<Mesh> solid;
	float speed = 0;
};

} // namespace godot
