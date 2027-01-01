// Groups that fight together: where everyone stands, and whom they go for.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>
#include <map>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const float TOUCHING = 3.6; // whoever is so near is fought in any case
const float LAGGING = 9; // the front waits for those who are so far from their spots

Dictionary get_rules() {
	return Rules::get("squads");
}

Dictionary get_formation(int formation) {
	return Array(get_rules()["formations"])[formation];
}

Dictionary get_behaviour(const Squad *squad) {
	return Array(get_rules()["behaviours"])[squad->behaviour];
}

float get_turn(const Vector3 &way) {
	return Math::atan2(-way.x, -way.z);
}

float get_distance(const Vector3 &a, const Vector3 &b) {
	return Vector2(a.x - b.x, a.z - b.z).length();
}

Vector3 get_middle(const std::vector<Person *> &group) {
	Vector3 sum;
	for (const Person *person : group) {
		sum += person->get_position() / group.size();
	}
	return Vector3(sum.x, 0, sum.z);
}

bool is_in(const std::vector<Person *> &group, const Person *person) {
	return std::find(group.begin(), group.end(), person) != group.end();
}

bool shoots(const Person *person) {
	return person->get_weapon().has("shoots");
}

/// Whether the group itself decides what someone does now.
bool is_led(const Person *person) {
	return person->formed && !person->on_own && !person->refusing && person->school_days <= 0 && (person->stage == Person::STANDING || person->stage == Person::FIGHTING);
}

/// A shield in the front row, and who pushes forward with them.
bool is_front(const Person *person) {
	const int role = Town::get_role(person);
	return role == Squad::FRONT || role == Squad::COVER || (role == Squad::FLANK && person->squad->plan != Squad::GO_ROUND);
}

} // namespace

// Who belongs together

std::vector<Person *> Town::get_members(const Squad *squad) const {
	std::vector<Person *> members;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->squad == squad) {
			members.push_back(person.get());
		}
	}
	return members;
}

/// The one that these people are, all of them and nobody else. Or nullptr.
Squad *Town::find_squad(const std::vector<Person *> &group) const {
	Squad *squad = group.empty() ? nullptr : group[0]->squad;
	const bool alike = squad && std::all_of(group.begin(), group.end(), [&](const Person *person) { return person->squad == squad; });
	return alike && get_members(squad).size() == group.size() ? squad : nullptr;
}

/// Makes one of them when they are not one yet. They take over what the first of them was told.
Squad *Town::take_squad(const std::vector<Person *> &group) {
	if (Squad *squad = find_squad(group)) {
		return squad;
	}
	int number = 1;
	while (std::any_of(squads.begin(), squads.end(), [&](const std::unique_ptr<Squad> &squad) { return squad->number == number; })) {
		number++;
	}
	squads.push_back(std::make_unique<Squad>());
	Squad *squad = squads.back().get();
	if (const Squad *before = group[0]->squad) {
		squad->formation = before->formation;
		squad->behaviour = before->behaviour;
		squad->plan = before->plan;
		squad->on_call = before->on_call;
	}
	squad->number = number;
	squad->place = squad->post = get_middle(group);
	squad->turn = squad->goal_turn = get_turn(squad->place - get_square());
	for (Person *person : group) {
		person->squad = squad;
	}
	forget_empty_squads();
	return squad;
}

/// Kept, because a screen may still show them.
void Town::forget_empty_squads() {
	for (size_t i = squads.size(); i > 0; i--) {
		const Squad *squad = squads[i - 1].get();
		if (std::none_of(people.begin(), people.end(), [squad](const std::unique_ptr<Person> &person) { return person->squad == squad; })) {
			disbanded_squads.push_back(std::move(squads[i - 1]));
			squads.erase(squads.begin() + i - 1);
		}
	}
	changed = true;
}

void Town::leave_squads(const std::vector<Person *> &group) {
	for (Person *person : group) {
		const bool stood = person->formed;
		person->squad = nullptr;
		person->role = Squad::BY_WEAPON;
		person->formed = person->on_own = person->walled = false;
		if (stood && !person->gone) {
			person->enemy = nullptr;
			decide(person);
		}
	}
	forget_empty_squads();
}

int Town::get_role(const Person *person) {
	if (person->role != Squad::BY_WEAPON) {
		return person->role;
	}
	if (person->held.kind == "shield") {
		return Squad::COVER;
	}
	if (shoots(person)) {
		return Squad::DISTANCE;
	}
	return person->title == "Priest" ? Squad::FOLLOW : person->get_class().is_rider() ? Squad::FLANK : Squad::FRONT;
}

