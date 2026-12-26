#pragma once

#include <godot_cpp/classes/mesh_instance3d.hpp>

namespace godot::fire {

/// Flames, smoke, sparks and a glow on the ground. Every fire shares one mesh and material, and
/// moves in the shader. The scale of the place is how high the flames are.
MeshInstance3D *make(const Transform3D &place);
/// Fire that shoots from one place to another for a second.
Node3D *make_breath(const Vector3 &from, const Vector3 &to);
void free_library();

} // namespace godot::fire
