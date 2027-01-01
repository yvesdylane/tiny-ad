// What people do from second to second: walk, take, carry, build.
#include "town/computer_player.h"
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const double SLICE = 0.5; // seconds between two looks at slow things, such as learning
const Vector3 UP = Vector3(0, 1, 0);
const float ROOM = 2.6; // between people who stand
const float STUMP_TIME = 0.3; // the part of its growing time that a felled tree is a stump
const float TOUCH = 1.3; // from the middle of someone to a wall that they touch

/// Home from an enemy, or to a tower on the wall.
bool hurries(const Person *person) {
	return person->runs || (person->on_walls && person->place);
}

} // namespace

/// What someone brings, as others see it.
Node3D *Town::make_load(const String &resource) {
	ItemModel *load = memnew(ItemModel);
	load->set_kind("load_" + resource);
	return load;
}

/// How someone's work looks. It depends on what they work on and with.
String Town::find_work_animation(const Person *person) const {
	if (person->task == "hunt") {
		return "cut_meat";
	}
	if ((person->task == "farm" && person->source) || (person->task == "wood" && person->held.is_empty())) {
		return "pick_berries"; // or fallen branches
	}
	return Rules::get_task(person->task).get("animation", "idle");
}

/// Lets time pass for all towns of the map.
bool Town::advance(double delta) {
	bool result = false;
	for (Town *town : ground->towns) {
		town->live(delta);
	}
	for (Town *town : ground->towns) {
		result = result || town->changed;
		town->changed = false;
	}
	return result;
}

void Town::live(double delta) {
	if (paths_changed) {
		find_paths();
	}
	if (computer) {
		computer->advance(delta);
	}
	for (size_t i = notices.size(); i > 0; i--) {
		if ((notices[i - 1].seconds_left -= delta) <= 0) {
			notices.erase(notices.begin() + i - 1);
		}
	}
	advance_squads(delta);
	for (size_t i = 0; i < people.size(); i++) {
		Person *person = people[i].get();
		advance_effects(person, delta);
		if (person->stage == Person::STANDING) {
			stand(person, delta);
		} else if (person->stage == Person::FIGHTING) {
			fight(person, delta);
		} else if (person->stage == Person::WALKING) {
			move(person, delta);
		} else if ((person->seconds -= person->stage == Person::WORKING ? delta * person->rate : delta) <= 0) {
			finish(person);
		}
	}
	alarm_left = MAX(alarm_left - delta, 0.0);
	alarm_quiet = MAX(alarm_quiet - delta, 0.0);
	advance_creatures(delta);
	advance_herds(delta);
	advance_recruits(delta);
	advance_defence(delta);
	advance_alarm(delta);
	advance_machines(delta);
	advance_sight(delta);
	if ((slice += delta) >= SLICE) {
		pass_time(slice);
		open_gates();
		slice = 0;
	}
	if (map_changed) {
		map_changed = false;
		show_map();
	}
}

void Town::advance_recruits(double delta) {
	for (size_t i = 0; i < recruits.size(); i++) {
		Recruit *recruit = recruits[i].get();
		if (std::any_of(recruits.begin(), recruits.begin() + i, [&](const std::unique_ptr<Recruit> &other) { return other->at == recruit->at; })) {
			continue; // others come first there
		}
		if ((recruit->seconds_left = MAX(recruit->seconds_left - delta, 0.0)) > 0) {
			continue;
		}
		if (count_people() + recruit->count > get_room()) {
			tell("There is no room for new people. Build a house or upgrade the town centre", "no room");
			continue;
		}
		come_in(recruit);
		recruits.erase(recruits.begin() + i--);
		changed = true;
	}
}

/// Where everyone stands, or where they are going to.
std::vector<Vector3> Town::get_taken_places(const std::vector<Person *> &except) const {
	std::vector<Vector3> taken;
	for (const std::unique_ptr<Person> &person : people) {
		if (!person->inside && std::find(except.begin(), except.end(), person.get()) == except.end()) {
			const bool walks = person->stage == Person::WALKING && !person->way.empty();
			taken.push_back(walks ? person->way.back() : person->node->get_position());
		}
	}
	return taken;
}

bool Town::is_room_at(const Vector3 &spot, const std::vector<Vector3> &taken) const {
	return paths.get_open_place(spot) == spot && std::none_of(taken.begin(), taken.end(), [&](const Vector3 &other) { return Vector2(spot.x - other.x, spot.z - other.z).length_squared() < ROOM * ROOM; });
}

/// The nearest place where nobody else stands. It is taken from then on.
Vector3 Town::find_room(const Vector3 &near, std::vector<Vector3> &taken) const {
	Vector3 best = near;
	for (int i = 0; i < 600; i++) { // around it, further and further away
		const Vector3 spot = near + Vector3(0.9 * Math::sqrt((float)i), 0, 0).rotated(UP, i * 2.4);
		if (is_room_at(spot, taken)) {
			best = spot;
			break;
		}
	}
	taken.push_back(best);
	return best;
}

