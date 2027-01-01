// The towns of goblins, orcs, centaurs and lizardfolk: how they are laid out, grow, raid, defend themselves and fall.
#include "town/town.h"
#include "models/fire.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);

Dictionary get_rules() {
	return Rules::get("monster_towns");
}

Dictionary get_stage(int stage) {
	return Array(get_rules()["stages"])[stage - 1];
}

/// What is special about the towns of one people.
Dictionary get_people(const CreatureGroup *group) {
	return Dictionary(get_rules()["peoples"])[group->kind];
}

/// One building of a plan. `place` is seen from the middle of the town, whose gate is towards +z.
struct Plot {
	String what;
	Vector3 place;
	float turn = 0;
};

/// Every stage keeps the homes of the one before, so a town grows around itself.
std::vector<Plot> get_plan(int stage) {
	const Dictionary rules = get_stage(stage);
	std::vector<Plot> plan;
	const Array rings = rules["rings"];
	for (int i = 0; i < rings.size(); i++) {
		const Dictionary ring = rings[i];
		const Array homes = ring["homes"];
		for (int k = 0; k < homes.size(); k++) { // with their doors to the middle
			const float angle = Math::deg_to_rad((double)homes[k]);
			const Array stores = ring.get("stores", Array());
			const String what = ring.has("hall") ? "hall" : stores.has(homes[k]) ? "store" : "home";
			plan.push_back({ what, Vector3(0, 0, ring["far"]).rotated(UP, angle), angle + (float)Math::PI });
		}
	}
	const int sides = rules.get("walls", 0);
	const Array gates = rules.get("gates", Array());
	const float side = get_rules()["wall_length"];
	const float far = sides == 0 ? 0 : side / 2 / Math::tan(Math::PI / sides);
	for (int i = 0; i < sides; i++) {
		const float angle = i * Math::TAU / sides;
		plan.push_back({ gates.has(i) ? "gate" : "wall", Vector3(0, 0, far).rotated(UP, angle), angle + (float)Math::PI / 2 });
	}
	const Array towers = rules.get("towers", Array());
	for (int i = 0; i < towers.size(); i++) {
		const float angle = Math::deg_to_rad((double)towers[i]);
		plan.push_back({ "tower", Vector3(0, 0, far - 4.5).rotated(UP, angle), angle });
	}
	return plan;
}

} // namespace

float Town::get_town_size(int stage) const {
	return stage <= 0 ? 0.0f : (float)(double)get_stage(stage)["size"];
}

/// Puts the buildings there that the stage has, and that were not there yet.
void Town::build_monster_town(CreatureGroup *group) {
	for (std::unique_ptr<Dwelling> &old : dwellings) { // walls of an earlier stage
		if (old->group == group) {
			old->health = 0;
			old->node->set_visible(false);
			rubble.push_back(std::move(old));
		}
	}
	dwellings.erase(std::remove(dwellings.begin(), dwellings.end(), nullptr), dwellings.end());
	const Dictionary health = get_rules()["health"], girth = get_rules()["girth"];
	const std::vector<Plot> plan = get_plan(group->stage);
	for (size_t i = 0; i < plan.size(); i++) {
		dwellings.push_back(std::make_unique<Dwelling>());
		Dwelling *dwelling = dwellings.back().get();
		dwelling->group = group;
		dwelling->what = plan[i].what;
		dwelling->number = i;
		dwelling->full = dwelling->health = health[plan[i].what];
		dwelling->defence = get_rules()["defence"];
		dwelling->girth = girth[plan[i].what];
		dwelling->node = CreatureModel::make_thing(group->kind + String("_") + plan[i].what);
		dwelling->node->set_position(group->home + plan[i].place.rotated(UP, group->turn));
		dwelling->node->set_rotation(Vector3(0, plan[i].turn + group->turn, 0));
		dwelling->node->set_name(group->kind + String("_") + plan[i].what);
		world->add_child(dwelling->node, true);
	}
	for (const std::unique_ptr<Source> &source : sources) { // they cut what stands in their way
		const Vector3 place = source->node->get_position();
		if (!source->creature && !source->is_gone() && std::any_of(dwellings.begin(), dwellings.end(), [&](const std::unique_ptr<Dwelling> &one) { return one->group == group && one->get_position().distance_to(place) < one->girth + 5; })) {
			source->amount = source->days_to_grow = 0;
			show_source(source.get());
		}
	}
	change_land(true);
}

