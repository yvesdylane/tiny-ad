// Fights: the rules that people and creatures share, and what people do in one.
#include "town/town.h"
#include "models/fire.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const float ELBOWS = 2.2; // between those who fight side by side
const float HAND = 3, BODY = 0.9; // how high an arrow starts and hits
const float SLACK = 1.5; // how far an enemy can step back from a blow that has begun
const double LOOK = 0.5; // seconds between two looks where the enemy is

Dictionary get_rules() {
	return Rules::get("fighting");
}

/// How long someone would last in a fight, and how much they would do in it.
double get_power(const Fighter *fighter, double might) {
	return Math::sqrt(MAX(fighter->health, 0.0) * (100 + fighter->get_stat(Fighter::DEFENCE)) / 100 * might);
}

} // namespace

double Town::measure_strength(const Person *person) {
	const Dictionary weapon = person->get_weapon();
	return get_power(person, person->get_damage(weapon) / (double)weapon["seconds"] / (1 - person->armour.get_stops()));
}

double Town::measure_strength(const Creature *creature) {
	return get_power(creature, creature->get_stat(Fighter::STRENGTH) / 10 * (1 + creature->added_damage));
}

namespace {

String get_about(const Person *person) {
	return Person::with_article(person->title);
}

} // namespace

// The rules for all

/// Turns someone towards a place.
void Town::face(Fighter *fighter, const Vector3 &place, double delta) {
	const Vector3 way = place - fighter->get_position();
	if (way.length_squared() > 0.01) {
		Node3D *body = fighter->get_body();
		body->set_rotation(Vector3(0, Math::lerp_angle(body->get_rotation().y, (float)Math::atan2(-way.x, -way.z), (float)MIN(delta * 9, 1.0)), 0));
	}
}

/// Goes along their way for a moment. Returns true at its end.
bool Town::follow_way(Fighter *fighter, double step, float turning) {
	Vector3 place = fighter->get_position();
	Node3D *body = fighter->get_body();
	while (fighter->corner < fighter->way.size()) {
		const Vector3 way = fighter->way[fighter->corner] - place;
		const float length = way.length();
		if (length > step) {
			body->set_position(place + way / length * step);
			body->set_rotation(Vector3(0, Math::lerp_angle(body->get_rotation().y, (float)Math::atan2(-way.x, -way.z), MIN(turning, 1.0f)), 0));
			return false;
		}
		step -= length;
		place = fighter->way[fighter->corner++];
	}
	body->set_position(place);
	return true;
}

/// A free place around the enemy, the nearest first, so that not all come from the same side.
Vector3 Town::find_side(const Fighter *fighter, float reach) const {
	const Vector3 goal = fighter->enemy->get_position(), way = (fighter->get_position() - goal).normalized() * reach;
	const auto is_free = [&](const Vector3 &place) {
		const auto stands_there = [&](const Fighter *other) { return other != fighter && other->enemy == fighter->enemy && other->get_position().distance_to(place) < ELBOWS + (fighter->get_girth() + other->get_girth()) / 2; };
		return std::none_of(ground->towns.begin(), ground->towns.end(), [&](const Town *town) { return std::any_of(town->people.begin(), town->people.end(), [&](const std::unique_ptr<Person> &person) { return stands_there(person.get()); }); }) &&
				std::none_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return stands_there(creature.get()); });
	};
	for (int i = 0; i < 9; i++) {
		const Vector3 place = goal + way.rotated(UP, (i + 1) / 2 * 0.7 * (i % 2 ? 1 : -1));
		if (is_free(place) && paths.get_open_place(place) == place) {
			return place;
		}
	}
	return goal + way;
}