/// As in 0 A.D.: side by side along the front of a building, from the middle outwards, then in the next row.
Vector3 Town::find_room_before(const Place *place, std::vector<Vector3> &taken) const {
	const float half = get_plot(place->node).x / 2, turn = place->node->get_rotation().y;
	for (int row = 0; row < 5; row++) {
		for (int i = 0; i / 2 * ROOM <= half; i++) {
			const float aside = (i + 1) / 2 * (i % 2 ? ROOM : -ROOM);
			const Vector3 spot = get_door(place) + Vector3(aside, 0, -row * ROOM).rotated(UP, turn);
			if (Math::abs(aside) <= half && is_room_at(spot, taken)) {
				taken.push_back(spot);
				return spot;
			}
		}
	}
	return find_room(get_door(place), taken);
}

/// New people appear in front of the building and go where the player wants them.
void Town::come_in(const Recruit *recruit) {
	const Place *door = recruit->at;
	std::vector<Vector3> taken = get_taken_places();
	std::vector<Person *> group;
	const Dictionary knows = Rules::get("knows_a_weapon");
	static const char *WEAPONS[] = { "sword", "shield", "lance", "archery" };
	for (int i = 0; i < recruit->count; i++) {
		Citizen *citizen = memnew(Citizen);
		citizen->randomize_look(random);
		const Vector3 spot = find_room_before(door, taken);
		citizen->set_position(spot);
		citizen->set_rotation(Vector3(0, door->node->get_rotation().y, 0)); // away from the building
		world->add_child(citizen);
		Dictionary kind = recruit->kind;
		if (PersonClass::find(kind["name"]).is_soldier()) {
			kind = kind.duplicate();
			kind["points"] = (int)Math::round((int)kind["points"] * (1 + get_effect("soldier_points")));
		}
		Person *person = add_person(citizen, kind);
		if (person->title == "Citizen" && general_level >= (int)knows["general"] && random->randf() < (double)knows["chance"]) {
			person->skills[WEAPONS[random->randi() % 4]] = Array::make(random->randi_range(1, knows["most_level"]), 0);
		}
		person->home = spot;
		citizen->set_visible(is_in_view(spot));
		const Array seconds = Rules::get("walking")["rest"];
		rest(person, random->randf_range(seconds[0], seconds[1]));
		group.push_back(person);
	}
	const String title = group[0]->title.to_lower();
	tell(group.size() == 1 ? "A new " + title + " has come" : vformat("%d new people have come: %s", (int)group.size(), title));
	if (!door->has_rally) {
		return;
	}
	const String task = find_task_at(door->rally_source, door->rally_place);
	if (task.is_empty()) {
		gather(group, door->rally);
	} else {
		set_task(group, task, door->rally_source, door->rally_place);
	}
}

void Town::move(Person *person, double delta) {
	const double speed = get_speed(person) * (hurries(person) ? (double)Rules::get("fighting")["run"] : 1.0);
	const bool there = follow_way(person, speed * delta, delta * 10);
	if (there || (person->delivering && !person->gathering && is_touching(person, person->store))) {
		arrive(person);
	}
}

/// Returns false when there is none.
bool Town::find_way(Person *person, const Vector3 &goal) {
	person->way = find_way_from(person, goal);
	person->corner = 0;
	return !person->way.empty() && person->way.back().distance_to(paths.get_open_place(goal)) <= 4;
}

void Town::walk(Person *person, const Vector3 &goal) {
	if (is_too_dangerous(person, goal)) {
		rest(person, 3);
		person->stage = Person::WAITING;
		person->trouble = "Waits inside until the attack is over";
		return;
	}
	if (find_way(person, goal)) {
		begin_walk(person);
	} else if (under_attack) { // the gates are shut, no need to tell it at every try
		rest(person, 3);
		person->stage = Person::WAITING;
		person->trouble = "Waits for the gates to open";
	} else {
		wait(person, "Someone can't get through. Is there a gate?");
	}
}

void Town::begin_walk(Person *person) {
	set_inside(person, false);
	const String gait = hurries(person) ? "run" : "walk";
	if (person->stage != Person::WALKING || person->node->get_animation() != gait) {
		person->node->set_animation(gait);
	}
	person->stage = Person::WALKING;
}

void Town::wait(Person *person, const String &trouble) {
	set_inside(person, false);
	person->stage = Person::WAITING;
	person->has_begun = true;
	person->at_once = person->breaks_off = false;
	person->seconds = 4;
	person->trouble = trouble;
	person->node->set_animation("idle");
	tell(trouble, trouble);
}

/// Those who work in a building are not shown, so a big town has less to draw.
void Town::set_inside(Person *person, bool inside) {
	if (person->inside != inside) {
		person->inside = inside;
		person->in_open = inside && person->place && Rules::get_building(person->place->node->get_kind()).has("stands");
		const bool hidden = inside && !person->in_open;
		person->node->set_visible(!hidden && is_in_view(person->get_position()));
		person->node->set_process_mode(hidden ? Node::PROCESS_MODE_DISABLED : Node::PROCESS_MODE_INHERIT);
	}
}

bool Town::works_indoors(const Person *person) const {
	return person->place && (person->school_days > 0 || person->on_walls || Rules::get_task(person->task).has("indoors")) &&
			!Rules::get_building(person->place->node->get_kind()).has("outdoors");
}

void Town::rest(Person *person, double seconds) {
	set_inside(person, false);
	person->stage = Person::RESTING;
	person->seconds = seconds;
	person->node->set_animation("idle");
}

