#include "screens/session.h"
#include "game/game.h"
#include "rules/rules.h"
#include "screens/advice.h"
#include "town/orders.h"

#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/templates/hash_map.hpp>

#include <algorithm>
#include <iterator>

using namespace godot;

namespace {

const uint64_t DOUBLE_CLICK = 500, FLARE_TIME = 6000; // milliseconds
const Color ENEMY = Color::hex(0xE02A20FF);
const float NEAR_ENEMY = 16; // so far from a click an enemy is still meant
const float BORDER_REACH = 4; // a click this near to the border means the border

uint64_t now() {
	return Time::get_singleton()->get_ticks_msec();
}

bool is_held(Key key) {
	return Input::get_singleton()->is_physical_key_pressed(key);
}

template <typename T>
bool contains(const std::vector<T *> &list, const T *one) {
	return std::find(list.begin(), list.end(), one) != list.end();
}

template <typename T>
void add_or_remove(std::vector<T *> &list, T *one, bool remove) {
	const auto here = std::find(list.begin(), list.end(), one);
	if (here == list.end() && !remove) {
		list.push_back(one);
	} else if (here != list.end()) {
		list.erase(here);
	}
}

/// Their class comes from a training or patrols.
bool is_soldier(const Person *person) {
	const Array own = Dictionary(Rules::get("classes")[person->title]).get("own", Array());
	for (int i = 0; i < own.size(); i++) {
		if (own[i] == Variant("patrol") || Dictionary(Rules::get("activities")[own[i]]).get("training", false)) {
			return true;
		}
	}
	return false;
}

/// A circle on the ground, as the camera sees it.
PackedVector2Array get_circle(const TownCamera *camera, const Vector3 &center, float radius, int corners = 48) {
	PackedVector2Array points;
	for (int i = 0; i <= corners; i++) {
		points.push_back(camera->get_screen(center + Vector3(radius, 0, 0).rotated(Vector3(0, 1, 0), i * Math::TAU / corners)));
	}
	return points;
}

/// The edge of a building's plot.
PackedVector2Array get_plot(const TownCamera *camera, const Place *place) {
	const Vector2 plot = Town::get_plot(place->node);
	const float x = plot.x / 2 + 1, z = plot.y / 2 + 1;
	PackedVector2Array points;
	for (const Vector3 &corner : { Vector3(-x, 0, -z), Vector3(x, 0, -z), Vector3(x, 0, z), Vector3(-x, 0, z), Vector3(-x, 0, -z) }) {
		points.push_back(camera->get_screen(place->node->get_transform().orthonormalized().xform(corner)));
	}
	return points;
}

void draw_ring(Control *canvas, const PackedVector2Array &ring, const Color &color) {
	canvas->draw_polyline(ring, Color(0, 0, 0, 0.55 * color.a), 4, true);
	canvas->draw_polyline(ring, color, 2, true);
}

float get_ring_size(const Source *source) {
	return source->creature ? source->creature->kind->ring : source->kind.ends_with("deposit") ? 4 : source->is_bush() || !source->book.is_empty() ? 3 : 2.4;
}

} // namespace

// What is selected

void Session::Selection::forget_gone() {
	people.erase(std::remove_if(people.begin(), people.end(), [](const Person *person) { return person->gone; }), people.end());
	places.erase(std::remove_if(places.begin(), places.end(), [](const Place *place) { return place->gone; }), places.end());
	if (source && (source->amount <= 0 || !source->node->is_visible())) { // also an animal that nobody sees any more
		source = nullptr;
	}
	if (dwelling && dwelling->health <= 0) {
		dwelling = nullptr;
	}
	if (rival && (!rival->can_be_hurt() || !rival->get_body()->is_visible())) {
		rival = nullptr;
	}
}

void Session::Selection::add(const Selection &other) {
	for (Person *person : other.people) {
		if (!contains(people, person)) {
			people.push_back(person);
		}
	}
	for (Place *place : other.places) {
		if (people.empty() && !contains(places, place)) {
			places.push_back(place);
		}
	}
	if (!people.empty()) { // people and buildings have nothing to do together
		places.clear();
	}
	source = is_empty() ? other.source : nullptr;
}

void Session::select(const Selection &value) {
	selected = value;
	aim = NOTHING;
	page = BY_ITSELF;
	followed = nullptr;
	game->refresh();
}

/// A click. Shift adds, Ctrl leaves out.
void Session::choose(const Selection &touched) {
	const bool more = is_held(KEY_SHIFT), less = is_held(KEY_CTRL);
	if (!more && !less) {
		select(touched);
		return;
	}
	Selection next = selected;
	if (!touched.people.empty() && next.places.empty()) {
		add_or_remove(next.people, touched.people[0], less);
	} else if (!touched.places.empty() && next.people.empty()) {
		add_or_remove(next.places, touched.places[0], less);
	} else {
		return;
	}
	next.source = nullptr;
	select(next);
}

Rect2 Session::get_box() const {
	const Vector2 start = game->camera->get_start();
	return Rect2(start, finger - start).abs();
}

bool Session::is_seen(const Person *person, const Rect2 &area) const {
	const Vector3 middle = person->node->get_position() + Vector3(0, 2, 0);
	return !person->inside && !game->camera->is_position_behind(middle) && area.has_point(game->camera->get_screen(middle));
}

/// Everyone of the same class on the screen, or all buildings of the same kind there.
void Session::select_alike(const Selection &like) {
	const Rect2 window = Rect2(Vector2(), game->get_window_size());
	Selection all;
	if (!like.people.empty()) {
		for (const std::unique_ptr<Person> &other : game->town->people) {
			if (other->title == like.people[0]->title && other->school_days <= 0 && is_seen(other.get(), window)) {
				all.people.push_back(other.get());
			}
		}
	} else if (!like.places.empty()) {
		for (const std::unique_ptr<Place> &other : game->town->places) {
			const Vector3 middle = other->node->get_position();
			if (other->node->get_kind() == like.places[0]->node->get_kind() && !game->camera->is_position_behind(middle) && window.has_point(game->camera->get_screen(middle))) {
				all.places.push_back(other.get());
			}
		}
	}
	select(all);
}