/// Goes after the enemy. Returns true when they are near enough to strike.
bool Town::close_in(Fighter *fighter, float reach, double speed, double delta) {
	const Vector3 here = fighter->get_position(), goal = fighter->enemy->get_position();
	const float away = here.distance_to(goal), wanted = reach + fighter->enemy->get_girth();
	const bool flies = fighter->as_creature() && fighter->as_creature()->in_air;
	if (away <= wanted) {
		fighter->way.clear();
		fighter->corner = 0;
		fighter->stuck = 0;
		return true;
	}
	if ((fighter->look_again -= delta) <= 0) {
		fighter->look_again = LOOK * random->randf_range(0.8, 1.2);
		const Vector3 stand = find_side(fighter, wanted * 0.8);
		fighter->way = flies ? std::vector<Vector3>{ stand } : find_way_from(fighter, stand);
		fighter->corner = 0;
		const bool reaches = !fighter->way.empty() && fighter->way.back().distance_to(goal) <= wanted + 1;
		fighter->stuck = reaches ? 0 : fighter->stuck + LOOK;
	}
	fighter->blow = 0;
	if (!follow_way(fighter, speed * delta, delta * 10)) {
		return false;
	}
	// A way ends in the middle of a square of the ground, which can be a step too far.
	const Vector3 now = fighter->get_position(), next = now.move_toward(Vector3(goal.x, now.y, goal.z), speed * delta);
	if (paths.get_open_place(next) == next) {
		face(fighter, goal, delta);
		fighter->get_body()->set_position(next);
	}
	make_room(fighter, delta);
	return false;
}

/// Those who fight side by side don't stand in each other.
void Town::make_room(Fighter *fighter, double delta) {
	const Vector3 here = fighter->get_position();
	Vector3 push;
	const auto look_at = [&](const Fighter *other) {
		if (other != fighter && other->enemy && other->can_be_hurt()) {
			const Vector3 way = here - other->get_position();
			const float length = way.length(), room = ELBOWS + (fighter->get_girth() + other->get_girth()) / 2;
			if (length < room) {
				push += (length > 0.05 ? way / length : Vector3(1, 0, 0).rotated(UP, random->randf_range(0, Math::TAU))) * (room - length);
			}
		}
	};
	for (const Town *town : ground->towns) {
		for (const std::unique_ptr<Person> &person : town->people) {
			look_at(person.get());
		}
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		look_at(creature.get());
	}
	if (push.length_squared() > 0.01) {
		const Vector3 place = here + push.limit_length(1) * delta * 3;
		if (paths.get_open_place(place) == place) {
			fighter->get_body()->set_position(place);
		}
	}
}

/// Goes on with a blow, or begins the next one. Between two blows the enemy may have moved away.
Town::Moment Town::swing(Fighter *fighter, double delta, double seconds, double lands) {
	if (fighter->blow <= 0) {
		fighter->blow += seconds; // so that no time is lost between two
		fighter->landed = false;
		return BEGINS;
	}
	fighter->blow -= delta;
	if (!fighter->landed && fighter->blow <= seconds * (1 - lands)) {
		fighter->landed = true;
		return LANDS;
	}
	return NOTHING;
}

void Town::shoot(const Vector3 &from, Fighter *target, const Hit &hit, Fighter *archer) {
	Arrow arrow;
	ItemModel *model = memnew(ItemModel);
	model->set_kind("arrow");
	arrow.node = model;
	arrow.target = target;
	arrow.archer = archer;
	arrow.from = from;
	arrow.hit = hit;
	arrow.seconds = MAX(from.distance_to(target->get_position()) / (double)get_rules()["arrow_speed"], 0.1);
	world->add_child(arrow.node);
	arrow.node->set_position(from);
	if (hit.weapon == "bow" && archer && archer->as_person() && target->as_dwelling() && has_fire_arrows()) {
		arrow.node->add_child(fire::make(Transform3D(Basis().scaled(Vector3(1, 1, 1) * 0.8), Vector3())));
	}
	arrows.push_back(arrow);
}

void Town::advance_arrows(double delta) {
	for (size_t i = 0; i < arrows.size(); i++) {
		Arrow &arrow = arrows[i];
		const Vector3 goal = arrow.target->get_position() + Vector3(0, BODY, 0);
		arrow.age += delta;
		if (arrow.age >= arrow.seconds) {
			arrow.node->queue_free();
			const Arrow landed = arrow;
			arrows.erase(arrows.begin() + i--);
			if (landed.goes_through > 0) {
				go_through(landed, goal);
			}
			if (landed.splash > 0) {
				splash(landed, goal);
			}
			if (landed.ability) {
				land_rock(landed);
			} else {
				hurt(landed.target, landed.hit, landed.archer);
			}
			continue;
		}
		const auto get_place = [&](float share) { return arrow.from.lerp(goal, share) + Vector3(0, arrow.from.distance_to(goal) * 0.3 * share * (1 - share), 0); };
		const float share = arrow.age / arrow.seconds;
		arrow.node->look_at_from_position(get_place(share), get_place(share + 0.05));
	}
}

