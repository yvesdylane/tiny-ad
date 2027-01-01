// What the player knows of the map and sees now. The rest of it is dark, as in 0 A.D.
#include "rules/rules.h"
#include "town/town.h"

#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>

#include <algorithm>

using namespace godot;

namespace {

const double LOOK_EVERY = 0.2; // seconds
const int SEEN_LAYER = 1, UNKNOWN_LAYER = 4; // of what the cameras draw

double get_rule(const char *name) {
	return Dictionary(Rules::get("sight"))[name];
}

} // namespace

/// The squares inside the border. Found again only when that changes.
void Town::find_own_ground() {
	own_ground.clear();
	Rect2 area;
	for (const PackedVector3Array &line : territory.get_lines()) {
		for (const Vector3 &point : line) {
			area = area.has_area() ? area.expand(Vector2(point.x, point.z)) : Rect2(Vector2(point.x, point.z), Vector2(0.01, 0.01));
		}
	}
	for (int i = 0; i < exploration.count_squares(); i++) {
		const Vector3 middle = exploration.get_middle(i);
		if (area.has_point(Vector2(middle.x, middle.z)) && territory.has(middle)) {
			own_ground.push_back(i);
		}
	}
}

/// Everyone looks around: people, buildings, machines and friends. The town always sees its own ground.
void Town::update_sight() {
	exploration.close_eyes();
	for (const int square : own_ground) {
		exploration.see_square(square);
	}
	for (const std::unique_ptr<Place> &place : places) {
		if (!place->built || place->gone) {
			continue;
		}
		const Dictionary rules = Rules::get_building(place->node->get_kind());
		const double beyond = rules.has("territory") ? get_by_level(place.get(), rules["territory"]) + get_rule("beyond_border") : 0.0;
		exploration.see(place->node->get_position(), MAX(beyond, MAX(get_rule("buildings"), get_tower_reach(place.get()))));
	}
	const double people_see = get_rule("people"), scouts_see = get_rule("scouts");
	for (const std::unique_ptr<Person> &person : people) {
		if (!person->inside) {
			const bool scout = person->task == "patrol" || person->task == "hunt" || person->get_class().is_soldier();
			const double higher = stands_on_wall(person.get()) ? (double)Rules::get("wall_walk")["sees"] : 0.0;
			exploration.see(person->node->get_position(), (scout ? scouts_see : people_see) + higher);
		}
	}
	for (const std::unique_ptr<CreatureGroup> &group : groups) {
		if (group->is_friend() && group->stage > 0) {
			exploration.see(group->home, get_town_size(group->stage) + get_rule("beyond_border"));
		}
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->is_alive() && creature->group->is_friend()) {
			exploration.see(creature->node->get_position(), people_see);
		}
	}
	if (viewed) {
		show_seen();
		show_rivals();
	}
}

/// Creatures are there only while someone sees them. Dead ones and buildings stay where they were found.
void Town::show_seen() {
	for (const std::unique_ptr<Creature> &creature : creatures) {
		const Vector3 place = creature->node->get_position();
		creature->node->set_visible(creature->is_alive() ? exploration.is_seen(place) : creature->source->amount > 0 && exploration.is_known(place));
	}
	for (const std::unique_ptr<Dwelling> &dwelling : dwellings) {
		dwelling->node->set_visible(dwelling->health > 0 && exploration.is_known(dwelling->get_position()));
	}
	if (exploration.has_grown()) { // trees in the dark would stand as black shapes before bright ground
		const TypedArray<Node> nodes = world->get_children();
		for (int i = 0; i < nodes.size(); i++) {
			if (NatureObject *nature = Object::cast_to<NatureObject>(nodes[i])) {
				nature->set_layers(exploration.is_known(nature->get_position()) ? SEEN_LAYER : UNKNOWN_LAYER);
			}
		}
	}
}

void Town::advance_sight(double delta) {
	if ((sight_age += delta) >= LOOK_EVERY) {
		sight_age = 0;
		update_sight();
	}
	if (viewed) {
		exploration.fade(delta);
	}
}

/// What the camera of the player draws.
uint32_t Town::get_seen_layers() {
	return ~UNKNOWN_LAYER & 0xFFFFF;
}

/// Something in front of the camera that makes unknown ground black, and dims what nobody sees now.
MeshInstance3D *Town::make_darkness() {
	Ref<ShaderMaterial> material;
	material.instantiate();
	material->set_shader(ResourceLoader::get_singleton()->load("res://shaders/darkness.gdshader"));
	material->set_shader_parameter("known", exploration.get_picture());
	material->set_shader_parameter("width", exploration.get_width());
	material->set_render_priority(Material::RENDER_PRIORITY_MAX); // over everything
	Ref<QuadMesh> window;
	window.instantiate();
	window->set_size(Vector2(2, 2));
	MeshInstance3D *darkness = memnew(MeshInstance3D);
	darkness->set_mesh(window);
	darkness->set_material_override(material);
	darkness->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	darkness->set_extra_cull_margin(16384); // it is always in view
	darkness->set_layer_mask(2); // not for the small map
	return darkness;
}

/// The same for the small map.
Ref<ShaderMaterial> Town::make_map_darkness() {
	Ref<ShaderMaterial> material;
	material.instantiate();
	material->set_shader(ResourceLoader::get_singleton()->load("res://shaders/map_darkness.gdshader"));
	material->set_shader_parameter("known", exploration.get_picture());
	material->set_shader_parameter("share", get_map_size() / exploration.get_width());
	return material;
}
