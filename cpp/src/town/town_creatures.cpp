// The creatures around the town: where they live, when they run, warn or attack.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const Vector3 SQUARE = Vector3(0, 0, -14); // in front of the town centre
const float BITE = 0.5; // the part of a creature's blow after which it hits
const float SLACK = 1.5; // how far someone can step back from a blow that has begun

double get_wild(const char *name) {
	return Rules::get("wild")[name];
}

} // namespace

Creature *Town::add_creature(CreatureGroup *group, int coat, bool antlers) {
	CreatureModel *node = memnew(CreatureModel);
	node->set_kind(group->kind);
	node->set_coat(coat);
	node->set_antlers(antlers);
	node->set_name("Animal" + itos(creatures.size() + 1)); // a saved story finds it by this name
	world->add_child(node);

	sources.push_back(std::make_unique<Source>());
	Source *source = sources.back().get();
	source->node = node;
	source->kind = group->kind;
	source->amount = Dictionary(Rules::get("nature")[group->kind])["amount"];

	creatures.push_back(std::make_unique<Creature>());
	Creature *creature = creatures.back().get();
	creature->node = node;
	creature->source = source;
	creature->group = group;
	creature->kind = &CreatureKind::find(group->kind);
	creature->health = creature->get_stat(Fighter::HEALTH);
	creature->breath = creature->kind->breath;
	creature->waits.resize(creature->kind->abilities.size(), 0);
	source->creature = creature;
	group->size++;
	graze(creature);
	return creature;
}

/// The groups that a start has around it. In an older story only those of kinds that it does not know yet.
void Town::add_groups() {
	const Dictionary wanted = start.get("creatures", Dictionary());
	const Array kinds = wanted.keys();
	for (int i = 0; i < kinds.size(); i++) {
		if (std::any_of(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &group) { return group->kind == String(kinds[i]); })) {
			continue;
		}
		if (paths_changed) {
			find_paths();
		}
		const CreatureKind &kind = CreatureKind::find(kinds[i]);
		const int coats = CreatureModel::count_coats(kinds[i]);
		for (int k = 0; k < (int)wanted[kinds[i]]; k++) {
			const Vector3 home = find_home(kind);
			groups.push_back(std::make_unique<CreatureGroup>());
			CreatureGroup *group = groups.back().get();
			group->kind = kinds[i];
			group->home = home;
			const int count = random->randi_range(kind.least, kind.most);
			for (int number = 0; number < count; number++) {
				const bool antlers = group->kind == "deer" && (number == 0 || random->randf() < 0.15);
				Creature *creature = add_creature(group, random->randi_range(1, coats), antlers);
				creature->node->set_position(paths.get_open_place(home + Vector3(kind.roam * 0.7 * Math::sqrt(random->randf()), 0, 0).rotated(UP, random->randf_range(0, Math::TAU))));
				creature->node->set_rotation(Vector3(0, random->randf_range(0, Math::TAU), 0));
			}
		}
	}
}

float Town::get_distance_to_buildings(const Vector3 &place) const {
	float least = 1e9;
	for (const std::unique_ptr<Place> &other : places) {
		least = MIN(least, get_nearest_wall(other.get(), place).distance_to(place));
	}
	return least;
}

/// Open ground near the town, but not in it, away from the other herds, and where people can come.
Vector3 Town::find_home(const CreatureKind &kind) const {
	const float reach = get_map_size() * get_wild("map_part");
	Vector3 best = Vector3(reach, 0, reach);
	int least = 1 << 30;
	for (int i = 0; i < 300 && least > 0; i++) {
		const Vector3 spot = Vector3(random->randf_range(-reach, reach), 0, random->randf_range(-reach, reach));
		const float away = get_distance_to_buildings(spot);
		if (away < kind.away[0]) {
			continue;
		}
		if (kind.is_dangerous() && territory.has(spot)) {
			continue;
		}
		// The fewer things are wrong with it, the better.
		int wrong = away > kind.away[1] ? 4 : 0;
		wrong += std::any_of(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &other) { return other->home.distance_to(spot) < get_wild("between_herds"); }) ? 4 : 0;
		wrong += std::count_if(sources.begin(), sources.end(), [&](const std::unique_ptr<Source> &source) { return !source->creature && source->node->get_position().distance_to(spot) < 7; });
		if (wrong >= least) {
			continue;
		}
		const std::vector<Vector3> way = paths.find(SQUARE, spot);
		if (!way.empty() && way.back().distance_to(spot) < 4) {
			least = wrong;
			best = spot;
		}
	}
	return best;
}

