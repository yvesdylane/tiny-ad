// The creatures around the town: where they live, when they run, warn or attack.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const float BITE = 0.5; // the part of a creature's blow after which it hits
const float THIEF = 0.6; // so much nearer someone with a load seems to a thief
const float SLACK = 1.5; // how far someone can step back from a blow that has begun

double get_dive(const CreatureKind &kind) {
	for (const Ability *ability : kind.abilities) {
		if (ability->skill == "dive") {
			return ability->damage;
		}
	}
	return 0;
}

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
	group->town = group->town ? group->town : find_nearest_town(group->home);
	creature->town = group->town;
	creature->health = creature->get_stat(Fighter::HEALTH);
	creature->breath = creature->kind->breath;
	creature->waits.resize(creature->kind->abilities.size(), 0);
	source->creature = creature;
	group->size++;
	graze(creature);
	return creature;
}

/// The groups that a start has around it. In an older story only those of kinds that it does not know yet.
void Town::add_groups(bool bosses) {
	const Dictionary wanted = start.get("creatures", Dictionary());
	const Array kinds = wanted.keys();
	for (int i = 0; i < kinds.size(); i++) {
		if (std::any_of(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &group) { return group->kind == String(kinds[i]) && group->stage == 0; })) {
			continue;
		}
		const CreatureKind &kind = CreatureKind::find(kinds[i]);
		if (kind.is_boss() != bosses) {
			continue;
		}
		Vector3 last;
		if (paths_changed) {
			find_paths();
		}
		const int coats = CreatureModel::count_coats(kinds[i]);
		for (int k = 0; k < (int)wanted[kinds[i]]; k++) {
			const bool mirrored = get_rival() && k % 2; // the same for both towns
			const bool between = get_rival() && bosses && k % 2 == 0 && k == (int)wanted[kinds[i]] - 1; // a boss alone is as far from both towns
			const Vector3 home = mirrored ? paths.get_open_place(-last) : between ? paths.get_open_place(Vector3()) : bosses ? find_area(kind.area) : find_home(kind, k > 1 || (k > 0 && !get_rival()));
			last = home;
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
			show_lair(group);
			if (bosses) {
				fill_area(group);
			}
		}
	}
}

float Town::get_distance_to_buildings(const Vector3 &place) const {
	float least = 1e9;
	for (const Place *other : get_all_places()) {
		least = MIN(least, get_nearest_wall(other, place).distance_to(place));
	}
	return least;
}