/// Chooses what to do next. Whatever someone did before is over.
void Town::decide(Person *person) {
	const Place *was_in = person->inside ? person->place : nullptr;
	person->source = nullptr;
	person->place = nullptr;
	person->store = nullptr;
	person->delivering = false;
	person->runs = false;
	person->enemy = nullptr;
	show_load(person);
	person->trouble = "";
	leave_order(person);
	person->recovers = person->recovers && person->get_health_share() < (double)Rules::get("squads")["recovered"];
	if (person->school_days > 0) {
		person->place = find_workplace(person, "study");
		if (person->place && person->place == was_in) {
			arrive(person);
			return;
		}
		if (person->place) {
			walk(person, get_door(person->place));
			return;
		}
		person->school_days = 0;
		person->sent = false;
		stop_reading(person);
	}
	if (person->refusing) {
		walk(person, get_square() + Vector3(3, 0, 0).rotated(UP, random->randf_range(0, Math::TAU)));
	} else if (person->recovers) {
		person->at_once = person->breaks_off = false;
		rest(person, 2);
	} else if (person->formed && person->squad) {
		person->at_once = person->breaks_off = person->on_own = false;
		set_inside(person, false);
		person->way.clear();
		person->look_again = 0;
		person->stage = Person::STANDING;
	} else if (hides(person) && !person->at_once) {
		hide(person);
	} else if (Place *shelf = person->at_once || person->book.is_empty() ? nullptr : find_book_place(person->node->get_position())) {
		person->delivering = true;
		person->store = shelf;
		walk(person, get_door(shelf));
	} else if (person->load_amount > 0 && !person->at_once) {
		Place *store = find_store(person->node->get_position(), person->load);
		if ((int)stock[person->load] >= get_space(person->load) || !store) {
			wait(person, "The stores are full of " + person->load);
			return;
		}
		person->delivering = true;
		person->store = store;
		const Vector3 here = person->node->get_position(), wall = get_nearest_wall(store, here);
		if (is_touching(person, store)) {
			arrive(person);
		} else if (const Vector3 side = wall + (here - wall).normalized(); find_way(person, side)) { // any side will do
			person->way.push_back(side); // the way ends on an open square, a step away from the wall
			begin_walk(person);
		} else {
			walk(person, get_door(store));
		}
	} else if (!person->steps.empty() && is_task_done(person)) { // after their load is in a store
		take_step(person);
	} else if (person->task == "idle") {
		person->at_once = person->breaks_off = false;
		const Array seconds = Rules::get("walking")["rest"];
		rest(person, random->randf_range(seconds[0], seconds[1]));
	} else {
		decide_work(person, was_in);
	}
}

