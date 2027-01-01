// The ground that the town controls, those who guard its border, and how hard its buildings are to take.
#include "rules/rules.h"
#include "town/town.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>

#include <algorithm>

using namespace godot;

namespace {

const Color LINE = Color(0.3, 0.5, 1.0);
const float LINE_WIDTH = 0.7, GLOW_WIDTH = 3.5, HEIGHT = 0.15;

} // namespace

/// Called when a building is ready, better or gone. Sites do not count yet, as in 0 A.D.
void Town::update_territory() {
	std::vector<Territory::Area> roots, others;
	size_t centres = 0;
	for (const std::unique_ptr<Place> &place : places) {
		const String kind = place->node->get_kind();
		const Dictionary rules = Rules::get_building(kind);
		const bool wall_stands = kind == "gate" && place->on_wall; // while a gate is built into it
		if (!rules.has("territory") || (!place->built && !wall_stands)) {
			continue;
		}
		const Vector3 center = place->node->get_position();
		const Territory::Area area = { Vector2(center.x, center.z), (float)get_by_level(place.get(), rules["territory"]) };
		if (kind == "town_centre") {
			roots.insert(roots.begin() + centres++, area); // the oldest stays the main one
		} else {
			(kind == "camp" ? roots : others).push_back(area);
		}
	}
	std::vector<std::pair<Person *, Vector3>> walkers; // where each goes now
	for (const std::unique_ptr<Person> &person : people) {
		const std::vector<Vector3> route = is_on_border(person.get()) ? territory.get_route(person->border_part) : std::vector<Vector3>();
		if (person->border_next >= 0 && person->border_next < (int)route.size()) {
			walkers.push_back({ person.get(), route[person->border_next] });
		}
	}
	const size_t towns = territory.get_lines().size();
	territory.set(roots, others, get_map_size() * 0.47);
	const bool spread = territory.get_lines().size() != towns; // those of the whole border share the towns again
	for (const auto &[person, goal] : walkers) { // the others stay on their side
		const std::vector<Vector3> route = territory.get_route(person->border_part);
		const auto nearest = std::min_element(route.begin(), route.end(), [&, goal = goal](const Vector3 &a, const Vector3 &b) { return a.distance_to(goal) < b.distance_to(goal); });
		person->border_next = route.empty() || (spread && person->border_part.is_whole()) ? -1 : (int)(nearest - route.begin());
	}
	find_own_ground();
	show_border();

	double paved = 0;
	for (const std::unique_ptr<Place> &place : places) {
		if (place->built && place->node->get_kind() == "pavement" && territory.has(place->node->get_position())) {
			const Vector2 plot = get_plot(place->node);
			paved += plot.x * plot.y;
		}
	}
	const float area = territory.get_area();
	paved_share = area > 0 ? paved / area : 0;
}

/// A line on the ground, that fades towards the inside.
void Town::show_border() {
	if (!border) {
		Ref<StandardMaterial3D> material;
		material.instantiate();
		material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
		material->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
		material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
		material->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
		border = memnew(MeshInstance3D);
		border->set_material_override(material);
		border->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
		border->set_layer_mask(2); // so that the small map can leave it out
		add_child(border);
	}
	PackedVector3Array corners;
	PackedColorArray colors;
	const auto add = [&](const Vector3 &a, const Vector3 &b, const Vector3 &c, const Vector3 &d, float outer, float inner) {
		for (const Vector3 &corner : { a, b, c, a, c, d }) {
			corners.push_back(corner);
		}
		for (const float alpha : { outer, outer, inner, outer, inner, inner }) {
			colors.push_back(Color(LINE, alpha));
		}
	};
	const Vector3 up = Vector3(0, HEIGHT, 0);
	for (const PackedVector3Array &line : territory.get_lines()) {
		for (int i = 0; i < line.size(); i++) {
			const int k = (i + 1) % line.size();
			const Vector3 a = line[i] + up, b = line[k] + up, a_in = Territory::get_inwards(line, i), b_in = Territory::get_inwards(line, k);
			add(a, b, b + b_in * LINE_WIDTH, a + a_in * LINE_WIDTH, 0.95, 0.95);
			add(a + a_in * LINE_WIDTH, b + b_in * LINE_WIDTH, b + b_in * GLOW_WIDTH, a + a_in * GLOW_WIDTH, 0.4, 0);
		}
	}
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	if (!corners.is_empty()) {
		Array arrays;
		arrays.resize(Mesh::ARRAY_MAX);
		arrays[Mesh::ARRAY_VERTEX] = corners;
		arrays[Mesh::ARRAY_COLOR] = colors;
		mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	}
	border->set_mesh(mesh);
}