void Town::graze(Creature *creature) {
	const Array rest = Rules::get("wild")["rest"];
	creature->stage = Creature::GRAZING;
	creature->seconds = random->randf_range(rest[0], rest[1]);
	creature->node->set_animation(random->randf() < 0.6 ? "graze" : "idle");
}

void Town::go(Creature *creature, const std::vector<Vector3> &way, bool flees) {
	creature->way = way;
	creature->corner = 0;
	creature->stage = flees ? Creature::FLEEING : Creature::WALKING;
}

/// Runs from a place, together with its group. One that is out of breath has to stay.
void Town::flee(Creature *creature, const Vector3 &from) {
	if (!creature->is_alive() || creature->breath < 1 || (creature->stage == Creature::FLEEING && !creature->way.empty() && creature->way.back().distance_to(creature->node->get_position()) > 6)) {
		return;
	}
	const Vector3 here = creature->node->get_position();
	const float reach = get_map_size() * get_wild("map_part"), flight = creature->kind->flight;
	const Vector3 way = (here - from).normalized() + (creature->group->home - from).normalized() * 0.6;
	const Vector3 ahead = way.length() < 0.1 ? Vector3(1, 0, 0).rotated(UP, random->randf_range(0, Math::TAU)) : way.normalized();
	for (const bool careful : { true, false }) { // away from the buildings, if there is a way
		for (int i = 0; i < 12; i++) { // straight away, then more and more to the sides
			const float turn = (i + 1) / 2 * 0.5 * (i % 2 ? 1 : -1) + random->randf_range(-0.15, 0.15);
			const Vector3 goal = here + ahead.rotated(UP, turn) * flight * random->randf_range(0.85, 1.1);
			if (MAX(Math::abs(goal.x), Math::abs(goal.z)) > reach || (careful && get_distance_to_buildings(goal) < get_wild("keep_off"))) {
				continue;
			}
			const std::vector<Vector3> found = paths.find(here, goal);
			if (!found.empty() && found.back().distance_to(here) > flight * 0.5) {
				go(creature, found, true);
				creature->enemy = nullptr;
				if (creature->kind->mode == CreatureKind::RUN) {
					creature->group->home = creature->group->home.lerp(found.back(), 0.4);
				}
				return;
			}
		}
	}
}

void Town::scare(CreatureGroup *group, const Vector3 &from) {
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->group == group) {
			flee(creature.get(), from);
		}
	}
}

/// What creatures do about the people they see.
void Town::look_out() {
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *creature = one.get();
		if (!creature->is_alive()) {
			continue;
		}
		update_traits(creature);
		const CreatureKind &kind = *creature->kind;
		if (creature->calm > 0 || creature->stage == Creature::FIGHTING || (kind.is_dangerous() && creature->stage == Creature::FLEEING)) {
			continue;
		}
		const Vector3 here = creature->get_position();
		const float sight = MAX(kind.sight, kind.shy);
		Person *seen = nullptr;
		float least = sight;
		for (const std::unique_ptr<Person> &person : people) {
			const float away = person->get_position().distance_to(here);
			if (away < least && person->can_be_hurt() && (kind.mode != CreatureKind::RUN || away < kind.shy || (away < kind.sight && stalks(person.get())))) {
				least = away;
				seen = person.get();
			}
		}
		if (!seen || kind.mode == CreatureKind::DEFEND) {
			if (creature->stage == Creature::WARNING) {
				graze(creature);
			}
			continue;
		}
		const Vector3 place = seen->get_position();
		if (kind.mode == CreatureKind::RUN) {
			scare(creature->group, place);
		} else if (place.distance_to(creature->group->home) > kind.chase) {
			continue; // it would have to go too far
		} else if (kind.mode == CreatureKind::WARN && least > kind.near) {
			if (creature->stage != Creature::WARNING) {
				creature->stage = Creature::WARNING;
				creature->seconds = 0;
				creature->way.clear();
				creature->node->set_animation("warn");
				tell(Person::begin_sentence(Person::with_article(kind.name)) + " warns someone. They should go away", "warns " + kind.id);
			}
			creature->enemy = seen; // only looks at them
			if (creature->seconds > kind.patience) {
				enrage(creature, seen);
			}
		} else if (kind.only_if_more && count_people_at(place, 14) >= count_alive(creature->group)) {
			if (least < sight * 0.6) {
				scare(creature->group, place); // they are too many
			}
		} else {
			enrage(creature, seen);
		}
	}
}