void Town::decide_work(Person *person, const Place *was_in) {
	const Vector3 here = person->node->get_position();
	const String task = person->task;
	const Dictionary collecting = find_collecting(person);
	if (!collecting.is_empty()) {
		const String resource = collecting["resource"];
		if ((int)stock[resource] >= get_space(resource)) {
			wait(person, "The stores are full of " + resource);
			return;
		}
	}
	if (collecting.has("from")) { // something in nature
		person->source = find_source(person, collecting["from"]);
		if (!person->source) {
			const Array kinds = collecting["from"];
			const bool more = std::any_of(sources.begin(), sources.end(), [&](const std::unique_ptr<Source> &source) { return source->amount > 0 && kinds.has(source->kind) && !is_known(source->node->get_position()); });
			wait(person, more ? "No more " + String(collecting["resource"]) + " in the places you know. Explore the map" : String(collecting["trouble"]));
			return;
		}
		person->last_used = person->source;
		if (person->source->creature && person->source->creature->is_alive()) {
			begin_fight(person, person->source->creature, false);
			return;
		}
		const Vector3 place = person->source->node->get_position();
		float distance = person->source->creature ? 1.7 : 2.6;
		if (person->source->kind.ends_with("deposit") || person->source->is_bush()) {
			const AABB box = person->source->plant->get_bounds();
			distance = MAX(box.size.x, box.size.z) / 2 + 1.2;
		}
		Vector3 side = here - place;
		side = side.length() < 0.1 ? Vector3(1, 0, 0) : side.normalized();
		person->facing = place;
		// The more there are, the further around it they stand.
		const int others = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other.get() != person && other->source == person->source; });
		const float around = MIN(0.6 + others * 0.4, Math::PI);
		walk(person, place + side.rotated(UP, random->randf_range(-around, around)) * distance);
		return;
	}
	if (task == "fetch") {
		person->source = person->chosen_source;
		if (!person->source || person->source->amount <= 0) {
			if (!go_back(person)) {
				set_task({ person }, "idle", nullptr, nullptr, false);
			}
			return;
		}
		person->facing = person->source->node->get_position();
		walk(person, person->facing + (here - person->facing).normalized() * 2.2);
		return;
	}
	if (person->on_walls) {
		walk_wall(person, const_cast<Place *>(was_in));
		return;
	}
	if (task == "patrol") {
		decide_patrol(person);
		return;
	}
	if (lacks_weapon(person)) {
		const String weak = find_weakness(person, task);
		wait(person, String(Rules::get_task(task)["name"]) + ": " + (weak.is_empty() ? String("there is no free weapon") : "someone " + weak.to_lower()));
		return;
	}
	Place *place = task == "forge" ? find_forge_work(person) : find_workplace(person, task);
	if (!place && task == "forge" && has_building("blacksmith")) { // smiths stay there, also without an order
		place = find_smithy(person);
	}
	if (!place && (task == "build" || (task == "forge" && std::all_of(orders.begin(), orders.end(), [](const std::unique_ptr<Order> &order) { return order->maker != nullptr; }))) && go_back(person)) {
		return;
	}
	if (!place) {
		if (task == "build") {
			wait(person, "The builders have nothing to build");
		} else if (task == "farm") {
			wait(person, person->chosen_place && person->chosen_place->node->get_kind() == "field" ? vformat("A field has room for %d farmers. The others need another one", get_most_workers(person->chosen_place)) : String(collecting["trouble"]));
		} else if (task == "man" && person->chosen_place && person->chosen_place->built && !person->chosen_place->gone) {
			wait(person, "There is no more room for them there");
		} else if (task == "man") {
			set_task({ person }, "idle", nullptr, nullptr, false);
		} else if (task == "study") {
			wait(person, has_building("school") ? "The school is full" : "There is no school");
		} else if (task == "forge") {
			const bool all_taken = std::all_of(orders.begin(), orders.end(), [](const std::unique_ptr<Order> &order) { return order->maker != nullptr; });
			wait(person, all_taken ? "There is nothing to forge. Order something" : "The forge is full, or the order needs a better smith");
		} else {
			wait(person, Rules::get_task(task).get("locked", "There is no work"));
		}
		return;
	}
	person->place = place;
	if (place == was_in && works_indoors(person)) { // no need to go out and in again
		arrive(person);
		return;
	}
	const Vector3 center = place->node->get_position();
	const float turn = place->node->get_rotation().y;
	const Vector2 half = get_plot(place->node) / 2;
	person->facing = center;
	if (task == "farm") {
		const Vector3 spot = Vector3(random->randf_range(-half.x, half.x), 0, random->randf_range(-half.y, half.y)) * 0.75;
		person->facing = center + spot.rotated(UP, turn) + Vector3(random->randf_range(-1, 1), 0, random->randf_range(-1, 1));
		walk(person, center + spot.rotated(UP, turn));
	} else if (task == "herd") {
		const Vector3 spot = place->node->get_transform().orthonormalized().xform(find_pen_spot(place, false));
		person->facing = spot + (center - spot) * 0.5;
		walk(person, spot);
	} else if (task == "build") { // somewhere along the walls
		const float along = random->randf_range(-1, 1);
		const Vector3 sides[] = { Vector3(half.x, 0, half.y * along), Vector3(-half.x, 0, half.y * along), Vector3(half.x * along, 0, half.y), Vector3(half.x * along, 0, -half.y) };
		const bool wall = place->node->is_line(); // its short sides touch the next piece
		Vector3 spot = sides[wall ? 2 + random->randi() % 2 : random->randi() % 4];
		for (const Vector3 &side : sides) { // of two sides, the nearer
			if (wall && side.x != sides[2].x) {
				continue;
			}
			if (random->randf() < 0.5 && (center + side.rotated(UP, turn)).distance_to(here) < (center + spot.rotated(UP, turn)).distance_to(here)) {
				spot = side;
			}
		}
		walk(person, center + spot.rotated(UP, turn));
	} else {
		walk(person, get_door(place) + (works_indoors(person) ? Vector3() : Vector3(random->randf_range(-3, 3), 0, random->randf_range(-1, 1))));
	}
}

/// Guards stay with someone, walk around a building or from stop to stop. The others walk
/// along the border, or from building to building when there is none.
void Town::decide_patrol(Person *person) {
	const Vector3 here = person->node->get_position();
	if (person->guarded && person->guarded->gone) {
		person->guarded = nullptr;
		tell("Someone who was guarded has died");
	}
	if (person->guarded) {
		const Vector3 other = person->guarded->node->get_position();
		person->facing = here * 2 - other; // looks away from them
		if (here.distance_to(other) < 5.5) {
			arrive(person);
		} else {
			walk(person, other + Vector3(3.5, 0, 0).rotated(UP, random->randf_range(0, Math::TAU)));
		}
		return;
	}
	if (const size_t count = person->patrol_stops.size(); count > 0) {
		if (person->has_begun) { // they were at the last one, or found no way to it
			person->patrol_next = (person->patrol_next + 1) % count;
			person->has_begun = false;
		}
		const Vector3 goal = person->patrol_stops[person->patrol_next];
		person->facing = goal * 2 - person->patrol_stops[(person->patrol_next + count - 1) % count];
		walk(person, goal);
		return;
	}
	if (person->chosen_place && person->chosen_place->gone) {
		person->chosen_place = nullptr;
	}
	if (!person->chosen_place && walk_border(person)) {
		return;
	}
	std::vector<Place *> stops;
	for (const std::unique_ptr<Place> &place : places) {
		if (person->chosen_place ? place.get() == person->chosen_place : place->node->get_kind() != "wall" && !Rules::get_building(place->node->get_kind()).has("small")) {
			stops.push_back(place.get());
		}
	}
	if (stops.empty()) {
		wait(person, "There is nothing to guard");
		return;
	}
	const Place *stop = stops[random->randi() % stops.size()];
	const Vector2 half = get_plot(stop->node) / 2 + Vector2(3, 3);
	const Vector3 corner = Vector3(random->randi() % 2 ? half.x : -half.x, 0, random->randi() % 2 ? half.y : -half.y);
	person->facing = stop->node->get_position() + corner * 3; // looks away from the town
	walk(person, stop->node->get_position() + corner.rotated(UP, stop->node->get_rotation().y));
}