void Session::select_idle(bool all, bool soldiers) {
	std::vector<Person *> idle = game->town->get_idle();
	if (soldiers) {
		idle.erase(std::remove_if(idle.begin(), idle.end(), [](const Person *person) { return !is_soldier(person); }), idle.end());
	}
	if (idle.empty()) {
		return;
	}
	Selection next;
	next.people = all ? idle : std::vector<Person *>{ idle[next_idle++ % idle.size()] };
	select(next);
	if (!all) {
		show_selection();
	}
}

/// Everyone that a number calls: a group, or units.
Session::Selection Session::get_group(int number) const {
	Selection group = groups[number];
	group.forget_gone();
	for (const std::unique_ptr<Unit> &unit : game->town->units) {
		if (unit->key == number) {
			Selection members;
			members.people = get_present(unit.get());
			group.add(members);
		}
	}
	return group;
}

/// Whole units keep the number, also in the saved town. Anything else is a group for now.
void Session::use_group(int number, bool save, bool add) {
	if (save) {
		const bool units = are_only_units();
		game->town->set_key(units ? get_chosen_units() : std::vector<Unit *>(), number);
		groups[number] = units ? Selection() : selected;
		groups[number].source = nullptr;
		game->refresh();
		return;
	}
	const Selection group = get_group(number);
	if (group.is_empty()) {
		return;
	}
	const bool twice = last_group == number && now() - last_group_time < DOUBLE_CLICK;
	last_group = number;
	last_group_time = now();
	Selection next = add ? selected : Selection();
	next.add(group);
	select(next);
	if (twice) {
		show_selection();
	}
}

/// Moves the camera to what is selected.
void Session::show_selection() {
	Vector3 middle;
	for (const Person *person : selected.people) {
		middle += person->node->get_position() / selected.people.size();
	}
	for (const Place *place : selected.places) {
		middle += place->node->get_position() / selected.places.size();
	}
	if (selected.source) {
		middle = selected.source->node->get_position();
	}
	if (selected.rival) {
		middle = selected.rival->get_position();
	}
	if (!selected.is_empty()) {
		game->camera->go_to(middle);
	}
}

// The mouse

Session::Goal Session::look(const Vector2 &point) const {
	Goal found;
	found.ground = game->town->keep_on_map(game->camera->get_ground(point), game->town->is_round() ? 0.48 : 0.6);
	const TownCamera::Sight sight = game->camera->see(game->town, point);
	found.person = sight.person;
	found.source = sight.source;
	found.place = sight.place;
	found.dwelling = sight.dwelling;
	found.rival = sight.rival;
	return found;
}

/// Keys that are held down choose what a right click means, as the buttons do for a left one.
Session::Aim Session::get_aim() const {
	return aim != NOTHING ? aim : is_held(KEY_P) ? PATROL : is_held(KEY_G) ? GUARD : is_held(KEY_J) ? REPAIR : is_held(KEY_T) ? ATTACK : NOTHING;
}

void Session::set_aim(Aim value) {
	aim = aim == value ? NOTHING : value;
	placement.reset();
	game->refresh();
}

void Session::tap(const Vector2 &point) {
	selected.forget_gone();
	menu_open = false;
	if (placement) {
		placement->move(game->camera->get_ground(point));
		if (placement->click()) {
			place_building(is_held(KEY_SHIFT));
		}
		return;
	}
	if (const Squad *squad = aim == NOTHING ? find_flag_at(point) : nullptr) {
		last_tap_time = 0;
		select_squad(squad);
		return;
	}
	const Goal goal = look(point);
	if (aim != NOTHING) {
		const Aim what = aim;
		aim_kept = what == PATROL && is_held(KEY_SHIFT);
		aim = aim_kept ? PATROL : NOTHING;
		give_order(goal, what, is_held(KEY_SHIFT));
		return;
	}
	Selection touched;
	if (goal.person) {
		touched.people.push_back(goal.person);
	} else if (goal.place) {
		touched.places.push_back(goal.place);
	} else if (goal.rival) {
		touched.rival = goal.rival;
	} else {
		touched.source = goal.source;
		touched.dwelling = goal.dwelling;
	}
	const bool twice = now() - last_tap_time < DOUBLE_CLICK && last_tap.distance_to(point) < 12;
	last_tap = point;
	last_tap_time = twice ? 0 : now();
	if (!twice) {
		before = selected;
		choose(touched);
		return;
	}
	// The first click took the selection away. People who were selected are sent there.
	before.forget_gone();
	if (!before.people.empty() && !goal.person && (!goal.place || !find_task(goal).is_empty())) {
		select(before);
		give_order(goal, NOTHING, false);
	} else {
		select_alike(touched);
	}
}

void Session::drag(const Vector2 &point) {
	if (placement) {
		turning = true;
		placement->drag(game->camera->get_ground(game->camera->get_start()), game->camera->get_ground(point));
		return;
	}
	dragging = true;
	finger = point;
}

