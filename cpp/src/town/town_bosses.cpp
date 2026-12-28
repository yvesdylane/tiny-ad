// The five great ones: the areas that they rule, what wakes them, their skills, and what the town gets for beating one.
#include "town/town.h"
#include "models/fire.h"
#include "rules/rules.h"

#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/tween.hpp>

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const Vector3 SQUARE = Vector3(0, 0, -14); // in front of the town centre
const float NOTICE = 10; // how far outside an area people notice it
const double BREATH = 2.6, BURNS = 1.1; // seconds that a dragon breathes fire, and until it burns

Vector3 get_front(const Creature *creature, const Vector3 &goal) {
	const Vector3 way = goal - creature->get_position();
	return Vector3(way.x, 0, way.z).normalized();
}

} // namespace

// Areas

/// A wide open place far from the town, best at this part of the way to the edge of the round map.
Vector3 Town::find_area(float area, float part) const {
	const float reach = get_map_size() * (double)Rules::get("wild")["map_part"] - area * 0.4f;
	Vector3 best = Vector3(0, 0, reach);
	double least = 1e9;
	for (int i = 0; i < 400; i++) {
		const Vector3 spot = Vector3(reach * Math::sqrt(random->randf_range(0.2, 1)), 0, 0).rotated(UP, random->randf_range(0, Math::TAU));
		double wrong = MAX(area + 14 - get_distance_to_buildings(spot), 0.0f) * 2 + Math::abs(reach * part - spot.length()) * 0.1;
		for (int k = 0; k < 12; k++) {
			for (const float beyond : { 2.0f, 6.0f, 10.0f }) { // guards walk along the border
				wrong += territory.has(spot + Vector3(area + beyond, 0, 0).rotated(UP, k * Math::TAU / 12)) ? 6 : 0;
			}
		}
		for (const std::unique_ptr<CreatureGroup> &other : groups) {
			const CreatureKind &one = CreatureKind::find(other->kind);
			const float room = area + 4 + (one.is_boss() ? one.area : other->stage > 0 ? get_town_size(3) : one.roam);
			wrong += MAX(room - other->home.distance_to(spot), 0.0f) * (one.is_boss() || other->stage > 0 ? 3 : 1);
		}
		for (const std::unique_ptr<Source> &source : sources) {
			if (!source->creature && !source->is_gone()) {
				const float away = source->node->get_position().distance_to(spot);
				wrong += away < 9 ? 5 : away < area && source->kind.ends_with("deposit") ? 8 : 0; // the town needs those that are there from the start
			}
		}
		if (wrong >= least) {
			continue;
		}
		const std::vector<Vector3> way = paths.find(SQUARE, spot);
		if (!way.empty() && way.back().distance_to(spot) < 5) {
			least = wrong;
			best = spot;
		}
	}
	return best;
}

/// The valuables that a boss guards. They stay when it is dead.
void Town::fill_area(CreatureGroup *group) {
	const CreatureKind &kind = CreatureKind::find(group->kind);
	const Dictionary nature = kind.brings.get("nature", Dictionary());
	const Array kinds = nature.keys(), ring = kind.brings.get("ring", Array::make(8, 16));
	int all = 0, number = 0;
	for (int i = 0; i < kinds.size(); i++) {
		all += (int)Array(nature[kinds[i]])[0];
	}
	const float first = random->randf_range(0, Math::TAU);
	for (int i = 0; i < kinds.size(); i++) {
		const Array wanted = nature[kinds[i]]; // how many, and how much is in each
		for (int k = 0; k < (int)wanted[0]; k++, number++) {
			Vector3 spot;
			for (int tries = 0; tries < 20; tries++) {
				spot = group->home + Vector3(random->randf_range(ring[0], ring[1]), 0, 0).rotated(UP, first + (number + random->randf_range(-0.3, 0.3)) * Math::TAU / all);
				if (is_on_map(spot, Rules::get("wild")["map_part"]) && is_free("flag", spot, 0)) {
					break;
				}
			}
			Source *source = add_nature(kinds[i], 1 + random->randi() % 3, keep_on_map(spot, Rules::get("wild")["map_part"]), random->randf_range(0, Math::TAU));
			source->amount = source->full = wanted[1];
		}
	}
	const String book = kind.brings.get("book", "");
	if (!book.is_empty() && !all_known) {
		add_book(book, paths.get_open_place(group->home + Vector3(0, 0, 6).rotated(UP, first)));
	}
	paths_changed = map_changed = true;
}