int Town::count_people_at(const Vector3 &place, float reach) const {
	return std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->can_be_hurt() && person->get_position().distance_to(place) < reach; });
}

int Town::count_alive(const CreatureGroup *group) const {
	return std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->group == group && creature->is_alive(); });
}

/// Adds up what the traits of a creature do at this moment.
void Town::update_traits(Creature *creature) {
	std::fill(creature->added, creature->added + 4, 0.0);
	creature->added_damage = 0;
	if (creature->kind->abilities.empty()) {
		return;
	}
	const Vector3 here = creature->get_position();
	const bool fights = creature->stage == Creature::FIGHTING;
	const double others = std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &other) { return other.get() != creature && other->is_alive() && other->group->kind == creature->group->kind && other->get_position().distance_to(here) < 16; });
	const double enemies = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->enemy && person->enemy->as_creature() && person->enemy->as_creature()->group == creature->group; });
	for (const Ability *ability : creature->kind->abilities) {
		const bool works = ability->skill.is_empty() &&
				(ability->when == Ability::ALWAYS || (ability->when == Ability::FIGHTING && fights) ||
						(ability->when == Ability::HURT && creature->get_health_share() <= ability->value) ||
						(ability->when == Ability::GROUP && others >= ability->value) ||
						(ability->when == Ability::ALONE && enemies == 1) || (ability->when == Ability::MANY && enemies >= ability->value));
		if (works) {
			for (int i = 0; i < 4; i++) {
				creature->added[i] += ability->stats[i];
			}
			creature->added_damage += ability->damage;
		}
	}
}

/// Begins to fight, with those of its group that are near.
void Town::enrage(Creature *creature, Fighter *enemy) {
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *other = one.get();
		const bool joins = other == creature || (other->group == creature->group && other->get_position().distance_to(creature->get_position()) < creature->kind->together);
		if (!joins || !other->is_alive() || other->stage == Creature::FIGHTING) {
			continue;
		}
		other->stage = Creature::FIGHTING;
		other->enemy = enemy;
		other->calm = 0;
		other->way.clear();
		other->corner = 0;
		other->look_again = other->stuck = 0;
		other->blow = 0;
		other->landed = true;
		std::fill(other->waits.begin(), other->waits.end(), 0.0);
		update_traits(other);
	}
	changed = true;
}

/// Goes back to where it lives, and leaves everyone alone until it is there.
void Town::go_home(Creature *creature) {
	creature->enemy = nullptr;
	creature->calm = 10;
	go(creature, paths.find(creature->get_position(), creature->group->home), false);
}

/// Another one to fight: somebody near who fights its group, or whom it can see.
Fighter *Town::find_victim(const Creature *creature) const {
	const Vector3 here = creature->get_position();
	Fighter *best = nullptr;
	float least = MAX(creature->kind->sight, 16.0f);
	for (const std::unique_ptr<Person> &person : people) {
		const Creature *enemy = person->enemy ? person->enemy->as_creature() : nullptr;
		const bool fights = enemy && enemy->group == creature->group;
		const float away = person->get_position().distance_to(here) * (fights ? 0.5 : 1.0);
		if (away < least && person->can_be_hurt() && (fights || creature->kind->is_dangerous())) {
			least = away;
			best = person.get();
		}
	}
	return best;
}

