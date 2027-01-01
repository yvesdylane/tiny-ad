// Those who guard on top of the walls: up a ladder, along the walls that are linked, and into the towers in an attack.
#include "rules/rules.h"
#include "town/town.h"

#include <algorithm>

using namespace godot;

namespace {

const float HIGH = 3; // no walk on a wall is lower
const float LANE = 0.35; // from the middle, so that those who meet pass each other
const float ELBOWS = 2.4; // between two who look out
const float FROM_END = 1.8; // where they turn round
const int LADDERS_TO_TRY = 8;

Dictionary get_rules() {
	return Rules::get("wall_walk");
}

float get_flat_length(const Vector3 &way) {
	return Vector2(way.x, way.z).length();
}

/// Between the ground and the top.
bool is_on_ladder(const Person *person) {
	if (person->stage != Person::WALKING || person->corner >= person->way.size()) {
		return false;
	}
	return person->way[person->corner].y < 0.1 || (person->corner > 0 && person->way[person->corner - 1].y < 0.1);
}

} // namespace

bool Town::stands_on_wall(const Person *person) {
	return person->is_up() && person->get_position().y > HIGH && !is_on_ladder(person);
}

/// Whether it can do something to someone who may be on a wall.
bool Town::can_reach(const Creature *creature, const Person *person) {
	const float height = person->get_position().y;
	return height < HIGH || creature->kind->shoots || creature->kind->flies || creature->kind->reach > height;
}

// Up and down

/// A ladder needs free ground.
static bool is_foot_free(const TownPaths &paths, const WallWalk &walk, int piece) {
	const Vector3 foot = walk.get_ladder_foot(piece);
	return walk.has_ladder(piece) && paths.get_open_place(foot).distance_to(foot) < 1.5;
}

void Town::show_ladder(Place *place) {
	const int level = place->node->get_level();
	if (!place->ladder) {
		place->ladder = make_building("wall_ladder");
		add_child(place->ladder);
	}
	if (place->ladder->get_level() != level) {
		place->ladder->set_level(level);
	}
	const float aside = place->node->is_short() ? place->node->get_length() * 0.3 : 0.0;
	place->ladder->set_position(place->node->get_position() + Vector3(aside, 0, 0).rotated(Vector3(0, 1, 0), place->node->get_rotation().y));
	place->ladder->set_rotation(place->node->get_rotation());
}

/// From the top of a wall to the nearest ladder and down. Empty for someone on the ground.
std::vector<Vector3> Town::get_way_down(const Vector3 &here) {
	if (here.y < 0.3) {
		return {};
	}
	const Vector3 below = paths.get_open_place(Vector3(here.x, 0, here.z));
	const WallWalk walk(places);
	const int piece = walk.find_under(here);
	if (piece < 0) {
		return { below };
	}
	const float half = walk.get_length(piece) / 2, x = CLAMP(walk.get_x(piece, here), -half, half);
	if (here.y < walk.get_top(piece, x).y - 0.6) { // on the ladder already
		return { below };
	}
	const WallWalk::Ways ways = walk.measure(piece, x);
	int best = -1;
	float least = 1e8;
	for (size_t i = 0; i < walk.pieces.size(); i++) {
		const float length = walk.pieces[i].run == walk.pieces[piece].run ? walk.get_length_to(ways, i, walk.get_ladder_x(i)) : 1e9;
		if (length < least && is_foot_free(paths, walk, i)) {
			least = length;
			best = i;
		}
	}
	if (best < 0) {
		return { below };
	}
	show_ladder(walk.pieces[best].place);
	std::vector<Vector3> way = walk.get_way_to(ways, best, walk.get_ladder_x(best));
	way.push_back(walk.get_ladder_foot(best));
	return way;
}

/// A way on the ground, for people also from the top of a wall. Empty when there is none.
std::vector<Vector3> Town::find_way_from(const Fighter *fighter, const Vector3 &goal) {
	const Vector3 here = fighter->get_position();
	const bool person = fighter->get_body() && dynamic_cast<const Person *>(fighter);
	std::vector<Vector3> way = person ? get_way_down(here) : std::vector<Vector3>();
	const std::vector<Vector3> rest = paths.find(way.empty() ? here : way.back(), goal);
	if (rest.empty()) {
		return rest;
	}
	way.insert(way.end(), rest.begin(), rest.end());
	return way;
}