Creature *Town::find_ruler(const Vector3 &place, float beyond) const {
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->is_alive() && creature->kind->is_boss() && creature->group->home.distance_to(place) < creature->kind->area + beyond) {
			return creature.get();
		}
	}
	return nullptr;
}

/// How much better fields grow on land that a boss left.
double Town::get_blessing(const Vector3 &place) const {
	double best = 0;
	for (const std::unique_ptr<CreatureGroup> &group : groups) {
		const CreatureKind &kind = CreatureKind::find(group->kind);
		if (kind.brings.has("farming") && group->home.distance_to(place) < kind.area && count_alive(group.get()) == 0) {
			best = MAX(best, (double)kind.brings["farming"]);
		}
	}
	return best;
}

/// Warns those who come near, and wakes one that sleeps when people do in its area what it does not like.
void Town::look_around(Creature *creature) {
	const CreatureKind &kind = *creature->kind;
	CreatureGroup *group = creature->group;
	bool works = false;
	for (const std::unique_ptr<Person> &person : people) {
		const float away = person->get_position().distance_to(group->home);
		if (!group->noticed && away < kind.area + NOTICE && person->can_be_hurt()) {
			group->noticed = true;
			tell(kind.brings.get("notice", ""));
		}
		works = works || (away < kind.area && person->stage == Person::WORKING && person->task == String(kind.wakes.get("task", "-")));
	}
	const int cut = kind.wakes.get("cut", 0);
	if (cut > 0 && group->cut >= (int)kind.wakes["warns_at"]) {
		tell(kind.wakes["warning"], "wakes " + kind.id);
	}
	if (works || (cut > 0 && group->cut >= cut)) {
		group->cut = 0;
		if (Fighter *enemy = find_victim(creature)) {
			enrage(creature, enemy);
			act(creature, "warn", 1.6);
			tell(kind.wakes["tells"]);
		}
	}
}

/// It never comes back, and what it guarded belongs to the town.
void Town::beat(Creature *creature) {
	const CreatureKind &kind = *creature->kind;
	CreatureGroup *group = creature->group;
	fame += creature->slain ? 0.0 : (double)kind.brings.get("fame", 0);
	const Dictionary gold = kind.brings.get("stock", Dictionary()), things = kind.brings.get("items", Dictionary());
	const Array resources = gold.keys(), kinds = things.keys();
	for (int i = 0; i < resources.size(); i++) { // a treasure does not need room in the store
		stock[resources[i]] = (int)stock[resources[i]] + (int)gold[resources[i]];
	}
	for (int i = 0; i < kinds.size(); i++) {
		add_item({ kinds[i], things[kinds[i]] });
	}
	if (group->treasure) {
		group->treasure->queue_free();
		group->treasure = nullptr;
	}
	for (Blaze &blaze : blazes) {
		blaze.seconds = 0;
	}
	tell(kind.brings.get("tells", kind.name + String(" is dead")));
	update_morale();
	changed = map_changed = true;
}

// Buildings

/// Someone hurt a dragon and got away. It comes for the town once.
void Town::plan_revenge(Creature *creature) {
	CreatureGroup *group = creature->group;
	if (creature->kind->revenge > 0 && group->revenge == 0 && creature->get_health_share() < 0.97) {
		group->revenge = day + creature->kind->revenge;
	}
}

void Town::begin_revenge() {
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *creature = one.get();
		CreatureGroup *group = creature->group;
		if (group->revenge <= 0 || day < group->revenge || !creature->is_alive() || creature->stage == Creature::FIGHTING || creature->stage == Creature::SCOUTING) {
			continue;
		}
		if (!group->found) { // it has to find the town of those who hurt it
			if (day >= group->next_scout) {
				group->next_scout = day + 1;
				send_scout(creature);
			}
			continue;
		}
		const Place *goal = nullptr;
		float least = 1e9;
		for (const std::unique_ptr<Place> &place : places) {
			const float away = place->node->get_position().distance_to(creature->get_position());
			if (get_health(place.get()) > 0 && !place->node->is_line() && away < least) {
				least = away;
				goal = place.get();
			}
		}
		if (!goal) {
			continue;
		}
		group->revenge = -1;
		group->raids = true;
		group->raided = goal->node->get_position();
		creature->calm = creature->seconds = creature->acts = 0;
		creature->way = { creature->get_position().move_toward(group->raided, least - 12) };
		creature->corner = 0;
		creature->stage = Creature::RAIDING;
		alarm = group->raided;
		alarm_left = 10;
		tell(vformat("The %s comes to burn your town!", creature->kind->name.to_lower()));
	}
}