/// The rules of a task that brings something in. Farmers pick fruit where the player chose it,
/// or when no field has room. Miners take what the player chose. Without a choice they look at
/// what there is less of, but a camp has no use for iron.
Dictionary Town::find_collecting(const Person *person) const {
	const Dictionary all = Rules::get("collecting");
	const auto is_left = [&](const Dictionary &rules) {
		const Array kinds = rules["from"];
		return std::any_of(sources.begin(), sources.end(), [&](const std::unique_ptr<Source> &source) { return source->amount > 0 && kinds.has(source->kind); });
	};
	if (person->task == "farm") {
		const Dictionary fruit = all["fruit"];
		const bool chosen = person->source || (person->chosen_source && person->chosen_source->is_bush()); // now, or by the player
		const bool picks = chosen || (!person->place && !person->chosen_place && !find_workplace(person, "farm"));
		return picks && is_left(fruit) ? fruit : (Dictionary)all["farm"];
	}
	if (person->task != "mine") {
		return all.get(person->task, Dictionary());
	}
	const Dictionary stone = all["mine"], iron = all["mine_iron"];
	if (person->chosen_source) {
		const Dictionary chosen = Array(iron["from"]).has(person->chosen_source->kind) ? iron : stone;
		if (is_left(chosen)) {
			return chosen;
		}
	}
	const bool wants_iron = has_building("town_centre") && (int)stock["iron"] < (double)Rules::data()["iron_share"] * (int)stock["stone"];
	const Dictionary first = wants_iron ? iron : stone, second = wants_iron ? stone : iron;
	const auto can = [&](const Dictionary &rules) {
		return (int)stock[rules["resource"]] < get_space(rules["resource"]) && is_left(rules);
	};
	return can(first) || !can(second) ? first : second;
}

/// The best place to take from: what the player chose or something near it, else near
/// and near to where it must be brought.
Source *Town::find_source(const Person *person, const Array &kinds) const {
	const Source *chosen = person->chosen_source;
	const Vector3 here = chosen ? chosen->node->get_position() : person->node->get_position();
	const float reach = get_map_size() * 0.62;
	Source *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Source> &source : sources) {
		if (source->amount <= 0 || !kinds.has(source->kind)) {
			continue;
		}
		const Vector3 place = source->node->get_position();
		if (source.get() != chosen && (MAX(Math::abs(place.x), Math::abs(place.z)) > reach || !is_known(place))) {
			continue;
		}
		float away = source.get() == chosen ? -1.0 : (place.distance_to(here) + (chosen ? 0.0 : 1.5 * place.distance_to(territory.is_empty() ? get_beginning() : territory.get_middle(place)))) * random->randf_range(1, 1.12);
		if (away > 0 && !(chosen && find_ruler(here)) && find_ruler(place)) {
			continue; // nobody goes there without being told
		}
		if (source->creature && away > 0) { // they stay after the same one, and leave no meat
			const Creature *creature = source->creature;
			if (creature->is_alive() && creature->kind->mode != CreatureKind::RUN && source.get() != person->last_used) {
				continue; // only on the player's word
			}
			away *= source.get() == person->last_used ? 0.15 : creature->is_alive() ? 1.0 : 0.5;
			const bool runs = creature->is_alive() && MAX(creature->kind->sight, creature->kind->shy) > get_reach(person, person->get_weapon());
			away *= runs ? (double)Dictionary(Rules::get("wild"))["avoid"] : 1.0;
		}
		if (away >= least) {
			continue;
		}
		const int others = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other.get() != person && other->source == source.get(); });
		if (others < (int)Dictionary(Rules::get("nature")[source->kind])["workers"]) {
			least = away;
			best = source.get();
		}
	}
	return best;
}

Place *Town::find_store(const Vector3 &from, const String &resource) const {
	const Dictionary stores = Rules::get("stores");
	Place *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Place> &place : places) {
		const Dictionary store = stores.get(place->node->get_kind(), Dictionary());
		const float away = get_nearest_wall(place.get(), from).distance_to(from);
		if (place->built && (store.has("all") || store.has(resource)) && away < least) {
			least = away;
			best = place.get();
		}
	}
	return best;
}

Place *Town::find_workplace(const Person *person, const String &task) const {
	const bool mans = task == "man"; // a tower, and only the one that the player chose
	const String kind = Rules::get_task(task).get("workplace", "");
	const Place *chosen = person->chosen_place; // the player's choice comes first, then what is near it
	const Vector3 here = (chosen ? (const Node3D *)chosen->node : person->node)->get_position();
	Place *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Place> &place : places) {
		if (task == "build" ? !place->needs_work() || (!place->needs_builders() && place.get() != chosen && place->hit < (double)Rules::get("damage")["wait"]) : mans ? place.get() != chosen || !place->built : !place->built || place->node->get_kind() != kind) {
			continue;
		}
		const int others = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other.get() != person && other->place == place.get(); });
		const int most = task == "build" ? (int)Rules::get("building_work")["most_builders"] : get_most_workers(place.get());
		const float away = place.get() == chosen ? -1.0 : place->node->get_position().distance_to(here);
		if (others < most && away < least) {
			least = away;
			best = place.get();
		}
	}
	return best;
}

Vector3 Town::get_door(const Place *place) const {
	return place->node->get_position() + Vector3(0, 0, -get_plot(place->node).y / 2 - 1.5).rotated(UP, place->node->get_rotation().y);
}

