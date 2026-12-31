// The health of buildings: how they are damaged, burn, fall and are repaired.
#include "town/town.h"
#include "models/fire.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

double Town::get_health(const Place *place) const {
	const Dictionary rules = Rules::get("damage");
	const Variant health = Rules::get_building(place->node->get_kind()).get("health", rules["health"]);
	const double full = health.get_type() == Variant::ARRAY ? (double)get_by_level(place, health) : (double)health;
	return full * (health.get_type() == Variant::ARRAY ? 1.0 : 1 + (double)rules["per_level"] * (place->node->get_level() - 1)) * (is_machine(place) ? 1 + get_effect("machine_health") : 1.0) * (place->built ? 1.0 : MAX(place->get_progress(), 0.1));
}

double Town::get_health_share(const Place *place) const {
	return CLAMP(1 - place->harm / MAX(get_health(place), 1.0), 0.0, 1.0);
}

void Town::damage(Place *place, double points) {
	if (place->gone || get_health(place) <= 0) {
		return;
	}
	const String kind = place->node->get_kind(), name = Rules::get_building(kind)["name"];
	place->harm += points;
	place->hit = 0;
	changed = true;
	alarm = place->node->get_position();
	alarm_left = 6;
	if (place->harm < get_health(place)) {
		show_damage(place);
		return;
	}
	if (place->built && !Rules::get_building(kind).has("small")) {
		grieve(-(double)Rules::get("damage")["morale"]);
		for (Invasion &invasion : invasions) {
			invasion.ruined = true;
		}
	}
	tell(name + String(place->built ? " was destroyed" : " was destroyed before it was ready"));
	place->harm = 0;
	show_damage(place);
	remove(place, true);
}

void Town::repair(Place *place, double seconds) {
	place->harm -= seconds * (double)Rules::get("damage")["repair"];
	changed = true;
	if (place->harm > 0) {
		show_damage(place);
		return;
	}
	place->harm = 0;
	show_damage(place);
	tell(String(Rules::get_building(place->node->get_kind())["name"]) + String(" is repaired"));
	for (const std::unique_ptr<Person> &person : people) {
		if (person->place == place && person->task == "build") {
			go_on_after(person.get(), place);
		}
	}
}

/// The less health is left, the more of it burns.
void Town::show_damage(Place *place) {
	const Array burns = Rules::get("damage")["burns"];
	const double share = get_health_share(place);
	size_t wanted = 0;
	for (int i = 0; i < burns.size(); i++) {
		wanted += place->harm > 0 && share < (double)burns[i];
	}
	while (place->fires.size() > wanted) {
		place->fires.back()->queue_free();
		place->fires.pop_back();
	}
	while (place->fires.size() < wanted) {
		static const Vector2 SPOTS[] = { Vector2(0.18, 0.02), Vector2(0.80, 0.22), Vector2(0.38, 0.92) }; // near the walls, where one sees them
		const AABB box = place->node->get_bounds();
		const Vector2 spot = SPOTS[place->fires.size() % 3];
		const float size = CLAMP(box.size.length() / 11, 0.7f, 2.2f);
		Node3D *node = fire::make(Transform3D(Basis().scaled(Vector3(1, 1, 1) * size), box.position + box.size * Vector3(spot.x, 0.45, spot.y)));
		place->node->add_child(node);
		place->fires.push_back(node);
	}
}