/// Whether a place lies behind someone, where they can't see who strikes them. A boss has nobody behind it: it is
/// too big to be taken by surprise. Who stands on a wall looks out from it.
bool Town::is_behind(const Fighter *who, const Vector3 &place) {
	Fighter *fighter = const_cast<Fighter *>(who);
	const Creature *creature = fighter->as_creature();
	const Person *person = fighter->as_person();
	if ((!creature && !person) || (creature && creature->kind->is_boss()) || (person && person->is_up())) {
		return false;
	}
	const float turn = who->get_body()->get_rotation().y;
	Vector3 way = place - who->get_position();
	way.y = 0;
	return way.normalized().dot(Vector3(-Math::sin(turn), 0, -Math::cos(turn))) < -0.5;
}

void Town::hurt(Fighter *who, const Hit &hit, Fighter *by) {
	if (!who->can_be_hurt()) {
		return;
	}
	if (Town *side = who->get_side(); side && side != this) { // its own town looks after it
		side->hurt(who, hit, by);
		return;
	}
	if (Place *place = who->as_place()) {
		hurt(place, hit, by);
		return;
	}
	if (Creature *creature = who->as_creature(); creature && !(by && by->as_creature())) { // from now on it deals with this town
		creature->town = this;
		creature->group->town = creature->group->base || creature->group->raids ? creature->group->town : this;
	}
	if (Dwelling *dwelling = who->as_dwelling()) {
		hurt(dwelling, hit, by);
		return;
	}
	const bool behind = by && is_behind(who, by->get_position());
	double defence = behind ? who->get_open_defence() * (double)Rules::get("squads")["from_behind"] : who->get_stat(Fighter::DEFENCE), covered = 1;
	if (const Person *person = who->as_person(); person && person->formed && !behind) {
		defence *= 1 + (person->steadied ? person->get_bonus("steady") : 0.0);
		if (person->walled) {
			const Dictionary wall = Dictionary(Array(Rules::get("squads")["formations"])[Squad::WALL])["wall"];
			defence *= 1 + (double)wall["defence"] + person->get_bonus("wall");
			covered = hit.weapon == "bow" ? (double)wall["arrows"] : 1.0;
		}
	}
	double part = hit.plain ? 1.0 : covered * 100 / (100 + defence);
	if (const Creature *creature = who->as_creature()) {
		for (const Ability *ability : creature->kind->abilities) { // hard scales, or a firm stand
			if (!ability->less.is_empty() && (ability->when != Ability::FIGHTING || creature->stage == Creature::FIGHTING)) {
				part *= 1 - (double)ability->less.get(hit.weapon, ability->less.get("all", 0));
			}
		}
	}
	if (const Person *person = who->as_person(); person && !hit.plain) {
		part *= (1 - get_armour(person)) * (stands_on_wall(person) ? 1 - (double)Rules::get("wall_walk")["cover"] : 1.0);
	}
	who->health -= hit.points * part;
	who->quiet = 0;
	if (by) {
		by->quiet = 0;
	}
	changed = true;
	Creature *creature = who->as_creature();
	if (creature) {
		react(creature, by);
	} else {
		Person *person = who->as_person();
		Creature *thief = by ? by->as_creature() : nullptr;
		if (thief && thief->is_alive() && thief->kind->steals && thief->loot_amount == 0 && person->load_amount > 0) {
			steal(thief, person); // before they drop it to fight
		}
		react(person, by);
	}
	if (by && by->as_creature() && by->can_be_hurt()) {
		follow_hit(by->as_creature(), who);
	}
}