Vector3 Town::get_nearest_wall(const Place *place, const Vector3 &from) {
	const Transform3D transform = place->node->get_transform().orthonormalized();
	const AABB box = place->node->get_bounds();
	const Vector3 inside = transform.affine_inverse().xform(from);
	return transform.xform(Vector3(CLAMP(inside.x, box.position.x, box.get_end().x), 0, CLAMP(inside.z, box.position.z, box.get_end().z)));
}

bool Town::is_touching(const Person *person, const Place *place) {
	const Vector3 here = person->node->get_position();
	return get_nearest_wall(place, here).distance_to(here) < TOUCH;
}

void Town::arrive(Person *person) {
	if (person->gathering) {
		person->gathering = person->runs = false;
		if (take_step(person)) {
			return;
		}
		const Array seconds = Rules::get("walking")["rest"];
		rest(person, seconds[1]);
		return;
	}
	if (person->delivering && !person->book.is_empty()) {
		bring_book(person);
		decide(person);
		return;
	}
	if (person->delivering) {
		const int brought = CLAMP(get_space(person->load) - (int)stock[person->load], 0, person->load_amount);
		stock[person->load] = (int)stock[person->load] + brought;
		add_leather(person->skin);
		person->skin = 0;
		hold(person, person->load, person->load_amount - brought);
		decide(person);
		return;
	}
	person->at_once = person->breaks_off = false;
	if (person->refusing) { // they quarrel until the day ends
		person->stage = Person::RESTING;
		person->seconds = 12;
		person->facing = get_square();
		person->node->set_animation(random->randi() % 2 ? "quarrel" : "idle");
	} else if (person->school_days > 0) {
		person->stage = Person::WORKING;
		person->seconds = 1e9; // learn() says when it is over
		person->node->set_animation("idle");
	} else if (person->task == "idle") {
		const Array seconds = Rules::get("walking")["rest"];
		rest(person, random->randf_range(seconds[0], seconds[1]));
		return;
	} else {
		const String task = person->task;
		const Dictionary collecting = find_collecting(person);
		if (task == "build" && (!person->place || !person->place->needs_work())) {
			decide(person);
			return;
		}
		if (person->source && person->source->amount <= 0 && find_task_at(person->source, nullptr) == task) { // others used it up
			decide(person);
			return;
		}
		if (task == "man" && person->place && is_machine(person->place) && get_door(person->place).distance_to(person->node->get_position()) > 5) { // it went away
			decide(person);
			return;
		}
		if (task == "fetch" && person->source) {
			take_book(person);
			return;
		}
		if (lacks_weapon(person)) { // someone took it while they were on the way
			decide(person);
			return;
		}
		if (person->source && person->source->creature) {
			if (person->source->node->get_position().distance_to(person->node->get_position()) > 5) { // somebody else killed it
				decide(person);
				return;
			}
			person->cuts = true;
			show_items(person);
		}
		if (person->load_amount > 0) { // they came without going to a store first
			person->put_down = true;
			show_items(person);
		}
		person->has_begun = true;
		if (collecting.is_empty() && is_task_done(person) && take_step(person)) {
			return;
		}
		if (!collecting.is_empty()) {
			person->seconds = (double)collecting["seconds"] * get_load(person);
		} else if (task == "herd") {
			person->seconds = Rules::get("herding")["tend_seconds"];
		} else if (task == "patrol") {
			const bool border = is_on_border(person) && !territory.is_empty();
			const Array stays = Rules::get("wall_walk")["stays"];
			person->seconds = person->on_walls ? (person->place ? 1e9 : random->randf_range(stays[0], stays[1])) : person->guarded ? 1.0 : !border ? random->randf_range(2, 5) : is_close_behind(person) ? 5.0 : 1.0;
		} else {
			person->seconds = 1e9; // goes on until something changes
		}
		person->stage = Person::WORKING;
		person->rate = get_rate(person, task);
		person->node->set_animation(find_work_animation(person));
	}
	set_inside(person, person->stage == Person::WORKING && works_indoors(person));
	const Vector3 look = person->facing - person->node->get_position();
	if (look.length_squared() > 0.1) {
		person->node->set_rotation(Vector3(0, Math::atan2(-look.x, -look.z), 0));
	}
}