void Session::drop(const Vector2 &point) {
	if (placement) {
		turning = false;
		place_building(is_held(KEY_SHIFT));
		return;
	}
	if (!dragging) {
		return;
	}
	dragging = false;
	finger = point;
	const Rect2 box = get_box();
	const bool only_soldiers = is_held(KEY_ALT), only_idle = is_held(KEY_I);
	Selection found;
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (is_seen(person.get(), box) && (!only_soldiers || is_soldier(person.get())) && (!only_idle || person->is_idle())) {
			found.people.push_back(person.get());
		}
	}
	if (aim == ATTACK) {
		std::vector<Fighter *> enemies;
		for (const std::unique_ptr<Creature> &creature : game->town->creatures) {
			const Vector3 middle = creature->get_position() + Vector3(0, 1, 0);
			if (creature->is_alive() && creature->node->is_visible() && !creature->group->is_friend() && !game->camera->is_position_behind(middle) && box.has_point(game->camera->get_screen(middle))) {
				enemies.push_back(creature.get());
			}
		}
		aim = NOTHING;
		std::vector<Fighter *> buildings;
		for (Fighter *rival : game->town->get_seen_rivals()) {
			const Vector3 middle = rival->get_position() + Vector3(0, 1, 0);
			if (!game->camera->is_position_behind(middle) && box.has_point(game->camera->get_screen(middle))) {
				(rival->as_person() ? enemies : buildings).push_back(rival);
			}
		}
		enemies = enemies.empty() ? buildings : enemies; // people first
		if (enemies.empty()) { // or a click with an unsteady hand
			give_order(look(box.get_center()), ATTACK, false);
		} else {
			attack(enemies);
		}
		game->refresh();
		return;
	}
	if (aim == GUARD) {
		aim = NOTHING;
		if (!found.people.empty()) {
			orders::give(game->town, "guard", selected.people, orders::NONE, found.people);
		}
		game->refresh();
		return;
	}
	if (aim == PATROL) {
		std::vector<Vector3> border;
		for (const PackedVector3Array &line : game->town->get_territory().get_lines()) {
			std::copy_if(line.begin(), line.end(), std::back_inserter(border), [&](const Vector3 &point) { return !game->camera->is_position_behind(point) && box.has_point(game->camera->get_screen(point)); });
		}
		if (border.empty()) {
			game->town->tell("Draw the box over a part of your border");
			return;
		}
		aim = NOTHING;
		aim_kept = false;
		orders::give(game->town, "patrol_border", selected.people, game->town->get_territory().find_part(border));
		game->refresh();
		return;
	}
	if (found.people.empty()) {
		for (const std::unique_ptr<Place> &place : game->town->places) {
			const Vector3 middle = place->node->get_position() + Vector3(0, 2, 0);
			if (!game->camera->is_position_behind(middle) && box.has_point(game->camera->get_screen(middle))) {
				found.places.push_back(place.get());
			}
		}
	}
	if (is_held(KEY_SHIFT)) {
		Selection next = selected;
		next.add(found);
		select(next);
	} else if (is_held(KEY_CTRL)) {
		Selection next = selected;
		for (Person *person : found.people) {
			add_or_remove(next.people, person, true);
		}
		select(next);
	} else {
		select(found);
	}
}

void Session::order(const Vector2 &point) {
	selected.forget_gone();
	const bool one_more = aim == PATROL && is_held(KEY_SHIFT);
	if (placement || (aim != NOTHING && !one_more)) { // a right click lets go
		cancel();
		return;
	}
	aim_kept = one_more;
	if (get_aim() == NOTHING && !is_held(KEY_SHIFT) && can_draw_front()) { // the order comes when the button is let go
		const Goal goal = look(point);
		const bool enemy = goal.dwelling || (goal.source && goal.source->creature && goal.source->creature->is_alive());
		if (!enemy && find_task(goal).is_empty()) {
			drawing_front = true;
			front_start = front_end = point;
			return;
		}
	}
	order_at(point);
}

void Session::order_at(const Vector2 &point) {
	give_order(look(point), get_aim(), is_held(KEY_SHIFT));
}

/// What people do there. Empty when they only walk.
String Session::find_task(const Goal &goal) const {
	const String task = Town::find_task_at(goal.source, goal.place);
	const bool forge = goal.place && goal.place->built && !goal.place->needs_work() && !game->town->get_forge(goal.place).is_empty();
	return task.is_empty() && forge && !game->town->orders.empty() ? String("forge") : task;
}

/// The training for what they have in their hands, or else for a weapon in the store.
String Session::find_training(const Person *person, const Place *place) const {
	String possible;
	const Array order = Rules::data()["training_order"];
	for (int i = 0; i < order.size(); i++) {
		const Dictionary work = Rules::get_task(order[i]);
		if (work["workplace"] != Variant(place->node->get_kind())) {
			continue;
		}
		if (person->task == String(order[i]) || Dictionary(work.get("items", Dictionary())).has(person->held.kind)) {
			return order[i];
		}
		if (possible.is_empty() && game->town->find_task_lock(order[i]).is_empty() && Town::find_weakness(person, order[i]).is_empty()) {
			possible = order[i];
		}
	}
	return possible;
}

void Session::train(Place *place) {
	int without = 0;
	const std::vector<Person *> group = selected.people;
	const Array order = Rules::data()["training_order"];
	std::vector<String> wanted;
	for (const Person *person : group) {
		wanted.push_back(find_training(person, place));
		without += wanted.back().is_empty();
	}
	for (int i = 0; i < order.size(); i++) {
		std::vector<Person *> alike;
		for (size_t k = 0; k < group.size(); k++) {
			if (wanted[k] == String(order[i])) {
				alike.push_back(group[k]);
			}
		}
		if (!alike.empty()) {
			orders::give(game->town, "set_task", alike, String(order[i]), place);
		}
	}
	if (without > 0) {
		game->town->tell(without == 1 ? String("One of them has no weapon to train with") : itos(without) + " of them have no weapon to train with");
	}
}

/// Everyone selected attacks one of these.
void Session::attack(const std::vector<Fighter *> &enemies) {
	if (enemies.empty()) {
		game->town->tell("There is nobody to attack there");
		return;
	}
	orders::give(game->town, "attack", selected.people, orders::pack_enemies(game->town, enemies));
	for (const Fighter *enemy : enemies) {
		show_goal({ enemy->get_position() });
	}
}