/// The creatures near a place that people have to fear at this moment, and everyone of the other town.
std::vector<Fighter *> Town::find_enemies(const Vector3 &near, float reach) const {
	std::vector<Fighter *> found = find_rivals(near, reach);
	for (const std::unique_ptr<Creature> &creature : creatures) {
		const bool fights = is_attacker(creature.get()) || (creature->stage == Creature::RAIDING && creature->group->base) || creature->stage == Creature::SCOUTING;
		if (creature->group->is_friend() || creature->group->leaves) {
			continue;
		}
		if (creature->is_alive() && (fights || (creature->kind->is_dangerous() && creature->stage != Creature::FLEEING)) && creature->get_position().distance_to(near) < reach) {
			found.push_back(creature.get());
		}
	}
	std::sort(found.begin(), found.end(), [&](const Fighter *a, const Fighter *b) { return a->get_position().distance_squared_to(near) < b->get_position().distance_squared_to(near); });
	return found;
}

// What people do

void Town::attack(const std::vector<Person *> &everyone, const std::vector<Fighter *> &enemies) {
	std::vector<Person *> group;
	std::vector<Squad *> whole;
	const bool prey = std::any_of(enemies.begin(), enemies.end(), [](Fighter *enemy) { return enemy->as_creature() && enemy->as_creature()->kind->mode == CreatureKind::RUN; });
	for (Person *person : everyone) { // whole groups follow their plan, the others go each alone
		Squad *squad = prey ? nullptr : person->squad;
		if (squad && std::find(whole.begin(), whole.end(), squad) != whole.end()) {
			continue;
		}
		const std::vector<Person *> members = squad ? get_members(squad) : std::vector<Person *>();
		if (squad && std::all_of(members.begin(), members.end(), [&](const Person *member) { return std::find(everyone.begin(), everyone.end(), member) != everyone.end(); })) {
			whole.push_back(squad);
		} else {
			group.push_back(person);
		}
	}
	for (Squad *squad : whole) {
		form_up(squad);
		squad->targets = enemies;
		squad->called = squad->retreats = squad->met = squad->baited = false;
		squad->waits = squad->met_for = 0;
		for (Person *person : get_members(squad)) {
			person->detour = 0;
			person->on_own = person->recovers = false;
			stand_down(person);
		}
	}
	if (!whole.empty()) {
		const Squad *squad = whole[0];
		const String plan = Dictionary(Array(Rules::get("squads")["plans"])[squad->plan])["name"];
		tell(whole.size() > 1 ? vformat("%d groups attack", (int)whole.size()) : squad->formation == Squad::ALONE ? vformat("Group %d attacks, each alone", squad->number) : vformat("Group %d attacks. Plan: %s", squad->number, plan.to_lower()));
	}
	if (group.empty()) {
		return;
	}
	const int most = (group.size() + enemies.size() - 1) / enemies.size(); // for each of them
	std::vector<int> chosen(enemies.size(), 0);
	int going = 0;
	for (Person *person : group) {
		if (person->gone || person->refusing) {
			continue;
		}
		if (person->school_days > 0 || person->task == "idle") {
			assign({ person }, "idle");
		}
		person->steps.clear();
		person->gathering = person->recovers = false;
		person->on_own = person->formed;
		size_t best = 0;
		float least = 1e9;
		for (size_t i = 0; i < enemies.size(); i++) {
			const float away = enemies[i]->get_position().distance_to(person->get_position()) + (chosen[i] >= most ? 1000 : 0);
			if (away < least) {
				least = away;
				best = i;
			}
		}
		chosen[best]++;
		begin_fight(person, enemies[best], true);
		going++;
	}
	const Creature *creature = enemies[0]->as_creature();
	const String name = enemies.size() == 1 && !creature ? (enemies[0]->as_person() ? Person::with_article(String("enemy ") + enemies[0]->as_person()->title.to_lower()) : String("a building")) : enemies.size() == 1 ? Person::with_article(creature->kind->name.to_lower()) : vformat("%d enemies", (int)enemies.size());
	tell(going == 0 ? String("They refuse to fight. Morale is too low") : going == 1 ? "One person attacks " + name : vformat("%d people attack %s", going, name));
}