/// Open ground near the town, but not in it, away from the other herds, and where people can come. On a round
/// map only the first group of a kind keeps near, the others live anywhere, and dangerous ones far away.
Vector3 Town::find_home(const CreatureKind &kind, bool anywhere) const {
	const float reach = get_map_size() * get_wild("map_part");
	Vector3 best = keep_on_map(Vector3(reach, 0, reach), get_wild("map_part"));
	const bool far = is_round() && kind.is_dangerous(); // a young town is left in peace
	const float nearest = far ? get_wild("peace") : (double)kind.away[0], farthest = far ? nearest + 90 : (double)kind.away[1];
	int least = 1 << 30;
	for (int i = 0; i < 300 && least > 0; i++) {
		const Vector3 spot = Vector3(random->randf_range(-reach, reach), 0, random->randf_range(-reach, reach));
		float away = is_on_map(spot, get_wild("map_part")) ? get_distance_to_buildings(spot) : 0;
		if (get_rival()) { // the next group lives on the opposite side
			away = MIN(away, get_distance_to_buildings(-spot));
		}
		if (away < nearest) {
			continue;
		}
		if (kind.is_dangerous() && is_claimed(spot)) {
			continue;
		}
		// The fewer things are wrong with it, the better.
		int wrong = away > farthest && !(anywhere && is_round()) ? 4 : 0;
		for (int k = 0; k < 8 && kind.is_dangerous(); k++) { // it would see those who walk along the border
			wrong += is_claimed(spot + Vector3(kind.sight + 3, 0, 0).rotated(UP, k * Math::TAU / 8)) ? 2 : 0;
		}
		wrong += std::any_of(groups.begin(), groups.end(), [&](const std::unique_ptr<CreatureGroup> &other) { return other->home.distance_to(spot) < get_wild("between_herds"); }) ? 4 : 0;
		wrong += find_ruler(spot, kind.roam + 12) || find_monster_town(spot, kind.roam + 12) ? 8 : 0;
		wrong += std::count_if(sources.begin(), sources.end(), [&](const std::unique_ptr<Source> &source) { return !source->creature && source->node->get_position().distance_to(spot) < 7; });
		if (wrong >= least) {
			continue;
		}
		const std::vector<Vector3> way = paths.find(get_square(), spot);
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
	if (creature->kind->mode == CreatureKind::SLEEP) {
		creature->seconds = 1e9; // until someone wakes it
		creature->node->set_animation("sleep");
		return;
	}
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
	if (!creature->is_alive() || creature->stage == Creature::SCOUTING || creature->breath < 1 || (creature->stage == Creature::FLEEING && !creature->way.empty() && creature->way.back().distance_to(creature->node->get_position()) > 6)) {
		return;
	}
	const Vector3 here = creature->node->get_position();
	const float flight = creature->kind->flight;
	const Vector3 way = (here - from).normalized() + (creature->group->home - from).normalized() * 0.6;
	const Vector3 ahead = way.length() < 0.1 ? Vector3(1, 0, 0).rotated(UP, random->randf_range(0, Math::TAU)) : way.normalized();
	for (const bool careful : { true, false }) { // away from the buildings, if there is a way
		for (int i = 0; i < 12; i++) { // straight away, then more and more to the sides
			const float turn = (i + 1) / 2 * 0.5 * (i % 2 ? 1 : -1) + random->randf_range(-0.15, 0.15);
			const Vector3 goal = here + ahead.rotated(UP, turn) * flight * random->randf_range(0.85, 1.1);
			if (!is_on_map(goal, get_wild("map_part")) || (careful && get_distance_to_buildings(goal) < get_wild("keep_off"))) {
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
		if (!creature->is_alive() || creature->town != this) {
			continue;
		}
		if (creature->group->is_friend() || creature->group->leaves) {
			continue;
		}
		update_traits(creature);
		const CreatureKind &kind = *creature->kind;
		if (creature->calm > 0 || creature->stage == Creature::FIGHTING || creature->stage == Creature::RAIDING || creature->stage == Creature::SCOUTING || (kind.is_dangerous() && creature->stage == Creature::FLEEING)) {
			continue;
		}
		if (kind.is_boss()) {
			look_around(creature);
		}
		if (kind.mode == CreatureKind::SLEEP) {
			continue;
		}
		const Vector3 here = creature->get_position();
		const float realm = get_realm(creature);
		// One that roams rests between two ways, and then only minds who comes close.
		const float sight = MAX(kind.sight, kind.shy) * (realm > 0 && creature->stage == Creature::GRAZING ? 0.5f : 1.0f);
		if (realm > 0) {
			warn_of_roamer(creature);
		}
		Person *seen = nullptr;
		float least = sight;
		for (const std::unique_ptr<Person> &person : people) {
			if ((kind.is_boss() || creature->group->stage > 0) && !is_in_area(person.get(), creature)) {
				continue; // who only walks past is safe
			}
			const float away = person->get_position().distance_to(here) * (kind.steals && person->load_amount > 0 ? THIEF : 1);
			if (away < least && person->can_be_hurt() && can_reach(creature, person.get()) && (kind.mode != CreatureKind::RUN || away < kind.shy || (away < kind.sight && stalks(person.get())))) {
				least = away;
				seen = person.get();
			}
		}
		if (Creature *prey = !seen && creature->stage != Creature::WARNING ? find_prey(creature, sight) : nullptr) {
			enrage(creature, prey);
			continue;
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
		} else if (place.distance_to(creature->group->home) > get_chase(creature)) {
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

/// Whether someone came to where a boss lives or roams, or close to a town of monsters.
bool Town::is_in_area(const Person *person, const Creature *creature) const {
	const CreatureGroup *group = creature->group;
	if (const float realm = get_realm(creature); realm > 0) {
		return person->get_position().distance_to(group->home) < realm && !is_barred(creature, person->get_position()); // those who walk along the border are safe too
	}
	return person->get_position().distance_to(group->home) < (group->stage > 0 ? get_town_size(group->stage) + 14 : CreatureKind::find(group->kind).area);
}

int Town::count_people_at(const Vector3 &place, float reach) const {
	return std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->can_be_hurt() && person->get_position().distance_to(place) < reach; });
}

int Town::count_alive(const CreatureGroup *group) const {
	return std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->group == group && creature->is_alive(); });
}

/// How far from its home it goes after someone.
float Town::get_chase(const Creature *creature) const {
	const CreatureGroup *group = creature->group;
	return group->is_friend() ? 1e6f : group->base ? 45.0f : group->stage > 0 ? get_town_size(group->stage) + 16 : MAX(creature->kind->chase, get_realm(creature));
}

/// Begins to fight, with those of its group that are near.
void Town::enrage(Creature *creature, Fighter *enemy) {
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *other = one.get();
		const bool joins = other == creature || (other->group == creature->group && other->get_position().distance_to(creature->get_position()) < creature->kind->together);
		if (!joins || !other->is_alive() || other->stage == Creature::FIGHTING || (other->stage == Creature::SCOUTING && other != creature) || (other->loot_amount > 0 && other != creature)) {
			continue;
		}
		other->stage = Creature::FIGHTING;
		other->enemy = enemy;
		other->fresh = true;
		other->dives = false;
		other->acts = other->backs = other->soars = 0;
		other->arrows = 1;
		other->calm = 0;
		other->duel = 0;
		other->way.clear();
		other->corner = 0;
		other->look_again = other->stuck = 0;
		other->blow = 0;
		other->landed = true;
		other->casts = nullptr;
		other->target = nullptr;
		other->aloft = 0;
		for (size_t i = 0; i < other->waits.size(); i++) { // those that work once in a fight
			other->waits[i] = other->kind->abilities[i]->again > 0 ? other->waits[i] : 0;
		}
		update_traits(other);
	}
	changed = true;
}

/// Goes back to where it lives, and leaves everyone alone until it is there.
void Town::go_home(Creature *creature) {
	creature->enemy = nullptr;
	creature->target = nullptr;
	creature->casts = nullptr;
	creature->aloft = 0;
	if (creature->kind->is_boss()) {
		plan_revenge(creature);
	}
	creature->calm = 10;
	if (get_realm(creature) > 0) { // it is at home everywhere, and rests where it is
		creature->calm = 0;
		graze(creature);
		creature->seconds = random->randf_range(Array(Rules::get("prey")["rests"])[0], Array(Rules::get("prey")["rests"])[1]);
		if (is_barred(creature, creature->get_position())) {
			roam(creature);
			creature->calm = 10;
		}
		return;
	}
	go(creature, paths.find(creature->get_position(), creature->group->home), false);
}

/// Another one to fight: somebody near who fights its group, or whom it can see.
Fighter *Town::find_victim(const Creature *creature) const {
	const Vector3 here = creature->get_position();
	if (creature->group->is_friend()) {
		const std::vector<Fighter *> found = find_enemies(here, 40);
		return found.empty() ? nullptr : found[0];
	}
	Fighter *best = nullptr;
	float least = MAX(creature->kind->sight, 16.0f);
	for (const std::unique_ptr<Person> &person : people) {
		const Creature *enemy = person->enemy ? person->enemy->as_creature() : nullptr;
		const bool fights = enemy && enemy->group == creature->group;
		if (!fights && (creature->kind->is_boss() || creature->group->stage > 0) && !creature->group->raids && !is_in_area(person.get(), creature)) {
			continue;
		}
		const float away = person->get_position().distance_to(here) * (fights ? 0.5 : 1.0) * (creature->kind->steals && person->load_amount > 0 ? THIEF : 1);
		if (away < least && person->can_be_hurt() && can_reach(creature, person.get()) && (fights || creature->kind->is_dangerous() || creature->kind->is_boss())) {
			least = away;
			best = person.get();
		}
	}
	for (const std::unique_ptr<Creature> &other : creatures) { // those who fight its group
		const Creature *enemy = other->enemy ? other->enemy->as_creature() : nullptr;
		const float away = other->get_position().distance_to(here) * 0.5;
		if (away < least && other->stage == Creature::FIGHTING && enemy && enemy->group == creature->group && other->group != creature->group) {
			least = away;
			best = other.get();
		}
	}
	return best || creature->kind->mode == CreatureKind::SLEEP || creature->group->raids ? best : find_prey(creature, least);
}

void Town::fight(Creature *creature, double delta) {
	const CreatureKind &kind = *creature->kind;
	const Vector3 here = creature->get_position(), ground = creature->group->get_ground();
	const float chase = get_chase(creature);
	Fighter *enemy = creature->enemy;
	if (creature->target) {
		break_down(creature, delta);
		return;
	}
	if (enemy && enemy->can_be_hurt() && enemy->get_position().distance_to(ground) > chase * 1.15) {
		enemy = nullptr; // it got away
	}
	if (tire_of(creature, delta)) {
		return;
	}
	if (enemy && get_realm(creature) > 0 && creature->unhurt > 6 && territory.has(enemy->get_position())) {
		go_home(creature); // it does not follow anyone into the town
		return;
	}
	if (!enemy || !enemy->can_be_hurt() || creature->stuck > (double)Rules::get("fighting")["stuck_seconds"]) {
		creature->enemy = creature->stuck > 0 ? nullptr : find_victim(creature);
		creature->look_again = 0;
		if (kind.breaks > 0 && (kind.is_boss() || creature->group->base) && !creature->enemy && (creature->target = find_target(creature, chase))) { // walls and houses are in its way
			creature->stuck = 0;
			return;
		}
		if (!creature->enemy || creature->enemy->get_position().distance_to(ground) > chase) {
			go_home(creature);
		}
		return;
	}
	creature->quiet = 0;
	creature->aloft = MAX(creature->aloft - delta, 0.0);
	if (creature->acts > 0) { // busy with a skill
		creature->acts -= delta;
		face(creature, enemy->get_position(), delta);
		if (creature->casts && (creature->casts_in -= delta) <= 0) {
			finish_cast(creature);
		}
		return;
	}
	const float away = here.distance_to(enemy->get_position()) - enemy->get_girth();
	const double speed = get_speed(creature);
	if (creature->soars > 0) { // up and away, to come down on them
		creature->soars -= delta;
		if (creature->way.empty()) {
			creature->way = { here + (here - enemy->get_position()).normalized() * 14 };
			creature->corner = 0;
		}
		follow_way(creature, speed * delta, delta * 6);
		if (creature->soars <= 0) {
			creature->dives = true;
			creature->way.clear();
		}
		return;
	}
	use_skills(creature);
	if (creature->acts > 0 || creature->soars > 0) {
		return;
	}
	if (creature->aloft > 0) { // stays above them, where only arrows come
		face(creature, enemy->get_position(), delta);
		if (away > 9) {
			creature->node->set_position(here.move_toward(Vector3(enemy->get_position().x, here.y, enemy->get_position().z), speed * delta));
		}
		return;
	}
	if (creature->backs <= 0 && creature->back_again <= 0 && away < kind.keeps) { // shoots while it runs from them
		const Vector3 goal = here + (here - enemy->get_position()).normalized() * 16;
		creature->way = paths.find(here, goal);
		creature->corner = 0;
		creature->back_again = 7;
		creature->backs = creature->way.empty() || goal.distance_to(ground) > chase ? 0 : 2.4;
	}
	if (creature->backs > 0) {
		creature->backs -= delta;
		creature->node->set_animation("run", creature->node->get_pace_for("run", speed, kind.steps[1]));
		if (follow_way(creature, speed * delta, delta * 9)) {
			creature->backs = 0;
		}
		if (creature->blow > 0) {
			strike(creature, delta);
		}
		return;
	}
	if (creature->blow <= 0 && !close_in(creature, kind.reach, speed, delta)) {
		if (!creature->in_air) {
			const bool charges = std::any_of(creature->effects.begin(), creature->effects.end(), [](const Effect &effect) { return effect.from->skill == "charge"; });
			creature->node->set_animation(creature->is_held() ? "idle" : charges ? "charge" : "run", creature->node->get_pace_for("run", speed, kind.steps[1]));
		}
		return;
	}
	if (creature->is_blinded()) {
		return;
	}
	make_room(creature, delta);
	if (away > kind.reach && !creature->landed) { // stays with someone who walks on
		const Vector3 next = here.move_toward(Vector3(enemy->get_position().x, here.y, enemy->get_position().z), speed * delta);
		if (paths.get_open_place(next) == next) {
			creature->node->set_position(next);
		}
	}
	face(creature, enemy->get_position(), delta);
	strike(creature, delta);
}

/// Goes on with a blow or a shot.
void Town::strike(Creature *creature, double delta) {
	const CreatureKind &kind = *creature->kind;
	Fighter *enemy = creature->enemy;
	const Vector3 here = creature->get_position();
	switch (swing(creature, delta, kind.blow, BITE)) {
		case BEGINS:
			creature->node->begin_animation("attack", kind.blow);
			break;
		case LANDS: {
			update_traits(creature);
			Hit hit;
			hit.points = creature->get_stat(Fighter::STRENGTH) / 10 * kind.blow * (1 + creature->added_damage + (creature->dives ? get_dive(kind) : 0.0));
			if (kind.shoots) {
				hit.weapon = "bow";
				for (int i = 0; i < creature->arrows; i++) {
					shoot(here + Vector3(0, creature->node->get_height() * 0.7, 0), enemy, hit, creature);
					arrows.back().age = -0.08 * i; // one behind the other
				}
				creature->arrows = 1;
			} else if (kind.heads > 1) { // each head bites someone else
				std::vector<Fighter *> bitten = find_foes(here, kind.reach + SLACK, creature);
				bitten.erase(std::remove_if(bitten.begin(), bitten.end(), [](Fighter *foe) { return foe->as_creature() && foe->as_creature()->is_out_of_reach(); }), bitten.end());
				bitten.resize(MIN(bitten.size(), (size_t)kind.heads));
				for (Fighter *foe : bitten) {
					hurt(foe, hit, creature);
				}
			} else if (!(enemy->as_creature() && enemy->as_creature()->is_out_of_reach() && !creature->in_air) && here.distance_to(enemy->get_position()) < kind.reach + enemy->get_girth() + SLACK) {
				for (Effect &effect : creature->effects) {
					if (effect.from->skill == "charge") { // runs them over
						enemy->thrown = (enemy->get_position() - here).normalized() * (double)effect.from->rules["throws"];
						effect.seconds = 0;
					}
				}
				hurt(enemy, hit, creature);
			}
			break;
		}
		case NOTHING:
			break;
	}
}

/// Those with wings fly to an enemy who is far away, and home.
void Town::set_lift(Creature *creature, double delta) {
	const CreatureKind &kind = *creature->kind;
	if (!kind.flies) {
		return;
	}
	const bool fights = creature->stage == Creature::FIGHTING && creature->enemy;
	const float away = fights ? creature->get_position().distance_to(creature->enemy->get_position()) : 0;
	const bool travels = (creature->stage == Creature::WALKING || creature->stage == Creature::RAIDING || creature->stage == Creature::SCOUTING || creature->stage == Creature::FLEEING) && !creature->way.empty() && creature->way.back().distance_to(creature->get_position()) > (creature->in_air ? 5 : 20);
	const bool flies = travels || creature->soars > 0 || (fights && creature->aloft > 0) || (fights && creature->acts <= 0 && creature->blow <= 0 && away > (creature->in_air ? 5 : 11));
	if (flies != creature->in_air) {
		creature->in_air = flies;
		update_traits(creature);
	}
	const float height = Rules::get("wild")["flight_height"];
	creature->lift = Math::move_toward(creature->lift, flies ? height : 0.0f, (float)delta * height * (flies ? 1.2f : 2.6f));
	creature->node->set_lift(creature->lift);
	if (flies && creature->acts <= 0) {
		creature->node->set_animation("fly");
	}
}

void Town::advance_creatures(double delta) {
	if (is_first() && (ground->looked += delta) >= get_wild("look_every")) {
		ground->looked = 0;
		share_creatures();
		for (Town *town : ground->towns) {
			town->begin_raids();
			town->begin_revenge();
			town->look_at_monster_towns();
			town->look_at_scouts();
			town->look_out();
			town->end_raids();
			town->judge_invasions();
		}
		for (const std::unique_ptr<CreatureGroup> &group : groups) {
			group->sated = MAX(group->sated - get_wild("look_every"), 0.0);
		}
		for (Town *town : ground->towns) {
			town->look_for_enemies();
		}
	}
	for (const std::unique_ptr<Creature> &one : creatures) {
		Creature *creature = one.get();
		if (!creature->is_alive() || creature->town != this) {
			continue;
		}
		const CreatureKind &kind = *creature->kind;
		advance_effects(creature, delta);
		regenerate(creature, delta);
		creature->calm = MAX(creature->calm - delta, 0.0);
		creature->unhurt += delta;
		creature->back_again = MAX(creature->back_again - delta, 0.0);
		set_lift(creature, delta);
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
		if (creature->stage == Creature::RAIDING) {
			if (kind.is_boss()) {
				burn_town(creature, delta);
			} else {
				raid(creature, delta);
			}
			continue;
		}
		if (creature->stage == Creature::SCOUTING) {
			scout(creature, delta);
			continue;
		}
		if (creature->stage == Creature::WARNING) {
			creature->seconds += delta;
			face(creature, creature->enemy->get_position(), delta);
			continue;
		}
		if (creature->stage == Creature::GRAZING) {
			if ((creature->seconds -= delta) <= 0 && get_realm(creature) > 0) {
				roam(creature);
			} else if (creature->seconds <= 0) {
				const Vector3 goal = creature->group->home + Vector3((creature->group->stage > 0 ? get_town_size(creature->group->stage) * 0.85f : kind.roam) * Math::sqrt(random->randf()), 0, 0).rotated(UP, random->randf_range(0, Math::TAU));
				go(creature, paths.find(creature->get_position(), goal), false);
			}
			continue;
		}
		const bool flees = creature->stage == Creature::FLEEING, returns = creature->calm > 0;
		const double speed = creature->in_air || creature->loot_amount > 0 ? get_speed(creature) : flees ? get_speed(creature) * (creature->breath > 0 ? 1.0 : get_wild("tired")) : get_wild("walk") * (returns || get_realm(creature) > 0 ? 2.5 : 1.0);
		const char *gait = flees ? "run" : "walk";
		if (!creature->in_air) {
			creature->node->set_animation(gait, creature->node->get_pace_for(gait, speed, kind.steps[flees ? 1 : 0]));
		}
		if (follow_way(creature, speed * delta, delta * (flees ? 9 : 4))) {
			if (creature->loot_amount > 0) { // safe at home
				if (Invasion *invasion = find_invasion(creature)) {
					invasion->robbed = true;
				}
				Dictionary &hoard = (creature->group->base ? creature->group->base : creature->group)->hoard;
				hoard[creature->loot] = (int)hoard.get(creature->loot, 0) + creature->loot_amount;
				creature->loot_amount = 0;
				creature->calm = 6;
				show_loot(creature);
			}
			graze(creature);
			if (get_realm(creature) > 0) {
				const Array rests = Rules::get("prey")["rests"];
				creature->seconds = random->randf_range(rests[0], rests[1]);
			}
		}
	}
	advance_monster_towers(delta);
	advance_arrows(delta);
	advance_blazes(delta);
	advance_thrown(delta);
}

/// What a creature does that was hurt.
void Town::react(Creature *creature, Fighter *by) {
	const CreatureKind &kind = *creature->kind;
	const Vector3 from = by ? by->get_position() : creature->get_position();
	creature->unhurt = 0;
	if (creature->health <= 0) {
		creature->health = 0;
		creature->stage = Creature::DEAD;
		creature->enemy = nullptr;
		creature->seconds = get_wild("body_lies");
		creature->node->set_animation("death");
		clear_effects(creature);
		if (Creature *slayer = by ? by->as_creature() : nullptr; slayer && !slayer->group->is_friend()) {
			slay(creature, slayer);
		} else {
			take_back(creature);
		}
		if (by && by->as_person()) {
			add_leather(kind.leather);
		}
		for (Town *town : ground->towns) {
			town->lose_invader(creature);
		}
		if (kind.is_boss()) { // also when another one killed it
			beat(creature);
		}
		if (creature->slain) { // the town had no part in it
		} else if (kind.mode != CreatureKind::RUN) { // the town learns from every enemy that it beats
			raise_field_by_making("military", kind.id);
		} else if (!made.has("hunting " + kind.id + " 1")) { // later ones bring no more than the work itself
			raise_field_by_making("hunting", kind.id);
		}
	}
	if (creature->stage == Creature::SCOUTING && !kind.is_boss()) { // it does not fight, but runs home
		if (!creature->returns) {
			turn_back(creature);
		}
		return;
	}
	if (kind.mode == CreatureKind::RUN) {
		scare(creature->group, from);
	} else if (creature->group->stage == 0 && count_alive(creature->group) <= creature->group->size * (1 - kind.gives_up)) {
		scare(creature->group, from);
	} else if (by && by->can_be_hurt()) {
		if (creature->is_alive() && creature->loot_amount > 0) {
			creature->breath = kind.breath; // it only wants to bring it home
		} else if (creature->is_alive()) {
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

/// The dead lie there for a while, those with meat longer. People sink into the ground at the end.
void Town::clear_bodies(double seconds) {
	const std::vector<Person *> all = get_all_people();
	for (const std::unique_ptr<Creature> &creature : creatures) {
		Source *source = creature->source;
		if (!is_first() || creature->is_alive() || source->amount <= 0 || (creature->seconds -= seconds) > 0) {
			continue;
		}
		const bool meat = !creature->slain && Dictionary(Rules::get("nature")[source->kind])["task"] != Variant("fight");
		if (meat && (creature->seconds > get_wild("body_lies") - get_wild("meat_lies") || std::any_of(all.begin(), all.end(), [&](const Person *person) { return person->source == source; }))) {
			continue; // someone can still take it
		}
		use_up(source);
		if (creature->slain && source->days_to_grow > 0) {
			source->days_to_grow = MIN(source->days_to_grow, (double)Rules::get("prey")["back_in"]);
		}
	}
	const double sinks = 4; // seconds
	for (const std::unique_ptr<Person> &person : dead) {
		if (!person->node->is_visible()) {
			continue;
		}
		person->seconds -= seconds;
		if (person->seconds <= 0) {
			person->node->set_visible(false);
		} else if (person->seconds < sinks) {
			person->node->set_position(person->get_position() - Vector3(0, seconds / sinks * 1.5, 0));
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
	for (Person *person : get_all_people()) { // nobody runs after it to the edge
		for (Source **source : { &person->chosen_source, &person->last_used }) {
			*source = *source == creature->source ? nullptr : *source;
		}
	}
	CreatureGroup *group = creature->group;
	if (group->stage == 0 && std::none_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &other) { return other->group == group && other->is_alive(); })) {
		group->home = find_home(*creature->kind, true);
		show_lair(group);
	}
	const float edge = get_map_size() * get_wild("map_part") * 1.1;
	const Vector3 way = group->home / MAX(MAX(Math::abs(group->home.x), Math::abs(group->home.z)), 1.0f);
	const Vector3 place = paths.get_open_place(keep_on_map((way.length() < 0.5 ? Vector3(1, 0, 0) : way) * edge, 0.5));
	creature->health = creature->get_stat(0);
	creature->slain = false;
	creature->breath = creature->kind->breath;
	creature->node->set_position(place);
	creature->node->set_visible(true);
	go(creature, paths.find(place, group->home), false);
}