/// The peoples that a start has around it, each in its own town.
void Town::add_monster_towns() {
	const Dictionary wanted = start.get("towns", Dictionary());
	const Array kinds = wanted.keys();
	for (int i = 0; i < kinds.size(); i++) {
		if (std::any_of(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &group) { return group->kind == String(kinds[i]) && group->stage != 0; })) {
			continue; // also when it fell
		}
		const Array stages = wanted[kinds[i]].get_type() == Variant::ARRAY ? (Array)wanted[kinds[i]] : Array::make(wanted[kinds[i]]);
		for (int k = 0; k < stages.size(); k++) { // a second one of the same size lies across the map, so that it is the same for both sides
			found_monster_town(kinds[i], stages[k], get_rival() && k % 2 && stages[k] == stages[k - 1], get_rival() && stages.size() == 1);
		}
	}
}

void Town::found_monster_town(const String &people, int stage, bool across, bool between) {
	if (paths_changed) {
		find_paths();
	}
	const CreatureKind &kind = CreatureKind::find(people);
	const Vector3 home = across ? -groups.back()->home : between ? Vector3() : find_area(get_town_size(3), is_round() ? random->randf_range(0.65, 1) : 1);
	groups.push_back(std::make_unique<CreatureGroup>());
	CreatureGroup *group = groups.back().get();
	group->kind = kind.id;
	group->home = home;
	group->stage = stage;
	group->town = find_nearest_town(home);
	group->turn = random->randf_range(0, Math::TAU); // they don't know where the player's town is
	show_lair(group);
	build_monster_town(group);
	find_paths();
	const int count = get_stage(group->stage)["people"];
	for (int number = 0; number < count; number++) {
		Creature *creature = add_creature(group, 1 + number % CreatureModel::count_coats(kind.id), false);
		creature->node->set_position(paths.get_open_place(home + Vector3(get_town_size(group->stage) * 0.8 * Math::sqrt(random->randf()), 0, 0).rotated(UP, random->randf_range(0, Math::TAU))));
		creature->node->set_rotation(Vector3(0, random->randf_range(0, Math::TAU), 0));
	}
	group->grows = get_people(group)["grows"];
	crown(group);
}

CreatureGroup *Town::find_monster_town(const Vector3 &place, float beyond) const {
	for (const std::unique_ptr<CreatureGroup> &group : groups) {
		if (group->stage > 0 && group->home.distance_to(place) < get_town_size(3) + beyond) {
			return group.get();
		}
	}
	return nullptr;
}

/// Nobody follows monsters into their own town, or goes on fighting there, unless the player tells them.
bool Town::is_at_home(const Creature *creature) const {
	const CreatureGroup *group = !creature ? nullptr : creature->group->base ? creature->group->base : creature->group;
	return group && group->stage > 0 && creature->get_position().distance_to(group->home) < (creature->group->base ? get_town_size(group->stage) + 10 : get_chase(creature) * 1.2f);
}

String Town::get_town_name(const CreatureGroup *group) {
	return CreatureKind::find(group->kind).name + String(" ") + (String)get_stage(MAX(group->stage, 1))["name"];
}

// Growing

Creature *Town::find_chief(const CreatureGroup *group) const {
	const auto here = std::find_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->chief && creature->is_alive() && creature->group == group; });
	return here == creatures.end() ? nullptr : here->get();
}

/// A stronghold has a chief, who is larger and stronger than the others.
void Town::crown(CreatureGroup *group) {
	if (group->stage < 3 || group->is_friend()) {
		return;
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->group == group && creature->is_alive()) {
			creature->chief = true;
			creature->health = creature->get_stat(Fighter::HEALTH);
			creature->node->set_scale(Vector3(1, 1, 1) * 1.3);
			return;
		}
	}
}

/// Whether nothing of the player stands where its next stage would be.
bool Town::has_room_to_grow(const CreatureGroup *group) const {
	const float size = get_town_size(group->stage + 1) + 4;
	const std::vector<Place *> all = get_all_places();
	return std::none_of(all.begin(), all.end(), [&](const Place *place) { return get_nearest_wall(place, group->home).distance_to(group->home) < size; });
}