/// On its way to the town, or burning one building after the other.
void Town::burn_town(Creature *creature, double delta) {
	if (creature->corner < creature->way.size()) {
		follow_way(creature, get_speed(creature) * delta, delta * 5);
		return;
	}
	creature->seconds += delta;
	Place *target = find_target(creature, creature->kind->area);
	if (!target || creature->seconds > (double)creature->kind->brings["burns_seconds"]) {
		go_home(creature);
		return;
	}
	const Vector3 here = creature->get_position(), goal = target->node->get_position();
	face(creature, goal, delta);
	if (creature->acts > 0) {
		const double before = creature->acts;
		creature->acts -= delta;
		if (before > BREATH - BURNS && creature->acts <= BREATH - BURNS) {
			show_breath(creature, goal);
			for (Person *person : find_people(goal, 5)) {
				Hit hit;
				hit.points = person->get_stat(Fighter::HEALTH) * 0.15;
				hit.plain = true;
				hurt(person, hit, creature);
			}
			damage(target, creature->kind->brings["burns"]);
		}
	} else if (get_nearest_wall(target, here).distance_to(here) > 13) {
		creature->node->set_animation("walk");
		creature->node->set_position(here.move_toward(goal, get_speed(creature) * 0.6 * delta));
	} else {
		act(creature, "breath", BREATH);
	}
}

/// The nearest building that it could break.
Place *Town::find_target(const Creature *creature, float reach) const {
	const Vector3 here = creature->get_position(), ground = creature->group->get_ground();
	Place *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Place> &place : places) {
		const float away = get_nearest_wall(place.get(), here).distance_to(here);
		if (away < least && get_health(place.get()) > 0 && place->node->get_position().distance_to(ground) < reach) {
			least = away;
			best = place.get();
		}
	}
	return best;
}

/// Goes to a building and hits it until it falls, or until someone is near enough to hit.
void Town::break_down(Creature *creature, double delta) {
	const CreatureKind &kind = *creature->kind;
	const Vector3 here = creature->get_position();
	const std::vector<Person *> near = find_people(here, kind.reach + 2);
	if (creature->target->gone || (creature->blow <= 0 && !near.empty())) {
		creature->target = nullptr;
		creature->enemy = near.empty() ? nullptr : near[0];
		creature->stuck = 0;
		return;
	}
	creature->quiet = 0;
	const Vector3 wall = get_nearest_wall(creature->target, here);
	face(creature, wall.distance_to(here) > 0.1 ? wall : creature->target->node->get_position(), delta);
	const bool machine = is_machine(creature->target);
	if (machine && here.distance_to(creature->group->get_ground()) > get_chase(creature) * 1.6) { // it rolled away
		go_home(creature);
		return;
	}
	if (creature->blow <= 0 && here.distance_to(wall) > kind.reach) {
		const double speed = get_speed(creature);
		if (machine && here.distance_to(wall) > 6) { // out of their gate first
			if ((creature->look_again -= delta) <= 0) {
				creature->look_again = 0.8;
				creature->way = paths.find(here, wall);
				creature->corner = 0;
			}
			creature->node->set_animation("run", creature->node->get_pace_for("run", speed, kind.steps[1]));
			follow_way(creature, speed * delta, delta * 9);
			return;
		}
		creature->node->set_animation("run", creature->node->get_pace_for("run", speed, kind.steps[1]));
		creature->node->set_position(here.move_toward(wall, speed * delta));
		return;
	}
	switch (swing(creature, delta, kind.blow, 0.5)) {
		case BEGINS:
			creature->node->begin_animation("attack", kind.blow);
			break;
		case LANDS:
			damage(creature->target, creature->get_stat(Fighter::STRENGTH) / 10 * kind.blow * (machine ? MAX(kind.breaks, 0.5) : kind.breaks));
			break;
		case NOTHING:
			break;
	}
}

// Skills

/// Those near a place, the nearest first.
std::vector<Person *> Town::find_people(const Vector3 &place, float reach) const {
	std::vector<Person *> found;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->can_be_hurt() && person->get_position().distance_to(place) < reach) {
			found.push_back(person.get());
		}
	}
	std::sort(found.begin(), found.end(), [&](const Person *a, const Person *b) { return a->get_position().distance_squared_to(place) < b->get_position().distance_squared_to(place); });
	return found;
}