void Session::give_order(const Goal &goal, Aim what, bool later) {
	Town *town = game->town;
	if (what == FLARE) {
		send_flare(goal.ground);
		return;
	}
	if (selected.people.empty()) {
		std::vector<Place *> machines;
		std::copy_if(selected.places.begin(), selected.places.end(), std::back_inserter(machines), [](const Place *place) { return place->built && Town::is_machine(place); });
		if (!machines.empty()) {
			Fighter *enemy = goal.rival ? goal.rival : goal.dwelling;
			if (goal.source && goal.source->creature && goal.source->creature->is_alive()) {
				enemy = goal.source->creature;
			}
			orders::give(town, "drive", machines, goal.ground, orders::pack_enemies(town, { enemy }));
			show_goal({ enemy ? enemy->get_position() : goal.ground });
			return;
		}
		for (Place *place : selected.places) { // new people go there
			orders::give(town, "set_rally", place, goal.ground, orders::find_number(town->sources, goal.source), goal.place);
		}
		if (!selected.places.empty()) {
			game->refresh();
		}
		return;
	}
	const std::vector<Person *> &people = selected.people;
	if (goal.dwelling && (what == ATTACK || what == NOTHING) && !later) {
		if (goal.dwelling->group->is_friend()) {
			town->tell("They are your friends");
		} else {
			attack({ goal.dwelling });
		}
		return;
	}
	if (goal.rival && (what == ATTACK || what == NOTHING) && !later) {
		attack({ goal.rival });
		return;
	}
	if (what == PATROL && goal.place && (goal.place->node->is_wall() || goal.place->node->get_kind() == "wall_tower")) {
		orders::give(town, "patrol_wall", people, goal.place, later);
		show_goal(goal);
	} else if (what == PATROL && !later && town->get_territory().get_distance_to_border(goal.ground) < BORDER_REACH) {
		orders::give(town, "patrol_border", people, BorderPart());
		show_goal({ goal.ground });
	} else if (what == PATROL) {
		orders::give(town, "patrol", people, goal.ground, later);
		show_goal({ goal.ground });
	} else if (what == GUARD) {
		const bool other = goal.person && !contains(people, goal.person);
		if (!other && !goal.place) {
			town->tell("Click a building or someone to guard");
			return;
		}
		if (other) {
			orders::give(town, "guard", people, orders::NONE, std::vector<Person *>{ goal.person });
			show_goal({ goal.person->node->get_position() });
		} else {
			orders::give(town, "guard", people, goal.place, std::vector<Person *>());
			show_goal(goal);
		}
	} else if (what == ATTACK) {
		Creature *enemy = goal.source ? goal.source->creature : nullptr;
		if (!enemy || !enemy->is_alive()) { // the nearest one there, for a click beside it or on the small map
			enemy = nullptr;
			float least = NEAR_ENEMY;
			for (const std::unique_ptr<Creature> &creature : town->creatures) {
				const float away = creature->get_position().distance_to(goal.ground);
				if (creature->is_alive() && creature->node->is_visible() && creature->kind->mode != CreatureKind::RUN && !creature->group->is_friend() && away < least) {
					least = away;
					enemy = creature.get();
				}
			}
		}
		Fighter *nearest = enemy;
		for (Fighter *rival : town->get_seen_rivals()) {
			if (const float away = rival->get_position().distance_to(goal.ground) - rival->get_girth(); away < (nearest ? nearest->get_position().distance_to(goal.ground) : NEAR_ENEMY)) {
				nearest = rival;
			}
		}
		attack(nearest ? std::vector<Fighter *>{ nearest } : std::vector<Fighter *>());
	} else if (what == REPAIR && !(goal.place && goal.place->needs_work())) {
		town->tell("There is nothing to build or repair there");
	} else {
		const String task = find_task(goal);
		if (later) {
			orders::give(town, "add_step", people, goal.ground, orders::find_number(town->sources, goal.source), task.is_empty() ? nullptr : goal.place);
		} else if (task.begins_with("train_")) {
			train(goal.place);
		} else if (!task.is_empty()) {
			orders::give(town, "send", people, orders::find_number(town->sources, goal.source), goal.place);
		} else {
			orders::give(town, "march", people, goal.ground, false, 0.0f, 0.0f);
		}
		show_goal(goal);
	}
	game->refresh();
}

void Session::send_flare(const Vector3 &where) {
	flare = where;
	flare_time = now();
	std::vector<Person *> guards;
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (person->task == "patrol" && !person->on_walls) { // the walls are not left alone
			guards.push_back(person.get());
		}
	}
	orders::give(game->town, "gather", guards, where);
	game->town->tell(guards.empty() ? String("A flare! Nobody is on patrol to answer it") : guards.size() == 1 ? String("A flare! One guard runs there") : "A flare! " + itos(guards.size()) + " guards run there");
	game->refresh();
}

void Session::begin_placing(const String &kind) {
	aim = NOTHING;
	placement = Placement::make(game->town, kind, advice::get_level(game->town, kind, build_level));
	placement->move(game->camera->get_ground(game->get_mouse()));
	game->refresh();
}

void Session::begin_moving(Place *place) {
	aim = NOTHING;
	placement = Placement::make_move(game->town, place);
	placement->move(game->camera->get_ground(game->get_mouse()));
	game->refresh();
}

void Session::place_building(bool again) {
	Town *town = game->town;
	const String kind = placement->get_kind();
	const String trouble = placement->find_trouble();
	if (!trouble.is_empty()) {
		town->tell(trouble);
		return;
	}
	placement->build(selected.people);
	const bool moved = placement->is_move();
	if (!again || moved || !town->find_missing(town->get_least_cost(kind, placement->get_level())).is_empty()) {
		placement.reset();
	}
	game->refresh();
}

// The keys

bool Session::press(const Ref<InputEventKey> &event) {
	const Key key = event->get_physical_keycode() != KEY_NONE ? event->get_physical_keycode() : event->get_keycode();
	const bool shift = event->is_shift_pressed(), ctrl = event->is_ctrl_pressed(), alt = event->is_alt_pressed();
	selected.forget_gone();
	if (key >= KEY_0 && key <= KEY_9) {
		use_group(key - KEY_0, ctrl, shift);
		return true;
	}
	if (key >= KEY_F5 && key <= KEY_F8) {
		const int number = key - KEY_F5;
		if (ctrl) {
			camera_places[number] = game->camera->get_place();
			has_camera_place[number] = true;
			game->town->tell("Camera place " + itos(number + 1) + " is set");
		} else if (has_camera_place[number]) {
			game->camera->go_to(camera_places[number]);
		}
		return true;
	}
	const Key recruits[] = { KEY_Z, KEY_X, KEY_C, KEY_V, KEY_B, KEY_N, KEY_M, KEY_COMMA };
	for (int i = 0; i < 8; i++) {
		if (key == recruits[i] && !ctrl) {
			recruit(i, shift);
			return true;
		}
	}
	switch (key) {
		case KEY_H: stop(); break;
		case KEY_Y: back_to_work(); break;
		case KEY_U: unload(); break;
		case KEY_DELETE: demolish(); break;
		case KEY_PERIOD: select_idle(shift); break;
		case KEY_SLASH: select_idle(shift, true); break;
		case KEY_F: followed = selected.people.empty() || followed ? nullptr : selected.people[0]; break;
		case KEY_R: game->camera->turn_back(); break;
		case KEY_K: set_aim(FLARE); break;
		case KEY_BRACKETLEFT:
		case KEY_BRACKETRIGHT:
			if (placement) {
				placement->turn(key == KEY_BRACKETLEFT ? Math::PI / 8 : -Math::PI / 8);
			}
			break;
		case KEY_L:
			tree_open = !tree_open;
			game->refresh();
			break;
		case KEY_F10:
			menu_open = !menu_open;
			game->refresh();
			break;
		case KEY_PAUSE: game->set_paused(!game->is_paused()); break;
		case KEY_SPACE:
			if (shift) {
				game->set_paused(!game->is_paused());
			} else if (!selected.is_empty()) {
				show_selection();
			}
			break;
		case KEY_G:
			if (!alt) {
				return false;
			}
			hidden = !hidden;
			game->refresh();
			break;
		default: return false;
	}
	return true;
}

