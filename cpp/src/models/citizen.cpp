#include "models/citizen.h"

#include <godot_cpp/classes/animation.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/bone_attachment3d.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <iterator>

using namespace godot;

namespace {

struct NamedColor {
	const char *name;
	Color color;
};

struct Build {
	const char *name;
	float size;
};

const char *PART_NAMES[] = { "body", "body_far", "hair", "hair_far" };

const Build MAN_BUILDS[] = { { "average", 1.0 }, { "tall", 1.09 }, { "stout", 0.97 }, { "strong", 1.05 }, { "small", 0.88 } };
const Build WOMAN_BUILDS[] = { { "average", 0.95 }, { "tall", 1.03 }, { "stout", 0.93 }, { "strong", 0.99 }, { "small", 0.84 } };
constexpr int BUILD_COUNT = 5;

const char *MAN_HAIRSTYLES[] = { "short", "swept", "messy", "tied", "receding", "shoulder" };
const char *WOMAN_HAIRSTYLES[] = { "long", "ponytail", "bun", "bob", "braid", "crown" };
constexpr int HAIRSTYLE_COUNT = 6;

const NamedColor HAIR_COLORS[] = {
	{ "black", Color(0.13, 0.12, 0.14) },
	{ "brown", Color(0.44, 0.27, 0.16) },
	{ "yellow", Color(0.90, 0.70, 0.36) },
	{ "gray", Color(0.74, 0.74, 0.76) },
};
const NamedColor SKIN_COLORS[] = {
	{ "pale", Color(0.93, 0.76, 0.67) },
	{ "light", Color(0.87, 0.67, 0.54) },
	{ "tan", Color(0.76, 0.55, 0.40) },
	{ "brown", Color(0.62, 0.42, 0.29) },
	{ "dark", Color(0.42, 0.27, 0.19) },
};
const Color CLOTHES_COLORS[] = {
	Color(0.72, 0.60, 0.42), Color(0.50, 0.55, 0.34), Color(0.62, 0.38, 0.28),
	Color(0.52, 0.50, 0.50), Color(0.70, 0.55, 0.30), Color(0.42, 0.50, 0.52),
};

/// Bones that equipment can be attached to.
const char *SLOTS[][2] = {
	{ "right_hand", "grip_r" }, { "left_hand", "grip_l" }, { "back", "back" }, { "belt", "belt" }, { "head", "Head" },
};

/// Work for which people put down what they hold.
const char *EMPTY_HANDED[] = { "pick_berries", "pray", "quarrel" };

template <int N>
Color find_color(const NamedColor (&colors)[N], const String &name) {
	for (const NamedColor &entry : colors) {
		if (name == entry.name) {
			return entry.color;
		}
	}
	return colors[0].color;
}

float find_size(const String &sex, const String &build) {
	const Build *builds = sex == "woman" ? WOMAN_BUILDS : MAN_BUILDS;
	for (int i = 0; i < BUILD_COUNT; i++) {
		if (build == builds[i].name) {
			return builds[i].size;
		}
	}
	return 1.0;
}

const char *find_bone(const String &slot) {
	for (const auto &entry : SLOTS) {
		if (slot == entry[0]) {
			return entry[1];
		}
	}
	return nullptr;
}

} // namespace

HashMap<String, Citizen::Library> Citizen::libraries;

void Citizen::free_library() {
	libraries.clear();
}

void Citizen::set_sex(const String &value) {
	sex = value;
	rebuild();
}

void Citizen::set_build(const String &value) {
	build = value;
	show_meshes();
}

void Citizen::set_hairstyle(const String &value) {
	hairstyle = value;
	show_meshes();
}

void Citizen::set_hair_color(const String &value) {
	hair_color = value;
	show_colors();
}

void Citizen::set_skin_color(const String &value) {
	skin_color = value;
	show_colors();
}

void Citizen::set_clothes_color(const Color &value) {
	clothes_color = value;
	show_colors();
}

void Citizen::set_team_color(const Color &value) {
	team_color = value;
	show_colors();
}

void Citizen::set_animation(const String &value) {
	animation = value;
	show_animation(0.2);
}

void Citizen::set_animation_time(double seconds) {
	if (player) {
		player->seek(seconds);
	}
}

void Citizen::set_manner(const String &value) {
	if (manner != value) {
		manner = value;
		show_animation(0.2);
	}
}

void Citizen::show_animation(double blend) {
	if (!player) {
		return;
	}
	const String special = animation + "_" + manner;
	const String name = player->has_animation(special) ? special : animation;
	if (player->get_current_animation() != name) {
		player->play(name, blend);
		const Ref<Animation> shown = player->get_animation(name);
		if (shown.is_valid() && shown->get_loop_mode() != Animation::LOOP_NONE) { // so that a crowd doesn't move as one
			player->seek(UtilityFunctions::randf() * shown->get_length());
		}
	}
	const bool empty = std::any_of(std::begin(EMPTY_HANDED), std::end(EMPTY_HANDED), [&](const char *work) { return animation == work; });
	for (const char *slot : { "right_hand", "left_hand" }) {
		const ObjectID *id = equipment.getptr(slot);
		if (Node3D *item = id ? Object::cast_to<Node3D>(ObjectDB::get_instance(*id)) : nullptr) {
			item->set_visible(!empty);
		}
	}
}

