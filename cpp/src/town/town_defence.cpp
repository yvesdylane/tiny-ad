// Gates that close in an attack, and the people in towers who shoot from there.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

Dictionary get_rules() {
	return Rules::get("defence");
}

double get_by_level(const Place *place, const Array &by_level) {
	return by_level[CLAMP(place->node->get_level(), 1, (int)by_level.size()) - 1];
}

/// How far the walls of a big building are from its middle, more than those of a tower.
double get_thickness(const Place *place) {
	const Vector2 plot = Town::get_plot(place->node);
	return MAX(MIN(plot.x, plot.y) / 2 - 6.5, 0.0);
}

Dictionary get_bow() {
	return Dictionary(Rules::get("fighting")["weapons"])["bow"];
}

/// Their own bow, or a plain one that lies in the tower.
Item get_tower_bow(const Person *person) {
	return person->held.kind == "bow" ? person->held : Item{ "bow", get_rules()["own_bow"] };
}

bool is_gate(const Place *place) {
	return place->built && !place->gone && place->node->get_kind() == "gate";
}

} // namespace

/// Creatures that fight or raid in the territory, or close to a gate.
std::vector<Fighter *> Town::find_attackers() const {
	const Dictionary rules = get_rules();
	std::vector<Fighter *> found;
	const auto is_here = [&](const Vector3 &here) {
		return territory.has(here) || std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return is_gate(place.get()) && place->node->get_position().distance_to(here) < (double)rules["gate_watch"]; });
	};
	for (Fighter *rival : find_rivals(get_beginning(), 1e9)) {
		const Person *person = rival->as_person();
		if ((!person || person->is_brave() || person->enemy) && is_here(rival->get_position())) {
			found.push_back(rival);
		}
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (!creature->is_alive() || creature->kind->mode == CreatureKind::RUN || creature->group->is_friend() || (!is_attacker(creature.get()) && creature->stage != Creature::RAIDING)) {
			continue;
		}
		if (is_here(creature->get_position())) {
			found.push_back(creature.get());
		}
	}
	return found;
}

bool Town::is_outside_walls(const Vector3 &place) const {
	return walls.is_outside(walls.get_open_place(place));
}

/// Whether walls go all around the middle of a town.
bool Town::has_ring() const {
	const std::vector<Vector3> &middles = territory.get_middles();
	return std::any_of(middles.begin(), middles.end(), [this](const Vector3 &middle) { return !is_outside_walls(middle); });
}

/// Whether walls protect their town, and they are not behind them.
bool Town::is_shut_out(const Person *person) const {
	const Vector3 here = person->get_position();
	return is_outside_walls(here) && !is_outside_walls(territory.get_middle(here));
}

void Town::set_gate_order(Place *gate, GateOrder order) {
	gate->order = order;
	update_gates(find_attackers());
	changed = true;
}

/// Those who don't fight come inside, and the gates close behind them.
void Town::begin_attack() {
	under_attack = true;
	const bool ring = has_ring();
	const bool gates = std::any_of(places.begin(), places.end(), [](const std::unique_ptr<Place> &place) { return is_gate(place.get()) && place->order == GateOrder::BY_ITSELF; });
	if (!ring) {
		return;
	}
	if (gates) {
		tell("An attack! The gates close once everyone is inside");
	}
	for (const std::unique_ptr<Person> &one : people) {
		Person *person = one.get();
		if (!person->inside && !person->enemy && !person->runs && !person->refusing && !is_guarding(person) && is_shut_out(person)) {
			run_home(person, person->get_position() * 2 - territory.get_middle(person->get_position()));
		}
	}
}

/// Whether someone stays outside in an attack, because they are there to fight.
bool Town::is_guarding(const Person *person) {
	return person->is_soldier() || person->task == "patrol" || person->was_told;
}

void Town::update_gates(const std::vector<Fighter *> &attackers) {
	const Dictionary rules = get_rules();
	const bool ring = has_ring();
	const bool waits = ring && std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) {
		return !person->inside && !person->enemy && !is_guarding(person.get()) && person->stage == Person::WALKING && is_shut_out(person.get());
	});
	for (const std::unique_ptr<Place> &place : places) {
		if (!is_gate(place.get())) {
			continue;
		}
		const Vector3 here = place->node->get_position();
		const auto is_near = [&](const Fighter *fighter, double reach) { return fighter->get_position().distance_to(here) < reach; };
		bool shut = place->order == GateOrder::CLOSED;
		if (place->order == GateOrder::BY_ITSELF && under_attack) {
			const bool enemy_comes = std::any_of(attackers.begin(), attackers.end(), [&](const Fighter *enemy) { return is_near(enemy, rules["gate_closes"]); });
			const bool in_the_way = std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return !person->inside && is_near(person.get(), 3); }) ||
					std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &other) { return is_machine(other.get()) && other->node->get_position().distance_to(here) < 7; });
			shut = place->shut || enemy_comes || (!waits && !in_the_way);
		}
		place->node->set_open(!shut);
		if (shut != place->shut) {
			place->shut = shut;
			changed = true;
			change_land(false);
		}
	}
}

