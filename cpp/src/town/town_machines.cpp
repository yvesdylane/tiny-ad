// Siege machines: how they are made, and how their crew moves them and shoots.
#include "town/town.h"
#include "models/machine.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const float APART = 10; // between two machines
const float AIMED = 0.06; // the turn, in radians, that is still good enough to shoot

Dictionary get_rules(const Place *place) {
	return Rules::get_building(place->node->get_kind());
}

float get_turn_to(const Node3D *node, const Vector3 &goal) {
	const Vector3 way = goal - node->get_position();
	return Math::atan2(-way.x, -way.z);
}

/// How far it is from the wall of a building, or from the middle of someone small.
float get_gap(const Vector3 &here, const Fighter *target) {
	return here.distance_to(target->get_position()) - target->get_girth();
}

} // namespace

bool Town::is_machine(const Place *place) {
	return Object::cast_to<Machine>(place->node) != nullptr;
}

String Town::find_missing_to_make(const Place *workshop, const String &machine) const {
	const Dictionary rules = Rules::get_building(machine);
	const int level = rules["workshop"];
	return rules.has("waits") ? (String)rules["waits"] : !is_known(machine) ? String("Needs its book") : workshop->node->get_level() < level ? vformat("Needs a siege workshop of level %d", level) : find_missing(get_build_cost(machine));
}

/// Marks a site for it in front of the workshop. Returns nullptr when there is no room.
Place *Town::make_machine(Place *workshop, const String &machine) {
	const Vector3 door = get_door(workshop);
	const float turn = workshop->node->get_rotation().y;
	for (int row = 0; row < 5; row++) {
		for (const int side : { 0, -1, 1, -2, 2 }) {
			const Vector3 spot = door + Vector3(side * APART, 0, -APART * (row + 0.7)).rotated(UP, turn);
			const bool taken = std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return is_machine(place.get()) && place->node->get_position().distance_to(spot) < APART * 0.9; });
			if (!taken && paths.get_open_place(spot) == spot && is_free(machine, spot, turn)) {
				return build(machine, spot, turn);
			}
		}
	}
	tell("There is no room for it in front of the workshop");
	return nullptr;
}

int Town::count_crew(const Place *machine) const {
	return get_inside(machine).size();
}

int Town::get_least_crew(const Place *machine) {
	return get_rules(machine).get("crew", 1);
}

void Town::drive(const std::vector<Place *> &group, const Vector3 &goal, Fighter *target) {
	int number = 0, without = 0;
	for (Place *place : group) {
		if (!is_machine(place) || !place->built || place->gone) {
			continue;
		}
		without += count_crew(place) < get_least_crew(place);
		const Dictionary shoots = get_rules(place)["shoots"];
		const Dwelling *dwelling = target ? target->as_dwelling() : nullptr;
		const bool friendly = dwelling && dwelling->group->is_friend();
		if (target && shoots.has("hit") && (friendly || (!dwelling && !target->as_place() && shoots.has("only_buildings")))) {
			tell(friendly ? String("They are your friends") : "A " + String(get_rules(place)["name"]).to_lower() + " can only break buildings");
			continue;
		}
		place->target = shoots.has("hit") ? target : nullptr;
		place->look_again = 0;
		const Vector3 spot = goal + (number ? Vector3(APART * ((number + 1) / 2), 0, 0).rotated(UP, number * Math::PI) : Vector3()); // next to each other
		place->way = place->target ? std::vector<Vector3>() : paths.find(place->node->get_position(), spot);
		place->corner = 0;
		number++;
	}
	if (without > 0) {
		tell("It needs its crew first. Select people and right click the machine");
	}
}

/// What it was told to shoot at, or else the strongest enemy in reach.
Fighter *Town::choose_target(const Place *machine) const {
	const Dictionary shoots = get_rules(machine)["shoots"];
	const Vector3 here = machine->node->get_position();
	if (shoots.has("only_buildings")) {
		// What stands in the way of the one it was sent to, such as a wall, comes first.
		if (machine->target && machine->target->as_place()) {
			return get_gap(here, machine->target) <= (double)shoots["reach"] ? machine->target : (Fighter *)find_rival_place(here, shoots["reach"]);
		}
		const Dwelling *wanted = machine->target ? machine->target->as_dwelling() : nullptr;
		if (Place *building = wanted ? nullptr : find_rival_place(here, shoots["reach"])) {
			return building;
		}
		return wanted && get_gap(here, machine->target) <= (double)shoots["reach"] ? machine->target : (Fighter *)find_dwelling(here, shoots["reach"], wanted ? wanted->group : nullptr);
	}
	return machine->target ? machine->target : (Fighter *)find_target(machine, shoots["least"], shoots["reach"], true);
}