void Citizen::set_far_distance(float value) {
	far_distance = value;
	if (!model) {
		return;
	}
	parts[BODY]->set_visibility_range_end(far_distance);
	parts[HAIR]->set_visibility_range_end(far_distance);
	parts[BODY_FAR]->set_visibility_range_begin(far_distance);
	parts[HAIR_FAR]->set_visibility_range_begin(far_distance);
}

void Citizen::randomize_look(const Ref<RandomNumberGenerator> &random) {
	ERR_FAIL_COND(random.is_null());
	set_sex(random->randi() % 2 ? "woman" : "man");
	const bool woman = sex == "woman";
	set_build((woman ? WOMAN_BUILDS : MAN_BUILDS)[random->randi() % BUILD_COUNT].name);
	set_hairstyle((woman ? WOMAN_HAIRSTYLES : MAN_HAIRSTYLES)[random->randi() % HAIRSTYLE_COUNT]);
	set_hair_color(HAIR_COLORS[random->randi() % std::size(HAIR_COLORS)].name);
	set_skin_color(SKIN_COLORS[random->randi() % std::size(SKIN_COLORS)].name);
	set_clothes_color(CLOTHES_COLORS[random->randi() % std::size(CLOTHES_COLORS)]);
}

void Citizen::equip(const String &slot, Node3D *item) {
	ERR_FAIL_NULL_MSG(find_bone(slot), "No such equipment slot: " + slot);
	if (equipment.has(slot)) {
		if (Node *old = Object::cast_to<Node>(ObjectDB::get_instance(equipment[slot]))) {
			if (Node *turned = old->get_parent()) {
				turned->get_parent()->queue_free(); // the holder, and the item with it
			} else {
				memdelete(old);
			}
		}
		equipment.erase(slot);
	}
	if (item) {
		equipment[slot] = item->get_instance_id();
		attach(slot);
		show_animation(0);
	}
}

void Citizen::attach(const String &slot) {
	Node3D *item = Object::cast_to<Node3D>(ObjectDB::get_instance(equipment[slot]));
	if (!skeleton || !item) {
		return; // not in the scene yet; rebuild() will do it
	}
	BoneAttachment3D *holder = memnew(BoneAttachment3D);
	holder->set_bone_name(find_bone(slot));
	// The model faces +Z, but Godot's forward is -Z.
	Node3D *turned = memnew(Node3D);
	turned->set_rotation(Vector3(0, Math::PI, 0));
	skeleton->add_child(holder);
	holder->add_child(turned);
	turned->add_child(item);
}

float Citizen::get_head_height() const {
	if (!skeleton) {
		return 0;
	}
	const int bone = skeleton->find_bone(find_bone("head"));
	return (skeleton->get_global_transform().xform(skeleton->get_bone_global_pose(bone).origin)).y - get_global_position().y;
}

void Citizen::detach_all() {
	for (const KeyValue<String, ObjectID> &entry : equipment) {
		Node *item = Object::cast_to<Node>(ObjectDB::get_instance(entry.value));
		if (item && item->get_parent()) {
			item->get_parent()->remove_child(item);
		}
	}
}

void Citizen::rebuild() {
	if (!is_node_ready()) {
		return;
	}
	const Library *library = get_library(sex);
	ERR_FAIL_NULL(library);
	if (model) {
		detach_all();
		memdelete(model);
	}
	model = Object::cast_to<Node3D>(library->scene->instantiate());
	model->set_rotation(Vector3(0, Math::PI, 0));
	add_child(model);
	skeleton = Object::cast_to<Skeleton3D>(model->find_children("*", "Skeleton3D", true, false)[0]);
	player = Object::cast_to<AnimationPlayer>(model->find_children("*", "AnimationPlayer", true, false)[0]);
	material.instantiate();
	material->set_shader(library->shader);
	material->set_shader_parameter("albedo_texture", library->texture);
	for (int i = 0; i < PART_COUNT; i++) {
		parts[i] = Object::cast_to<MeshInstance3D>(skeleton->get_node_internal(NodePath(PART_NAMES[i])));
		parts[i]->set_material_override(material);
	}
	set_far_distance(far_distance);
	show_meshes();
	show_colors();
	for (const KeyValue<String, ObjectID> &entry : equipment) {
		attach(entry.key);
	}
	show_animation(0);
}

void Citizen::show_meshes() {
	if (!model) {
		return;
	}
	const HashMap<String, Ref<Mesh>> &meshes = get_library(sex)->meshes;
	const String names[PART_COUNT] = { build, build + "_far", "hair_" + hairstyle, "hair_" + hairstyle + "_far" };
	for (int i = 0; i < PART_COUNT; i++) {
		const Ref<Mesh> *mesh = meshes.getptr(names[i]);
		parts[i]->set_mesh(mesh ? *mesh : Ref<Mesh>());
	}
	const float size = find_size(sex, build);
	model->set_scale(Vector3(size, size, size));
}