/// Goes to the nearest ladder that they can get to. Returns false when there is none.
bool Town::climb_wall(Person *person, const WallWalk &walk, int run) {
	const Vector3 here = person->get_position();
	std::vector<int> ladders;
	for (size_t i = 0; i < walk.pieces.size(); i++) {
		if (walk.pieces[i].run == run && is_foot_free(paths, walk, i)) {
			ladders.push_back(i);
		}
	}
	std::sort(ladders.begin(), ladders.end(), [&](int a, int b) { return walk.get_ladder_foot(a).distance_squared_to(here) < walk.get_ladder_foot(b).distance_squared_to(here); });
	for (size_t i = 0; i < ladders.size() && i < LADDERS_TO_TRY; i++) {
		const int piece = ladders[i];
		const Vector3 foot = walk.get_ladder_foot(piece), top = walk.get_top(piece, walk.get_ladder_x(piece));
		std::vector<Vector3> way = find_way_from(person, foot);
		if (way.empty() || way.back().distance_to(foot) > 2) {
			continue;
		}
		way.push_back(foot);
		way.push_back(top);
		person->way = way;
		person->corner = 0;
		person->facing = top + walk.get_front(piece) * 10;
		person->wall_behind = walk.joints[walk.pieces[piece].joints[random->randi() % 2]].place;
		show_ladder(walk.pieces[piece].place);
		begin_walk(person);
		return true;
	}
	return false;
}

// The orders

void Town::patrol_wall(const std::vector<Person *> &all, Place *place, bool later) {
	std::vector<Person *> group;
	for (Person *person : all) {
		if (person->gone) {
			continue;
		}
		if (later && !is_free(person)) {
			push_step(person, { place->node->get_position(), nullptr, place, true });
		} else {
			group.push_back(person);
		}
	}
	if (group.empty()) {
		return;
	}
	const WallWalk walk(places);
	const int piece = walk.find(place);
	if (piece < 0) {
		tell(place->built ? "No finished wall is joined to this tower" : "This wall is not ready yet");
		return;
	}
	const int most = walk.get_room(piece);
	int others = 0;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->on_walls && std::find(group.begin(), group.end(), person.get()) == group.end()) {
			const int guarded = walk.find(person->chosen_place);
			others += guarded >= 0 && walk.pieces[guarded].run == walk.pieces[piece].run;
		}
	}
	const int room = MAX(most - others, 0), wanted = group.size();
	if (room == 0) {
		tell(vformat("This wall is full. It has room for %d", most));
		return;
	}
	const Vector3 goal = place->node->get_position();
	std::sort(group.begin(), group.end(), [&](const Person *a, const Person *b) { return a->get_position().distance_squared_to(goal) < b->get_position().distance_squared_to(goal); });
	group.resize(MIN(wanted, room));
	assign(group, "patrol", nullptr, walk.pieces[piece].place);
	for (Person *person : group) {
		person->on_walls = true;
	}
	start_work(group, true);
	if (wanted > room) {
		tell(vformat("%d go up. This wall has room for %d, so %d stay behind", room, most, wanted - room));
	} else {
		tell(wanted == 1 ? String("One person guards the wall") : itos(wanted) + " people guard the wall");
	}
}

int Town::count_wall_guards(const Place *place) const {
	const WallWalk walk(places);
	const int piece = walk.find(place);
	return piece < 0 ? 0 : std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) {
		const int guarded = person->on_walls ? walk.find(person->chosen_place) : -1;
		return guarded >= 0 && walk.pieces[guarded].run == walk.pieces[piece].run;
	});
}

int Town::get_wall_room(const Place *place) const {
	const WallWalk walk(places);
	const int piece = walk.find(place);
	return piece < 0 ? 0 : walk.get_room(piece);
}

std::vector<Vector3> Town::get_wall_lines(const Person *person) const {
	std::vector<Vector3> lines;
	const WallWalk walk(places);
	const int guarded = person->on_walls ? walk.find(person->chosen_place) : -1;
	for (size_t i = 0; i < walk.pieces.size() && guarded >= 0; i++) {
		if (walk.pieces[i].run != walk.pieces[guarded].run) {
			continue;
		}
		const float half = walk.get_length(i) / 2;
		std::vector<Vector3> way = { walk.get_top(i, -half) };
		walk.go(way, i, -half, half);
		for (size_t k = 1; k < way.size(); k++) {
			lines.push_back(way[k - 1]);
			lines.push_back(way[k]);
		}
	}
	return lines;
}

// What they do