// Those who guard it

bool Town::is_on_border(const Person *person) {
	return person->task == "patrol" && !person->guarded && !person->chosen_place && person->patrol_stops.empty();
}

void Town::patrol_border(const std::vector<Person *> &group, const BorderPart &part) {
	assign(group, "patrol");
	for (Person *person : group) {
		person->border_part = part;
	}
	start_work(group, true);
	const String who = group.size() == 1 ? String("One person patrols ") : itos(group.size()) + " people patrol ";
	tell(who + (territory.is_empty() ? String("between the buildings") : part.is_whole() ? String("the whole border") : part.is_around_town() ? String("the border of one town") : "the " + part.get_side() + " border"));
}

/// The nearest stop, or the one farthest from the others who walk the same way. A town without guards comes first.
int Town::choose_border_stop(const Person *person, const std::vector<Vector3> &route) const {
	const int count = route.size();
	std::vector<int> others;
	for (const std::unique_ptr<Person> &other : people) {
		if (other.get() != person && is_on_border(other.get()) && other->border_next >= 0 && other->border_next < count && other->border_part == person->border_part) {
			others.push_back(other->border_next);
		}
	}
	const Vector3 here = person->node->get_position();
	int best = 0, most_room = -1;
	Round round;
	for (int i = 0; i < count; i++) {
		if (!round.has(i)) {
			round = territory.get_round(person->border_part, i);
		}
		int room = count;
		for (const int other : others) {
			const int away = Math::abs(other - i);
			room = round.has(other) ? MIN(room, MIN(away, round.count - away)) : room;
		}
		if (room > most_room || (room == most_room && route[i].distance_to(here) < route[best].distance_to(here))) {
			best = i;
			most_room = room;
		}
	}
	return best;
}

/// Goes to the next stop. Returns false when there is no border.
bool Town::walk_border(Person *person) {
	const std::vector<Vector3> route = territory.get_route(person->border_part);
	if (route.empty()) {
		return false;
	}
	if (person->border_next < 0 || person->border_next >= (int)route.size()) {
		person->border_next = choose_border_stop(person, route);
		person->has_begun = false;
	}
	const Round round = territory.get_round(person->border_part, person->border_next);
	if (person->has_begun) {
		person->border_next = round.get_next(person->border_next);
	}
	person->has_begun = false;
	for (size_t i = 0; (int)i < round.count && find_ruler(route[person->border_next], 4); i++) { // around the area of a boss
		person->border_next = round.get_next(person->border_next);
	}
	const Vector3 goal = route[person->border_next];
	person->facing = goal * 2 - territory.get_middle(goal); // looks out
	walk(person, goal);
	return true;
}

/// Whether the next one ahead is so near that they should wait a bit, to stay spread out.
bool Town::is_close_behind(const Person *person) const {
	const Round round = territory.get_round(person->border_part, person->border_next);
	const int count = round.count;
	int together = 1, least = count;
	for (const std::unique_ptr<Person> &one : people) {
		const Person *other = one.get();
		if (other == person || !is_on_border(other) || !round.has(other->border_next) || !(other->border_part == person->border_part)) {
			continue;
		}
		together++;
		const int ahead = Math::posmod(other->border_next - person->border_next, count);
		if (ahead > 0 || other > person) { // of two at the same place only one waits
			least = MIN(least, ahead);
		}
	}
	return together > 1 && least < 0.7 * count / together;
}

// How hard buildings are to take

float Town::get_outside_share() const {
	const Dictionary rules = Rules::get("border");
	int centre = 1;
	for (const std::unique_ptr<Place> &place : places) {
		if (place->built && place->node->get_kind() == "town_centre") {
			centre = MAX(centre, place->node->get_level());
		}
	}
	const double share = (double)rules["outside"] + (double)rules["per_centre_level"] * (centre - 1) + (double)rules["per_military_level"] * (get_field_level("military") - 1);
	return MIN(share, (double)rules["most_outside"]);
}

Resistance Town::get_resistance(const Place *place) const {
	const Dictionary rules = Rules::get("border"), building = Rules::get_building(place->node->get_kind());
	Resistance result;
	result.outside = !territory.has(place->node->get_position());
	result.share = result.outside ? get_outside_share() : 1;
	const double full = (double)building.get("resistance", rules["resistance"]) * (1 + (double)rules["per_level"] * (place->node->get_level() - 1));
	result.points = Math::round(full * result.share);
	result.guards = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return (person->inside && person->place == place) || (person->task == "patrol" && person->chosen_place == place); });
	result.recovery = (result.outside ? 0 : (int)building.get("recovery", rules["recovery"])) + result.guards * (int)rules["per_guard"];
	return result;
}
