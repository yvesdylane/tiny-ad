// Monsters that search the map for the player's town. Nobody can attack it before one of theirs has seen it and is home again.
#include "rules/rules.h"
#include "town/town.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);

Dictionary get_rules() {
	return Rules::get("scouting");
}

Dictionary get_people(const CreatureGroup *group) {
	return Dictionary(Rules::get("monster_towns")["peoples"])[group->kind];
}

} // namespace

/// Whether a group goes to the player's town by itself, and has to know where it is.
bool Town::is_raider(const CreatureGroup *group) const {
	if (group->base || group->leaves || group->is_friend()) {
		return false;
	}
	return group->stage > 0 ? get_people(group).has("raid") : CreatureKind::find(group->kind).raid_every > 0;
}

/// Whether the player's border or a building can be seen from a place.
bool Town::can_see_town(const Vector3 &place, float sight) const {
	if (territory.has(place)) {
		return true;
	}
	for (int i = 0; i < 16; i++) {
		if (territory.has(place + Vector3(sight * (i % 2 ? 0.5f : 1.0f), 0, 0).rotated(UP, i * Math::TAU / 16))) {
			return true;
		}
	}
	return std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &one) { return !one->gone && one->node->get_position().distance_to(place) < sight; });
}

/// From now on they can come. They need some time to get ready.
void Town::learn_of_town(CreatureGroup *group) {
	group->found = true;
	group->seen.clear();
	const CreatureKind &kind = CreatureKind::find(group->kind);
	const int first = group->next_raid > 0 ? group->next_raid : group->stage > 0 ? (int)Dictionary(get_people(group)["raid"])["from"] : kind.raid_from + random->randi_range(0, kind.raid_every / 2);
	group->next_raid = MAX(first, day + (int)get_rules()["ready_in"]);
}

void Town::send_scout(Creature *creature) {
	creature->stage = Creature::SCOUTING;
	creature->group->scouting = true;
	creature->tour.clear();
	creature->away = 0;
	creature->calm = 0;
	creature->news = creature->returns = false;
	creature->way.clear();
	creature->corner = 0;
}

/// Sends the first ones out, and others when those don't come back.
void Town::plan_scouts() {
	const Dictionary rules = get_rules();
	for (const std::unique_ptr<CreatureGroup> &one : groups) {
		CreatureGroup *group = one.get();
		if (group->town != this || group->found || !is_raider(group)) {
			continue;
		}
		if (can_see_town(group->home, (group->stage > 0 ? get_town_size(group->stage) : 0) + (double)rules["beside"])) { // it stands beside them
			learn_of_town(group);
			continue;
		}
		if (group->scouting && std::none_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->group == group && creature->stage == Creature::SCOUTING; })) {
			group->scouting = false; // all are back, or dead
			group->next_scout = day + (int)rules["again_in"];
		}
		if (group->next_scout == 0) {
			group->next_scout = MAX(day, (int)rules["from"]) + random->randi_range(0, 2);
		}
		if (group->scouting || day < group->next_scout || count_alive(group) < 2) {
			continue;
		}
		int left = MAX(group->stage, 1);
		for (const std::unique_ptr<Creature> &creature : creatures) {
			if (left > 0 && creature->group == group && !creature->chief && (creature->stage == Creature::GRAZING || creature->stage == Creature::WALKING)) {
				send_scout(creature.get());
				left--;
			}
		}
	}
}

/// The next place to look at: one that nobody has seen, and not too far.
std::vector<Vector3> Town::find_unseen(const Creature *creature) const {
	const Vector3 here = creature->get_position();
	const Dictionary rules = get_rules();
	const float share = Rules::get("wild")["map_part"], edge = get_map_size() * share, new_at = rules["new_at"];
	Vector3 best;
	float most = -1e9;
	for (int i = 0; i < 40; i++) {
		const Vector3 goal = Vector3(random->randf_range(-edge, edge), 0, random->randf_range(-edge, edge));
		if (!is_on_map(goal, share)) {
			continue;
		}
		float away = MIN(goal.distance_to(creature->group->home), new_at * 2);
		for (const PackedVector3Array &list : { creature->group->seen, creature->tour }) {
			for (const Vector3 &place : list) {
				away = MIN(away, place.distance_to(goal));
			}
		}
		if (away < new_at) {
			continue;
		}
		const float worth = away - here.distance_to(goal) * 0.35f;
		if (worth > most) {
			most = worth;
			best = goal;
		}
	}
	if (most <= -1e9) {
		return {};
	}
	return creature->kind->flies ? std::vector<Vector3>{ here, best } : paths.find(here, best);
}

/// What the scouts see on their way.
void Town::look_at_scouts() {
	plan_scouts();
	const Dictionary rules = get_rules();
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *creature = one.get();
		if (creature->group->town != this || creature->stage != Creature::SCOUTING) {
			continue;
		}
		CreatureGroup *group = creature->group;
		const Vector3 here = creature->get_position();
		creature->away += (double)Rules::get("wild")["look_every"];
		if (creature->tour.is_empty() || creature->tour[creature->tour.size() - 1].distance_to(here) > (double)rules["sees"]) {
			creature->tour.push_back(here);
		}
		if (!creature->news && can_see_town(here, rules["sees"])) {
			creature->news = true;
			if (creature->kind->is_boss()) { // it needs nobody else
				group->found = true;
				graze(creature);
				continue;
			}
			tell(vformat("%s scout has seen your town! Kill it before it is home", Person::begin_sentence(Person::with_article(creature->kind->name.to_lower()))));
			turn_back(creature);
		} else if (!creature->returns && (group->found || !(group->revenge > 0 || is_raider(group)) || creature->away > (double)rules["seconds"])) {
			turn_back(creature);
		}
	}
}

void Town::turn_back(Creature *creature) {
	creature->returns = true;
	const Vector3 here = creature->get_position(), home = creature->group->home;
	creature->way = creature->kind->flies ? std::vector<Vector3>{ here, home } : paths.find(here, home);
	creature->corner = 0;
}

/// Goes on searching, or home with what it knows.
void Town::scout(Creature *creature, double delta) {
	const bool hurries = creature->news || creature->unhurt < 10;
	const double speed = get_speed(creature) * (hurries ? 0.9 : (double)get_rules()["pace"]);
	const char *gait = hurries ? "run" : "walk";
	if (!creature->in_air) {
		creature->node->set_animation(gait, creature->node->get_pace_for(gait, speed, creature->kind->steps[hurries ? 1 : 0]));
	}
	if (creature->corner < creature->way.size() && !follow_way(creature, speed * delta, delta * (hurries ? 8 : 5))) {
		return;
	}
	if (!creature->returns) {
		creature->way = find_unseen(creature);
		creature->corner = 0;
		if (creature->way.empty()) { // everything that it can reach was seen, and has to be looked at again
			creature->group->seen.clear();
			turn_back(creature);
		}
		return;
	}
	CreatureGroup *group = creature->group;
	if (creature->news && !group->found) {
		learn_of_town(group);
		tell(vformat("%s scout got home. Now the %s know where your town is", Person::begin_sentence(Person::with_article(creature->kind->name.to_lower())),
				group->stage > 0 ? (String)get_people(group)["plural"] : creature->kind->name.to_lower() + String("s")));
	} else if (!group->found) {
		group->seen.append_array(creature->tour);
	}
	creature->tour.clear();
	graze(creature);
}
