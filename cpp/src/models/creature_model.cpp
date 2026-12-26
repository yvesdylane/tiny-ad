#include "models/creature_model.h"

#include <godot_cpp/classes/animation.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace {

const char *FOLDER = "res://assets/animals/";
const float EASY = 0.35; // so much bigger than the animal is what the mouse can hit

} // namespace

HashMap<String, Ref<PackedScene>> CreatureModel::scenes;
HashMap<String, Ref<Mesh>> CreatureModel::things;
HashMap<String, Ref<StandardMaterial3D>> CreatureModel::materials;

void CreatureModel::free_library() {
	scenes.clear();
	things.clear();
	materials.clear();
}

int CreatureModel::count_coats(const String &kind) {
	int count = 0;
	while (ResourceLoader::get_singleton()->exists(String(FOLDER) + kind + String("_") + itos(count + 1) + ".png")) {
		count++;
	}
	return count;
}

Ref<StandardMaterial3D> CreatureModel::get_material(const String &kind, int coat) {
	const String name = kind + String("_") + itos(coat);
	Ref<StandardMaterial3D> &material = materials[name];
	if (material.is_null()) {
		material.instantiate();
		material->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, ResourceLoader::get_singleton()->load(String(FOLDER) + name + ".png"));
		material->set_roughness(1);
		material->set_specular(0);
		if (kind.ends_with("_hair")) {
			material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA_SCISSOR);
			material->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
		}
	}
	return material;
}

void CreatureModel::set_kind(const String &value) {
	kind = value;
	rebuild();
}

void CreatureModel::set_coat(int value) {
	coat = MAX(value, 1);
	show_coat();
}

void CreatureModel::set_antlers(bool value) {
	antlers = value;
	show_coat();
}

void CreatureModel::set_animation(const String &value, double speed) {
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

void CreatureModel::begin_animation(const String &value, double seconds) {
	animation = value;
	if (player && player->has_animation(value)) {
		pace = player->get_animation(value)->get_length() / seconds;
		player->set_speed_scale(pace);
		player->play(value, 0.15);
		player->seek(0);
	}
}

double CreatureModel::get_pace_for(const String &value, double speed, double round) const {
	return player ? speed * player->get_animation(value)->get_length() / round : 1;
}

void CreatureModel::set_lift(float value) {
	lift = value;
	if (model) {
		model->set_position(Vector3(0, lift, 0));
	}
}

MeshInstance3D *CreatureModel::make_thing(const String &name) {
	Ref<Mesh> &mesh = things[name];
	if (mesh.is_null()) {
		const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load(String(FOLDER) + name + ".glb");
		ERR_FAIL_COND_V(scene.is_null(), memnew(MeshInstance3D));
		Node *source = scene->instantiate();
		mesh = Object::cast_to<MeshInstance3D>(source->find_children("*", "MeshInstance3D", true, false)[0])->get_mesh();
		memdelete(source);
		Ref<StandardMaterial3D> material;
		material.instantiate();
		material->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, ResourceLoader::get_singleton()->load(String(FOLDER) + name + ".png"));
		material->set_roughness(1);
		material->set_specular(0);
		material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA_DEPTH_PRE_PASS);
		material->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
		material->set_render_priority(name.ends_with("_ground") ? -2 : -1); // or it would be drawn over the fires on it
		mesh->surface_set_material(0, material);
	}
	MeshInstance3D *node = memnew(MeshInstance3D);
	node->set_mesh(mesh);
	const bool thin = name == "web" || name == "cobweb" || name == "dust" || name == "marsh" || name.ends_with("_ground");
	node->set_cast_shadows_setting(thin ? GeometryInstance3D::SHADOW_CASTING_SETTING_OFF : GeometryInstance3D::SHADOW_CASTING_SETTING_ON);
	return node;
}

Vector3 CreatureModel::get_head() const {
	const TypedArray<Node> found = find_children("*", "Skeleton3D", true, false);
	const Skeleton3D *bones = found.is_empty() ? nullptr : Object::cast_to<Skeleton3D>(found[0]);
	const int head = bones ? bones->find_bone("head") : -1;
	return head < 0 ? get_global_position() + Vector3(0, get_height(), 0) : (bones->get_global_transform() * bones->get_bone_global_pose(head)).origin;
}

void CreatureModel::skip_animation() {
	if (player) {
		player->stop(); // or it stays half in the movement before
		player->play(animation);
		player->seek(player->get_animation(animation)->get_length(), true);
	}
}

float CreatureModel::find_hit(const Vector3 &from, const Vector3 &way) const {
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

void CreatureModel::rebuild() {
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
	model->set_position(Vector3(0, lift, 0));
	model->set_rotation(Vector3(0, Math::PI, 0)); // it faces +Z, but Godot's forward is -Z
	add_child(model, false, INTERNAL_MODE_FRONT);
	player = Object::cast_to<AnimationPlayer>(model->find_children("*", "AnimationPlayer", true, false)[0]);
	body = horns = nullptr;
	hair.clear();
	const TypedArray<Node> nodes = model->find_children("*", "MeshInstance3D", true, false);
	for (int i = 0; i < nodes.size(); i++) {
		MeshInstance3D *mesh = Object::cast_to<MeshInstance3D>(nodes[i]);
		const String name = mesh->get_name();
		if (name.begins_with("hair")) {
			hair.push_back(mesh);
		} else {
			(name.begins_with("antlers") ? horns : body) = mesh;
		}
	}
	show_coat();
	set_animation(animation, pace);
}

void CreatureModel::show_coat() {
	if (body) {
		body->set_material_override(get_material(kind, coat));
	}
	for (MeshInstance3D *mesh : hair) {
		mesh->set_material_override(get_material(kind + String("_hair"), coat));
	}
	if (horns) {
		horns->set_material_override(get_material(kind, 1));
		horns->set_visible(antlers);
	}
}

void CreatureModel::_notification(int what) {
	if (what == NOTIFICATION_READY) {
		rebuild();
	}
}

void CreatureModel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_kind", "value"), &CreatureModel::set_kind);
	ClassDB::bind_method(D_METHOD("get_kind"), &CreatureModel::get_kind);
	ClassDB::bind_method(D_METHOD("set_coat", "value"), &CreatureModel::set_coat);
	ClassDB::bind_method(D_METHOD("get_coat"), &CreatureModel::get_coat);
	ClassDB::bind_method(D_METHOD("set_antlers", "value"), &CreatureModel::set_antlers);
	ClassDB::bind_method(D_METHOD("has_antlers"), &CreatureModel::has_antlers);
	ClassDB::bind_method(D_METHOD("set_animation", "value", "speed"), &CreatureModel::set_animation, DEFVAL(1.0));
	ClassDB::bind_method(D_METHOD("get_animation"), &CreatureModel::get_animation);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "kind", PROPERTY_HINT_ENUM, "hare,deer,sheep,horse,boar,aurochs,bear,wolf,rat,spider,griffin,goblin,orc,centaur,lizardfolk,minotaur,forest_guardian,stone_giant,hydra,dragon"), "set_kind", "get_kind");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "coat", PROPERTY_HINT_RANGE, "1,4"), "set_coat", "get_coat");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "antlers"), "set_antlers", "has_antlers");
}
