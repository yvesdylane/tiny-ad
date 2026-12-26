#include "models/machine.h"

#include <godot_cpp/classes/animation.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/texture2d.hpp>

using namespace godot;

namespace {

const float ROUND = 8.9; // how far a machine comes while its wheels turn once

String get_model_path(const String &file) {
	return "res://assets/machines/" + file + ".glb";
}

} // namespace

bool Machine::is_machine(const String &kind) {
	return ResourceLoader::get_singleton()->exists(get_model_path(kind));
}

Node3D *Machine::add_model(const String &file, AnimationPlayer *&player) {
	const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load(get_model_path(file));
	ERR_FAIL_COND_V(scene.is_null(), nullptr);
	Node3D *model = Object::cast_to<Node3D>(scene->instantiate());
	model->set_rotation(Vector3(0, Math::PI, 0)); // it faces +Z, but Godot's forward is -Z
	add_child(model, false, INTERNAL_MODE_FRONT);
	const TypedArray<Node> players = model->find_children("*", "AnimationPlayer", true, false);
	player = players.is_empty() ? nullptr : Object::cast_to<AnimationPlayer>(players[0]);
	const TypedArray<Node> nodes = model->find_children("*", "MeshInstance3D", true, false);
	for (int i = 0; i < nodes.size(); i++) {
		MeshInstance3D *part = Object::cast_to<MeshInstance3D>(nodes[i]);
		if (solid.is_null()) {
			solid = part->get_mesh();
		}
		const Ref<StandardMaterial3D> material = part->get_mesh()->surface_get_material(0);
		if (material.is_valid() && material->get_name().begins_with("team_")) {
			Ref<ShaderMaterial> coloured;
			coloured.instantiate();
			coloured->set_shader(ResourceLoader::get_singleton()->load("res://shaders/items.gdshader"));
			const Ref<Texture2D> texture = material->get_texture(BaseMaterial3D::TEXTURE_ALBEDO);
			coloured->set_shader_parameter("albedo_texture", texture);
			coloured->set_shader_parameter("team_color", get_team_color());
			part->set_material_override(coloured);
		}
	}
	return model;
}

void Machine::show_model() {
	if (!is_node_ready() || standing) {
		return;
	}
	solid.unref();
	standing = add_model(kind, stands);
	rolls = stands;
	if (ResourceLoader::get_singleton()->exists(get_model_path(kind + String("_packed")))) {
		packed = add_model(kind + String("_packed"), rolls);
		packed->set_visible(false);
	}
	if (stands && stands->has_animation("idle")) {
		stands->play("idle");
	}
}

Ref<Mesh> Machine::get_solid_mesh() const {
	return solid;
}

void Machine::set_speed(float units) {
	if (!standing || !rolls) {
		return;
	}
	if ((units > 0) != (speed > 0)) {
		if (packed) {
			standing->set_visible(units <= 0);
			packed->set_visible(units > 0);
		}
		if (units > 0) {
			rolls->play("walk");
		} else {
			stands->set_speed_scale(1);
			stands->play("idle");
		}
	}
	speed = units;
	if (speed > 0) {
		rolls->set_speed_scale(speed * rolls->get_animation("walk")->get_length() / ROUND);
	}
}

void Machine::load(double seconds) {
	if (stands && stands->has_animation("attack")) {
		stands->set_speed_scale(stands->get_animation("attack")->get_length() / seconds);
		stands->play("attack");
		stands->seek(0);
	}
}