void Town::begin_fight(Person *person, Fighter *enemy, bool told) {
	leave_order(person);
	set_inside(person, false);
	show_load(person);
	if (person->load_amount > 0 && person->at_once && person->task == "hunt") { // the meat goes on top of it
		person->put_down = true;
		show_items(person);
	} else if (person->load_amount > 0) { // they need their hands
		hold(person, person->load, 0);
	}
	person->delivering = person->gathering = person->runs = false;
	person->place = person->store = nullptr;
	person->stage = Person::FIGHTING;
	person->enemy = enemy;
	person->was_told = told;
	person->post = person->get_position();
	person->way.clear();
	person->corner = 0;
	person->look_again = person->stuck = 0;
	person->blow = 0;
	person->landed = true;
	person->has_begun = true;
	person->trouble = "";
	changed = true;
}

/// Looks for another enemy, or goes back to work.
void Town::end_fight(Person *person) {
	if (person->formed) { // the next one is for their group to say
		person->on_own = false;
		stand_down(person);
		return;
	}
	const Vector3 here = person->get_position();
	Fighter *last = person->enemy;
	const bool hunted = person->task == "hunt" && person->source;
	person->enemy = nullptr;
	if (!hunted) {
		std::vector<Fighter *> others = find_enemies(here, get_rules()["guard_sight"]);
		if (Place *next = person->was_told && last && last->as_place() ? find_rival_place(here, get_rules()["next_building"]) : nullptr) {
			others.push_back(next); // they go on until nothing is left there
		}
		for (Fighter *other : others) {
			const Creature *creature = other->as_creature();
			const bool near_post = other->get_position().distance_to(person->post) < (double)get_rules()["people_follow"] || (person->was_told && !creature);
			if (other != last && near_post && (!creature || ((person->was_told || !is_at_home(creature)) && (creature->stage == Creature::FIGHTING || person->was_told)))) {
				const Vector3 post = person->post;
				begin_fight(person, other, person->was_told);
				person->post = post;
				return;
			}
		}
	}
	if (person->was_told && take_step(person)) {
		return;
	}
	person->home = person->was_told ? here : person->home;
	decide(person);
}

/// How far someone's weapon reaches.
double Town::get_reach(const Person *person, const Dictionary &weapon) const {
	return person->get_reach(weapon) * (1 + (weapon.has("shoots") ? get_effect("arrows") : 0.0));
}

/// What one of their blows does, with what the forge makes of their weapon.
double Town::get_damage(const Person *person, const Dictionary &weapon) const {
	return person->get_damage(weapon) * (person->held.is_empty() ? 1.0 : get_item_bonus());
}

/// The share of a hit that their armour takes away.
double Town::get_armour(const Person *person) const {
	return person->armour.get_stops() * get_item_bonus();
}

