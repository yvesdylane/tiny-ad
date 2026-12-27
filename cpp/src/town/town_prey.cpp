// Creatures against each other: who hunts whom, and the one that roams through a large part of the map.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const float STEP = 6; // between two places at which a way is looked at

Dictionary get_rules() {
	return Rules::get("prey");
}

/// A town and those whom it sent out are one.
const CreatureGroup *get_root(const Creature *creature) {
	return creature->group->base ? creature->group->base : creature->group;
}

} // namespace

/// Whether a creature attacks another one that it sees.
bool Town::hunts(const Creature *creature, const Creature *other) const {
	if (!other->is_alive() || creature->kind == other->kind || get_root(creature) == get_root(other) || creature->group->is_friend() || other->group->leaves) {
		return false;
	}
	const Array &prey = creature->kind->hunts;
	return (prey.has("all") || prey.has(other->kind->id)) && !other->is_out_of_reach() && other->calm <= 0;
}

/// The nearest one that it would attack. Nobody goes into a town of others, or to the lair of a boss.
Creature *Town::find_prey(const Creature *creature, float sight) const {
	if (creature->kind->hunts.is_empty() || creature->group->sated > 0) {
		return nullptr;
	}
	const Vector3 here = creature->get_position();
	const float chase = get_chase(creature);
	Creature *best = nullptr;
	for (const std::unique_ptr<Creature> &other : creatures) {
		const Vector3 place = other->get_position();
		const float away = place.distance_to(here);
		if (away >= sight || !hunts(creature, other.get()) || place.distance_to(creature->group->home) > chase || territory.has(place) || is_at_home(other.get())) {
			continue;
		}
		if (const Creature *ruler = find_ruler(place); ruler && ruler != creature) {
			continue;
		}
		sight = away;
		best = other.get();
	}
	return best;
}

/// Everyone whom a skill of a creature can hit: people, and the creatures that it fights or that fight it. The nearest first.
std::vector<Fighter *> Town::find_foes(const Vector3 &place, float reach, const Creature *by) const {
	std::vector<Fighter *> found;
	for (Person *person : find_people(place, reach)) {
		found.push_back(person);
	}
	for (const std::unique_ptr<Creature> &other : creatures) {
		const Creature *enemy = other->enemy ? other->enemy->as_creature() : nullptr;
		const bool fights = by->enemy == other.get() || (enemy && other->stage == Creature::FIGHTING && get_root(enemy) == get_root(by));
		if (fights && other->is_alive() && get_root(other.get()) != get_root(by) && other->get_position().distance_to(place) < reach + other->get_girth()) {
			found.push_back(other.get());
		}
	}
	std::sort(found.begin(), found.end(), [&](const Fighter *a, const Fighter *b) { return a->get_position().distance_to(place) - a->get_girth() < b->get_position().distance_to(place) - b->get_girth(); });
	return found;
}

/// Whether it fights people, or the friends of the town. What animals do to each other is not the town's affair.
bool Town::is_attacker(const Creature *creature) {
	const Creature *enemy = creature->enemy ? creature->enemy->as_creature() : nullptr;
	return creature->stage == Creature::FIGHTING && (!enemy || enemy->group->is_friend());
}

/// Two that cannot beat each other go their ways. Returns true when that is so.
bool Town::tire_of(Creature *creature, double delta) {
	Creature *enemy = creature->enemy ? creature->enemy->as_creature() : nullptr;
	if (!enemy || creature->group->is_friend() || enemy->group->is_friend()) {
		creature->duel = 0;
		return false;
	}
	if ((creature->duel += delta) < (double)get_rules()["tires_after"]) {
		return false;
	}
	for (Creature *one : { enemy, creature }) {
		if (one->is_alive() && one->stage == Creature::FIGHTING) {
			go_home(one);
		}
		one->calm = get_rules()["calm"];
	}
	return true;
}