/// Another one joins the town: one who fell long ago makes place for it, or a new one is made.
void Town::bear(CreatureGroup *group) {
	Creature *child = nullptr;
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->group == group && !creature->is_alive() && creature->source->amount <= 0) {
			child = creature.get();
			child->source->amount = 1;
			child->source->days_to_grow = 0;
			child->chief = false;
			child->node->set_scale(Vector3(1, 1, 1));
			child->node->set_visible(true);
			child->breath = child->kind->breath;
			break;
		}
	}
	child = child ? child : add_creature(group, random->randi_range(1, CreatureModel::count_coats(group->kind)), false);
	child->health = child->get_stat(Fighter::HEALTH);
	child->node->set_position(paths.get_open_place(group->home + Vector3(get_town_size(group->stage) * 0.5 * Math::sqrt(random->randf()), 0, 0).rotated(UP, random->randf_range(0, Math::TAU))));
	graze(child);
}

/// What a day brings to them.
void Town::grow_monster_towns() {
	const Dictionary rules = get_rules();
	for (size_t i = 0; i < groups.size(); i++) {
		CreatureGroup *group = groups[i].get();
		if (group->stage <= 0 || group->town != this) {
			continue;
		}
		const Dictionary people = get_people(group);
		for (const std::unique_ptr<Dwelling> &dwelling : dwellings) {
			if (dwelling->group == group && dwelling->health > 0) {
				dwelling->health = MIN(dwelling->health + dwelling->full * (double)rules["repairs"], dwelling->full);
			}
		}
		const int count = count_alive(group);
		if (group->is_friend()) {
			const Dictionary friends = rules["friends"];
			group->loyalty = MIN(group->loyalty + (double)friends[morale >= (double)friends["morale"] ? "up" : "down"], 100.0);
			if (group->loyalty <= 0) {
				group->loyalty = 0;
				tell("The " + get_town_name(group).to_lower() + " rises against you. The people there were unhappy for too long");
				while (count_alive(group) < (int)get_stage(group->stage)["people"] / 2) { // others of their kind join them
					bear(group);
				}
				continue;
			}
			stock["food"] = MAX((int)stock["food"], MIN((int)stock["food"] + (int)Math::round(count * (double)friends["food"]), get_space("food")));
		}
		const int homes = std::count_if(dwellings.begin(), dwellings.end(), [&](const std::unique_ptr<Dwelling> &one) { return one->group == group && one->health > 0 && one->what == "home"; });
		if (--group->grows <= 0) {
			group->grows = people["grows"];
			if (count < MIN(homes * (int)rules["in_home"], (int)rules["most"])) {
				bear(group);
			}
		}
		const Array stages = rules["stages"];
		if (group->stage < stages.size() && count >= (int)get_stage(group->stage + 1)["from"] && has_room_to_grow(group)) {
			group->stage++;
			build_monster_town(group);
			crown(group);
			if (group->noticed) {
				tell("The " + get_stage(group->stage - 1)["name"].operator String() + " of the " + (String)people["plural"] + " has become a " + (String)get_stage(group->stage)["name"]);
			}
		}
		if (people.has("angry_at") && !group->is_friend()) { // what stands near them
			const int near = std::count_if(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return place->built && !place->node->is_line() && place->node->get_position().distance_to(group->home) < get_town_size(group->stage) + (double)people["near"]; });
			group->anger = near == 0 ? MAX(group->anger - 1, 0) : group->anger + near;
			if (near > 0) {
				group->found = true;
				tell("Your buildings near the marsh make the " + (String)people["plural"] + " angry", "angry " + group->kind);
			}
		}
		if (!people.has("raid") || group->is_friend()) {
			continue;
		}
		const Dictionary raid = people["raid"];
		if (group->next_raid == 0) {
			group->next_raid = MAX(day, (int)raid["from"]) + random->randi_range(0, raid["every"]);
		}
		const bool angry = !people.has("angry_at") || group->anger >= (int)people["angry_at"];
		const bool worth = raid["wants"] != Variant("food") || (int)stock["food"] >= (int)raid["if"];
		if (group->found && day >= group->next_raid && angry && worth) {
			group->next_raid = day + (int)raid["every"] + random->randi_range(0, 2);
			group->anger = 0;
			send_raid(group);
		}
	}
}

