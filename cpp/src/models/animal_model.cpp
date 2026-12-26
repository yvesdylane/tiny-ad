#include "models/animal_model.h"

#include <godot_cpp/classes/animation.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace {

const char *FOLDER = "res://assets/animals/";
const float EASY = 0.35; // so much bigger than the animal is what the mouse can hit

} // namespace

HashMap<String, Ref<PackedScene>> AnimalModel::scenes;
HashMap<String, Ref<StandardMaterial3D>> AnimalModel::materials;

void AnimalModel::free_library() {
	scenes.clear();
	materials.clear();
}

int AnimalModel::count_coats(const String &kind) {
	int count = 0;
	while (ResourceLoader::get_singleton()->exists(String(FOLDER) + kind + String("_") + itos(count + 1) + ".png")) {
		count++;
	}
	return count;
}

Ref<StandardMaterial3D> AnimalModel::get_material(const String &kind, int coat) {
	const String name = kind + String("_") + itos(coat);
	Ref<StandardMaterial3D> &material = materials[name];
	if (material.is_null()) {
		material.instantiate();
		material->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, ResourceLoader::get_singleton()->load(String(FOLDER) + name + ".png"));
		material->set_roughness(1);
		material->set_specular(0);
	}
	return material;
}

void AnimalModel::set_kind(const String &value) {
	kind = value;
	rebuild();
}

void AnimalModel::set_coat(int value) {
	coat = MAX(value, 1);
	show_coat();
}

void AnimalModel::set_antlers(bool value) {
	antlers = value;
	show_coat();
}

void AnimalModel::set_animation(const String &value, double speed) {
	const bool same = animation == value;
	animation = value;
	pace = speed;
	if (!player) {
		return;
	}
	player->set_speed_scale(speed);
	if (same && player->get_current_animation() == value) {
		return;
	}
	player->play(value, 0.2);
	const Ref<Animation> shown = player->get_animation(value);
	if (shown.is_valid() && shown->get_loop_mode() != Animation::LOOP_NONE) { // so that a herd doesn't move as one
		player->seek(UtilityFunctions::randf() * shown->get_length());
	}
}

double AnimalModel::get_pace_for(const String &value, double speed, double round) const {
	return player ? speed * player->get_animation(value)->get_length() / round : 1;
}

void AnimalModel::skip_animation() {
	if (player) {
		player->stop(); // or it stays half in the movement before
		player->play(animation);
		player->seek(player->get_animation(animation)->get_length(), true);
	}
}

float AnimalModel::find_hit(const Vector3 &from, const Vector3 &way) const {
	if (!is_visible() || !body) {
		return -1;
	}
	const Transform3D inverse = model->get_global_transform().affine_inverse();
	const Vector3 start = inverse.xform(from), line = inverse.basis.xform(way);
	AABB box = body->get_mesh()->get_aabb();
	if (animation == "death") { // it lies on its side
		box.size.y *= 0.5;
		box.position.x -= box.size.y / 2;
		box.size.x += box.size.y;
	}
	box = box.grow(EASY);
	return box.intersects_ray(start, line) ? MAX((box.get_center() - start).dot(line), 0.0f) : -1.0f;
}

void AnimalModel::rebuild() {
	if (!is_node_ready()) {
		return;
	}
	Ref<PackedScene> &scene = scenes[kind];
	if (scene.is_null()) {
		scene = ResourceLoader::get_singleton()->load(String(FOLDER) + kind + ".glb");
		ERR_FAIL_COND(scene.is_null());
	}
	if (model) {
		memdelete(model);
	}
	model = Object::cast_to<Node3D>(scene->instantiate());
	model->set_rotation(Vector3(0, Math::PI, 0)); // it faces +Z, but Godot's forward is -Z
	add_child(model, false, INTERNAL_MODE_FRONT);
	player = Object::cast_to<AnimationPlayer>(model->find_children("*", "AnimationPlayer", true, false)[0]);
	body = horns = nullptr;
	const TypedArray<Node> nodes = model->find_children("*", "MeshInstance3D", true, false);
	for (int i = 0; i < nodes.size(); i++) {
		MeshInstance3D *mesh = Object::cast_to<MeshInstance3D>(nodes[i]);
		(String(mesh->get_name()).begins_with("antlers") ? horns : body) = mesh;
	}
	show_coat();
	set_animation(animation, pace);
}

void AnimalModel::show_coat() {
	if (body) {
		body->set_material_override(get_material(kind, coat));
	}
	if (horns) {
		horns->set_material_override(get_material(kind, 1));
		horns->set_visible(antlers);
	}
}

void AnimalModel::_notification(int what) {
	if (what == NOTIFICATION_READY) {
		rebuild();
	}
}

void AnimalModel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_kind", "value"), &AnimalModel::set_kind);
	ClassDB::bind_method(D_METHOD("get_kind"), &AnimalModel::get_kind);
	ClassDB::bind_method(D_METHOD("set_coat", "value"), &AnimalModel::set_coat);
	ClassDB::bind_method(D_METHOD("get_coat"), &AnimalModel::get_coat);
	ClassDB::bind_method(D_METHOD("set_antlers", "value"), &AnimalModel::set_antlers);
	ClassDB::bind_method(D_METHOD("has_antlers"), &AnimalModel::has_antlers);
	ClassDB::bind_method(D_METHOD("set_animation", "value", "speed"), &AnimalModel::set_animation, DEFVAL(1.0));
	ClassDB::bind_method(D_METHOD("get_animation"), &AnimalModel::get_animation);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "kind", PROPERTY_HINT_ENUM, "hare,deer,sheep"), "set_kind", "get_kind");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "coat", PROPERTY_HINT_RANGE, "1,4"), "set_coat", "get_coat");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "antlers"), "set_antlers", "has_antlers");
}