void Town::set_role(const std::vector<Person *> &group, int role) {
	for (Person *person : group) {
		person->role = role;
		if (person->squad) {
			person->squad->shape = 0;
		}
	}
	changed = true;
}

void Town::set_behaviour(const std::vector<Person *> &group, int behaviour) {
	take_squad(group)->behaviour = behaviour;
	changed = true;
}

void Town::set_plan(const std::vector<Person *> &group, int plan) {
	Squad *squad = take_squad(group);
	squad->plan = plan;
	squad->shape = 0;
	squad->waits = 0;
	squad->baited = false;
	for (Person *person : group) {
		person->detour = 0;
	}
	changed = true;
}

void Town::set_on_call(const std::vector<Person *> &group, bool comes) {
	take_squad(group)->on_call = comes;
	changed = true;
}

/// They take their places where they are.
void Town::set_formation(const std::vector<Person *> &group, int formation) {
	Squad *squad = take_squad(group);
	squad->formation = formation;
	squad->shape = 0;
	squad->width = 0;
	if (std::none_of(group.begin(), group.end(), [](const Person *person) { return person->formed; })) {
		squad->place = squad->post = get_middle(group);
		squad->way.clear();
	}
	form_up(squad);
}

/// Everyone leaves what they do and stands with the others.
void Town::form_up(Squad *squad) {
	const std::vector<Person *> members = get_members(squad);
	if (std::none_of(members.begin(), members.end(), [](const Person *person) { return person->formed; })) {
		squad->place = get_middle(members);
		squad->way.clear();
		squad->targets.clear();
		squad->met = squad->called = squad->retreats = false;
	}
	for (Person *person : members) {
		if (person->formed || person->refusing || person->gone) {
			continue;
		}
		leave_school(person);
		stop_reading(person);
		if (person->on_walls) {
			assign({ person }, "idle"); // who remembers the wall
		}
		person->steps.clear();
		person->gathering = person->runs = person->on_own = person->recovers = false;
		person->enemy = nullptr;
		person->formed = true;
		person->spot = person->get_position();
		decide(person);
	}
	share_items(); // those who worked take a weapon
	squad->shape = 0;
	squad->looks = 0;
	changed = true;
}

/// They go back to what they did before they stood together. Their choices are kept.
void Town::break_up(Squad *squad) {
	for (Person *person : get_members(squad)) {
		if (person->formed) {
			person->formed = person->on_own = person->walled = false;
			person->enemy = nullptr;
			person->home = person->get_position();
			decide(person);
		}
	}
	squad->targets.clear();
	squad->way.clear();
	squad->met = squad->called = squad->retreats = false;
	share_items(); // tools for their work
	changed = true;
}

// Where they stand

/// Gives everyone a spot: shields and swords in front, then the archers, then those who follow.
/// Nobody crosses the way of another if it can be helped.
void Town::arrange(Squad *squad, std::vector<Person *> members, bool fights) const {
	const int formation = squad->formation == Squad::MARCH && fights ? Squad::LINE : squad->formation;
	const Dictionary rules = get_formation(formation);
	const float beside = rules["beside"], between = rules["rows"];
	if (formation == Squad::ALONE) {
		for (size_t i = 0; i < members.size(); i++) {
			members[i]->slot = Vector3(beside * 0.75 * Math::sqrt((float)i), 0, 0).rotated(UP, i * 2.4);
		}
		return;
	}
	std::vector<Person *> front, archers, behind, sides;
	for (Person *person : members) {
		const int role = get_role(person);
		person->flanks = false;
		if (role == Squad::DISTANCE) {
			archers.push_back(person);
		} else if (role == Squad::FOLLOW) {
			behind.push_back(person);
		} else if (role == Squad::FLANK && squad->plan == Squad::GO_ROUND) {
			sides.push_back(person);
		} else {
			front.push_back(person);
		}
	}
	std::stable_sort(front.begin(), front.end(), [](const Person *a, const Person *b) { return get_role(a) == Squad::COVER && get_role(b) != Squad::COVER; });
	if (squad->plan == Squad::GO_ROUND && sides.empty() && front.size() >= 3) { // a third of the front, without the shields
		for (size_t wanted = front.size() / 3; wanted > 0 && get_role(front.back()) != Squad::COVER; wanted--) {
			sides.push_back(front.back());
			front.pop_back();
		}
	}
	const auto get_side = [&](const Person *person) { return (person->get_position() - squad->place).rotated(UP, -squad->turn).x; };
	float back = 0, widest = 0;
	const int wide = formation != Squad::MARCH && squad->width > 0 ? MAX((int)(squad->width / beside) + 1, 1) : (int)rules["wide"];
	const auto fill = [&](const std::vector<Person *> &group) {
		for (size_t first = 0; first < group.size(); first += wide) {
			std::vector<Person *> row(group.begin() + first, group.begin() + MIN(first + wide, group.size()));
			std::stable_sort(row.begin(), row.end(), [&](const Person *a, const Person *b) { return get_side(a) < get_side(b); });
			for (size_t i = 0; i < row.size(); i++) {
				row[i]->slot = Vector3((i - (row.size() - 1) / 2.0f) * beside, 0, back);
			}
			widest = MAX(widest, (row.size() - 1) * beside / 2);
			back += between;
		}
	};
	fill(front);
	if (formation != Squad::MARCH) {
		back = front.empty() ? 0 : MAX(back, (float)rules["archers"]);
	}
	fill(archers);
	if (formation != Squad::MARCH && !behind.empty()) {
		back = MAX(back, (float)get_rules()["follow_back"]);
	}
	fill(behind);
	for (size_t i = 0; i < sides.size(); i++) {
		sides[i]->flanks = true;
		sides[i]->slot = Vector3(widest + 5 + (i % 2) * beside, 0, (i / 2) * between - 1);
	}
}

