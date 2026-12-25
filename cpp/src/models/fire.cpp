#include "models/fire.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>

namespace godot::fire {

namespace {

const int CARDS[] = { 1, 7, 13, 7 }; // glow, smoke, flames, sparks. Later ones are drawn over earlier ones
Ref<ArrayMesh> mesh;

/// Square cards that all lie at the origin. The shader moves them by their UV2: a number of their own, and what they show.
void make_mesh() {
	PackedVector3Array corners;
	PackedVector2Array squares, marks;
	for (int what = 0; what < 4; what++) {
		for (int i = 0; i < CARDS[what]; i++) {
			for (const Vector2 &corner : { Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 0), Vector2(1, 1), Vector2(0, 1) }) {
				corners.push_back(Vector3());
				squares.push_back(corner);
				marks.push_back(Vector2((float)i / CARDS[what], what));
			}
		}
	}
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = corners;
	arrays[Mesh::ARRAY_TEX_UV] = squares;
	arrays[Mesh::ARRAY_TEX_UV2] = marks;
	Ref<ShaderMaterial> material;
	material.instantiate();
	material->set_shader(ResourceLoader::get_singleton()->load("res://shaders/fire.gdshader"));
	mesh.instantiate();
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	mesh->surface_set_material(0, material);
	mesh->set_custom_aabb(AABB(Vector3(-2.3, 0, -2.3), Vector3(4.6, 4.4, 4.6)));
}

} // namespace

MeshInstance3D *make(const Transform3D &place) {
	if (mesh.is_null()) {
		make_mesh();
	}
	MeshInstance3D *node = memnew(MeshInstance3D);
	node->set_mesh(mesh);
	node->set_transform(place);
	node->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	return node;
}

void free_library() {
	mesh.unref();
}

} // namespace godot::fire