void Town::fight(Person *person, double delta) {
	Fighter *enemy = person->enemy;
	Creature *creature = enemy->as_creature();
	const Dictionary rules = get_rules();
	const Vector3 here = person->get_position(), goal = enemy->get_position();
	const bool stays = person->on_walls && !person->was_told && person->is_up(); // they only shoot, and don't leave the wall
	if (stays && (person->held.kind != "bow" || !enemy->can_be_hurt() || find_wall_target(person) == nullptr)) {
		decide(person);
		return;
	}
	const bool prey = creature && creature->kind->mode == CreatureKind::RUN;
	const bool too_far = !person->was_told && !person->formed && (here.distance_to(person->post) > (double)rules["people_follow"] || is_at_home(creature) || (creature && !creature->kind->is_boss() && find_ruler(here)));
	const bool ran_away = creature && creature->stage == Creature::FLEEING && !prey && here.distance_to(goal) > (double)rules["guard_sight"];
	if (!enemy->can_be_hurt() || too_far || ran_away || person->stuck > (double)rules["stuck_seconds"]) {
		if (person->stuck > 0 && person->was_told) {
			tell("Someone can't get to the enemy");
			person->was_told = false;
		}
		end_fight(person);
		return;
	}
	Dictionary weapon = person->get_weapon();
	if (weapon.has("shoots") && !prey && !stays && here.distance_to(goal) < (double)weapon["close"] + enemy->get_girth()) { // too near for a bow
		weapon = Dictionary(rules["weapons"])["knife"];
	}
	const double hasty = person->get_bonus(weapon.has("shoots") ? "shots" : "strikes");
	const double seconds = (double)weapon["seconds"] / (1 + hasty);
	if (stays && Vector2(goal.x - here.x, goal.z - here.z).length() > get_reach(person, weapon) + enemy->get_girth()) {
		person->enemy = find_wall_target(person); // another one is nearer now
		return;
	}
	if (person->blow <= 0 && stays_put(person) && here.distance_to(goal) > get_reach(person, weapon) + enemy->get_girth() + 0.3) {
		stand_down(person);
		return;
	}
	if (person->blow <= 0 && !stays && !close_in(person, get_reach(person, weapon), get_speed(person) * (prey ? 1.0 : (double)rules["run"]), delta)) {
		const String gait = person->is_held() ? "idle" : prey ? "walk" : "run";
		if (person->node->get_animation() != gait) {
			person->node->set_animation(gait);
		}
		return;
	}
	make_room(person, delta);
	face(person, goal, delta);
	person->quiet = 0;
	if (person->is_blinded()) {
		if (person->node->get_animation() != String("idle")) {
			person->node->set_animation("idle");
		}
		person->blow = 0;
		return;
	}
	switch (swing(person, delta, seconds, weapon["lands"])) {
		case BEGINS:
			person->node->set_animation(weapon["animation"]);
			person->node->set_animation_time(0);
			break;
		case LANDS: {
			Hit hit;
			hit.weapon = weapon["animation"] == String("quarrel") ? String() : weapon.has("shoots") || person->held.kind != String("bow") ? person->held.kind : String("knife");
			if (prey) { // hunters know where to hit those that only run
				hit.points = (double)Rules::get("hunting")["hit"] * person->get_stat(Fighter::STRENGTH) / 10 * get_rate(person, "hunt");
			} else {
				hit.points = get_damage(person, weapon) * (1 + (creature ? person->get_bonus("slays") : 0.0));
			}
			if (weapon.has("shoots")) {
				shoot(here + Vector3(0, HAND, 0), enemy, hit, person);
			} else if (!(creature && creature->is_out_of_reach()) && here.distance_to(goal) < get_reach(person, weapon) + enemy->get_girth() + SLACK) {
				hurt(enemy, hit, person);
			}
			break;
		}
		case NOTHING:
			break;
	}
}

/// What someone does who was hurt.
void Town::react(Person *person, Fighter *by) {
	Creature *creature = by ? by->as_creature() : nullptr;
	const Person *rival = by ? by->as_person() : nullptr;
	const String name = creature ? Person::with_article(creature->kind->name.to_lower()) : rival ? "an enemy " + rival->title.to_lower() : String("an enemy");
	if (person->health <= 0) {
		person->health = 0;
		alarm = person->get_position();
		alarm_left = 6;
		if (creature) {
			creature->group->kills++;
			if (Invasion *invasion = find_invasion(creature)) {
				invasion->kills++;
			}
		}
		if (rival) {
			rival->town->beat_rival(person);
		}
		die(person, Person::begin_sentence(name) + " has killed " + get_about(person));
		return;
	}
	if (!creature && !get_rival()) {
		return;
	}
	alarm = person->get_position();
	alarm_left = 6;
	if (alarm_quiet <= 0) {
		tell(Person::begin_sentence(name) + " attacks " + get_about(person));
		alarm_quiet = get_rules()["alarm_every"];
	}
	if (!by || !by->can_be_hurt()) { // an arrow from a tower. Only the brave stay
		if (!person->enemy && !person->is_brave() && !person->runs && !person->gathering && !person->breaks_off) {
			run_home(person, person->get_position() * 2 - get_square());
		}
		return;
	}
	call_help(person->get_position(), by);
	if (person->squad && person->squad->behaviour == Squad::PASSIVE && !person->was_told) {
		if (!person->runs) {
			person->enemy = nullptr;
			run_home(person, by->get_position());
		}
		return;
	}
	if (person->formed && !person->on_own && person->stage == Person::STANDING) {
		person->squad->looks = MIN(person->squad->looks, 0.05); // their group looks at once
		return;
	}
	if (person->enemy) {
		const bool busy = (person->formed && !person->on_own) || (person->enemy->can_be_hurt() && !person->enemy->as_place() && person->get_position().distance_to(person->enemy->get_position()) < 6);
		if (!busy) {
			begin_fight(person, by, person->was_told);
		}
		return;
	}
	if ((person->gathering && !person->runs) || person->breaks_off) {
		return; // the player wants them somewhere else
	}
	if (person->on_walls && person->is_up()) {
		return; // those with a bow shoot, see advance_walls()
	}
	const bool slower = person->runs && get_speed(person) * (double)get_rules()["run"] < (creature ? get_speed(creature) : 0.0);
	if (person->is_brave() || slower) { // no use to run from something faster
		begin_fight(person, by, false);
	} else if (!person->runs) {
		run_home(person, by->get_position());
	}
}