// Raids

/// Some of a town come to the player's. They are a group of their own until they are back.
void Town::send_raid(CreatureGroup *group) {
	const Dictionary people = get_people(group), raid = people["raid"];
	const Place *goal = nullptr;
	if (raid["wants"] == Variant("food")) {
		goal = find_store(group->home, "food");
	} else {
		float least = 1e9;
		for (const std::unique_ptr<Place> &place : places) {
			const float away = place->node->get_position().distance_to(group->home);
			if (get_health(place.get()) > 0 && !place->node->is_line() && away < least) {
				least = away;
				goal = place.get();
			}
		}
	}
	if (!goal) {
		return;
	}
	groups.push_back(std::make_unique<CreatureGroup>());
	CreatureGroup *party = groups.back().get();
	party->kind = group->kind;
	party->home = group->home;
	party->base = group;
	party->town = this;
	party->raids = true;
	party->raided = get_door(goal);
	int left = MIN((int)Array(raid["sizes"])[group->stage - 1], count_alive(group) / 2);
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *creature = one.get();
		if (left == 0) {
			break;
		}
		if (creature->group != group || creature->chief || (creature->stage != Creature::GRAZING && creature->stage != Creature::WALKING)) {
			continue;
		}
		creature->group = party;
		party->size++;
		creature->calm = creature->seconds = 0;
		const Vector3 beside = Vector3(random->randf_range(-5, 5), 0, random->randf_range(-5, 5));
		go(creature, paths.find(creature->get_position(), paths.get_open_place(party->raided + beside)), false);
		creature->stage = Creature::RAIDING;
		left--;
	}
	begin_invasion(party);
	tell(Person::begin_sentence((String)people["plural"]) + (raid["wants"] == Variant("food") ? " are coming for your food" : " are coming to attack your town"));
}

/// Someone of a raid is there.
void Town::plunder(Creature *creature, double delta) {
	const Dictionary people = get_people(creature->group), raid = people["raid"];
	const Vector3 here = creature->get_position(), goal = creature->group->raided;
	if (raid["wants"] != Variant("food")) { // whoever and whatever is near
		enrage(creature, find_victim(creature));
		return;
	}
	face(creature, goal, delta);
	if (here.distance_to(goal) > 14) {
		if (Invasion *invasion = find_invasion(creature)) {
			invasion->kept_out = true;
		}
		tell("The " + (String)people["plural"] + " can't get in, and go home", "kept out " + creature->group->kind);
		go_home(creature);
		return;
	}
	creature->node->set_animation("graze");
	if ((creature->seconds += delta) < (double)raid["seconds"]) {
		return;
	}
	const int part = MIN((int)raid["takes"], (int)stock["food"]);
	if (part > 0) {
		stock["food"] = (int)stock["food"] - part;
		creature->loot = "food";
		creature->loot_amount = part;
		show_loot(creature);
		changed = true;
		tell("The " + (String)people["plural"] + " steal your food. Kill them before they are home", "steals " + creature->group->kind);
	}
	go_home(creature);
}

/// Those who are left belong to their town again.
void Town::end_town_raid(CreatureGroup *party) {
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->group == party) {
			creature->group = party->base;
			if (creature->is_alive() && (creature->stage == Creature::FIGHTING || creature->stage == Creature::RAIDING)) {
				go_home(creature.get());
			}
		}
	}
	groups.erase(std::find_if(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &group) { return group.get() == party; }));
}

// Every moment