Vector3 Town::get_spot(const Squad *squad, const Person *person) const {
	return paths.get_open_place(squad->place + person->slot.rotated(UP, squad->turn));
}

/// Where everyone of a whole group would stand there.
std::vector<Vector3> Town::plan_spots(const std::vector<Person *> &group, const Vector3 &goal, float turn, float width) const {
	const Squad *squad = find_squad(group);
	std::vector<Vector3> spots;
	if (!squad || squad->formation == Squad::ALONE) {
		return spots;
	}
	Squad planned = *squad;
	planned.place = goal;
	planned.turn = turn;
	planned.width = width;
	std::vector<Vector3> before;
	for (const Person *person : group) {
		before.push_back(person->slot);
	}
	arrange(&planned, group, false);
	for (size_t i = 0; i < group.size(); i++) {
		spots.push_back(get_spot(&planned, group[i]));
		group[i]->slot = before[i];
	}
	return spots;
}

/// Sends the middle of their front somewhere. Returns false when there is no way.
bool Town::lead(Squad *squad, const Vector3 &goal) {
	squad->way = paths.find(squad->place, goal);
	squad->corner = 0;
	return !squad->way.empty() && squad->way.back().distance_to(goal) < 6;
}

/// Groups that are selected as a whole go there in formation, side by side. The others only walk there, and in a
/// battle they come back to their group afterwards. The player can draw where they look and how wide they stand.
void Town::march(const std::vector<Person *> &group, const Vector3 &goal, bool drawn, float turn, float width) {
	std::vector<Squad *> whole;
	std::vector<Person *> others;
	for (Person *person : group) {
		if (person->gone) {
			continue;
		}
		Squad *squad = person->squad;
		if (squad && std::find(whole.begin(), whole.end(), squad) != whole.end()) {
			continue;
		}
		const std::vector<Person *> members = squad ? get_members(squad) : std::vector<Person *>();
		const bool all = squad && squad->formation != Squad::ALONE && std::all_of(members.begin(), members.end(), [&](const Person *member) { return is_in(group, member); });
		if (all) {
			whole.push_back(squad);
		} else {
			others.push_back(person);
		}
	}
	std::vector<Person *> walking;
	for (Person *person : others) {
		if (person->formed && person->squad && (person->squad->met || !person->squad->targets.empty())) {
			gather(person, paths.get_open_place(goal));
		} else {
			walking.push_back(person);
		}
	}
	if (!walking.empty()) {
		gather(walking, goal);
	}
	if (whole.empty()) {
		return;
	}
	if (!drawn) {
		turn = get_turn(goal - get_middle(get_members(whole[0])));
	}
	// More than one stand beside each other, from the left to the right.
	std::vector<float> widths;
	float sum = 0;
	for (const Squad *squad : whole) {
		const Dictionary rules = get_formation(squad->formation);
		const int count = MIN((int)get_members(squad).size(), (int)rules["wide"]);
		widths.push_back(drawn && width > 0 ? width / whole.size() : count * (float)rules["beside"]);
		sum += widths.back() + 3;
	}
	float left = -sum / 2;
	for (size_t i = 0; i < whole.size(); i++) {
		Squad *squad = whole[i];
		const float aside = whole.size() == 1 ? 0 : left + (widths[i] + 3) / 2;
		left += widths[i] + 3;
		form_up(squad);
		squad->targets.clear();
		squad->met = squad->baited = squad->retreats = squad->called = false;
		squad->width = drawn && width > 0 ? widths[i] : 0;
		squad->post = paths.get_open_place(goal + Vector3(aside, 0, 0).rotated(UP, turn));
		squad->goal_turn = turn;
		squad->turn = get_distance(squad->post, squad->place) > 4 ? get_turn(squad->post - squad->place) : turn;
		squad->shape = 0;
		for (Person *person : get_members(squad)) { // also out of a fight
			person->detour = 0;
			person->on_own = false;
			stand_down(person);
		}
		if (!lead(squad, squad->post)) {
			tell("The group can't get there");
		}
	}
	changed = true;
}