/// The way to a tower with room for one more, on the same wall. Nearer to them and to the enemy is better.
Place *Town::find_seat(const Person *person, const WallWalk &walk, int piece, std::vector<Vector3> &way) const {
	const Vector3 here = person->get_position();
	const float half = walk.get_length(piece) / 2;
	const WallWalk::Ways ways = walk.measure(piece, CLAMP(walk.get_x(piece, here), -half, half));
	const std::vector<Fighter *> attackers = find_attackers();
	int best = -1;
	float least = 1e8;
	for (size_t i = 0; i < walk.joints.size(); i++) {
		const Place *tower = walk.joints[i].tower;
		if (!tower || ways.lengths[i] > 1e8 || get_health_share(tower) <= (double)Dictionary(Rules::get("defence"))["leave_at"]) {
			continue;
		}
		const int taken = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other.get() != person && other->place == tower && other->task != "build"; });
		if (taken >= get_most_workers(tower)) {
			continue;
		}
		float enemy = attackers.empty() ? 0 : 1e8;
		for (const Fighter *attacker : attackers) {
			enemy = MIN(enemy, attacker->get_position().distance_to(walk.joints[i].place));
		}
		if (ways.lengths[i] + enemy < least) {
			least = ways.lengths[i] + enemy;
			best = i;
		}
	}
	if (best < 0) {
		return nullptr;
	}
	way = walk.get_way_to_joint(ways, best);
	return walk.joints[best].tower;
}

/// Whom someone with a bow can hit from up there. Those who only live near are left alone.
Fighter *Town::find_wall_target(const Person *person) const {
	const Dictionary weapon = person->get_weapon();
	if (person->held.kind != "bow" || !weapon.has("shoots")) {
		return nullptr;
	}
	const Vector3 here = person->get_position(), foot = Vector3(here.x, 0, here.z);
	const double reach = get_reach(person, weapon);
	for (Fighter *enemy : find_enemies(foot, reach + 8)) {
		const Creature *creature = enemy->as_creature();
		const bool fights = !creature || creature->stage == Creature::FIGHTING || creature->stage == Creature::RAIDING;
		if ((fights || territory.has(enemy->get_position())) && enemy->get_position().distance_to(foot) <= reach + enemy->get_girth()) {
			return enemy;
		}
	}
	return nullptr;
}

/// Along the wall and all that is linked to it, with stops to look out. At an end they turn round.
void Town::walk_wall(Person *person, Place *was_in) {
	const WallWalk walk(places);
	const Vector3 here = person->get_position();
	int guarded = person->chosen_place ? walk.find(person->chosen_place) : -1;
	const int piece = here.y > 0.3 ? walk.find_under(here) : -1;
	if (guarded < 0 && piece < 0) {
		tell("The wall that they guarded is gone");
		set_task({ person }, "idle", nullptr, nullptr, false);
		return;
	}
	if (guarded < 0) {
		guarded = piece;
		person->chosen_place = walk.pieces[piece].place;
	}
	if (piece < 0 || walk.pieces[piece].run != walk.pieces[guarded].run) {
		if (!climb_wall(person, walk, walk.pieces[guarded].run)) {
			wait(person, "Someone can't get to a ladder on the inside of the wall");
		}
		return;
	}
	if (under_attack) {
		if (was_in && was_in->node->get_kind() == "wall_tower" && !was_in->gone && get_health_share(was_in) > (double)Dictionary(Rules::get("defence"))["leave_at"]) {
			person->place = was_in;
			arrive(person);
			return;
		}
		std::vector<Vector3> way;
		if (Place *tower = find_seat(person, walk, piece, way)) {
			person->place = tower;
			person->facing = tower->node->get_position() + walk.get_front(piece) * 10;
			person->way = way;
			person->corner = 0;
			begin_walk(person);
			return;
		}
		if (Fighter *enemy = find_wall_target(person)) {
			set_inside(person, false);
			begin_fight(person, enemy, false);
			return;
		}
	}

	const auto get_farther = [&](int number) { // the end where they did not come from
		const int *ends = walk.pieces[number].joints;
		return walk.joints[ends[0]].place.distance_to(person->wall_behind) > walk.joints[ends[1]].place.distance_to(person->wall_behind) ? ends[0] : ends[1];
	};
	const auto get_turn = [&](int number, int joint) { // where they turn round
		return walk.get_end(number, joint) * (1 - MIN(2 * FROM_END / walk.get_length(number), 0.8f));
	};
	std::vector<Vector3> way;
	const auto go = [&](int number, float from, float to) { walk.go(way, number, from, to, from < to ? LANE : -LANE); };
	const float half = walk.get_length(piece) / 2;
	float x = CLAMP(walk.get_x(piece, here), -half, half);
	int at = piece, ahead = get_farther(piece);
	if (walk.joints[ahead].pieces.size() == 1 && Math::abs(x - get_turn(piece, ahead)) < 1.5) {
		person->wall_behind = walk.joints[ahead].place;
		ahead = walk.get_other_joint(piece, ahead);
	}
	bool passed = false;
	for (int left = 1 + random->randi() % (int)get_rules()["spots"]; left > 0; left--) {
		std::vector<int> next = walk.joints[ahead].pieces;
		next.erase(std::remove(next.begin(), next.end(), at), next.end());
		if (next.empty()) {
			break;
		}
		go(at, x, walk.get_end(at, ahead));
		at = next[random->randi() % next.size()];
		x = walk.get_end(at, ahead);
		way.push_back(walk.get_top(at, x));
		person->wall_behind = walk.joints[ahead].place;
		ahead = walk.get_other_joint(at, ahead);
		passed = true;
	}
	float goal = get_turn(at, ahead);
	const std::vector<Vector3> taken = get_taken_places({ person });
	for (int i = 0; i < 6 && passed; i++) { // somewhere on the last one, not beside someone else
		goal = random->randf_range(-0.35, 0.35) * walk.get_length(at);
		const Vector3 spot = walk.get_top(at, goal);
		if (std::none_of(taken.begin(), taken.end(), [&](const Vector3 &other) { return get_flat_length(other - spot) < ELBOWS; })) {
			break;
		}
	}
	go(at, x, goal);
	person->way = way;
	person->corner = 0;
	person->facing = way.back() + walk.get_front(at) * 10;
	begin_walk(person);
}