void Town::look_at_monster_towns() {
	const Dictionary rules = get_rules();
	for (size_t i = groups.size(); i > 0; i--) {
		CreatureGroup *group = groups[i - 1].get();
		if (group->town != this) {
			continue;
		}
		if (group->base) {
			group->raid_seconds += (double)Rules::get("wild")["look_every"];
			const bool busy = std::any_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->group == group && (creature->stage == Creature::RAIDING || creature->stage == Creature::FIGHTING); });
			const bool satisfied = group->kills > 0 && group->kills >= group->size * (double)rules["raid_kills"];
			if (!busy || satisfied || group->raid_seconds > (double)rules["raid_seconds"]) {
				end_town_raid(group);
			}
			continue;
		}
		if (group->leaves) { // to the edge of the map, and beyond
			for (const std::unique_ptr<Creature> &creature : creatures) {
				if (creature->group == group && creature->is_alive() && (creature->stage == Creature::GRAZING || creature->corner >= creature->way.size())) {
					vanish(creature.get());
				}
			}
			continue;
		}
		if (group->stage <= 0) {
			continue;
		}
		const float size = get_town_size(group->stage);
		if (!group->noticed && std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->get_position().distance_to(group->home) < size + 30; })) {
			group->noticed = true;
			tell("Your people found " + Person::with_article(get_town_name(group).to_lower()) + ". " + (String)get_people(group)["about"]);
		}
		if (group->is_friend()) {
			continue;
		}
		const int away = std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->group->base == group && creature->is_alive(); });
		if (!find_chief(group) && count_alive(group) + away <= (int)get_stage(group->stage)["people"] * (double)rules["falls_at"]) {
			fall(group);
		}
	}
	send_friends();
}

/// Half of a town that joined the player's comes when that is attacked.
void Town::send_friends() {
	if (std::none_of(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &group) { return group->is_friend() && group->town == this; })) {
		return;
	}
	const std::vector<Fighter *> attackers = find_attackers();
	if (attackers.empty()) {
		return;
	}
	for (const std::unique_ptr<CreatureGroup> &group : groups) {
		if (!group->is_friend() || group->town != this) {
			continue;
		}
		int left = count_alive(group.get()) / 2 - std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &one) { return one->group == group.get() && one->stage == Creature::FIGHTING; });
		for (const std::unique_ptr<Creature> &creature : creatures) {
			if (left <= 0) {
				break;
			}
			if (creature->group == group.get() && (creature->stage == Creature::GRAZING || creature->stage == Creature::WALKING)) {
				creature->stage = Creature::FIGHTING;
				creature->enemy = attackers[random->randi() % attackers.size()];
				creature->way.clear();
				creature->corner = 0;
				creature->calm = creature->look_again = creature->stuck = creature->blow = creature->acts = creature->backs = creature->soars = 0;
				creature->landed = true;
				tell("Your friends from the " + get_town_name(group.get()).to_lower() + " come to help", "friends " + group->kind);
				left--;
			}
		}
	}
}

/// Their towers shoot at the people whom they would attack.
void Town::advance_monster_towers(double delta) {
	burn_dwellings(delta);
	const Dictionary shoots = get_rules()["shoots"];
	for (const std::unique_ptr<Dwelling> &tower : dwellings) {
		if (tower->group->town != this || tower->what != "tower" || tower->health <= 0 || tower->group->is_friend() || (tower->reload -= delta) > 0) {
			continue;
		}
		tower->reload = 0.5; // until it looks again
		const bool hostile = CreatureKind::find(tower->group->kind).mode == CreatureKind::ATTACK || std::any_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &one) { return one->group == tower->group && one->stage == Creature::FIGHTING; });
		const Vector3 here = tower->get_position();
		const std::vector<Person *> near = hostile ? find_people(here, shoots["reach"]) : std::vector<Person *>();
		if (near.empty()) {
			continue;
		}
		Hit hit;
		hit.points = shoots["hit"];
		hit.weapon = "bow";
		shoot(here + Vector3(0, shoots["height"], 0), near[0], hit, nullptr);
		tower->reload = (double)shoots["seconds"] * random->randf_range(0.9, 1.1);
	}
}

// Taking them

