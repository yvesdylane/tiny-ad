#include "models/world_model.h"
#include "models/fire.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace {

enum Kind { STRUCTURES, FOLIAGE, ITEMS, KIND_COUNT };
Ref<ShaderMaterial> materials[KIND_COUNT];
HashMap<uint32_t, Ref<ShaderMaterial>> team_materials[KIND_COUNT]; // by colour; foliage has none

Ref<ShaderMaterial> get_material(Kind kind) {
	Ref<ShaderMaterial> &material = materials[kind];
	if (material.is_null()) {
		static const char *NAMES[] = { "structures", "foliage", "items" };
		const String name = NAMES[kind];
		ResourceLoader *loader = ResourceLoader::get_singleton();
		Ref<Shader> shader = loader->load("res://shaders/" + name + ".gdshader");
		Ref<Texture2D> texture = loader->load("res://assets/world/" + name + ".png");
		ERR_FAIL_COND_V(shader.is_null() || texture.is_null(), material);
		material.instantiate();
		material->set_shader(shader);
		material->set_shader_parameter("albedo_texture", texture);
	}
	return material;
}

Ref<ShaderMaterial> get_team_material(Kind kind, const Color &color) {
	Ref<ShaderMaterial> &material = team_materials[kind][color.to_rgba32()];
	if (material.is_null()) {
		material = get_material(kind)->duplicate();
		material->set_shader_parameter("team_color", color);
	}
	return material;
}

} // namespace

HashMap<String, LocalVector<Ref<Mesh>>> WorldModel::library;
HashMap<Ref<Mesh>, PackedVector3Array> WorldModel::faces;
HashMap<Ref<Mesh>, LocalVector<Transform3D>> WorldModel::flames;

void WorldModel::free_library() {
	library.clear();
	faces.clear();
	flames.clear();
	fire::free_library();
	for (HashMap<uint32_t, Ref<ShaderMaterial>> &teams : team_materials) {
		teams.clear();
	}
	for (Ref<ShaderMaterial> &material : materials) {
		material.unref();
	}
}

const LocalVector<Ref<Mesh>> &WorldModel::get_meshes(const String &file) const {
	const String path = "res://assets/world/" + get_folder() + "/" + file + ".glb";
	if (const LocalVector<Ref<Mesh>> *existing = library.getptr(path)) {
		return *existing;
	}
	LocalVector<Ref<Mesh>> meshes;
	Ref<PackedScene> source;
	if (ResourceLoader::get_singleton()->exists(path)) {
		source = ResourceLoader::get_singleton()->load(path);
	}
	if (source.is_valid()) {
		Node *scene = source->instantiate();
		const TypedArray<Node> nodes = scene->find_children("*", "MeshInstance3D", true, false); // in file order
		for (int i = 0; i < nodes.size(); i++) {
			const Ref<Mesh> mesh = Object::cast_to<MeshInstance3D>(nodes[i])->get_mesh();
			for (int surface = 0; surface < mesh->get_surface_count(); surface++) {
				const Ref<Material> original = mesh->surface_get_material(surface);
				const String name = original.is_valid() ? original->get_name() : String();
				mesh->surface_set_material(surface, get_material(name == "foliage" ? FOLIAGE : name == "items" ? ITEMS : STRUCTURES));
			}
			meshes.push_back(mesh);
			const TypedArray<Node> marks = Object::cast_to<Node>(nodes[i])->get_children();
			LocalVector<Transform3D> places;
			for (int k = 0; k < marks.size(); k++) {
				if (const Node3D *mark = Object::cast_to<Node3D>(marks[k])) {
					places.push_back(mark->get_transform());
				}
			}
			if (!places.is_empty()) {
				flames.insert(mesh, places);
			}
		}
		memdelete(scene);
	} else {
		ERR_PRINT("No such model: " + path);
	}
	return library.insert(path, meshes)->value;
}

void WorldModel::set_kind(const String &value) {
	kind = value;
	show_model();
}

void WorldModel::set_number(int value) {
	number = MAX(value, 1);
	show_model();
}

void WorldModel::set_team_color(const Color &value) {
	team_color = value;
	show_team();
}

void WorldModel::show_team() {
	const Ref<Mesh> mesh = model ? model->get_mesh() : Ref<Mesh>();
	for (int surface = 0; mesh.is_valid() && surface < mesh->get_surface_count(); surface++) {
		Ref<Material> material; // none for leaves. The last model may have left one here, as a stump does for the tree after it
		for (const Kind kind : { STRUCTURES, ITEMS }) {
			if (mesh->surface_get_material(surface) == get_material(kind)) {
				material = get_team_material(kind, team_color);
			}
		}
		model->set_surface_override_material(surface, material);
	}
}

void WorldModel::show_model() {
	if (!is_node_ready()) {
		return;
	}
	if (!model) {
		model = memnew(MeshInstance3D);
		model->set_layer_mask(layers);
		add_child(model, false, INTERNAL_MODE_FRONT);
	}
	const LocalVector<Ref<Mesh>> &meshes = get_meshes(get_file());
	model->set_mesh(meshes.is_empty() ? Ref<Mesh>() : meshes[MIN(number, (int)meshes.size()) - 1]);
	show_team();
	for (MeshInstance3D *fire : fires) {
		fire->queue_free();
	}
	fires.clear();
	if (const LocalVector<Transform3D> *places = flames.getptr(model->get_mesh())) {
		for (const Transform3D &place : *places) {
			fires.push_back(fire::make(place));
			fires[fires.size() - 1]->set_visible(lit);
			add_child(fires[fires.size() - 1], false, INTERNAL_MODE_FRONT);
		}
	}
}