void Session::cancel() {
	if (placement || aim != NOTHING) {
		placement.reset();
		aim = NOTHING;
	} else if (hidden) {
		hidden = false;
	} else if (menu_open) {
		menu_open = false;
	} else if (!selected.is_empty()) {
		select(Selection());
	} else {
		menu_open = true;
	}
	game->refresh();
}

void Session::stop() {
	if (!selected.people.empty()) {
		orders::give(game->town, "set_task", selected.people, "idle", orders::NONE);
		game->refresh();
	}
}

void Session::back_to_work() {
	if (!selected.people.empty()) {
		orders::give(game->town, "back_to_work", selected.people);
		game->refresh();
	}
}

/// Those inside come out, and stop what they did there.
void Session::unload() {
	Selection out;
	for (const Place *place : selected.places) {
		for (Person *person : game->town->get_inside(place)) {
			if (person->school_days <= 0) {
				out.people.push_back(person);
			}
		}
	}
	if (!out.people.empty()) {
		orders::give(game->town, "set_task", out.people, "idle", orders::NONE);
		select(out);
	}
}

void Session::demolish() {
	if (selected.places.empty()) {
		return;
	}
	const std::vector<Place *> places = selected.places;
	const auto destroy = [this, places] {
		for (Place *place : places) {
			orders::give(game->town, "remove", place);
		}
		select(Selection());
	};
	if (std::all_of(places.begin(), places.end(), [](const Place *place) { return !place->built && !place->moving; })) {
		destroy(); // the cost of a site comes back
		return;
	}
	const String what = places.size() > 1 ? itos(places.size()) + (std::all_of(places.begin(), places.end(), Town::is_machine) ? " machines" : " buildings") : "the " + String(Rules::get_building(places[0]->node->get_kind())["name"]).to_lower();
	PackedStringArray back;
	for (const char *name : RESOURCES) {
		int sum = 0;
		for (const Place *place : places) {
			sum += (int)game->town->get_refund(place).get(name, 0);
		}
		if (sum > 0) {
			back.push_back(vformat("%d %s", sum, name));
		}
	}
	const String text = back.is_empty() ? String("What it cost does not come back. Building technology 3 gives a part of it back.") : "You get " + String(" and ").join(back) + " back.";
	game->open(make_question_screen("Destroy " + what + "?", "It is gone for good. " + text, "Destroy", destroy));
}

void Session::recruit(int number, bool many) {
	const std::vector<Dictionary> kinds = get_recruits();
	if (number >= (int)kinds.size()) {
		return;
	}
	Town *town = game->town;
	const int count = many ? 5 : 1;
	String missing = find_recruit_lock(kinds[number]);
	if (missing.is_empty()) {
		missing = town->find_missing(Town::get_recruit_cost(kinds[number], count));
	}
	if (!missing.is_empty()) {
		town->tell(missing);
		return;
	}
	// The one with the least to do takes them.
	const auto get_queue = [town](const Place *place) { return std::count_if(town->recruits.begin(), town->recruits.end(), [place](const std::unique_ptr<Recruit> &one) { return one->at == place; }); };
	Place *least = *std::min_element(selected.places.begin(), selected.places.end(), [&](const Place *a, const Place *b) { return get_queue(a) < get_queue(b); });
	orders::give(town, "recruit", String(Dictionary(kinds[number])["name"]), least, count);
	game->refresh();
}

void Session::leave() {
	const bool story = game->town == game->story;
	game->open(make_question_screen(story ? "Leave the town?" : "Leave the battle?", story ? "Your story is saved. You come back to this same moment." : "This battle ends when you leave.",
			story ? "Save and leave" : "Leave", [this] { game->leave_town(); }));
}

// Every frame

/// A number that is another one when the panels have something else to show.
int64_t Session::get_state() const {
	const Town *town = game->town;
	Array state = Array::make(town->stock.hash(), town->items.hash(), town->count_people(), town->get_room(), (int)town->orders.size(), (int)town->recruits.size(), town->get_idle().size(), town->general_level, town->get_field_level("building"), town->get_field_level("smithing"), town->has_building("blacksmith"), town->get_alarm());
	for (const std::unique_ptr<Unit> &unit : town->units) {
		if (tree_open || unit->key >= 0) {
			state.append_array(Array::make(unit->line, unit->number, unit->path, unit->key));
			for (const Person *person : town->get_members(unit.get())) {
				state.append_array(Array::make(person->title, person->school_days > 0));
			}
		}
	}
	for (const Person *person : selected.people) {
		if (selected.people.size() == 1) {
			state.append_array(Array::make(person->held.kind, person->held.level, person->level, person->load, person->stats[0] + person->stats[1] + person->stats[2] + person->stats[3]));
		}
		state.append_array(Array::make(person->title, person->task, person->ready, person->trains, person->school_days > 0, person->gone));
		state.append_array(Array::make(person->role, person->formed, person->squad ? person->squad->number : 0, person->squad ? person->squad->formation * 1000 + person->squad->behaviour * 100 + person->squad->plan * 10 + person->squad->on_call : 0));
	}
	for (const Place *place : selected.places) {
		state.append_array(Array::make(place->node->get_level(), place->needs_builders(), place->needs_work(), place->built, place->gone, (int)town->get_inside(place).size(), place->has_rally));
	}
	if (is_market_open()) { // its rates change with time
		state.push_back(count_deals());
		for (const char *name : RESOURCES) {
			state.push_back(Math::round(town->get_price_shift(name)));
			state.push_back(given == name ? 0 : town->get_exchange(given, name, count_deals()));
		}
	}
	if (selected.source) {
		state.append(selected.source->amount > 0);
		state.append(selected.source->creature && selected.source->creature->is_alive());
	}
	if (selected.dwelling) {
		state.append_array(Array::make(selected.dwelling->health > 0, selected.dwelling->group->stage, selected.dwelling->group->is_friend()));
	}
	if (selected.rival) {
		const Person *person = selected.rival->as_person();
		const Place *place = selected.rival->as_place();
		state.append_array(Array::make(selected.rival->can_be_hurt(), person ? person->title : String(), person ? person->held.level : place->node->get_level(), place && place->built));
	}
	return state.hash();
}