/// Away from an enemy, to where others can help. They go back to work after a while.
void Town::run_home(Person *person, const Vector3 &from) {
	const Vector3 here = person->get_position();
	const Place *best = nullptr;
	for (const std::unique_ptr<Place> &place : places) {
		const String kind = place->node->get_kind();
		if (place->built && (kind == "town_centre" || kind == "camp" || kind == "barracks") && place->node->get_position().distance_to(here) > 12) {
			best = !best || place->node->get_position().distance_to(here) < best->node->get_position().distance_to(here) ? place.get() : best;
		}
	}
	std::vector<Vector3> taken = get_taken_places({ person });
	const Vector3 home = person->home, away = (here - from).normalized();
	gather(person, find_room(best ? get_door(best) : here + away * 25, taken));
	person->home = person->task == "idle" ? person->home : home; // whoever has no work stays there
	person->runs = true;
	person->node->set_animation("run");
}

/// Those who guard, train or have nothing to do come, the nearest first, until they are enough.
void Town::call_help(const Vector3 &place, Fighter *enemy) {
	Creature *creature = enemy->as_creature();
	if (is_at_home(creature)) {
		return;
	}
	const Dictionary rules = get_rules();
	const bool dares = creature && creature->kind->is_boss() && !territory.has(place); // only those who are there help someone in the area of a boss
	const double reach = rules[dares ? "guard_sight" : "help_reach"];
	double danger = 0, help = 0;
	int count = 0; // of the enemies
	if (!creature) { // all of them who are there, and a building is as hard as some people
		danger = enemy->as_place() ? 1e9 : 0;
		for (Fighter *other : find_rivals(enemy->get_position(), rules["guard_sight"])) {
			danger += other->as_person() && other->as_person()->is_brave() ? measure_strength(other->as_person()) : 0.0;
			count++;
		}
		danger = MAX(danger, enemy->as_person() ? measure_strength(enemy->as_person()) : 0.0);
	}
	for (const std::unique_ptr<Creature> &other : creatures) {
		if (!creature) {
			break;
		}
		if (creature->stage == Creature::SCOUTING && other.get() != creature) {
			continue; // it is alone
		}
		if (other->group == creature->group && other->is_alive() && (other.get() == creature || creature->group->stage <= 0 || other->stage == Creature::FIGHTING)) {
			danger += measure_strength(other.get());
			count++;
		}
	}
	double wanted = dares ? 1e9 : danger * (double)rules["help_power"]; // against a boss all of them are needed
	std::vector<Person *> free;
	for (const std::unique_ptr<Person> &person : people) {
		const float away = person->get_position().distance_to(place);
		const bool is_there = person->enemy && away < (double)rules["guard_sight"];
		if (is_there) {
			help += measure_strength(person.get());
		} else if (can_help(person.get()) && away < (person->squad ? MIN(reach, (double)rules["guard_sight"]) : reach)) { // groups come together, see call_town()
			free.push_back(person.get());
		}
	}
	if (territory.has(place) || territory.get_distance_to_border(place) < 40) {
		call_town(place, enemy, danger, help, count);
		wanted = alert == 1 ? 0 : wanted; // they are strong enough
	}
	std::sort(free.begin(), free.end(), [&](const Person *a, const Person *b) { return a->get_position().distance_squared_to(place) < b->get_position().distance_squared_to(place); });
	for (Person *person : free) {
		if (help >= wanted) {
			return;
		}
		help += measure_strength(person);
		begin_fight(person, enemy, false);
		person->post = place;
	}
}

