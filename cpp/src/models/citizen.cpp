#include "models/citizen.h"

#include <godot_cpp/classes/animation.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/bone_attachment3d.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <iterator>
#include <vector>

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

// Armour is a shell around the clothes, so that it fits every build and moves with the body.

constexpr int ARMOUR_LEVELS = 5; // the first is of level 2. The texture has a row for each.
constexpr int AROUND = 18, SLEEVE_AROUND = 8;
const float TORSO_ROWS[] = { 1.98, 2.14, 2.30, 2.46, 2.64, 2.82, 3.00, 3.14, 3.27, 3.38, 3.47 };
const float SLEEVE_ROWS[] = { 3.02, 3.14, 3.26, 3.36 };
const float GAP = 0.03, SLEEVE_GAP = 0.035; // between it and the clothes
const float SLEEVE_PART = 0.2; // of the row in the texture, at the bottom

std::vector<Ref<StandardMaterial3D>> armour_looks;

Ref<StandardMaterial3D> get_armour_look(int level) {
	if (armour_looks.empty()) {
		const Ref<Texture2D> texture = ResourceLoader::get_singleton()->load("res://assets/citizens/armour.png");
		for (int i = 0; i < ARMOUR_LEVELS; i++) {
			Ref<StandardMaterial3D> look;
			look.instantiate();
			look->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, texture);
			look->set_uv1_scale(Vector3(1, 1.0 / ARMOUR_LEVELS, 1));
			look->set_uv1_offset(Vector3(0, (float)i / ARMOUR_LEVELS, 0));
			look->set_roughness(i == 0 ? 0.9 : i < 3 ? 0.55 : 0.35);
			look->set_specular(i == 0 ? 0.2 : 0.6);
			look->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
			armour_looks.push_back(look);
		}
	}
	return armour_looks[CLAMP(level - 2, 0, ARMOUR_LEVELS - 1)];
}

struct Triangle {
	Vector3 corners[3];
	int part; // 0 the torso and what hangs from it, 1 the left and 2 the right upper arm, -1 anything else
};

/// Where the outline of a part at some height is cut by a ray from the middle, for each direction.
std::vector<float> get_outline(const std::vector<Triangle> &triangles, int part, float y, const Vector2 &middle, int around) {
	std::vector<float> far(around, 0);
	for (const Triangle &triangle : triangles) {
		if (triangle.part != part) {
			continue;
		}
		Vector2 ends[2];
		int found = 0;
		for (int i = 0; i < 3 && found < 2; i++) {
			const Vector3 &a = triangle.corners[i], &b = triangle.corners[(i + 1) % 3];
			if ((a.y < y) != (b.y < y)) {
				const Vector3 place = a.lerp(b, (y - a.y) / (b.y - a.y));
				ends[found++] = Vector2(place.x, place.z) - middle;
			}
		}
		if (found < 2) {
			continue;
		}
		const Vector2 along = ends[1] - ends[0];
		for (int k = 0; k < around; k++) {
			const Vector2 way = Vector2(0, 1).rotated(-Math::TAU * k / around);
			const float turn = way.cross(along);
			if (Math::abs(turn) < 1e-6) {
				continue;
			}
			const float away = ends[0].cross(along) / turn, share = ends[0].cross(way) / turn;
			if (away > 0 && share >= -0.001 && share <= 1.001) {
				far[k] = MAX(far[k], away);
			}
		}
	}
	for (int k = 0; k < around; k++) { // small holes, such as at the sides
		if (far[k] == 0) {
			far[k] = MAX(far[(k + 1) % around], far[(k + around - 1) % around]);
		}
	}
	return far;
}

} // namespace

HashMap<String, Citizen::Library> Citizen::libraries;

void Citizen::free_library() {
	libraries.clear();
	armour_looks.clear();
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
	armour_part = nullptr; // it was in the old model
	set_far_distance(far_distance);
	show_meshes();
	show_colors();
	show_armour();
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
	show_armour();
}

void Citizen::set_armour(int level) {
	if (armour != level) {
		armour = level;
		show_armour();
	}
}

void Citizen::show_armour() {
	if (!model || (armour == 0 && !armour_part)) {
		return;
	}
	if (armour_part) {
		armour_part->set_visible(armour > 0);
	}
	if (armour == 0) {
		return;
	}
	if (!armour_part) {
		armour_part = memnew(MeshInstance3D);
		skeleton->add_child(armour_part);
		armour_part->set("skin", parts[BODY]->get("skin"));
		armour_part->set_skeleton_path(NodePath(".."));
	}
	Ref<Mesh> &mesh = get_library(sex)->armours[build];
	if (mesh.is_null()) {
		mesh = make_armour();
	}
	armour_part->set_mesh(mesh);
	armour_part->set_material_override(get_armour_look(armour));
}