/// Everyone runs to the town centre. Someone who is not the whole group stays there until their wounds are better.
void Town::fall_back(const std::vector<Person *> &group) {
	std::vector<Squad *> done;
	int going = 0;
	for (Person *person : group) {
		Squad *squad = person->squad;
		if (person->gone || (squad && std::find(done.begin(), done.end(), squad) != done.end())) {
			continue;
		}
		const std::vector<Person *> members = squad ? get_members(squad) : std::vector<Person *>();
		if (squad && std::all_of(members.begin(), members.end(), [&](const Person *member) { return is_in(group, member); })) {
			form_up(squad);
			const Place *safe = find_shelter(get_middle(members));
			squad->place = squad->post = safe ? get_door(safe) + Vector3(0, 0, -4).rotated(UP, safe->node->get_rotation().y) : get_square();
			squad->turn = squad->goal_turn = safe ? (float)safe->node->get_rotation().y : squad->turn;
			squad->way.clear();
			squad->targets.clear();
			squad->met = squad->called = false;
			squad->retreats = true;
			squad->shape = 0;
			for (Person *member : members) {
				member->on_own = false;
				stand_down(member);
			}
			done.push_back(squad);
			going += members.size();
			continue;
		}
		person->on_own = false;
		person->enemy = nullptr;
		run_home(person, person->get_position() + (person->get_position() - get_square()));
		person->recovers = true;
		going++;
	}
	if (going > 0) {
		tell(going == 1 ? String("One person falls back") : itos(going) + " people fall back");
	}
	changed = true;
}

/// Leaves a fight and goes back to their spot.
void Town::stand_down(Person *person) {
	if (person->formed && person->stage == Person::FIGHTING) {
		person->enemy = nullptr;
		person->blow = 0;
		person->landed = true;
		person->way.clear();
		person->look_again = 0;
		person->stage = Person::STANDING;
	} else if (person->formed && person->gathering) {
		person->gathering = person->runs = false;
		decide(person);
	}
}

// From second to second

/// Whether nothing stands between two places that are near each other.
bool Town::is_open_between(const Vector3 &from, const Vector3 &to) const {
	const int steps = MAX((int)(from.distance_to(to) / 0.8), 1);
	for (int i = 1; i <= steps; i++) {
		const Vector3 point = from.lerp(to, (float)i / steps);
		if (paths.get_open_place(point) != point) {
			return false;
		}
	}
	return true;
}

/// Goes to their spot and stays there.
void Town::stand(Person *person, double delta) {
	const Squad *squad = person->squad;
	const Dictionary rules = Rules::get("fighting");
	const Vector3 here = person->get_position();
	const bool steps_back = (person->steps_back -= delta) > 0, moving = !squad->way.empty();
	const Vector3 goal = person->spot;
	const float away = get_distance(here, goal);
	if (away < (moving ? 0.02f : 0.35f)) {
		if (person->node->get_animation() != String("idle") && !moving) {
			person->node->set_animation("idle");
		}
		person->way.clear();
		face(person, here + Vector3(0, 0, -5).rotated(UP, squad->turn), delta);
		return;
	}
	const bool hurries = steps_back || squad->retreats || squad->met || squad->called || person->detour > 0 || away > 2.5;
	const double speed = get_speed(person) * (hurries ? (double)rules["run"] : 1.0), step = speed * delta;
	const String gait = person->is_held() ? "idle" : hurries && away > 1.5 ? "run" : "walk";
	if (person->node->get_animation() != gait) {
		person->node->set_animation(gait);
	}
	if (away < 14 && here.y < 0.3 && is_open_between(Vector3(here.x, 0, here.z), goal)) {
		person->way.clear();
		const Vector3 next = here.move_toward(Vector3(goal.x, here.y, goal.z), step);
		if (away > 0.5) {
			face(person, goal, delta);
		}
		person->node->set_position(next);
		return;
	}
	if ((person->look_again -= delta) <= 0 || person->way.empty()) {
		person->look_again = 1.2 * random->randf_range(0.8, 1.2);
		person->way = find_way_from(person, goal);
		person->corner = 0;
	}
	if (!person->way.empty() && follow_way(person, step, delta * 10)) {
		person->way.clear();
	}
}