/// Another creature killed it. The town gets nothing for that, and a new one comes sooner.
void Town::slay(Creature *creature, Creature *by) {
	creature->slain = true;
	creature->loot_amount = 0;
	show_loot(creature);
	if (!by->kind->hunts.has("all")) {
		by->group->sated = get_rules()["sated"];
	}
	if (creature->kind->mode == CreatureKind::RUN) {
		scare(creature->group, by->get_position());
	}
}

// The one that roams

/// The realm of a boss that does not stay at its lair. 0 for others, and while the town is still young.
float Town::get_realm(const Creature *creature) const {
	const CreatureKind &kind = *creature->kind;
	return kind.realm > 0 && day >= kind.roams_from ? kind.realm * get_map_size() : 0.0f;
}

/// Ground that a roaming one keeps away from: the player's, towns of monsters and what other bosses rule.
bool Town::is_barred(const Creature *creature, const Vector3 &place) const {
	const float room = get_rules()["keeps_off"];
	for (int i = 0; i < 8; i++) {
		if (territory.has(place + Vector3(room, 0, 0).rotated(UP, i * Math::TAU / 8))) {
			return true;
		}
	}
	if (territory.has(place)) {
		return true;
	}
	return std::any_of(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &group) {
		if (group.get() == creature->group) {
			return false;
		}
		const CreatureKind &kind = CreatureKind::find(group->kind);
		const float size = group->stage > 0 ? get_town_size(group->stage) : kind.is_boss() && count_alive(group.get()) > 0 ? kind.area : -room;
		return group->home.distance_to(place) < size + room;
	});
}

/// The way to the next place where it rests, or nothing when it finds none.
std::vector<Vector3> Town::find_stop(const Creature *creature) const {
	const Vector3 here = creature->get_position(), home = creature->group->home;
	const float realm = get_realm(creature), edge = get_map_size() * (double)Rules::get("wild")["map_part"];
	const Array legs = get_rules()["legs"];
	const auto is_open = [&](const Vector3 &from, const Vector3 &to) {
		const int steps = Math::ceil(from.distance_to(to) / STEP);
		for (int i = 1; i <= steps; i++) {
			if (is_barred(creature, from.lerp(to, (float)i / steps))) {
				return false;
			}
		}
		return true;
	};
	const bool inside = is_barred(creature, here); // it followed someone, and has to get out first
	for (int i = 0; i < 40; i++) {
		const Vector3 goal = here + Vector3(random->randf_range(legs[0], legs[1]), 0, 0).rotated(UP, random->randf_range(0, Math::TAU));
		if (goal.length() > edge || goal.distance_to(home) > realm || is_barred(creature, goal) || (!inside && !is_open(here, goal))) {
			continue;
		}
		const std::vector<Vector3> way = paths.find(here, goal);
		bool good = !way.empty() && way.back().distance_to(goal) < 5;
		for (size_t k = 1; k < way.size() && good && !inside; k++) {
			good = is_open(way[k - 1], way[k]);
		}
		if (good) {
			return way;
		}
	}
	return {};
}

/// Goes on through its realm, and tells the town when it comes near.
void Town::roam(Creature *creature) {
	std::vector<Vector3> way = find_stop(creature);
	if (way.empty()) {
		way = paths.find(creature->get_position(), creature->group->home);
	}
	if (!creature->group->roams) {
		creature->group->roams = true;
		tell(creature->kind->brings.get("leaves", ""));
	}
	go(creature, way, false);
}

void Town::warn_of_roamer(const Creature *creature) {
	const Vector3 here = creature->get_position();
	const float reach = get_rules()["warns_at"];
	const bool near = std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->can_be_hurt() && !territory.has(person->get_position()) && person->get_position().distance_to(here) < reach; });
	if (near) {
		tell(vformat("The %s is close to your people outside the border!", creature->kind->name.to_lower()), "near " + creature->kind->id);
	}
}