/// Whether someone can leave what they do to fight for others.
bool Town::can_help(const Person *person) {
	const bool ready = person->task == "patrol" || person->task == "idle" || person->task.begins_with("train_");
	return ready && !person->formed && !person->recovers && !(person->squad && person->squad->behaviour == Squad::PASSIVE) && !person->on_walls && person->is_brave() && !person->enemy && !person->at_once && !person->gone && !person->refusing && person->school_days <= 0 && (!person->gathering || person->runs) && person->get_health_share() > 0.3;
}

/// Guards go for what they see, when they are strong enough together.
void Town::look_for_enemies() {
	const Dictionary rules = get_rules();
	for (const std::unique_ptr<Person> &one : people) {
		Person *person = one.get();
		if (!can_help(person)) {
			continue;
		}
		const Vector3 here = person->get_position();
		for (Fighter *enemy : find_enemies(here, rules["guard_sight"])) {
			Creature *creature = enemy->as_creature();
			if (!creature) {
				call_help(here, enemy);
				if (person->enemy) {
					break;
				}
				continue;
			}
			if (!is_attacker(creature) && !(person->squad && person->squad->behaviour <= Squad::AGGRESSIVE) && (person->task != "patrol" || (creature->stage != Creature::SCOUTING && !territory.has(creature->get_position())))) {
				continue; // nobody goes out to look for them
			}
			if (creature->kind->is_boss() && !territory.has(creature->get_position())) {
				continue;
			}
			call_help(here, creature);
			if (person->enemy) {
				break;
			}
		}
	}
}

/// Out of a fight wounds heal, faster for those who rest.
void Town::heal(double seconds) {
	const Dictionary rules = get_rules();
	const double days = seconds / (double)Rules::data()["day_seconds"] * (has_building("house_of_healing") ? (double)Rules::get_building("house_of_healing")["heals"] : 1.0);
	for (const std::unique_ptr<Person> &person : people) {
		person->quiet += seconds;
		const double full = person->get_stat(Fighter::HEALTH);
		if (person->quiet > (double)rules["heal_after"] && person->health < full) {
			const bool rests = person->stage == Person::RESTING || person->inside;
			person->health += full * days * (double)rules[rests ? "heal_resting" : "heal"];
		}
		person->health = MIN(person->health, full);
	}
	const Dictionary wild = Rules::get("wild");
	for (const std::unique_ptr<Creature> &creature : creatures) {
		creature->quiet += creature->town == this ? seconds : 0.0;
		if (creature->town == this && creature->is_alive() && creature->quiet > (double)wild["heal_after"]) {
			const double full = creature->get_stat(Fighter::HEALTH);
			creature->health = MIN(creature->health + full * (double)wild["heal"] * seconds, full);
		}
	}
}

double Town::get_speed(const Person *person) const {
	const Dictionary rules = Rules::get("walking");
	if (person->is_held()) {
		return 0;
	}
	const bool on_roads = paved_share >= (double)rules["paved_share"] && territory.has(person->node->get_position());
	return ((double)rules["speed"] + (double)rules["per_speed_point"] * person->get_stat(Fighter::SPEED)) * (1 + person->get_bonus("walk")) * (1 - person->armour.get_slower()) * (on_roads ? 1 + (double)rules["paved_faster"] : 1.0);
}

double Town::get_speed(const Creature *creature) const {
	const Dictionary rules = Rules::get("walking");
	if (creature->is_held()) {
		return 0;
	}
	return ((double)rules["speed"] + (double)rules["per_speed_point"] * creature->get_stat(Fighter::SPEED)) * (double)Rules::get("wild")["run"];
}