void Town::advance_squads(double delta) {
	for (const std::unique_ptr<Squad> &one : squads) {
		Squad *squad = one.get();
		std::vector<Person *> members;
		for (const std::unique_ptr<Person> &person : people) {
			if (person->squad == squad && person->formed) {
				members.push_back(person.get());
			}
		}
		if (members.empty()) {
			squad->way.clear();
			squad->targets.clear();
			squad->met = squad->retreats = false;
			continue;
		}
		if ((squad->looks -= delta) <= 0) {
			const double looks = get_rules()["looks"];
			squad->looks = looks * random->randf_range(0.9, 1.1);
			command(squad, members, looks);
		}
		// The front goes as fast as the slowest of them, and waits for those who are behind.
		if (!squad->way.empty()) {
			const Dictionary rules = get_formation(squad->formation);
			double speed = 1e9;
			float lag = 0;
			int counted = 0;
			for (const Person *person : members) {
				if (is_led(person) && person->stage == Person::STANDING) {
					speed = MIN(speed, get_speed(person));
					lag += get_distance(person->get_position(), person->spot);
					counted++;
				}
			}
			speed = (counted > 0 ? speed : 0.0) * (double)rules["pace"] * (squad->called ? (double)Rules::get("fighting")["run"] : 1.0) * (counted > 0 && lag / counted > LAGGING ? 0.2 : 1.0);
			double step = speed * delta;
			while (squad->corner < squad->way.size() && step > 0) {
				const Vector3 ahead = squad->way[squad->corner] - squad->place;
				const float length = ahead.length();
				if (length > 0.1) {
					squad->turn = Math::lerp_angle(squad->turn, get_turn(ahead), (float)MIN(delta * 2.5, 1.0));
				}
				if (length > step) {
					squad->place += ahead / length * step;
					step = 0;
				} else {
					squad->place = squad->way[squad->corner++];
					step -= length;
				}
			}
			if (squad->corner >= squad->way.size()) {
				squad->way.clear();
			}
		} else {
			squad->turn = Math::lerp_angle(squad->turn, squad->goal_turn, (float)MIN(delta * 2.5, 1.0));
		}
		for (Person *person : members) {
			if (person->detour == 0 && person->steps_back <= 0) {
				person->spot = get_spot(squad, person);
			}
		}
	}
}

/// Has someone fight this one, or nobody.
void Town::set_enemy(Person *person, Fighter *enemy, bool told) {
	if (!enemy) {
		if (person->stage == Person::FIGHTING) {
			stand_down(person);
		}
		return;
	}
	if (enemy == person->enemy && person->stage == Person::FIGHTING) {
		return;
	}
	if (person->blow > 0 && !person->landed && person->enemy && person->enemy->can_be_hurt()) {
		return; // first the blow that has begun
	}
	begin_fight(person, enemy, told);
	person->post = person->spot;
}