void WorldModel::set_lit(bool value) {
	lit = value;
	for (MeshInstance3D *fire : fires) {
		fire->set_visible(lit);
	}
}

void WorldModel::set_layers(uint32_t value) {
	layers = value;
	if (model) {
		model->set_layer_mask(layers);
	}
}

Ref<Mesh> WorldModel::get_solid_mesh() const {
	return model ? model->get_mesh() : Ref<Mesh>();
}

Ref<Mesh> Building::get_solid_mesh() const {
	if (!open || !is_gate(kind)) {
		return WorldModel::get_solid_mesh();
	}
	const LocalVector<Ref<Mesh>> &meshes = get_meshes(kind);
	return meshes.is_empty() ? Ref<Mesh>() : meshes[MIN(number, (int)meshes.size()) - 1];
}

AABB WorldModel::get_bounds() const {
	const Ref<Mesh> mesh = get_solid_mesh();
	return mesh.is_valid() ? mesh->get_aabb() : AABB();
}

float WorldModel::find_hit(const Vector3 &from, const Vector3 &way) const {
	const Transform3D inverse = get_global_transform().affine_inverse();
	const Vector3 start = inverse.xform(from), line = inverse.basis.xform(way); // not made shorter, so lengths stay those of the town
	if (!is_visible() || !get_bounds().intersects_ray(start, line)) {
		return -1;
	}
	const Ref<Mesh> mesh = get_solid_mesh();
	if (!faces.has(mesh)) {
		faces.insert(mesh, mesh->get_faces());
	}
	const PackedVector3Array &corners = faces[mesh];
	const Vector3 *corner = corners.ptr();
	float nearest = -1;
	for (int i = 0; i + 2 < corners.size(); i += 3) {
		const Vector3 a = corner[i + 1] - corner[i], b = corner[i + 2] - corner[i], across = line.cross(b);
		const float size = a.dot(across);
		if (Math::abs(size) < 1e-9) {
			continue; // seen from the side
		}
		const Vector3 off = start - corner[i], turned = off.cross(a);
		const float u = off.dot(across) / size, v = line.dot(turned) / size, length = b.dot(turned) / size;
		if (u >= 0 && v >= 0 && u + v <= 1 && length > 0 && (nearest < 0 || length < nearest)) {
			nearest = length;
		}
	}
	return nearest;
}

void WorldModel::_notification(int what) {
	if (what == NOTIFICATION_READY) {
		show_model();
	}
}

void WorldModel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_kind", "value"), &WorldModel::set_kind);
	ClassDB::bind_method(D_METHOD("get_kind"), &WorldModel::get_kind);
	ClassDB::bind_method(D_METHOD("set_team_color", "value"), &WorldModel::set_team_color);
	ClassDB::bind_method(D_METHOD("get_team_color"), &WorldModel::get_team_color);
}

void Building::set_length(float value) {
	const bool was_short = is_short();
	length = value;
	set_rise(rise);
	if (is_short() != was_short) {
		show_model();
	}
}

void Building::set_open(bool value) {
	if (open != value) {
		open = value;
		show_model();
	}
}

void Building::set_rise(float value) {
	rise = value;
	set_scale(Vector3(is_line() ? length / (is_short() ? WALL_LENGTH / 2 : WALL_LENGTH) : 1.0f, rise, 1));
}

void Building::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_level", "value"), &Building::set_level);
	ClassDB::bind_method(D_METHOD("get_level"), &Building::get_level);
	ClassDB::bind_method(D_METHOD("get_level_count"), &Building::get_level_count);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "kind", PROPERTY_HINT_ENUM,
						 "town_centre,house,farm,field,storehouse,woodcutter,blacksmith,barracks,archery_range,stable,"
						 "temple,school,market,watchtower,wall,wall_post,wall_tower,gate,camp,"
						 "animal_pen,fence,fence_gate,pavement,flag,fountain,decorative_tree,fruit_bush,planted_tree"),
			"set_kind", "get_kind");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "level", PROPERTY_HINT_RANGE, "1,3,1,or_greater"), "set_level", "get_level");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "team_color"), "set_team_color", "get_team_color");
}

void NatureObject::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_variant", "value"), &NatureObject::set_variant);
	ClassDB::bind_method(D_METHOD("get_variant"), &NatureObject::get_variant);
	ClassDB::bind_method(D_METHOD("get_variant_count"), &NatureObject::get_variant_count);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "kind", PROPERTY_HINT_ENUM,
						 "oak,pine,olive,young_tree,berry_bush,rock,stone_deposit,iron_deposit,tree_stump,grass"),
			"set_kind", "get_kind");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "variant", PROPERTY_HINT_RANGE, "1,3,1,or_greater"), "set_variant", "get_variant");
}

void ItemModel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_level", "value"), &ItemModel::set_level);
	ClassDB::bind_method(D_METHOD("get_level"), &ItemModel::get_level);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "kind", PROPERTY_HINT_ENUM,
						 "axe,hammer,pickaxe,farm_tool,lance,sword,bow,shield,small_spear,bag,load_wood,load_stone,load_iron,load_food,berry_basket,arrow,knife"),
			"set_kind", "get_kind");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "level", PROPERTY_HINT_RANGE, "1,6,1"), "set_level", "get_level");
}