void Citizen::show_colors() {
	if (!model) {
		return;
	}
	material->set_shader_parameter("hair_color", find_color(HAIR_COLORS, hair_color));
	material->set_shader_parameter("skin_color", find_color(SKIN_COLORS, skin_color));
	material->set_shader_parameter("clothes_color", clothes_color);
	material->set_shader_parameter("team_color", team_color);
}

const Citizen::Library *Citizen::get_library(const String &sex) {
	if (const Library *existing = libraries.getptr(sex)) {
		return existing;
	}
	ResourceLoader *loader = ResourceLoader::get_singleton();
	Ref<PackedScene> source = loader->load(sex == "woman" ? "res://assets/citizens/citizens_women.glb"
														  : "res://assets/citizens/citizens_men.glb");
	Library library;
	library.shader = loader->load("res://shaders/citizen.gdshader");
	ERR_FAIL_COND_V(source.is_null() || library.shader.is_null(), nullptr);

	Node *model = source->instantiate();
	int kept = 0;
	const TypedArray<Node> nodes = model->find_children("*", "MeshInstance3D", true, false);
	for (int i = 0; i < nodes.size(); i++) {
		MeshInstance3D *node = Object::cast_to<MeshInstance3D>(nodes[i]);
		const Ref<Mesh> mesh = node->get_mesh();
		library.meshes[node->get_name()] = mesh;
		const Ref<BaseMaterial3D> original = mesh->surface_get_material(0);
		if (original.is_valid()) {
			library.texture = original->get_texture(BaseMaterial3D::TEXTURE_ALBEDO);
		}
		if (kept == PART_COUNT) {
			memdelete(node);
		} else { // every mesh uses the same skin, so any node can show any of them
			node->set_name(PART_NAMES[kept++]);
			node->set_mesh(Ref<Mesh>());
		}
	}
	model->set_scene_file_path("");
	library.scene.instantiate();
	library.scene->pack(model);
	memdelete(model);
	return &libraries.insert(sex, library)->value;
}

void Citizen::_notification(int what) {
	if (what == NOTIFICATION_READY) {
		rebuild();
	} else if (what == NOTIFICATION_PREDELETE && !model) {
		// Never entered the scene, so nothing else owns the equipment.
		for (const KeyValue<String, ObjectID> &entry : equipment) {
			if (Object *item = ObjectDB::get_instance(entry.value)) {
				memdelete(item);
			}
		}
	}
}

void Citizen::_bind_methods() {
	ClassDB::bind_method(D_METHOD("randomize_look", "random"), &Citizen::randomize_look);
	ClassDB::bind_method(D_METHOD("equip", "slot", "item"), &Citizen::equip);

#define BIND_CITIZEN_PROPERTY(type, name, hint, hint_text)                             \
	ClassDB::bind_method(D_METHOD("set_" #name, "value"), &Citizen::set_##name); \
	ClassDB::bind_method(D_METHOD("get_" #name), &Citizen::get_##name);          \
	ADD_PROPERTY(PropertyInfo(type, #name, hint, hint_text), "set_" #name, "get_" #name)

	BIND_CITIZEN_PROPERTY(Variant::STRING, sex, PROPERTY_HINT_ENUM, "man,woman");
	BIND_CITIZEN_PROPERTY(Variant::STRING, build, PROPERTY_HINT_ENUM, "average,tall,stout,strong,small");
	BIND_CITIZEN_PROPERTY(Variant::STRING, hairstyle, PROPERTY_HINT_ENUM_SUGGESTION,
			"short,swept,messy,tied,receding,shoulder,long,ponytail,bun,bob,braid,crown");
	BIND_CITIZEN_PROPERTY(Variant::STRING, hair_color, PROPERTY_HINT_ENUM, "black,brown,yellow,gray");
	BIND_CITIZEN_PROPERTY(Variant::STRING, skin_color, PROPERTY_HINT_ENUM, "pale,light,tan,brown,dark");
	BIND_CITIZEN_PROPERTY(Variant::COLOR, clothes_color, PROPERTY_HINT_NONE, "");
	BIND_CITIZEN_PROPERTY(Variant::COLOR, team_color, PROPERTY_HINT_NONE, "");
	BIND_CITIZEN_PROPERTY(Variant::STRING, animation, PROPERTY_HINT_ENUM,
			"idle,walk,run,chop,mine,farm,pick_berries,cut_meat,build,forge,pray,stab,strike,swing_axe,bash,shoot,quarrel,death");
	BIND_CITIZEN_PROPERTY(Variant::STRING, manner, PROPERTY_HINT_ENUM_SUGGESTION, "axe,pickaxe,farm_tool,lance,sword,shield,bow,wood,food,stone");
	BIND_CITIZEN_PROPERTY(Variant::FLOAT, far_distance, PROPERTY_HINT_RANGE, "0,200,0.5,or_greater,suffix:m");
#undef BIND_CITIZEN_PROPERTY
}