/// Looks after everyone on the walls, twice a second.
void Town::advance_walls(const std::vector<Fighter *> &attackers) {
	const bool guards = std::any_of(people.begin(), people.end(), [](const std::unique_ptr<Person> &person) { return person->on_walls || person->is_up(); });
	const bool ladders = std::any_of(places.begin(), places.end(), [](const std::unique_ptr<Place> &place) { return place->ladder != nullptr; });
	if (!guards && !ladders) {
		return;
	}
	const WallWalk walk(places);
	const double sight = Rules::get("fighting")["guard_sight"];
	bool called = false;
	for (const std::unique_ptr<Person> &one : people) {
		Person *person = one.get();
		if (!person->on_walls || person->school_days > 0 || person->refusing) {
			continue;
		}
		if (person->inside) {
			if (!under_attack) {
				decide(person);
			}
			continue;
		}
		if (!stands_on_wall(person)) {
			continue;
		}
		const Vector3 here = person->get_position();
		for (Fighter *enemy : attackers) {
			if (!called && enemy->get_position().distance_to(here) < sight) {
				called = true;
				call_help(here, enemy);
			}
		}
		const int piece = walk.find_under(here);
		std::vector<Vector3> way;
		if (piece < 0 || person->was_told || (person->place && person->stage == Person::WALKING)) {
			continue; // on the way to a tower, or to a fight
		}
		if (under_attack && find_seat(person, walk, piece, way)) {
			decide(person);
		} else if (person->stage != Person::FIGHTING) {
			if (Fighter *enemy = find_wall_target(person)) {
				begin_fight(person, enemy, false);
			}
		}
	}
	for (const std::unique_ptr<Place> &place : places) {
		if (!place->ladder) {
			continue;
		}
		const int piece = walk.find(place.get());
		const bool used = piece >= 0 && std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) {
			const int at = person->on_walls ? walk.find(person->chosen_place) : person->is_up() ? walk.find_under(person->get_position()) : -1;
			return at >= 0 && walk.pieces[at].run == walk.pieces[piece].run;
		});
		if (!used) {
			place->ladder->queue_free();
			place->ladder = nullptr;
		}
	}
}

/// Called when a building was taken away. Those who stood on it come down, the others go on with what is left.
void Town::leave_wall(Place *place) {
	if (place->ladder) {
		place->ladder->queue_free();
		place->ladder = nullptr;
	}
	if (!place->node->is_wall()) {
		return;
	}
	const WallWalk walk(places);
	int beside = -1;
	for (const float side : { -0.5f, 0.5f }) {
		const Vector3 end = place->node->get_position() + Vector3(place->node->get_length() * side, 0, 0).rotated(Vector3(0, 1, 0), place->node->get_rotation().y);
		beside = beside < 0 ? walk.find_under(end) : beside;
	}
	for (const std::unique_ptr<Person> &one : people) {
		Person *person = one.get();
		if (person->on_walls && person->chosen_place == place) {
			person->chosen_place = beside < 0 ? nullptr : walk.pieces[beside].place;
		}
		const Vector3 here = person->get_position();
		if (!person->is_up()) {
			continue;
		}
		if (walk.find_under(here) < 0) {
			person->node->set_position(paths.get_open_place(Vector3(here.x, 0, here.z)));
		}
		if (person->stage != Person::FIGHTING || person->on_walls) {
			decide(person);
		}
	}
}