/// Uses the skills that are ready. Returns true when one of them takes the time of a blow.
void Town::use_skills(Creature *creature) {
	for (size_t i = 0; i < creature->waits.size(); i++) {
		const Ability *ability = creature->kind->abilities[i];
		if (ability->skill.is_empty() || creature->waits[i] > 0) {
			continue;
		}
		if (ability->skill == "call") { // others of its kind that don't fight yet
			std::vector<Creature *> others;
			const Vector3 here = creature->get_position();
			for (const std::unique_ptr<Creature> &other : creatures) {
				if (other->group->kind == creature->group->kind && other->is_alive() && other->stage != Creature::FIGHTING && other->get_position().distance_to(here) < (double)ability->rules["reach"]) {
					others.push_back(other.get());
				}
			}
			if (others.empty()) {
				continue;
			}
			std::sort(others.begin(), others.end(), [&](const Creature *a, const Creature *b) { return a->get_position().distance_squared_to(here) < b->get_position().distance_squared_to(here); });
			others.resize(MIN(others.size(), (size_t)(int)ability->rules["count"]));
			for (Creature *other : others) {
				if (other->stage != Creature::FIGHTING) {
					enrage(other, creature->enemy);
				}
			}
			tell(vformat("%s! %s calls others", ability->name, Person::with_article(creature->kind->name)));
			for (const std::unique_ptr<Creature> &other : creatures) { // one of them is enough
				if (other->group->kind == creature->group->kind && other->stage == Creature::FIGHTING) {
					other->waits[i] = ability->again > 0 ? ability->again : 1e9;
				}
			}
		}
	}
}

void Town::fight(Creature *creature, double delta) {
	const CreatureKind &kind = *creature->kind;
	const Vector3 here = creature->get_position(), home = creature->group->home;
	Fighter *enemy = creature->enemy;
	if (enemy && enemy->can_be_hurt() && enemy->get_position().distance_to(home) > kind.chase * 1.15) {
		enemy = nullptr; // it got away
	}
	if (!enemy || !enemy->can_be_hurt() || creature->stuck > (double)Rules::get("fighting")["stuck_seconds"]) {
		creature->enemy = creature->stuck > 0 ? nullptr : find_victim(creature);
		creature->look_again = 0;
		if (!creature->enemy || creature->enemy->get_position().distance_to(home) > kind.chase) {
			go_home(creature);
		}
		return;
	}
	creature->quiet = 0;
	use_skills(creature);
	const float reach = kind.reach + enemy->get_girth();
	if (creature->blow <= 0 && !close_in(creature, kind.reach, get_speed(creature), delta)) {
		creature->node->set_animation("run", creature->node->get_pace_for("run", get_speed(creature), kind.steps[1]));
		return;
	}
	make_room(creature, delta);
	face(creature, enemy->get_position(), delta);
	switch (swing(creature, delta, kind.blow, BITE)) {
		case BEGINS:
			creature->node->begin_animation("attack", kind.blow);
			break;
		case LANDS:
			if (here.distance_to(enemy->get_position()) < reach + SLACK) {
				Hit hit;
				hit.points = creature->get_stat(Fighter::STRENGTH) / 10 * kind.blow * (1 + creature->added_damage);
				hurt(enemy, hit, creature);
			}
			break;
		case NOTHING:
			break;
	}
}

void Town::advance_creatures(double delta) {
	if ((looked += delta) >= get_wild("look_every")) {
		looked = 0;
		look_out();
		look_for_enemies();
	}
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *creature = one.get();
		if (!creature->is_alive()) {
			continue;
		}
		const CreatureKind &kind = *creature->kind;
		creature->calm = MAX(creature->calm - delta, 0.0);
		for (double &wait : creature->waits) {
			wait = MAX(wait - delta, 0.0);
		}
		if (creature->stage == Creature::FLEEING) {
			creature->breath = MAX(creature->breath - delta, 0.0);
		} else {
			creature->breath = MIN(creature->breath + delta * get_wild("recover"), kind.breath);
		}
		if (creature->stage == Creature::FIGHTING) {
			fight(creature, delta);
			continue;
		}
		if (creature->stage == Creature::WARNING) {
			creature->seconds += delta;
			face(creature, creature->enemy->get_position(), delta);
			continue;
		}
		if (creature->stage == Creature::GRAZING) {
			if ((creature->seconds -= delta) <= 0) {
				const Vector3 goal = creature->group->home + Vector3(kind.roam * Math::sqrt(random->randf()), 0, 0).rotated(UP, random->randf_range(0, Math::TAU));
				go(creature, paths.find(creature->get_position(), goal), false);
			}
			continue;
		}
		const bool flees = creature->stage == Creature::FLEEING, returns = creature->calm > 0;
		const double speed = flees ? get_speed(creature) * (creature->breath > 0 ? 1.0 : get_wild("tired")) : get_wild("walk") * (returns ? 2.5 : 1.0);
		const char *gait = flees ? "run" : "walk";
		creature->node->set_animation(gait, creature->node->get_pace_for(gait, speed, kind.steps[flees ? 1 : 0]));
		if (follow_way(creature, speed * delta, delta * (flees ? 9 : 4))) {
			graze(creature);
		}
	}
	advance_arrows(delta);
}