/// Whether nobody without a weapon should go there now.
bool Town::is_too_dangerous(const Person *person, const Vector3 &goal) const {
	return under_attack && (!person->gathering || person->runs) && !is_guarding(person) && has_ring() && is_outside_walls(goal) && !is_outside_walls(person->get_position());
}

double Town::get_tower_reach(const Place *place) const {
	const Dictionary shoots = Rules::get_building(place->node->get_kind()).get("shoots", Dictionary());
	if (shoots.has("reach")) {
		return shoots["reach"];
	}
	if (shoots.is_empty()) {
		return 0;
	}
	double best = 0;
	for (const Person *person : get_inside(place)) {
		best = MAX(best, person->held.kind == "bow" ? get_tower_reach(place, person) : 0.0);
	}
	const double own = (double)get_bow()["reach"] * (1 + get_effect("arrows")) * (1 + ::get_by_level(place, shoots["farther"])) + get_thickness(place);
	return shoots.has("own") ? MAX(best, own) : best > 0 ? best : own;
}

/// Each archer shoots as far as their bow and skill let them, and farther from up there.
double Town::get_tower_reach(const Place *place, const Person *archer) const {
	const Dictionary shoots = Rules::get_building(place->node->get_kind())["shoots"];
	return archer->get_reach(get_bow(), get_tower_bow(archer)) * (1 + get_effect("arrows")) * (1 + ::get_by_level(place, shoots["farther"])) + get_thickness(place);
}

/// How far others of its kind must be from a building: where a watchtower shoots, or the distance between town centres.
double Town::get_lonely_reach(const Place *place) const {
	const Dictionary rules = Rules::get_building(place->node->get_kind());
	return rules.get("lonely", rules.has("alone") ? get_tower_reach(place) : 0.0);
}

const Place *Town::find_too_near(const String &kind, const Vector3 &position, const Place *except) const {
	const bool all = Rules::get_building(kind).has("lonely"); // town centres keep away from those of the other side too
	for (const Place *place : all ? get_all_places() : get_own_places()) {
		if (place != except && !place->gone && place->node->get_kind() == kind && place->node->get_position().distance_to(position) < get_lonely_reach(place)) {
			return place;
		}
	}
	return nullptr;
}

/// How many of those inside can shoot.
int Town::count_archers(const Place *place) const {
	const std::vector<Person *> inside = get_inside(place);
	return std::count_if(inside.begin(), inside.end(), [](const Person *person) { return person->held.kind == "bow"; });
}

/// The one to shoot at, or nullptr. Nobody can be hit right at the foot of a tower.
Fighter *Town::find_target(const Place *place, double least, double most, bool strongest) const {
	Fighter *best = nullptr;
	double worth = 0;
	const Vector3 here = place->node->get_position();
	for (Fighter *enemy : find_enemies(here, most)) {
		const Creature *creature = enemy->as_creature();
		const bool fights = !creature || creature->stage == Creature::FIGHTING || creature->stage == Creature::RAIDING;
		if ((!fights && !territory.has(enemy->get_position())) || enemy->get_position().distance_to(here) < least) {
			continue; // those who only live near it are left alone
		}
		if (!best || (strongest && enemy->health > worth)) {
			best = enemy;
			worth = enemy->health;
		}
	}
	return best;
}

/// A stone is too slow for the small and quick ones: great monsters, or else buildings of enemies.
Fighter *Town::find_stone_target(const Place *place, double least, double most) const {
	const Vector3 here = place->node->get_position();
	for (Fighter *enemy : find_enemies(here, most)) {
		Creature *creature = enemy->as_creature();
		if (creature && creature->kind->is_boss() && creature->get_position().distance_to(here) > least) {
			return creature;
		}
	}
	if (Place *building = find_rival_place(here, most)) {
		return building;
	}
	return find_dwelling(here, most, nullptr);
}

/// A tower's own arrow, and one of everyone inside. Returns whether there was anything to shoot at.
bool Town::shoot_together(Place *place, const std::vector<Person *> &inside, const Vector3 &top, double foot) {
	const Dictionary bow = get_bow(), shoots = Rules::get_building(place->node->get_kind())["shoots"];
	int count = 0;
	const auto let_go = [&](Fighter *target, double points, Person *archer) {
		Hit hit;
		hit.points = points;
		hit.weapon = "bow";
		shoot(top + Vector3(random->randf_range(-1, 1), 0, random->randf_range(-1, 1)), target, hit, archer);
		arrows.back().age = -0.05 * count++; // one just behind the other
	};
	if (Fighter *target = find_target(place, foot, get_tower_reach(place), false)) {
		let_go(target, ::get_by_level(place, shoots["own"]) * get_item_bonus(), nullptr);
	}
	for (Person *person : inside) {
		if (Fighter *target = find_target(place, foot, get_tower_reach(place, person), false)) {
			// They keep the pace of the tower, so what makes them faster makes their arrow stronger.
			let_go(target, person->get_damage(bow, get_tower_bow(person)) * get_item_bonus() * (1 + person->get_bonus("shots")), person);
			practise_shot(person, bow["seconds"]);
		}
	}
	return count > 0;
}