/// Lays rings around the clothes of this build, and hangs them on the same bones.
Ref<Mesh> Citizen::make_armour() const {
	const Ref<Mesh> body = parts[BODY]->get_mesh();
	Object *skin = parts[BODY]->get("skin"); // by name, as the classes built into the library are few
	ERR_FAIL_COND_V(body.is_null() || !skin, Ref<Mesh>());
	HashMap<String, int> bones;
	std::vector<String> names;
	for (int i = 0; i < (int)skin->get("bind_count"); i++) {
		const String bind = "bind/" + itos(i);
		String name = skin->get(bind + String("/name"));
		if (name.is_empty()) {
			name = skeleton->get_bone_name(skin->get(bind + String("/bone")));
		}
		bones[name] = i;
		names.push_back(name);
	}
	std::vector<Triangle> triangles;
	for (int surface = 0; surface < body->get_surface_count(); surface++) {
		const Array arrays = body->surface_get_arrays(surface);
		const PackedVector3Array places = arrays[Mesh::ARRAY_VERTEX];
		const PackedInt32Array order = arrays[Mesh::ARRAY_INDEX], owners = arrays[Mesh::ARRAY_BONES];
		const PackedFloat32Array weights = arrays[Mesh::ARRAY_WEIGHTS];
		const int each = owners.size() / places.size();
		const auto get_part = [&](int vertex) {
			float shares[4] = {};
			for (int i = 0; i < each; i++) {
				const String &name = names[owners[vertex * each + i]];
				const int part = name == "upperarm_l" ? 1 : name == "upperarm_r" ? 2 : name == "pelvis" || name.begins_with("spine") || name.begins_with("thigh") ? 0 : 3;
				shares[part] += weights[vertex * each + i];
			}
			const int most = std::max_element(shares, shares + 4) - shares;
			return most == 3 ? -1 : most;
		};
		for (int i = 0; i + 2 < order.size(); i += 3) {
			Triangle triangle;
			int parts[3];
			for (int k = 0; k < 3; k++) {
				triangle.corners[k] = places[order[i + k]];
				parts[k] = get_part(order[i + k]);
			}
			triangle.part = MAX(MAX(parts[0], parts[1]), parts[2]);
			if (parts[0] < 0 || parts[1] < 0 || parts[2] < 0) {
				triangle.part = triangle.corners[0].y > 3 ? triangle.part : -1;
			}
			triangles.push_back(triangle);
		}
	}

	PackedVector3Array places, normals;
	PackedVector2Array where;
	PackedInt32Array order, owners;
	PackedFloat32Array weights;
	const auto add = [&](const Vector3 &place, const Vector2 &on_texture, std::initializer_list<std::pair<const char *, float>> held_by) {
		places.push_back(place);
		where.push_back(on_texture);
		int count = 0;
		for (const auto &one : held_by) {
			owners.push_back(bones.has(one.first) ? bones[one.first] : 0);
			weights.push_back(one.second);
			count++;
		}
		for (; count < 4; count++) {
			owners.push_back(0);
			weights.push_back(0);
		}
	};
	const auto join = [&](int first, int rows, int around) { // the last of a row lies on its first
		for (int row = 0; row + 1 < rows; row++) {
			for (int k = 0; k < around; k++) {
				const int a = first + row * (around + 1) + k, b = a + 1, c = a + around + 1, d = c + 1;
				for (const int corner : { a, b, c, b, d, c }) {
					order.push_back(corner);
				}
			}
		}
	};

	const int rows = std::size(TORSO_ROWS);
	const float low = TORSO_ROWS[0], high = TORSO_ROWS[rows - 1];
	for (const float y : TORSO_ROWS) {
		std::vector<float> outline = get_outline(triangles, 0, y, Vector2(), AROUND);
		const std::vector<float> rough = outline;
		for (int k = 0; k < AROUND; k++) { // smoother than cloth, but nowhere under it
			const float beside = (rough[(k + 1) % AROUND] + rough[(k + AROUND - 1) % AROUND]) / 2;
			outline[k] = MIN(MAX(rough[k], beside), 0.62f) + GAP;
		}
		const float legs = CLAMP((2.3f - y) / 0.4f, 0.0f, 1.0f) * 0.9f; // the strips below the belt follow them
		const float chest = CLAMP((y - 2.5f) / 0.42f, 0.0f, 1.0f), waist = CLAMP((y - 2.15f) / 0.35f, 0.0f, 1.0f);
		for (int k = 0; k <= AROUND; k++) {
			const Vector2 way = Vector2(0, 1).rotated(-Math::TAU * k / AROUND) * outline[k % AROUND];
			const float left = CLAMP(0.5f + way.x / 0.32f, 0.0f, 1.0f);
			const Vector2 on_texture = Vector2(0.5 + (float)k / AROUND, (high - y) / (high - low) * (1 - SLEEVE_PART));
			if (y < 2.3f) {
				add(Vector3(way.x, y, way.y), on_texture, { { "pelvis", (1 - legs) * (1 - waist) }, { "spine_01", (1 - legs) * waist }, { "thigh_l", legs * left }, { "thigh_r", legs * (1 - left) } });
			} else {
				add(Vector3(way.x, y, way.y), on_texture, { { "pelvis", 1 - waist }, { "spine_01", waist * (1 - chest) }, { "spine_03", waist * chest } });
			}
		}
	}
	join(0, rows, AROUND);
	for (const int side : { 1, 2 }) {
		const char *arm = side == 1 ? "upperarm_l" : "upperarm_r";
		const int first = places.size(), count = std::size(SLEEVE_ROWS);
		Vector3 top;
		for (int row = 0; row < count; row++) {
			const float y = SLEEVE_ROWS[row];
			Vector2 least(1e9, 1e9), most(-1e9, -1e9);
			for (const Triangle &triangle : triangles) {
				for (const Vector3 &corner : triangle.corners) {
					if (triangle.part == side && Math::abs(corner.y - y) < 0.13) {
						least = least.min(Vector2(corner.x, corner.z));
						most = most.max(Vector2(corner.x, corner.z));
					}
				}
			}
			const Vector2 middle = (least + most) / 2;
			const std::vector<float> outline = get_outline(triangles, side, y, middle, SLEEVE_AROUND);
			for (int k = 0; k <= SLEEVE_AROUND; k++) {
				const Vector2 way = middle + Vector2(0, 1).rotated(-Math::TAU * k / SLEEVE_AROUND) * (MIN(outline[k % SLEEVE_AROUND], 0.24f) + SLEEVE_GAP);
				const float share = row == count - 1 ? 0.55f : 0.9f;
				add(Vector3(way.x, y, way.y), Vector2((float)k / SLEEVE_AROUND, 1 - SLEEVE_PART * (0.02f + 0.75f * row / (count - 1))), { { arm, share }, { "spine_03", 1 - share } });
			}
			top = Vector3(middle.x, y, middle.y);
		}
		for (int k = 0; k <= SLEEVE_AROUND; k++) { // closed over the shoulder
			const Vector2 way = Vector2(0, 1).rotated(-Math::TAU * k / SLEEVE_AROUND) * 0.07f;
			add(top + Vector3(way.x, 0.09f, way.y), Vector2((float)k / SLEEVE_AROUND, 1 - SLEEVE_PART * 0.98f), { { arm, 0.4f }, { "spine_03", 0.6f } });
		}
		join(first, count + 1, SLEEVE_AROUND);
	}

	normals.resize(places.size());
	normals.fill(Vector3());
	for (int i = 0; i < order.size(); i += 3) {
		const Vector3 &a = places[order[i]], &b = places[order[i + 1]], &c = places[order[i + 2]];
		for (int k = 0; k < 3; k++) {
			normals[order[i + k]] += (c - a).cross(b - a);
		}
	}
	for (int i = 0; i < places.size(); i++) { // both ends of a row are one place
		Vector3 sum = normals[i];
		for (int k = MAX(0, i - AROUND); k < MIN((int)places.size(), i + AROUND + 1); k++) {
			if (k != i && places[k].is_equal_approx(places[i])) {
				sum += normals[k];
			}
		}
		normals[i] = sum;
	}
	for (Vector3 &normal : normals) {
		normal.normalize();
	}
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = places;
	arrays[Mesh::ARRAY_NORMAL] = normals;
	arrays[Mesh::ARRAY_TEX_UV] = where;
	arrays[Mesh::ARRAY_BONES] = owners;
	arrays[Mesh::ARRAY_WEIGHTS] = weights;
	arrays[Mesh::ARRAY_INDEX] = order;
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	return mesh;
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

Citizen::Library *Citizen::get_library(const String &sex) {
	if (Library *existing = libraries.getptr(sex)) {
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
	BIND_CITIZEN_PROPERTY(Variant::INT, armour, PROPERTY_HINT_RANGE, "0,6");
	BIND_CITIZEN_PROPERTY(Variant::FLOAT, far_distance, PROPERTY_HINT_RANGE, "0,200,0.5,or_greater,suffix:m");
#undef BIND_CITIZEN_PROPERTY
}