/// What a creature does that was hurt.
void Town::react(Creature *creature, Fighter *by) {
	const CreatureKind &kind = *creature->kind;
	const Vector3 from = by ? by->get_position() : creature->get_position();
	if (creature->health <= 0) {
		creature->health = 0;
		creature->stage = Creature::DEAD;
		creature->enemy = nullptr;
		creature->seconds = get_wild("body_lies");
		creature->node->set_animation("death");
		if (kind.mode != CreatureKind::RUN) { // the town learns from every enemy that it beats
			raise_field_by_making("military", kind.id);
		} else if (!made.has("hunting " + kind.id + " 1")) { // later ones bring no more than the work itself
			raise_field_by_making("hunting", kind.id);
		}
	}
	if (kind.mode == CreatureKind::RUN) {
		scare(creature->group, from);
	} else if (count_alive(creature->group) <= creature->group->size * (1 - kind.gives_up)) {
		scare(creature->group, from);
	} else if (by && by->can_be_hurt()) {
		if (creature->is_alive()) {
			const bool near = creature->enemy && creature->get_position().distance_to(creature->enemy->get_position()) < kind.reach + 3;
			enrage(creature, by);
			creature->enemy = near ? creature->enemy : by; // it does not turn from someone it bites
		} else { // the others saw it
			for (const std::unique_ptr<Creature> &other : creatures) {
				if (other->group == creature->group && other->is_alive() && other->get_position().distance_to(from) < kind.together) {
					enrage(other.get(), by);
					break;
				}
			}
		}
	}
}

/// The dead that nobody takes meat from lie there for a while.
void Town::clear_bodies(double seconds) {
	for (const std::unique_ptr<Creature> &creature : creatures) {
		Source *source = creature->source;
		if (!creature->is_alive() && source->amount > 0 && Dictionary(Rules::get("nature")[source->kind])["task"] == Variant("fight") && (creature->seconds -= seconds) <= 0) {
			use_up(source);
		}
	}
}

/// Whether someone is after an animal that would run from them.
bool Town::stalks(const Person *person) const {
	const Creature *creature = person->enemy ? person->enemy->as_creature() : nullptr;
	return creature && creature->kind->mode == CreatureKind::RUN;
}

/// Another one comes from the edge of the map and joins the group.
void Town::come_back(Creature *creature) {
	for (const std::unique_ptr<Person> &person : people) { // nobody runs after it to the edge
		for (Source **source : { &person->chosen_source, &person->last_used }) {
			*source = *source == creature->source ? nullptr : *source;
		}
	}
	CreatureGroup *group = creature->group;
	if (std::none_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &other) { return other->group == group && other->is_alive(); })) {
		group->home = find_home(*creature->kind);
	}
	const float edge = get_map_size() * get_wild("map_part") * 1.1;
	const Vector3 way = group->home / MAX(MAX(Math::abs(group->home.x), Math::abs(group->home.z)), 1.0f);
	const Vector3 place = paths.get_open_place(way * edge);
	creature->health = creature->get_stat(0);
	creature->breath = creature->kind->breath;
	creature->node->set_position(place);
	creature->node->set_visible(true);
	go(creature, paths.find(place, group->home), false);
}