/// Looks at the enemy, and tells everyone what to do until the next look.
void Town::command(Squad *squad, const std::vector<Person *> &members, double seconds) {
	const Dictionary rules = get_rules(), behaviour = get_behaviour(squad);
	squad->targets.erase(std::remove_if(squad->targets.begin(), squad->targets.end(), [](const Fighter *target) { return !target->can_be_hurt(); }), squad->targets.end());
	const bool told = !squad->targets.empty(), alone = squad->formation == Squad::ALONE;

	// Whom they see
	std::vector<Fighter *> foes = squad->targets;
	if (!squad->retreats) {
		for (Fighter *enemy : find_enemies(squad->place, 45)) {
			Creature *creature = enemy->as_creature();
			if (!creature) { // of the other town
				if (std::find(foes.begin(), foes.end(), enemy) == foes.end()) {
					foes.push_back(enemy);
				}
				continue;
			}
			const bool comes = is_attacker(creature) || creature->stage == Creature::RAIDING;
			const bool sought = (bool)behaviour["seeks"] && !creature->kind->is_boss() && !is_at_home(creature) && creature->get_position().distance_to(squad->place) < (double)Rules::get("fighting")["guard_sight"];
			if ((comes || sought) && std::find(foes.begin(), foes.end(), creature) == foes.end()) {
				foes.push_back(creature);
			}
		}
	}
	const auto get_gap = [](const Vector3 &place, const Fighter *foe) { return get_distance(place, foe->get_position()) - foe->get_girth(); };
	const auto find_nearest = [&](const Vector3 &place, const auto &fits) -> Fighter * {
		Fighter *best = nullptr;
		float least = 1e9;
		for (Fighter *foe : foes) {
			const float gap = get_gap(place, foe);
			if (gap < least && fits(foe)) {
				least = gap;
				best = foe;
			}
		}
		return best;
	};
	const auto anyone = [](const Fighter *) { return true; };
	if (alone && told && squad->way.empty()) { // wherever they are now
		squad->place = get_middle(members);
	}
	Fighter *leader = find_nearest(squad->place, anyone);
	const bool fights = leader && get_gap(squad->place, leader) < 30;

	// New spots when somebody came or is gone, or the choice is another one
	const int64_t shape = 1 + members.size() + 1000 * (squad->formation + 10 * squad->plan + 100 * (fights && squad->formation == Squad::MARCH)) + std::count_if(members.begin(), members.end(), shoots) * 1000000;
	if (shape != squad->shape) {
		squad->shape = shape;
		arrange(squad, members, fights);
		for (Person *person : members) {
			if (person->detour == 0 && person->steps_back <= 0) {
				person->spot = get_spot(squad, person);
			}
		}
	}

	const Dictionary wall = get_formation(squad->formation).get("wall", Dictionary());
	for (Person *person : members) {
		const int shields = wall.is_empty() || !is_led(person) ? 0 : std::count_if(members.begin(), members.end(), [&](const Person *other) { return other->held.kind == "shield" && is_led(other) && get_distance(other->get_position(), person->get_position()) < (double)wall["near"]; });
		person->walled = !wall.is_empty() && shields >= (int)wall["shields"];
		person->steadied = members.size() >= 3;
	}

	if (squad->retreats) {
		float lag = 0;
		for (Person *person : members) {
			if (is_led(person)) {
				set_enemy(person, nullptr, false);
			}
			lag += get_distance(person->get_position(), person->spot) / members.size();
		}
		if (lag < 3) {
			squad->retreats = false;
			tell(vformat("Group %d is back at the town centre", squad->number));
		}
		return;
	}
	if (!leader || (!told && squad->behaviour == Squad::PASSIVE)) {
		const bool over = squad->met || squad->baited;
		squad->met = squad->baited = false;
		squad->waits = squad->met_for = 0;
		for (Person *person : members) {
			if (person->on_own) {
				continue;
			}
			person->detour = 0;
			set_enemy(person, nullptr, false);
		}
		if (over && !squad->called) { // after an attack they stay there, else they go back to their post
			squad->shape = 0;
		}
		if (squad->way.empty() && get_distance(squad->place, squad->post) > 3 && !squad->called) {
			if (!lead(squad, squad->post)) {
				squad->post = squad->place;
			}
		}
		return;
	}

	// Where the group goes
	const Vector3 goal = leader->get_position();
	const float gap = get_gap(squad->place, leader);
	const bool draws = squad->plan == Squad::DRAW_IN && told && !alone;
	squad->met = squad->met || gap < (draws && squad->baited ? 12 : 9);
	squad->met_for = squad->met ? squad->met_for + seconds : 0;
	const float leash = told ? MAX((float)rules["told"], (float)behaviour["met"]) : (float)behaviour[squad->met ? "met" : "follows"];
	float shot = 1e9; // as far as all archers reach from their row
	for (const Person *person : members) {
		if (get_role(person) == Squad::DISTANCE && shoots(person)) {
			shot = MIN(shot, (float)get_reach(person, person->get_weapon()) - (float)get_formation(squad->formation)["archers"] - 1);
		}
	}
	const bool close_fight = std::any_of(foes.begin(), foes.end(), [&](const Fighter *foe) { return std::any_of(members.begin(), members.end(), [&](const Person *person) { return is_front(person) && get_gap(person->get_position(), foe) < 5; }); });
	squad->waits = close_fight ? 0 : squad->waits + (squad->way.empty() ? seconds : 0);
	float near = MAX(MIN((float)rules["waits_near"], shot), 6.0f);
	if (squad->plan == Squad::TOGETHER || squad->called || squad->waits > (double)rules["patience"]) { // nobody comes, so they go closer
		near = 6;
	} else if (draws && !squad->baited) {
		near = rules["bait_near"];
	}
	const bool may_go = told || (squad->plan == Squad::TOGETHER && !alone && get_distance(goal, squad->post) < leash + 6);
	if (alone && told) {
		squad->way.clear();
	} else if (may_go && gap > near) {
		if (!lead(squad, goal) && told && squad->way.empty()) {
			tell("The group can't get to the enemy");
			squad->targets.clear();
			squad->post = squad->place;
			return;
		}
	} else if (told || squad->met) {
		squad->way.clear();
		const float wanted = get_turn(goal - squad->place), other = Math::abs(Math::angle_difference(squad->goal_turn, wanted));
		if (gap > 7 || other > 1.2) { // in the middle of a fight nobody wants to change places
			squad->goal_turn = wanted;
		}
	}
	if (told && !squad->called) {
		squad->post = squad->place;
	}

	// Whom everyone goes for
	std::map<const Fighter *, int> attackers;
	for (const Person *person : members) {
		if (person->enemy) {
			attackers[person->enemy]++;
		}
	}
	const auto is_crowded = [&](const Fighter *foe) { return attackers[foe] >= 3 + (int)(foe->get_girth() * 5); };
	const auto hits_friend = [&](const Fighter *foe) { return foe->enemy && foe->enemy->as_person() && get_gap(foe->get_position(), foe->enemy) < 4; };
	const bool has_front = std::any_of(members.begin(), members.end(), is_front);
	for (Person *person : members) {
		person->back_again = MAX(person->back_again - seconds, 0.0);
		if (!is_led(person)) {
			continue;
		}
		const Vector3 here = person->get_position();
		const Dictionary weapon = person->get_weapon();
		const float reach = get_reach(person, weapon);
		const int role = get_role(person);
		Fighter *now = person->enemy, *nearest = find_nearest(here, anyone), *pick = nullptr;
		const float away = get_gap(here, nearest);
		person->baits = false;
		if (alone && told) {
			pick = now && now->can_be_hurt() ? now : find_nearest(here, [&](const Fighter *foe) { return !is_crowded(foe); });
			pick = pick ? pick : nearest;
		} else if (role == Squad::FOLLOW) {
			pick = find_nearest(here, [&](const Fighter *foe) { return foe->enemy == person && get_gap(here, foe) < TOUCHING; });
		} else if (weapon.has("shoots") && (role == Squad::DISTANCE || !is_front(person))) {
			const Array back = rules["steps_back"];
			if (person->steps_back > 0) {
				continue;
			}
			const bool threat = nearest->enemy == person && away < (double)back[0] && !nearest->as_place() && !(nearest->as_creature() && nearest->as_creature()->kind->shoots) && !(nearest->as_person() && shoots(nearest->as_person()));
			if (threat && has_front && person->back_again <= 0) { // behind their friends
				person->back_again = back[2];
				person->steps_back = back[1];
				const Vector3 from = (here - nearest->get_position()).normalized();
				person->spot = paths.get_open_place(here + from * 6 + Vector3(0, 0, 3).rotated(UP, squad->turn));
				stand_down(person);
				continue;
			}
			if (draws && !squad->baited) {
				pick = leader;
				person->baits = squad->way.empty() && gap < (double)rules["bait_near"] + 2;
				if (!person->baits) {
					pick = nullptr;
				}
			} else if (away < (double)weapon["close"]) {
				pick = nearest;
			} else if (get_gap(here, leader) <= reach) { // all arrows go to the same one
				pick = leader;
			} else {
				pick = now && now->can_be_hurt() && get_gap(here, now) <= reach ? now : away <= reach ? nearest : nullptr;
			}
		} else if (person->flanks && !alone) {
			const Vector3 ahead = (goal - squad->place).normalized(), side = ahead.rotated(UP, -Math::PI / 2);
			const Array round = rules["go_round"];
			if (away < 5 || person->detour == 3) {
				person->detour = 3;
				pick = now && now->can_be_hurt() ? now : nearest;
			} else if (person->detour > 0 || squad->met_for > 1.5) {
				const Vector3 corners[] = { goal + side * (float)round[0], goal + side * 5 + ahead * (float)round[1] };
				person->detour = MAX(person->detour, 1);
				if (get_distance(here, paths.get_open_place(corners[person->detour - 1])) < 4) {
					person->detour++;
				}
				if (person->detour < 3) {
					person->spot = paths.get_open_place(corners[person->detour - 1]);
				}
			}
		} else {
			const float home = leash;
			const auto is_allowed = [&](const Fighter *foe) { return home > 0 ? get_gap(person->spot, foe) < home : get_gap(here, foe) <= reach + 0.3; };
			if (now && now->can_be_hurt() && get_gap(here, now) < reach + 2 && (home > 0 || is_allowed(now))) {
				pick = now;
			}
			if (!pick && role == Squad::COVER && home > 0) { // first who goes for those they cover
				pick = find_nearest(here, [&](const Fighter *foe) {
					const Person *ward = foe->enemy ? foe->enemy->as_person() : nullptr;
					return ward && ward->squad == squad && (get_role(ward) == Squad::DISTANCE || get_role(ward) == Squad::FOLLOW) && get_gap(ward->get_position(), foe) < 8 && get_gap(person->spot, foe) < MAX(home, 14.0f);
				});
			}
			if (!pick && away < TOUCHING && (home > 0 || is_allowed(nearest))) {
				pick = nearest;
			}
			if (!pick && home > 0) { // nobody waits while a friend beside them is being hurt
				pick = find_nearest(here, [&](const Fighter *foe) { return hits_friend(foe) && !is_crowded(foe) && get_gap(person->spot, foe) < MAX(home, 18.0f); });
			}
			if (!pick) {
				pick = find_nearest(here, [&](const Fighter *foe) { return is_allowed(foe) && !is_crowded(foe); });
			}
			if (!pick) {
				pick = find_nearest(here, is_allowed);
			}
		}
		if (pick && pick != now) {
			attackers[pick]++;
		}
		set_enemy(person, pick, told);
	}
	if (draws && !squad->baited) { // they saw the archers
		squad->baited = std::any_of(foes.begin(), foes.end(), [&](const Fighter *foe) { return foe->enemy && foe->enemy->as_person() && (get_gap(squad->place, foe) < 20 || std::any_of(members.begin(), members.end(), [&](const Person *person) { return person->baits && get_gap(person->get_position(), foe) < 11; })); });
	}

	// The front stops every enemy who tries to pass.
	for (Fighter *foe : foes) {
		Creature *creature = foe->as_creature();
		if (!creature || creature->kind->shoots || creature->kind->is_boss() || creature->kind->flies || creature->stage != Creature::FIGHTING || !creature->enemy || !creature->enemy->as_person() || get_gap(creature->get_position(), creature->enemy) < creature->kind->reach + 1) {
			continue;
		}
		for (Person *person : members) {
			if (is_led(person) && is_front(person) && person != creature->enemy && person->can_be_hurt() && !person->is_up() && get_gap(person->get_position(), creature) < 3.5) {
				creature->enemy = person;
				creature->look_again = 0;
				break;
			}
		}
	}
}