void Session::process(double delta) {
	if (drawing_front) {
		front_end = game->get_mouse();
		if (!Input::get_singleton()->is_mouse_button_pressed(MOUSE_BUTTON_RIGHT)) {
			drawing_front = false;
			selected.forget_gone();
			Vector3 middle;
			float turn = 0, width = 0;
			if (can_draw_front() && get_front(middle, turn, width)) {
				orders::give(game->town, "march", selected.people, game->town->keep_on_map(middle, game->town->is_round() ? 0.48 : 0.6), true, turn, width);
				game->refresh();
			} else if (!selected.is_empty()) {
				order_at(front_start);
			}
		}
	}
	if ((state_age += delta) > 0.25) {
		state_age = 0;
		if (const int64_t state = get_state(); state != shown_state) {
			shown_state = state;
			game->refresh_later();
		}
	}
	if (aim_kept && !is_held(KEY_SHIFT)) {
		aim_kept = false;
		aim = NOTHING;
		game->refresh();
	}
	if (followed) {
		if (followed->gone) {
			followed = nullptr;
		} else {
			game->camera->go_to(followed->node->get_position());
		}
	}
	const bool over_town = !game->is_mouse_on_panel();
	if (placement && !turning && over_town) {
		placement->move(game->camera->get_ground(game->get_mouse()));
	}
	if ((hover_age += delta) > 0.08) {
		hover_age = 0;
		hover = over_town && !dragging && !placement ? look(game->get_mouse()) : Goal();
	}
}

/// As in 0 A.D., the mouse shows what the selected people would bring from there.
String Session::get_pointer() const {
	if (selected.people.empty() || dragging || placement || get_aim() != NOTHING || game->is_mouse_on_panel()) {
		return "";
	}
	const String task = find_task(hover);
	if (task == "mine") {
		return hover.source->kind == "iron_deposit" ? "iron" : "stone";
	}
	if (task == "farm") {
		return hover.source ? "fruit" : "farm";
	}
	return task == "wood" ? "wood" : task == "hunt" || task == "herd" ? "meat" : "";
}

// What is drawn over the town

void Session::show_goal(const Goal &where) {
	goal = where.source ? where.source->node->get_position() : where.place ? where.place->node->get_position() : where.ground;
	goal_radius = where.source ? 3 : where.place ? 8 : 2;
	goal_time = now();
}

/// A ring that closes around the place where people were sent.
void Session::draw_goal(Control *canvas) const {
	const float age = (now() - goal_time) / 700.0;
	if (goal_radius > 0 && age < 1 && !game->camera->is_position_behind(goal)) {
		canvas->draw_polyline(get_circle(game->camera, goal, goal_radius * (1.6 - 0.6 * age)), Color(ui::GOOD, 1 - age * age), 3, true);
	}
}

/// The part of the border that someone is in charge of.
void Session::draw_border(Control *canvas, const BorderPart &part) const {
	const Territory &territory = game->town->get_territory();
	const std::vector<PackedVector3Array> &lines = territory.get_lines();
	for (size_t number = 0; number < lines.size(); number++) {
		const PackedVector3Array &line = lines[number];
		for (int i = 0; i < line.size(); i++) {
			const Vector3 from = line[i], to = line[(i + 1) % line.size()];
			if (territory.is_in(part, number, from) && !game->camera->is_position_behind(from) && !game->camera->is_position_behind(to)) {
				canvas->draw_line(game->camera->get_screen(from), game->camera->get_screen(to), Color(1, 1, 1, 0.75), 3, true);
			}
		}
	}
}

/// The round of the first one selected who patrols, with what they do later.
void Session::draw_patrol(Control *canvas) const {
	for (const Person *person : selected.people) {
		if (!person->gone && Town::is_on_border(person)) {
			draw_border(canvas, person->border_part);
			return;
		}
		if (!person->gone && person->on_walls) { // all that is linked, so one sees how far they go
			const std::vector<Vector3> lines = game->town->get_wall_lines(person);
			for (size_t i = 0; i + 1 < lines.size(); i += 2) {
				if (!game->camera->is_position_behind(lines[i]) && !game->camera->is_position_behind(lines[i + 1])) {
					canvas->draw_line(game->camera->get_screen(lines[i]), game->camera->get_screen(lines[i + 1]), Color(1, 1, 1, 0.75), 3, true);
				}
			}
			return;
		}
		std::vector<Vector3> stops = person->patrol_stops;
		for (const Person::Step &step : person->steps) {
			if (step.patrol && !step.place) {
				stops.push_back(step.goal);
			}
		}
		if (stops.empty() || person->gone) {
			continue;
		}
		for (size_t i = 0; i < stops.size(); i++) {
			const Vector3 from = stops[i], to = stops[(i + 1) % stops.size()];
			if (!game->camera->is_position_behind(from) && !game->camera->is_position_behind(to)) {
				canvas->draw_dashed_line(game->camera->get_screen(from), game->camera->get_screen(to), Color(get_player_color(), 0.9), 2, 9);
				canvas->draw_circle(game->camera->get_screen(from), 4, get_player_color());
			}
		}
		return;
	}
}