/// The time of this stage is over.
void Town::finish(Person *person) {
	if (person->stage != Person::WORKING) {
		if (person->stage == Person::RESTING && person->is_idle() && !person->refusing && person->load_amount == 0 && person->steps.empty()) {
			const float reach = Rules::get("walking")["wander"];
			std::vector<Vector3> taken = get_taken_places({ person });
			if (random->randf() < 0.4) { // a fountain is where people like to be
				const auto fountain = std::find_if(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return place->built && place->node->get_kind() == "fountain" && place->node->get_position().distance_to(person->home) < 50; });
				if (fountain != places.end()) {
					walk(person, find_room((*fountain)->node->get_position() + Vector3(random->randf_range(5, 8), 0, 0).rotated(UP, random->randf_range(0, Math::TAU)), taken));
					return;
				}
			}
			walk(person, find_room(person->home + Vector3(random->randf_range(-reach, reach), 0, random->randf_range(-reach, reach)), taken));
		} else {
			decide(person);
		}
		return;
	}
	if (person->task == "herd" && person->school_days <= 0) {
		tend(person);
	}
	if (person->source || person->task == "farm") {
		String resource = "food";
		if (Source *source = person->source) {
			resource = source->kind == "stone_deposit" ? "stone" : source->kind == "iron_deposit" ? "iron" : person->task == "wood" ? "wood" : "food";
		}
		// What they brought along of the same goes with it, up to two loads. As in 0 A.D., anything else is lost.
		const int carried = person->load == resource ? person->load_amount : 0;
		int amount = CLAMP(2 * get_load(person) - carried, 0, get_load(person));
		if (Source *source = person->source) {
			amount = MIN(amount, (int)source->amount);
			const double richer = get_effect(source->creature ? "animals" : person->task == "wood" ? "wood" : person->task == "mine" ? "deposits" : "");
			source->amount -= amount / (1 + person->get_bonus("spares")) / (1 + richer);
			if (source->amount < 1) {
				if (Creature *ruler = person->task == "wood" ? find_ruler(source->node->get_position()) : nullptr) {
					ruler->group->cut++;
				}
				use_up(source);
			}
		}
		const double more = person->get_bonus("yield") + (resource == "iron" ? person->get_bonus("iron") : 0);
		person->skin = (carried > 0 ? person->skin : 0.0) + (person->source && person->source->creature ? amount * (double)Rules::data()["leather_per_food"] : 0.0);
		hold(person, resource, carried + Math::round(amount * (1 + more)));
	}
	decide(person);
}

/// How much someone takes at a time.
int Town::get_load(const Person *person) const {
	const Dictionary rules = Rules::get("carrying");
	return Math::round(((double)rules["amount"] + (double)rules["per_strength_point"] * person->stats[1]) * (1 + person->get_bonus("carry") + person->worn.get_extra_load() * get_item_bonus()));
}

/// Parts of one are kept until they are a whole one.
void Town::add_leather(double amount) {
	spare_leather += amount;
	const int whole = spare_leather;
	spare_leather -= whole;
	stock["leather"] = MAX((int)stock["leather"], MIN((int)stock["leather"] + whole, get_space("leather")));
}

void Town::hold(Person *person, const String &resource, int amount) {
	const bool before = person->load_amount > 0, now = amount > 0;
	person->load = resource;
	person->load_amount = amount;
	if (before != now) {
		show_items(person);
	}
}

/// They take up their load again, and put away the knife.
void Town::show_load(Person *person) {
	if (person->cuts || person->put_down) {
		person->cuts = person->put_down = false;
		show_items(person);
	}
}

/// Work without an end of its own. Called every slice of time.
void Town::work_steadily(Person *person, double seconds) {
	person->rate = get_rate(person, person->task);
	if (person->school_days > 0) {
		return;
	}
	Place *place = person->place;
	if (person->task == "build" && place && place->needs_builders()) {
		place->work_left -= seconds * person->rate;
		if (place->work_left <= 0) {
			finish_building(place);
		} else {
			show_progress(place);
		}
	} else if (person->task == "build" && place && place->needs_work()) {
		repair(place, seconds * person->rate);
	} else if (person->order && person->stage == Person::WORKING) {
		if ((person->order->work_left -= seconds * person->rate) <= 0) {
			finish_order(person);
		}
	} else if (person->task == "pray" && place) {
		const double days = seconds / (double)Rules::data()["day_seconds"];
		religion = MIN(religion + (double)Rules::get("religion")["per_priest_day"] * days * person->rate, 100.0);
	}
}

/// How fast someone works at a task. 1 is a healthy citizen without experience, with an item of level 2.
double Town::get_rate(const Person *person, const String &task) const {
	const Dictionary rules = Rules::get("working"), work = Rules::get_task(task);
	double rate = 1;
	const String skill = work.get("skill", "");
	rate += (double)rules["per_skill_level"] * person->get_skill_level(skill);
	if (person->get_class().get_fit(work.get("activity", "")) == PersonClass::OWN) {
		rate += (double)rules["own_class"];
	}
	rate *= 1 + person->get_bonus("work");
	const String field = work.get("field", "");
	if (!field.is_empty()) {
		rate *= 1 + (double)Dictionary(Rules::get("fields")[field]).get("per_level", rules["per_field_level"]) * (get_field_level(field) - 1);
	}
	if (task == "forge") {
		rate *= person->place ? (double)get_forge(person->place).get("speed", 1) : 1.0;
		if (person->order && person->order->item.get_kind_rules().has("tool")) {
			rate *= 1 + person->get_bonus("tools");
		}
	} else if (person->place && task != "build") { // a better building helps
		rate *= (double)Array(Rules::data()["level_speed"])[CLAMP(person->place->node->get_level(), 1, 3) - 1];
	}
	if (task == "farm" && person->place) { // each one more is a bit less use, as in 0 A.D.
		const int farmers = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other->place == person->place && other->task == "farm"; });
		const double crowding = 1 - (1 - (double)Rules::data()["field_crowding"]) * (1 - get_effect("less_crowding"));
		rate *= 1 + get_blessing(person->place->node->get_position());
		rate *= farmers > 1 ? (1 - Math::pow(crowding, farmers)) / (1 - crowding) / farmers : 1.0;
	}
	const bool picks = task == "farm" && person->source; // fruit is easy to pick without a tool
	rate *= picks ? MAX(get_pace(person, task), (double)Dictionary(Rules::get("collecting")["fruit"])["by_hand"]) : get_pace(person, task);

	const Dictionary food = Rules::get("ration");
	const double too_long = food["too_long_days"];
	if (hungry_days > 0) {
		rate *= (double)rules["no_food"];
	} else if (low_days > too_long) {
		rate *= (double)rules["low_ration"];
	} else if (generous_days > too_long) {
		rate *= (double)rules["lazy"];
	}
	if (extra_meal_given) {
		rate *= (double)rules["extra_meal"];
	}
	const Dictionary mood = Rules::get("morale");
	const int start = mood["start"], revolt = mood["revolt_under"];
	if (morale < start) {
		rate *= Math::lerp((double)rules["unhappy"], 1.0, CLAMP((morale - revolt) / (double)(start - revolt), 0.0, 1.0));
	} else {
		rate *= Math::lerp(1.0, (double)rules["very_happy"], (morale - start) / (double)(100 - start));
	}
	return rate;
}