/// A sword does little to a wall. Whoever lives there comes out.
void Town::hurt(Dwelling *dwelling, const Hit &hit, Fighter *by) {
	const Dictionary hits = get_rules()["hits"];
	const double points = hit.points * 100 / (100 + dwelling->defence) * (double)hits.get(hit.weapon, hits["other"]);
	if (hit.weapon == "bow" && by && by->as_person() && has_fire_arrows()) {
		set_fire(dwelling);
	}
	if (by) {
		by->quiet = 0;
	}
	Place *machine = by && by->as_person() && by->as_person()->inside && is_machine(by->as_person()->place) ? by->as_person()->place : nullptr;
	if (by && (by->can_be_hurt() || machine) && !dwelling->group->is_friend()) {
		Creature *nearest = nullptr;
		float least = get_town_size(dwelling->group->stage) * 1.5;
		for (const std::unique_ptr<Creature> &creature : creatures) {
			const float away = creature->get_position().distance_to(dwelling->get_position());
			if (creature->group == dwelling->group && creature->is_alive() && creature->stage != Creature::FIGHTING && away < least) {
				least = away;
				nearest = creature.get();
			}
		}
		if (nearest && by->can_be_hurt()) {
			enrage(nearest, by);
		} else if (nearest && nearest->get_position().distance_to(machine->node->get_position()) < CreatureKind::find(dwelling->group->kind).area + get_town_size(dwelling->group->stage)) { // its crew is safe inside, so they break the machine
			nearest->stage = Creature::FIGHTING;
			nearest->enemy = nullptr;
			nearest->target = machine;
			nearest->way.clear();
			nearest->calm = nearest->look_again = nearest->stuck = nearest->blow = nearest->acts = nearest->backs = nearest->soars = 0;
			nearest->landed = true;
		}
	}
	lose_health(dwelling, points);
}

void Town::lose_health(Dwelling *dwelling, double points) {
	dwelling->health -= points;
	dwelling->quiet = 0;
	changed = true;
	if (dwelling->health <= 0) {
		take_down(dwelling);
		tell(vformat("A %s of the %s is destroyed", dwelling->what == "hall" ? String("great hall") : dwelling->what, get_people(dwelling->group)["plural"]));
	}
}

bool Town::has_fire_arrows() const {
	return all_known || known.has("fire");
}

/// It loses health for some seconds. Another fire arrow only makes it burn longer.
void Town::set_fire(Dwelling *dwelling) {
	dwelling->burning = Dictionary(get_rules()["fire_arrows"])["seconds"];
	if (!dwelling->flame) {
		const AABB box = Object::cast_to<MeshInstance3D>(dwelling->node)->get_aabb();
		dwelling->flame = fire::make(Transform3D(Basis().scaled(Vector3(1, 1, 1) * 2.4), box.get_center() + Vector3(0, box.size.y * 0.1, 0)));
		dwelling->node->add_child(dwelling->flame);
	}
}

void Town::burn_dwellings(double delta) {
	const double points = Dictionary(get_rules()["fire_arrows"])["points"];
	for (const std::unique_ptr<Dwelling> &dwelling : dwellings) {
		if (dwelling->group->town != this || dwelling->burning <= 0) {
			continue;
		}
		dwelling->burning -= delta;
		if (dwelling->health > 0 && !dwelling->group->is_friend()) {
			lose_health(dwelling.get(), points * delta);
		}
		if (dwelling->burning <= 0) {
			dwelling->flame->queue_free();
			dwelling->flame = nullptr;
		}
	}
}

Dwelling *Town::find_dwelling(const Vector3 &near, float reach, const CreatureGroup *group) const {
	Dwelling *best = nullptr;
	float least = reach;
	for (const std::unique_ptr<Dwelling> &dwelling : dwellings) {
		if (dwelling->health <= 0 || dwelling->group->is_friend() || (group ? dwelling->group != group : CreatureKind::find(dwelling->group->kind).mode != CreatureKind::ATTACK)) {
			continue;
		}
		const float away = dwelling->get_position().distance_to(near) - dwelling->girth;
		if (away < least) {
			least = away;
			best = dwelling.get();
		}
	}
	return best;
}

/// It burns for a while where it stood.
void Town::take_down(Dwelling *dwelling) {
	dwelling->health = 0;
	dwelling->node->set_visible(false);
	change_land(true);
	if (dwelling->what != "wall" || random->randf() < 0.3) {
		Flash flash;
		flash.node = fire::make(Transform3D(Basis().scaled(Vector3(1, 1, 1) * random->randf_range(1.2, 2)), dwelling->get_position()));
		flash.seconds = random->randf_range(8, 24);
		world->add_child(flash.node);
		flashes.push_back(flash);
	}
}

void Town::vanish(Creature *creature) {
	creature->health = 0;
	creature->stage = Creature::DEAD;
	creature->enemy = nullptr;
	creature->way.clear();
	clear_effects(creature);
	use_up(creature->source);
	creature->source->days_to_grow = 0;
	creature->node->set_visible(false);
}

