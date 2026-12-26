#include "models/fire.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/curve.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/gradient_texture2d.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>

namespace godot::fire {

namespace {

const int CARDS[] = { 1, 7, 13, 7 }; // glow, smoke, flames, sparks. Later ones are drawn over earlier ones
Ref<ArrayMesh> mesh;
Ref<QuadMesh> puff; // of a dragon's breath
Ref<Gradient> cooling;
Ref<Curve> growing;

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

void make_puff() {
	Ref<Gradient> soft;
	soft.instantiate();
	soft->set_color(0, Color(1, 1, 1, 0.85));
	soft->set_color(1, Color(1, 1, 1, 0));
	Ref<GradientTexture2D> round;
	round.instantiate();
	round->set_gradient(soft);
	round->set_fill(GradientTexture2D::FILL_RADIAL);
	round->set_fill_from(Vector2(0.5, 0.5));
	round->set_fill_to(Vector2(0.5, 0));
	Ref<StandardMaterial3D> material;
	material.instantiate();
	material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	material->set_blend_mode(BaseMaterial3D::BLEND_MODE_ADD);
	material->set_billboard_mode(BaseMaterial3D::BILLBOARD_PARTICLES);
	material->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
	material->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, round);
	puff.instantiate();
	puff->set_material(material);
	cooling.instantiate();
	cooling->set_color(0, Color(1, 0.85, 0.45, 0.9));
	cooling->set_color(1, Color(0.25, 0.04, 0.01, 0));
	cooling->add_point(0.4, Color(1, 0.42, 0.08, 0.7));
	growing.instantiate();
	growing->add_point(Vector2(0, 0.25));
	growing->add_point(Vector2(1, 1));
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

Node3D *make_breath(const Vector3 &from, const Vector3 &to) {
	if (puff.is_null()) {
		make_puff();
	}
	const double seconds = 0.8;
	const float far = from.distance_to(to);
	CPUParticles3D *node = memnew(CPUParticles3D);
	node->set_position(from);
	node->set_mesh(puff);
	node->set_amount(200);
	node->set_lifetime(seconds);
	node->set_one_shot(true);
	node->set_explosiveness_ratio(0);
	node->set_speed_scale(1);
	node->set_use_local_coordinates(false);
	node->set_direction((to - from).normalized());
	node->set_spread(7);
	node->set_gravity(Vector3(0, 2, 0));
	node->set_param_min(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, far / seconds * 0.9);
	node->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, far / seconds * 1.15);
	node->set_param_min(CPUParticles3D::PARAM_SCALE, 4);
	node->set_param_max(CPUParticles3D::PARAM_SCALE, 7.5);
	node->set_param_curve(CPUParticles3D::PARAM_SCALE, growing);
	node->set_color_ramp(cooling);
	node->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	return node;
}

void free_library() {
	mesh.unref();
	puff.unref();
	cooling.unref();
	growing.unref();
}

} // namespace godot::fire