/// Archers in a tower learn only while they shoot.
void Town::practise_shot(Person *person, double seconds) {
	const Dictionary bow = get_bow();
	String news;
	person->practise(bow["activity"], bow["skill"], seconds / (double)Rules::data()["day_seconds"], 1, 1, random, news);
	if (!news.is_empty()) {
		tell(news);
	}
}

void Town::advance_towers(double delta) {
	const Dictionary rules = get_rules();
	for (const std::unique_ptr<Place> &one : places) {
		Place *place = one.get();
		const Dictionary shoots = place->built && !place->gone ? (Dictionary)Rules::get_building(place->node->get_kind()).get("shoots", Dictionary()) : Dictionary();
		if (shoots.is_empty() || (is_machine(place) && shoots.has("hit"))) {
			continue;
		}
		const std::vector<Person *> inside = get_inside(place);
		if (inside.empty() && !shoots.has("own")) {
			continue;
		}
		if (!inside.empty() && get_health_share(place) <= (double)rules["leave_at"]) {
			tell("Everyone leaves the " + String(Rules::get_building(place->node->get_kind())["name"]).to_lower() + " before it falls");
			for (Person *person : inside) {
				if (person->on_walls) { // to another tower, or back on the wall
					decide(person);
				} else {
					set_task({ person }, "idle", nullptr, nullptr, false);
				}
			}
			continue;
		}
		const AABB box = place->node->get_bounds();
		const Vector3 top = place->node->get_position() + Vector3(0, box.get_end().y * (double)shoots.get("height", 0.75), 0);
		if (shoots.has("hit")) { // one great weapon
			place->reload = MAX(place->reload - delta, 0.0);
			if (place->reload > 0 || (int)inside.size() < (int)shoots["people"]) {
				continue;
			}
			place->reload = 0.3; // until they look again
			const bool stones = shoots.get("weapon", "bolt") == Variant("stone");
			Fighter *target = stones ? find_stone_target(place, shoots["least"], shoots["reach"]) : find_target(place, shoots["least"], shoots["reach"], true);
			if (target) {
				Hit hit;
				hit.points = (double)shoots["hit"] * (1 + get_effect("machine_hits"));
				if (stones) {
					hit.weapon = "stone";
					throw_stone(top, target, hit, nullptr);
				} else {
					hit.weapon = "bolt";
					shoot(top, target, hit, nullptr);
					arrows.back().node->set_scale(Vector3(1, 1, 1) * 2.4);
				}
				place->reload = shoots["seconds"];
				raise_field("military", rules["per_shot"]);
			}
			continue;
		}
		const double foot = get_effect("foot") > 0 ? 0.0 : (double)rules["foot"] + get_thickness(place);
		if (shoots.has("own")) {
			place->reload = MAX(place->reload - delta, 0.0);
			if (place->reload <= 0) {
				place->reload = shoot_together(place, inside, top, foot) ? (double)get_bow()["seconds"] * random->randf_range(0.95, 1.05) : 0.3; // until it looks again
			}
			continue;
		}
		int left = shoots.get("archers", 1000);
		for (Person *person : inside) {
			if (person->held.kind != "bow" || left-- <= 0) {
				continue;
			}
			person->blow = MAX(person->blow - delta, 0.0);
			if (person->blow > 0) {
				continue;
			}
			person->blow = random->randf_range(0.3, 0.6); // so that they don't all shoot at once
			const Dictionary weapon = person->get_weapon();
			if (Fighter *target = find_target(place, foot, get_tower_reach(place, person), false)) {
				Hit hit;
				hit.points = get_damage(person, weapon);
				hit.weapon = "bow";
				shoot(top + Vector3(random->randf_range(-1, 1), 0, random->randf_range(-1, 1)), target, hit, person);
				person->blow = (double)weapon["seconds"] / (1 + person->get_bonus("shots")) * random->randf_range(0.95, 1.05);
				practise_shot(person, person->blow);
			}
		}
	}
}

void Town::advance_defence(double delta) {
	advance_towers(delta);
	if ((defence_looked += delta) < 0.5) {
		return;
	}
	const std::vector<Fighter *> attackers = find_attackers();
	quiet = attackers.empty() ? quiet + defence_looked : 0;
	defence_looked = 0;
	if (!attackers.empty() && !under_attack) {
		begin_attack();
	} else if (under_attack && quiet >= (double)get_rules()["opens_after"]) {
		under_attack = false;
		for (const std::unique_ptr<Person> &person : people) { // those who waited can go
			if (person->stage == Person::WAITING) {
				person->seconds = 0;
			}
		}
	}
	update_gates(attackers);
	advance_walls(attackers);
}