/// Few of them are left, and no chief. What they had belongs to the player now, and maybe the town too.
void Town::fall(CreatureGroup *group) {
	const Dictionary people = get_people(group);
	const String name = get_town_name(group).to_lower();
	const int stage = group->stage;
	fame += (double)Array(get_rules()["fame"])[stage - 1];
	Dictionary gold = Dictionary(people["stock"]).duplicate();
	const Array kinds = gold.keys();
	for (int i = 0; i < kinds.size(); i++) { // a treasure does not need room in the store
		stock[kinds[i]] = (int)stock[kinds[i]] + (int)gold[kinds[i]] * stage + (int)group->hoard.get(kinds[i], 0);
		group->hoard.erase(kinds[i]);
	}
	const Array stolen = group->hoard.keys();
	for (int i = 0; i < stolen.size(); i++) {
		stock[stolen[i]] = (int)stock[stolen[i]] + (int)group->hoard[stolen[i]];
	}
	group->hoard.clear();
	if (!all_known) {
		add_book(people["book"], paths.get_open_place(group->home + Vector3(0, 0, 5).rotated(UP, group->turn)));
		const Dictionary secret = Dictionary(Rules::get("books")["secret"]);
		const Array names = secret.keys();
		for (int i = 0; i < names.size(); i++) { // the next book about war that no town had yet
			if (Dictionary(secret[names[i]]).has("in_towns") && !placed_secrets.has(names[i])) {
				placed_secrets.append(names[i]);
				add_book(names[i], paths.get_open_place(group->home + Vector3(3, 0, 6).rotated(UP, group->turn)));
				break;
			}
		}
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->group->base == group) { // those on a raid too
			creature->group = group;
		}
	}
	groups.erase(std::remove_if(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &one) { return one->base == group; }), groups.end());
	const bool joins = people["joins"];
	if (joins) {
		group->loyalty = Dictionary(get_rules()["friends"])["begins"];
		tell("The " + name + " joins you! They bring food and come when you are attacked, but they don't trust you yet");
	} else {
		group->stage = -1;
		group->leaves = true;
		for (const std::unique_ptr<Dwelling> &dwelling : dwellings) {
			if (dwelling->group == group && dwelling->health > 0) {
				take_down(dwelling.get());
			}
		}
		if (group->lair) {
			group->lair->queue_free();
			group->lair = nullptr;
		}
		tell("The " + name + " has fallen! What they had is yours, and the rest of them run away");
	}
	const Vector3 edge = group->home.normalized() * get_map_size() * 0.5;
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->group != group) {
			continue;
		}
		if (!joins) {
			creature->source->days_to_grow = 0;
		}
		if (creature->is_alive()) {
			go_home(creature.get());
			if (!joins) {
				go(creature.get(), paths.find(creature->get_position(), edge + Vector3(random->randf_range(-9, 9), 0, random->randf_range(-9, 9))), true);
			}
		}
	}
	for (const std::unique_ptr<Person> &person : this->people) { // nobody goes on hitting them
		Fighter *enemy = person->enemy;
		if (enemy && ((enemy->as_creature() && enemy->as_creature()->group == group) || (enemy->as_dwelling() && enemy->as_dwelling()->group == group))) {
			end_fight(person.get());
		}
	}
	update_morale();
	changed = true;
	change_map();
}

// Trade

Array Town::get_trades(const CreatureGroup *group) {
	return get_people(group).get("trades", Array());
}

void Town::trade(const CreatureGroup *group, int number) {
	const Dictionary offer = get_trades(group)[number], cost = offer["gives"];
	const String missing = find_missing(cost);
	const float size = get_town_size(group->stage);
	if (!missing.is_empty()) {
		tell(missing);
	} else if (std::any_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &one) { return one->group == group && one->stage == Creature::FIGHTING; })) {
		tell("They don't trade while they fight");
	} else if (std::none_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->get_position().distance_to(group->home) < size + (double)get_rules()["trade_reach"]; })) {
		tell("Send someone to their town first. Stay a bit away from the wall");
	} else {
		pay(cost, 1);
		add_item({ offer["item"], offer["level"] }, offer["count"]);
		tell(vformat("The %s trade with you", get_people(group)["plural"]));
		changed = true;
	}
}