void Town::finish_building(Place *place) {
	const String name = String(Rules::get_building(place->node->get_kind())["name"]);
	const bool moved = place->moving;
	place->work = place->work_left = 0;
	place->paid = get_paid(place);
	const Array spent = place->moving ? Array() : place->spending.keys();
	for (int i = 0; i < spent.size(); i++) {
		place->paid[spent[i]] = (int)place->paid.get(spent[i], 0) + (int)place->spending[spent[i]];
	}
	place->spending = Dictionary();
	if (place->moving) {
		place->built = true;
		place->moving = false;
		tell(name + String(" stands in its new place"));
	} else if (place->built) {
		place->node->set_level(place->node->get_level() + 1);
		tell(name + String(" is now level ") + itos(place->node->get_level()));
	} else {
		place->built = true;
		tell(name + String(" is ready"));
	}
	if (const String growing = Rules::get_building(place->node->get_kind()).get("plants", ""); !growing.is_empty()) {
		plant(place, growing);
		return;
	}
	if (!moved && !Rules::get_building(place->node->get_kind()).has("small")) {
		raise_field_by_making("building", place->node->get_kind(), place->node->get_level());
	}
	show_progress(place);
	show_posts();
	update_territory();
	for (const std::unique_ptr<Person> &person : people) {
		if (person->place == place && person->task == "build") {
			go_on_after(person.get(), place);
		} else if (person->order && get_forge(person->place).is_empty()) { // the fire is no forge any more
			decide(person.get());
		} else if (person->stage == Person::WAITING) {
			person->seconds = 0; // perhaps this helps
		}
	}
	changed = true;
	change_land(true);
}

/// What was planted grows in the place of its site, and belongs to nature from now on.
void Town::plant(Place *place, const String &kind) {
	Source *source = add_nature(kind, 1 + random->randi() % 3, place->node->get_position(), place->node->get_rotation().y);
	source->plant->set_variant(1 + random->randi() % source->plant->get_variant_count());
	source->variant = source->plant->get_variant();
	source->amount = 0;
	source->days_to_grow = (double)Dictionary(Rules::get("nature")[kind])["days"] * (source->is_bush() ? 1 : 1 - STUMP_TIME);
	show_source(source);
	remove(place, true); // those who planted it go on
	changed = true;
	change_map();
}

/// A felled tree leaves a stump and grows again, a bush carries berries again, another animal comes, a deposit is gone.
void Town::use_up(Source *source) {
	const Dictionary rules = Rules::get("nature")[source->kind];
	source->amount = 0;
	source->days_to_grow = rules.get("days", 0);
	show_source(source);
	change_map();
	for (Person *person : get_all_people()) { // the others there look for something else
		if (person->source == source && person->stage == Person::WORKING && find_task_at(source, nullptr) == person->task) {
			person->seconds = 0;
		}
	}
	if (source->days_to_grow <= 0) {
		change_land(false);
	}
}

/// First a stump that sinks into the ground, then the same tree again, from small to big.
void Town::show_source(Source *source) {
	if (source->creature) {
		source->node->set_visible(source->amount > 0);
		return;
	}
	const double days = Dictionary(Rules::get("nature")[source->kind]).get("days", 0);
	const float grown = days > 0 ? CLAMP(1 - source->days_to_grow / days, 0.0, 1.0) : 1;
	NatureObject *node = source->plant;
	const Vector3 whole = Vector3(1, 1, 1) * (double)Dictionary(Rules::get("nature")[source->kind]).get("size", 1);
	const bool bush = source->is_bush(), stump = source->amount <= 0 && !bush && grown < STUMP_TIME;
	node->set_visible(!source->is_gone());
	const String kind = stump ? String("tree_stump") : source->kind;
	if (node->get_kind() != kind) {
		node->set_kind(kind);
		node->set_variant(stump ? 1 : source->variant);
	}
	if (source->amount > 0) {
		node->set_scale(whole);
	} else if (stump) {
		const float left = CLAMP((STUMP_TIME - grown) / 0.1f, 0.05f, 1.0f);
		node->set_scale(Vector3(0.6 + 0.4 * left, left, 0.6 + 0.4 * left));
	} else {
		const float size = bush ? Math::lerp(0.5f, 1.0f, grown) : Math::lerp(0.1f, 1.0f, (grown - STUMP_TIME) / (1 - STUMP_TIME));
		node->set_scale(whole * size);
	}
}