/// Whether someone fights only from where they stand.
bool Town::stays_put(const Person *person) {
	if (!person->formed || person->on_own || !person->squad || person->squad->formation == Squad::ALONE || person->baits) {
		return person->formed && !person->on_own && person->squad && person->squad->behaviour == Squad::STAND_GROUND && !person->was_told;
	}
	return (get_role(person) == Squad::DISTANCE && person->get_weapon().has("shoots")) || (person->squad->behaviour == Squad::STAND_GROUND && !person->was_told);
}

/// How strong enemies near this one are beside a group: 1 is the same, 2 is twice as strong.
double Town::compare(const std::vector<Person *> &group, Fighter *other) const {
	const Creature *enemy = other->as_creature();
	double ours = 0, theirs = 0;
	for (const Person *person : group) {
		ours += measure_strength(person);
	}
	if (!enemy) {
		for (Fighter *rival : find_rivals(other->get_position(), 20)) {
			theirs += rival->as_person() && rival->as_person()->is_brave() ? measure_strength(rival->as_person()) : 0.0;
		}
		return theirs / MAX(ours, 0.01);
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->is_alive() && creature->group == enemy->group && creature->get_position().distance_to(enemy->get_position()) < MAX(creature->kind->together, 20.0f)) {
			theirs += measure_strength(creature.get());
		}
	}
	return theirs / MAX(ours, 0.01);
}