/// Turns the great bow towards an enemy, and shoots when it is loaded.
void Town::aim_machine(Place *place, double delta) {
	const Dictionary shoots = get_rules(place)["shoots"];
	Machine *node = Object::cast_to<Machine>(place->node);
	Fighter *target = choose_target(place);
	if (!target) {
		return;
	}
	const float turn = node->get_rotation().y, wanted = get_turn_to(node, target->get_position()), left = Math::angle_difference(turn, wanted);
	const float step = delta * (double)get_rules(place)["turns"];
	node->set_rotation(Vector3(0, turn + CLAMP(left, -step, step), 0));
	const double away = get_gap(node->get_position(), target);
	if (place->reload > 0 || Math::abs(left) > AIMED || away < (double)shoots["least"] || away > (double)shoots["reach"]) {
		return;
	}
	Hit hit;
	hit.points = (double)shoots["hit"] * (1 + get_effect("machine_hits"));
	hit.weapon = shoots.get("weapon", "bolt");
	Person *archer = get_inside(place)[0]; // those who defend a building come for the crew
	if (hit.weapon == "ram") {
		shoot(node->get_position(), target, hit, archer);
		arrows.back().node->set_visible(false); // nothing flies, but the trunk needs a moment too
		arrows.back().seconds = (double)shoots["seconds"] * 0.5;
	} else if (hit.weapon == "stone") {
		throw_stone(node->get_transform().xform(Vector3(0, 5, -2)), target, hit, archer);
		arrows.back().splash = shoots["splash"];
	} else {
		shoot(node->get_transform().xform(Vector3(0, 2.4, -2.5)), target, hit, target->as_dwelling() || target->get_side() ? archer : nullptr);
		arrows.back().node->set_scale(Vector3(1, 1, 1) * 2.4);
		arrows.back().goes_through = shoots.get("through", 0);
	}
	place->reload = shoots["seconds"];
	node->load(place->reload);
	raise_field("military", Rules::get("defence")["per_shot"]);
}

void Town::throw_stone(const Vector3 &from, Fighter *target, const Hit &hit, Fighter *archer) {
	shoot(from, target, hit, archer);
	Arrow &stone = arrows.back();
	stone.node->queue_free();
	stone.node = memnew(Node3D);
	NatureObject *model = memnew(NatureObject);
	model->set_kind("stone_deposit");
	stone.node->add_child(model);
	world->add_child(stone.node);
	const AABB box = model->get_bounds(); // as round as it gets
	const Vector3 scale = Vector3(1.5, 1.5, 1.5) / box.size;
	model->set_scale(scale);
	model->set_position(-box.get_center() * scale);
	stone.node->set_position(from);
	stone.seconds *= 1.7; // heavier than an arrow
}

/// A stone also hurts those who stand beside what it hits.
void Town::splash(const Arrow &stone, const Vector3 &goal) {
	const Vector3 place = Vector3(goal.x, 0, goal.z);
	for (Fighter *rival : find_rivals(place, stone.splash + stone.target->get_girth())) {
		if (rival != stone.target) {
			Hit hit = stone.hit;
			hit.points *= 0.4;
			hurt(rival, hit, stone.archer);
		}
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature.get() != stone.target && creature->is_alive() && !creature->group->is_friend() && creature->get_position().distance_to(place) < stone.splash + stone.target->get_girth()) {
			Hit hit = stone.hit;
			hit.points *= 0.4;
			hurt(creature.get(), hit, stone.archer);
		}
	}
}