void Session::draw_rally(Control *canvas, const Place *place) const {
	const Vector3 from = place->node->get_position();
	const TownCamera *camera = game->camera;
	if (!place->has_rally || camera->is_position_behind(place->rally) || camera->is_position_behind(from)) {
		return;
	}
	const Vector2 foot = camera->get_screen(place->rally);
	canvas->draw_dashed_line(camera->get_screen(from), foot, Color(get_player_color(), 0.9), 2, 9);
	canvas->draw_line(foot, foot - Vector2(0, 40), Color::hex(0x1A1208FF), 5);
	canvas->draw_line(foot - Vector2(0, 1), foot - Vector2(0, 39), Color::hex(0x9A6A35FF), 2.6);
	const PackedVector2Array cloth = { foot + Vector2(2, -39), foot + Vector2(24, -35), foot + Vector2(19, -29), foot + Vector2(24, -22), foot + Vector2(2, -22) };
	canvas->draw_colored_polygon(cloth, Color::hex(0x2450B8FF));
	canvas->draw_polyline(cloth, Color(0, 0, 0, 0.7), 1.2, true);
}

void Session::draw_selection(Control *canvas) const {
	const TownCamera *camera = game->camera;
	for (const Person *person : selected.people) {
		const Vector3 place = person->node->get_position();
		if (!person->gone && !person->inside && !camera->is_position_behind(place)) {
			draw_ring(canvas, get_circle(camera, place, 1.6, 20), get_player_color());
		}
	}
	for (const std::unique_ptr<Place> &place : game->town->places) { // where another tower can't stand
		if (placement && place->node->get_kind() == placement->get_kind() && game->town->get_lonely_reach(place.get()) > 0 && !camera->is_position_behind(place->node->get_position())) {
			canvas->draw_polyline(get_circle(camera, place->node->get_position(), game->town->get_lonely_reach(place.get()), 72), Color(1, 0.3, 0.2, 0.8), 2, true);
		}
	}
	for (const Place *place : selected.places) {
		if (!place->gone && !camera->is_position_behind(place->node->get_position())) {
			draw_ring(canvas, get_plot(camera, place), get_player_color());
			if (const float reach = place->built && selected.places.size() == 1 ? game->town->get_tower_reach(place) : 0.0; reach > 0) { // how far those inside shoot
				canvas->draw_polyline(get_circle(camera, place->node->get_position(), reach, 72), Color(1, 0.85, 0.4, 0.8), 2, true);
			}
			draw_rally(canvas, place);
		}
	}
	if (selected.source && selected.source->node->is_visible() && !camera->is_position_behind(selected.source->node->get_position())) {
		draw_ring(canvas, get_circle(camera, selected.source->node->get_position(), get_ring_size(selected.source), 28), Color(1, 1, 1));
	}
	if (selected.dwelling && selected.dwelling->health > 0 && !camera->is_position_behind(selected.dwelling->get_position())) {
		draw_ring(canvas, get_circle(camera, selected.dwelling->get_position(), selected.dwelling->girth + 1.5, 28), Color(1, 1, 1));
	}
	const auto mark_rival = [&](Fighter *rival, float alpha) {
		if (rival->can_be_hurt() && rival->get_body()->is_visible() && !camera->is_position_behind(rival->get_position())) {
			draw_ring(canvas, rival->as_place() ? get_plot(camera, rival->as_place()) : get_circle(camera, rival->get_position(), 1.6, 20), Color(ENEMY, alpha));
		}
	};
	if (selected.rival) {
		mark_rival(selected.rival, 1);
	}
	// What the mouse is on, faintly
	if (hover.person && !hover.person->gone && !contains(selected.people, hover.person)) {
		draw_ring(canvas, get_circle(camera, hover.person->node->get_position(), 1.6, 20), Color(get_player_color(), 0.5));
	} else if (hover.place && !hover.place->gone && !contains(selected.places, hover.place)) {
		draw_ring(canvas, get_plot(camera, hover.place), Color(get_player_color(), 0.5));
	} else if (hover.source && hover.source->node->is_visible() && hover.source != selected.source) {
		draw_ring(canvas, get_circle(camera, hover.source->node->get_position(), get_ring_size(hover.source), 28), Color(1, 1, 1, 0.5));
	} else if (hover.rival && hover.rival != selected.rival) {
		mark_rival(hover.rival, 0.5);
	} else if (hover.dwelling && hover.dwelling->health > 0 && hover.dwelling != selected.dwelling) {
		draw_ring(canvas, get_circle(camera, hover.dwelling->get_position(), hover.dwelling->girth + 1.5, 28), Color(1, 1, 1, 0.5));
	}
}

/// A mark over those who are idle, have to wait or can take a new class.
void Session::draw_people_marks(Control *canvas) const {
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (person->inside) {
			continue;
		}
		const bool ready = person->ready, waits = person->stage == Person::WAITING;
		const Vector3 head = person->node->get_position() + Vector3(0, 5.4, 0);
		if ((!ready && !waits && !person->is_idle()) || game->camera->is_position_behind(head)) {
			continue;
		}
		// An arrow up for a new class, else one that points at the person.
		const float size = ready ? 9 : -9;
		const Vector2 tip = game->camera->get_screen(head) - Vector2(0, ready ? 9 : 0);
		if (!canvas->get_rect().has_point(tip)) {
			continue;
		}
		const PackedVector2Array shape = { tip, tip + Vector2(-6, size), tip + Vector2(6, size) };
		PackedVector2Array line = shape;
		line.push_back(tip);
		canvas->draw_colored_polygon(shape, ready ? ui::SELECTED : waits ? Color::hex(0xE8803CFF) : Color::hex(0xFFF3C4FF));
		canvas->draw_polyline(line, Color::hex(0x1A1208FF), 1.5, true);
	}
}

/// The colour of the town on the map, a little brighter.
Color Session::get_player_color() const {
	return game->town->get_color().lerp(Color(1, 1, 1), 0.2);
}