/// Begins a skill that works after a part of its movement.
void Town::cast(Creature *creature, const Ability *ability) {
	act(creature, String(ability->rules["animation"]).utf8().get_data(), ability->rules["lasts"]);
	creature->casts = ability;
	creature->casts_in = ability->rules["works"];
	if (ability->rules.has("tells")) {
		tell(ability->name + String("! ") + (String)ability->rules["tells"], ability->id);
	}
}

void Town::finish_cast(Creature *creature) {
	const Ability *ability = creature->casts;
	creature->casts = nullptr;
	if (!creature->enemy) {
		return;
	}
	const Vector3 here = creature->get_position(), goal = creature->enemy->get_position();
	if (ability->skill == "hold") {
		std::vector<Fighter *> found = find_foes(here, ability->rules["reach"], creature);
		found.resize(MIN(found.size(), (size_t)(int)ability->rules["count"]));
		for (Fighter *foe : found) {
			give_effect(foe, ability);
		}
	} else if (ability->skill == "grow") {
		grow_trees(creature, ability);
	} else if (ability->skill == "hurl") {
		throw_rock(creature, ability);
	} else if (ability->skill == "breathe") {
		show_breath(creature, goal);
		std::vector<Fighter *> found = find_foes(goal, ability->rules["wide"], creature);
		found.resize(MIN(found.size(), (size_t)(int)ability->rules["count"]));
		for (Fighter *foe : found) {
			Hit hit;
			hit.points = (double)ability->rules["points"] + (double)ability->rules["share"] * foe->get_stat(Fighter::HEALTH);
			hit.plain = true;
			hurt(foe, hit, creature);
		}
		burn_buildings(goal, ability->rules["wide"], ability->rules["buildings"]);
	} else if (ability->skill == "flames") {
		show_breath(creature, goal);
		Blaze blaze;
		blaze.ability = ability;
		blaze.by = creature;
		blaze.place = Vector3(goal.x, 0, goal.z);
		blaze.seconds = ability->seconds;
		blaze.node = memnew(Node3D);
		const float wide = ability->rules["wide"];
		for (int i = 0; i < 9; i++) { // one in the middle, the others around it
			const Vector3 spot = i == 0 ? Vector3() : Vector3(wide * (i % 2 ? 0.78 : 0.45), 0, 0).rotated(UP, i * Math::TAU / 8);
			blaze.node->add_child(fire::make(Transform3D(Basis().scaled(Vector3(1, 1, 1) * random->randf_range(1.8, 2.8)), spot)));
		}
		world->add_child(blaze.node);
		blaze.node->set_position(blaze.place);
		blazes.push_back(blaze);
	}
}

void Town::show_breath(Creature *creature, const Vector3 &goal) {
	Flash flash;
	flash.node = fire::make_breath(creature->node->get_head() + get_front(creature, goal) * 2, goal + UP);
	flash.seconds = 2.2;
	world->add_child(flash.node);
	flashes.push_back(flash);
}

void Town::burn_buildings(const Vector3 &around, float reach, double points) {
	std::vector<Place *> found;
	for (const std::unique_ptr<Place> &place : places) {
		if (get_nearest_wall(place.get(), around).distance_to(around) < reach) {
			found.push_back(place.get());
		}
	}
	for (Place *place : found) { // some of them fall
		damage(place, points);
	}
}

/// Real trees between it and those who fight it. They stay, and can be cut like any other.
void Town::grow_trees(Creature *creature, const Ability *ability) {
	const Vector3 here = creature->get_position(), front = get_front(creature, creature->enemy->get_position());
	const int count = ability->rules["count"];
	const float away = ability->rules["away"];
	for (int i = 0; i < count; i++) {
		const Vector3 spot = here + front.rotated(UP, (i - (count - 1) / 2.0f) * 0.34 + random->randf_range(-0.05, 0.05)) * (away + random->randf_range(-0.5, 0.5));
		if (!is_free("flag", spot, 0)) {
			continue;
		}
		Source *source = add_nature(random->randf() < 0.6 ? "oak" : "pine", 1 + random->randi() % 3, spot, random->randf_range(0, Math::TAU));
		Node3D *body = source->plant->get_child_count() > 0 ? Object::cast_to<Node3D>(source->plant->get_child(0)) : nullptr;
		if (body && is_inside_tree()) { // comes out of the ground
			const Vector3 scale = body->get_scale();
			body->set_scale(scale * 0.05);
			body->create_tween()->tween_property(body, NodePath("scale"), scale, 0.7)->set_trans(Tween::TRANS_BACK)->set_ease(Tween::EASE_OUT);
		}
	}
	for (Fighter *foe : find_foes(here, away + 3, creature)) { // pushed back behind them
		const Vector3 way = foe->get_position() - here;
		if (way.normalized().dot(front) > 0.2) {
			foe->thrown = way.normalized() * (away + 4 - way.length()) * 4;
		}
	}
	paths_changed = map_changed = true;
}