/// What flies on after it hit someone also hurts those behind.
void Town::go_through(const Arrow &arrow, const Vector3 &goal) {
	const Vector3 from = Vector3(arrow.from.x, 0, arrow.from.z), way = (Vector3(goal.x, 0, goal.z) - from).normalized();
	const float length = from.distance_to(Vector3(goal.x, 0, goal.z));
	std::vector<std::pair<float, Fighter *>> behind;
	const auto look_at = [&](Fighter *one) {
		const Vector3 other = one->get_position() - from;
		const float along = other.dot(way);
		if (one != arrow.target && one->can_be_hurt() && along > length - 1 && along < length + 12 && (other - way * along).length() < 1.5 + one->get_girth()) {
			behind.push_back({ along, one });
		}
	};
	for (const std::unique_ptr<Creature> &creature : creatures) {
		look_at(creature.get());
	}
	for (Fighter *rival : find_rivals(goal, 14)) {
		look_at(rival);
	}
	std::stable_sort(behind.begin(), behind.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (size_t i = 0; i < behind.size() && (int)i < arrow.goes_through; i++) {
		hurt(behind[i].second, arrow.hit, arrow.archer);
	}
}

/// The crew stays with its machine. One that it can't hide in shows them beside it.
void Town::carry_crew(Place *place, bool moving) {
	const Dictionary rules = get_rules(place);
	const Array spots = rules.get(moving ? "pulls" : "stands", Array());
	const Transform3D here = place->node->get_transform().orthonormalized();
	int number = 0;
	for (Person *person : get_inside(place)) {
		if (number >= spots.size()) {
			person->node->set_position(get_door(place));
			continue;
		}
		const Array spot = spots[number++];
		person->node->set_position(here.xform(Vector3(spot[0], 0, spot[1])));
		person->node->set_rotation(Vector3(0, place->node->get_rotation().y, 0));
		const String animation = moving ? "walk" : "idle";
		if (person->node->get_animation() != animation) {
			person->node->set_animation(animation);
		}
	}
}

void Town::advance_machines(double delta) {
	for (const std::unique_ptr<Place> &one : places) {
		Place *place = one.get();
		Machine *node = Object::cast_to<Machine>(place->node);
		if (!node || !place->built) {
			continue;
		}
		const Dictionary rules = get_rules(place), shoots = rules["shoots"];
		const bool ready = count_crew(place) >= get_least_crew(place);
		if (place->target && !place->target->can_be_hurt()) {
			const Dwelling *fallen = place->target->as_dwelling(); // on to the next one of that town
			place->target = place->target->as_place() ? (Fighter *)find_rival_place(node->get_position(), 60) : fallen && !fallen->group->is_friend() ? find_dwelling(node->get_position(), 60, fallen->group) : nullptr;
			place->way.clear();
		}
		if (place->target && ready && (place->look_again -= delta) <= 0) { // goes after it until it is near enough
			place->look_again = 0.7;
			const Vector3 goal = place->target->get_position();
			const bool near = get_gap(node->get_position(), place->target) < (double)shoots["reach"] * (place->way.empty() ? 1.0 : 0.85);
			place->way = near ? std::vector<Vector3>() : paths.find(node->get_position(), goal);
			place->corner = 0;
		}
		bool moving = ready && place->corner < place->way.size();
		if (moving) {
			// It turns on the spot before it rolls on, as it is long.
			const float turn = node->get_rotation().y, left = Math::angle_difference(turn, get_turn_to(node, place->way[place->corner]));
			const float step = delta * (double)rules["turns"];
			node->set_rotation(Vector3(0, turn + CLAMP(left, -step, step), 0));
			const double speed = rules["speed"];
			if (Math::abs(left) < 0.5) {
				const Vector3 next = node->get_position().move_toward(place->way[place->corner], speed * delta);
				node->set_position(next);
				place->corner += next.distance_to(place->way[place->corner]) < 0.05;
			}
			node->set_speed(speed);
			place->reload = MAX(place->reload, (double)rules["sets_up"]);
			moving = place->corner < place->way.size();
			changed = changed || !moving;
		}
		if (!moving) {
			node->set_speed(0);
			place->way.clear();
			place->reload = MAX(place->reload - delta, 0.0);
			if (ready && shoots.has("hit")) {
				aim_machine(place, delta);
			}
		}
		carry_crew(place, moving);
	}
}