/// As in 0 A.D., a bar over those who are hurt, in a fight or selected: green for people, red for creatures.
void Session::draw_health(Control *canvas) const {
	const auto draw = [&](const Fighter &fighter, float height, const Color &color) {
		const Vector3 above = fighter.get_position() + Vector3(0, height, 0);
		if (game->camera->is_position_behind(above)) {
			return;
		}
		const Vector2 point = game->camera->get_screen(above);
		if (!canvas->get_rect().has_point(point)) {
			return;
		}
		const float size = CLAMP(point.distance_to(game->camera->get_screen(above + Vector3(0, 1.4, 0))), 10.0f, 30.0f);
		const Rect2 bar = Rect2(point - Vector2(size, 2), Vector2(size * 2, 4));
		canvas->draw_rect(bar.grow(1), Color(0, 0, 0, 0.8));
		canvas->draw_rect(Rect2(bar.position, Vector2(bar.size.x * fighter.get_health_share(), bar.size.y)), color);
	};
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (person->can_be_hurt() && (person->get_health_share() < 0.995 || person->quiet < 3 || contains(selected.people, person.get()))) {
			draw(*person, 5.1, Color::hex(0x3CC020FF));
		}
	}
	for (Fighter *rival : game->town->get_seen_rivals()) {
		const Place *place = rival->as_place();
		if (rival->get_health_share() < 0.995 || (!place && rival->quiet < 3) || selected.rival == rival) {
			draw(*rival, place ? 9 : 5.1, ENEMY);
		}
	}
	for (const std::unique_ptr<Creature> &creature : game->town->creatures) {
		if (creature->is_alive() && creature->node->is_visible() && (creature->get_health_share() < 0.995 || creature->quiet < 3 || selected.source == creature->source)) {
			draw(*creature, creature->node->get_height() + creature->lift + 0.8, creature->group->is_friend() ? Color::hex(0x5C9BFFFF) : creature->stage == Creature::FIGHTING || creature->kind->is_dangerous() ? Color::hex(0xE02A20FF) : Color::hex(0xE0B030FF));
		}
	}
	for (const std::unique_ptr<Dwelling> &dwelling : game->town->dwellings) {
		if (dwelling->health > 0 && dwelling->node->is_visible() && (dwelling->health < dwelling->full || selected.dwelling == dwelling.get())) {
			draw(*dwelling, Object::cast_to<MeshInstance3D>(dwelling->node)->get_aabb().size.y + 1, dwelling->group->is_friend() ? Color::hex(0x5C9BFFFF) : Color::hex(0xE02A20FF));
		}
	}
}

/// How far building sites are, and how many people are inside.
void Session::draw_building_marks(Control *canvas) const {
	HashMap<const Place *, int> inside;
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (person->inside) {
			inside[person->place]++;
		}
	}
	for (const std::unique_ptr<Place> &place : game->town->places) {
		const Vector3 above = place->node->get_position() + Vector3(0, place->built ? 9 : 5, 0);
		if (game->camera->is_position_behind(above)) {
			continue;
		}
		const Vector2 point = game->camera->get_screen(above);
		if (place->needs_builders()) {
			const Rect2 bar = Rect2(point - Vector2(26, 3), Vector2(52, 6));
			canvas->draw_rect(bar.grow(1), Color(0, 0, 0));
			canvas->draw_rect(Rect2(bar.position, Vector2(bar.size.x * place->get_progress(), bar.size.y)), ui::METER);
		} else if (place->needs_work()) {
			const Rect2 bar = Rect2(point - Vector2(26, 2), Vector2(52, 4));
			canvas->draw_rect(bar.grow(1), Color(0, 0, 0, 0.8));
			canvas->draw_rect(Rect2(bar.position, Vector2(bar.size.x * game->town->get_health_share(place.get()), bar.size.y)), Color::hex(0x3CC020FF));
		}
		if (inside.has(place.get())) {
			const String count = itos(inside[place.get()]);
			const float width = 21 + ui::width_of(count, 14);
			const Rect2 sign = Rect2(point + Vector2(-width / 2, 8), Vector2(width, 18));
			canvas->draw_rect(sign, Color(0, 0, 0, 0.6));
			canvas->draw_texture_rect(ui::icon("people"), Rect2(sign.position + Vector2(1, 1), Vector2(16, 16)), false);
			canvas->draw_string(ui::font(ui::BOLD), sign.position + Vector2(18, 14), count, HORIZONTAL_ALIGNMENT_LEFT, -1, 14, ui::TITLE);
		}
	}
}

void Session::draw_marks(Control *canvas) {
	draw_patrol(canvas);
	draw_selection(canvas);
	draw_building_marks(canvas);
	draw_people_marks(canvas);
	draw_health(canvas);
	draw_goal(canvas);
	draw_flags(canvas);
	draw_front(canvas);
	draw_comparison(canvas);
	if (const float age = (now() - flare_time) / 1000.0; flare_time > 0 && now() - flare_time < FLARE_TIME && !game->camera->is_position_behind(flare)) {
		canvas->draw_polyline(get_circle(game->camera, flare, 2 + Math::fmod(age * 6, 8.0f)), Color(1, 0.35, 0.2, 1 - Math::fmod(age * 6, 8.0f) / 8), 4, true);
	}
	if (const Town *town = game->town; town->alarm_left > 0 && !game->camera->is_position_behind(town->alarm)) { // where someone was hurt
		const float age = Math::fmod((6 - town->alarm_left) * 1.2, 1.0);
		canvas->draw_polyline(get_circle(game->camera, town->alarm, 1.5 + age * 4), Color(1, 0.25, 0.15, 1 - age), 3, true);
	}
	if (dragging) { // a white line on a black one, as in 0 A.D.
		const Rect2 box = get_box();
		canvas->draw_rect(Rect2(box.position + Vector2(1, 1), box.size), Color(0, 0, 0), false, 1);
		canvas->draw_rect(box, Color(1, 1, 1), false, 1);
	}
	if (map_marks) {
		map_marks->queue_redraw();
	}
}

namespace godot {

Screen *make_session_screen() {
	return new Session;
}

} // namespace godot