void Town::throw_rock(Creature *creature, const Ability *ability) {
	Hit hit;
	hit.plain = true; // the same for everyone who survives it, whatever else the giant does to its strength
	const bool deadly = creature->enemy->get_stat(Fighter::DEFENCE) < (double)ability->rules["deadly_under"];
	hit.points = deadly ? 1e6 : creature->kind->stats[Fighter::STRENGTH] / 10 * creature->kind->blow * (double)ability->rules["times"];
	shoot(creature->get_position() + UP * creature->node->get_height() * 0.95, creature->enemy, hit, creature);
	Arrow &rock = arrows.back();
	rock.node->queue_free();
	rock.node = memnew(Node3D);
	NatureObject *model = memnew(NatureObject);
	rock.ore = random->randf() < 0.6 ? "stone_deposit" : "iron_deposit";
	model->set_kind(rock.ore);
	model->set_scale(Vector3(1, 1, 1) * 0.6);
	rock.node->add_child(model);
	world->add_child(rock.node);
	rock.node->set_position(rock.from);
	rock.seconds *= 1.7; // heavier than an arrow
	rock.ability = ability;
}

/// It hits someone, and stays there as ore that can be mined.
void Town::land_rock(const Arrow &rock) {
	const Vector3 place = rock.target->get_position();
	hurt(rock.target, rock.hit, rock.archer);
	for (int i = 0; i < 16; i++) {
		const Vector3 spot = place + Vector3(i * 0.4, 0, 0).rotated(UP, i * 2.4);
		if (is_free("flag", spot, 0)) {
			Source *source = add_nature(rock.ore, 1 + random->randi() % 3, Vector3(spot.x, 0, spot.z), random->randf_range(0, Math::TAU));
			source->amount = source->full = rock.ability->rules["amount"];
			paths_changed = map_changed = true;
			return;
		}
	}
}

void Town::regenerate(Creature *creature, double delta) {
	const double full = creature->get_stat(Fighter::HEALTH);
	if (creature->health >= full) {
		return;
	}
	for (size_t i = 0; i < creature->waits.size(); i++) {
		const Ability *ability = creature->kind->abilities[i];
		if (ability->when != Ability::HURT || creature->get_health_share() <= ability->value) {
			creature->health += ability->heals * full * delta;
		}
		if (ability->pulse > 0 && creature->waits[i] <= 0) {
			creature->health += ability->pulse * full;
			creature->waits[i] = ability->again;
		}
	}
	creature->health = MIN(creature->health, full);
}

/// Ground that burns, and what is only seen for a moment.
void Town::advance_blazes(double delta) {
	for (size_t i = blazes.size(); i > 0; i--) {
		Blaze &blaze = blazes[i - 1];
		if ((blaze.seconds -= delta) <= 0) {
			blaze.node->queue_free();
			blazes.erase(blazes.begin() + i - 1);
			continue;
		}
		if ((blaze.next -= delta) > 0) {
			continue;
		}
		blaze.next += 1;
		const Blaze now = blaze; // one who dies there can end the fight
		for (Fighter *foe : find_foes(now.place, now.ability->rules["wide"], now.by)) {
			Hit hit;
			hit.points = foe->get_stat(Fighter::HEALTH) * (double)now.ability->rules["share"];
			hit.plain = true;
			hurt(foe, hit, now.by);
		}
		burn_buildings(now.place, now.ability->rules["wide"], now.ability->rules["buildings"]);
	}
	for (size_t i = flashes.size(); i > 0; i--) {
		if ((flashes[i - 1].seconds -= delta) <= 0) {
			flashes[i - 1].node->queue_free();
			flashes.erase(flashes.begin() + i - 1);
		}
	}
}

/// Those whom something pushed away slide until they stop.
void Town::advance_thrown(double delta) {
	const auto slide = [&](Fighter *who) {
		if (who->thrown.length_squared() < 1) {
			who->thrown = Vector3();
			return;
		}
		const Vector3 next = who->get_position() + who->thrown * delta;
		if (paths.get_open_place(next) == next) {
			who->get_body()->set_position(next);
		} else {
			who->thrown = Vector3();
		}
		who->thrown *= Math::exp(-4 * delta);
	};
	for (const std::unique_ptr<Person> &person : people) {
		slide(person.get());
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		slide(creature.get());
	}
}
