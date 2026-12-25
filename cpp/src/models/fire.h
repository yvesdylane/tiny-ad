#pragma once

#include <godot_cpp/classes/mesh_instance3d.hpp>

namespace godot::fire {

/// Flames, smoke, sparks and a glow on the ground. Every fire shares one mesh and material, and
/// moves in the shader. The scale of the place is how high the flames are.
MeshInstance3D *make(const Transform3D &place);
void free_library();

} // namespace godot::fire
