#include "game/game.h"
#include "rules/rules.h"
#include "screens/advice.h"
#include "screens/session.h"
#include "town/orders.h"

#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/time.hpp>

#include <algorithm>
#include <map>

using namespace godot;

namespace {

const float STEP = ui::BUTTON + 1; // from one button to the next
const float WIDTH = 1024; // of the panels at the bottom, together
const Color HEALTH = Color::hex(0x30A01AFF), LOAD = Color::hex(0xE08A1EFF), EMPTY = Color::hex(0x4A4A4AFF), EXPERIENCE = Color::hex(0xE8E8E8FF), LEARNING = Color::hex(0x4C86D8FF), RESISTANCE = Color::hex(0xC9B458FF);
const Color BAND = Color::hex(0x1B3C86B0);
const float SPEEDS[] = { 0.5, 1, 1.5, 2, 4 };

Rect2 get_slot(int column, int row) {
	return Rect2(6 + column * STEP, 6 + row * STEP, ui::BUTTON, ui::BUTTON);
}

String get_kind_name(const Place *place) {
	return Rules::get_building(place->node->get_kind())["name"];
}

/// "Berry bush"
String get_source_name(const Source *source) {
	if (source->creature) {
		return source->creature->kind->name;
	}
	if (!source->book.is_empty()) {
		return Town::describe_book(source->book)["name"];
	}
	const String name = source->kind.replace("_", " ");
	return name.left(1).to_upper() + name.substr(1);
}

Ref<Texture2D> get_source_picture(const Source *source) {
	if (!source->book.is_empty()) {
		return ui::icon("scroll");
	}
	return ui::hud_picture(source->is_bush() ? String("bush") : source->creature || source->kind.ends_with("deposit") ? source->kind : String("tree"));
}

String get_people_text(int count) {
	return count == 1 ? String("1 person") : itos(count) + " people";
}

String get_speed_text(float speed) {
	return speed == Math::floor(speed) ? itos(speed) : String::num(speed, 1);
}

} // namespace

void Session::build() {
	selected.forget_gone();
	before.forget_gone();
	for (Selection &group : groups) {
		group.forget_gone();
	}
	if (selected.people.empty() && (aim == PATROL || aim == GUARD || aim == REPAIR || aim == ATTACK)) {
		aim = NOTHING;
	}
	map_marks = nullptr;
	if (hidden) {
		return;
	}
	const Vector2 window = game->get_window_size();
	Control *all = game->get_layer();
	const float left = Math::floor((window.x - WIDTH) / 2);
	if (!selected.is_empty()) {
		// The middle one lies behind those at its sides.
		middle_panel(ui::hud_panel(all, Rect2(left + 398, window.y - 204, 228, 204), ui::MIDDLE_PART));
		left_panel(ui::hud_panel(all, Rect2(left + 196, window.y - 166, 206, 166), ui::LEFT_PART));
		right_panel(ui::hud_panel(all, Rect2(left + 622, window.y - 166, 402, 166), ui::RIGHT_PART));
		queue_panel(all, Rect2(left + 638, window.y - 218, 386, 54));
		if (!selected.people.empty()) {
			page_tabs(all, Vector2(left + 638, window.y - (game->town->orders.empty() ? 196 : 250)));
		}
	}
	small_map(all, Rect2(left, window.y - 204, 200, 204));
	group_buttons(all);
	alarm_bell(all);
	unit_tree(all);
	top_bar(all);

	static const char *ASKS[] = { "", "Click a place, a wall or your border, or draw a box over a part of the border", "Click a building or someone to guard, or draw a box over a group", "Click a building to work on", "Click where the flare goes up", "Click an animal or monster to attack, or draw a box over a group" };
	const auto get_ask = [this] { return placement ? placement->get_advice() : String(ASKS[aim]); };
	const String ask = get_ask();
	if (!ask.is_empty()) {
		const float wide = placement ? 560 : ui::width_of(ask, 17) + 30; // what is said while placing changes
		Control *sign = ui::hud_panel(all, Rect2((window.x - wide) / 2, 80, wide, 34), ui::QUEUE_PART);
		keep(ui::text(sign, ask, Rect2(0, 0, wide, 34), 17, ui::TITLE, ui::BOLD, ui::CENTER), get_ask);
	}
	if (game->is_paused()) {
		ui::text(all, "Game paused", Rect2(0, 130, window.x, 40), 34, ui::TITLE, ui::HEAD, ui::CENTER);
	}
}

// The top

void Session::top_bar(Control *parent) {
	Town *town = game->town;
	const float width = game->get_window_size().x;
	Control *bar = ui::top_ribbon(parent, width);
	const auto count = [town](const String &resource) -> int {
		if (resource == "food") {
			return town->count_working("farm") + town->count_working("hunt");
		}
		if (resource == "wood") {
			return town->count_working("wood");
		}
		if (resource == "leather") {
			return 0;
		}
		return std::count_if(town->people.begin(), town->people.end(), [&](const std::unique_ptr<Person> &person) {
			return person->task == "mine" && (person->source && person->source->kind == "iron_deposit") == (resource == "iron");
		});
	};
	// An icon, a number and a smaller one below it
	const auto counter = [&](float x, const String &icon, const std::function<String()> &value, const std::function<String()> &below, const ui::Action &action, const std::function<ui::Hint()> &hint) {
		Control *place = ui::group(bar, Rect2(x, 0, 73, 36));
		ui::image(place, ui::icon(icon), Rect2(0, 0, 36, 36));
		keep(ui::text(place, value(), Rect2(38, below ? 2 : 0, 40, below ? 20 : 34), 17), value);
		if (below) {
			keep(ui::text(place, below(), Rect2(38, 19, 40, 14), 13, ui::MUTED), below);
		}
		if (action) {
			ui::touch(place, Rect2(0, 0, 73, 34), action);
		}
		ui::hint(place, hint);
	};
	float x = 11;
	for (const char *name : RESOURCES) {
		const String resource = name;
		counter(x, name, [town, resource] { return itos(town->stock[resource]); }, [count, resource] { const int at_work = count(resource); return at_work > 0 ? itos(at_work) : String(); },
				resource == "food" ? ui::Action([this] { game->open(make_food_screen()); }) : ui::Action(), [town, count, resource]() -> ui::Hint {
					const String about = resource == "leather" ? vformat("Comes with the meat of hunted animals and of those in the pen, and from some monsters. The stores hold %d.", town->get_space(resource)) : vformat("%d gather it. The stores hold %d.", count(resource), town->get_space(resource));
					return { resource.capitalize(), KEY_NONE, about, {}, "", resource == "food" ? vformat("Eaten in a day: %d, at a ration of %d%%. Click to change the ration.", (int)Math::round(town->get_food_per_day()), town->get_ration()) : String() };
				});
		x += 73;
	}
	counter(x, "people", [town] { return itos(town->count_people()) + "/" + itos(town->get_room()); }, nullptr, nullptr, [town]() -> ui::Hint {
		return { "People", KEY_NONE, vformat("%d live here, with room for %d. The town centre and houses make room, and more at each level.", town->count_people(), town->get_room()) };
	});
	x += 86;
	counter(x, "morale", [town] { return itos(town->morale); }, nullptr, [this] { game->open(make_morale_screen()); }, [town]() -> ui::Hint {
		return { "Morale", KEY_NONE, town->is_in_revolt() ? "People revolt!" : town->morale < 50 ? "People are unhappy and slow." : "People are happy and work well.", {}, "", "Click to see why." };
	});

	x = width / 2 + 60;
	counter(x, "scroll", [town] { return itos(town->general_level); }, nullptr, [this] { game->open(make_technology_screen()); }, [town]() -> ui::Hint {
		return { "Technology", KEY_NONE, "The general level is " + itos(town->general_level) + "." + (town->get_points_to_next_general() > 0 ? vformat(" The next one takes %d more levels in any fields.", town->get_points_to_next_general()) : String()), {}, "", "Click to see all fields." };
	});
	keep(ui::text(bar, "Day " + itos(town->day), Rect2(x + 70, 0, 80, 34), 17, ui::TITLE), [town] { return "Day " + itos(town->day); });
	ui::hint(ui::drawing(bar, Rect2(x + 68, 5, 70, 28), [town](Control *c) {
		c->draw_rect(Rect2(2, 23, 46, 2), Color(0, 0, 0, 0.6));
		c->draw_rect(Rect2(2, 23, 46 * town->day_time, 2), ui::GOLD);
	}), []() -> ui::Hint { return { "The day", KEY_NONE, "People eat and learn every day." }; });

	const auto button = [&](float place, const ui::IconButton &what) { ui::icon_button(bar, Rect2(width - place + 3, 3, 28, 28), what); };
	const int speed = std::find(std::begin(SPEEDS), std::end(SPEEDS), game->get_speed()) - std::begin(SPEEDS);
	const auto change_speed = [this, speed](int way) {
		game->set_speed(SPEEDS[(speed + way + std::size(SPEEDS)) % std::size(SPEEDS)]);
		game->refresh();
	};
	ui::IconButton faster;
	faster.picture = ui::hud_picture("time");
	faster.bare = true;
	faster.count = game->get_speed() == 1 ? String() : get_speed_text(game->get_speed()) + "x";
	faster.action = [change_speed] { change_speed(1); };
	faster.right_action = [change_speed] { change_speed(-1); };
	faster.hint = [this]() -> ui::Hint { return { "Game speed", KEY_NONE, "Now " + get_speed_text(game->get_speed()) + " times.", {}, "", "Click for faster, right click for slower." }; };
	button(284, faster);
	ui::IconButton pause;
	pause.bare = true;
	pause.chosen = game->is_paused();
	pause.action = [this] { game->set_paused(!game->is_paused()); };
	pause.hint = [this]() -> ui::Hint { return { game->is_paused() ? "Go on" : "Pause", KEY_PAUSE, "Orders can be given while the game is paused." }; };
	button(254, pause);
	ui::drawing(bar, Rect2(width - 251, 3, 28, 28), [this](Control *c) {
		if (game->is_paused()) {
			c->draw_colored_polygon({ Vector2(8, 5), Vector2(22, 14), Vector2(8, 23) }, ui::TITLE);
		} else {
			c->draw_rect(Rect2(8, 6, 4, 16), ui::TITLE);
			c->draw_rect(Rect2(16, 6, 4, 16), ui::TITLE);
		}
	});
	ui::IconButton controls;
	controls.bare = true;
	controls.picture = ui::hud_picture("manual");
	controls.action = [this] { game->open(make_controls_screen()); };
	controls.hint = []() -> ui::Hint { return { "Controls", KEY_NONE, "The mouse and the keys." }; };
	button(224, controls);
	ui::IconButton settings;
	settings.bare = true;
	settings.picture = ui::hud_picture("settings");
	settings.action = [this] { game->open(make_settings_screen()); };
	settings.hint = []() -> ui::Hint { return { "Settings", KEY_NONE, "Sound, picture and size of the panels." }; };
	button(194, settings);

	ui::image(parent, ui::icon("emblem"), Rect2(width / 2 - 48, -26, 96, 96));
	ui::image(parent, ui::hud_picture("emblem_over"), Rect2(width / 2 - 48, -26, 96, 96));
	if (menu_open) {
		menu(parent);
	}
	ui::stone_button(bar, "Menu", Rect2(width - 161, 4, 156, 28), [this] {
		menu_open = !menu_open;
		game->refresh();
	});
}

/// It slides out below its button.
void Session::menu(Control *parent) {
	const bool story = game->town == game->story;
	std::vector<std::pair<String, ui::Action>> entries;
	if (story) {
		entries.push_back({ "Save", [this] {
							   menu_open = false;
							   game->save_story();
							   game->town->tell("The story is saved");
							   game->refresh();
						   } });
	}
	entries.push_back({ "Settings", [this] {
						   menu_open = false;
						   game->open(make_settings_screen());
					   } });
	entries.push_back({ "Controls", [this] {
						   menu_open = false;
						   game->open(make_controls_screen());
					   } });
	entries.push_back({ game->is_paused() ? "Go on" : "Pause", [this] {
						   menu_open = false;
						   game->set_paused(!game->is_paused());
					   } });
	entries.push_back({ story ? "Save and leave" : "Leave the battle", [this] {
						   menu_open = false;
						   leave();
					   } });
	const float width = game->get_window_size().x;
	Control *panel = ui::hud_panel(parent, Rect2(width - 164, 33, 164, 10 + entries.size() * 34), ui::QUEUE_PART);
	for (size_t i = 0; i < entries.size(); i++) {
		ui::stone_button(panel, entries[i].first, Rect2(8, 8 + i * 34, 148, 28), entries[i].second);
	}
}

/// The numbered groups at the left edge.
void Session::group_buttons(Control *parent) {
	const float top = Math::floor(game->get_window_size().y / 2) - 228;
	int shown = 0;
	for (int i = 0; i < 10; i++) {
		const int number = (i + 1) % 10; // the 0 comes last, as on the keyboard
		const Selection group = get_group(number);
		if (group.is_empty()) {
			continue;
		}
		ui::IconButton button;
		button.picture = group.people.empty() ? ui::picture(group.places[0]->node->get_kind(), group.places[0]->node->get_level()) : ui::icon(group.people[0]->get_class().get_icon());
		button.count = itos(group.count());
		button.action = [this, number] { use_group(number, false, Input::get_singleton()->is_key_pressed(KEY_SHIFT)); };
		button.hint = [number]() -> ui::Hint { return { "Group " + itos(number), Key(KEY_0 + number), "Press the key twice to look at it.", {}, "", vformat("Ctrl+%d makes a new group of those who are selected.", number) }; };
		const Rect2 rect = Rect2(0, top + shown++ * STEP, ui::BUTTON, ui::BUTTON);
		ui::icon_button(parent, rect, button);
		ui::text(parent, itos(number), Rect2(rect.position + Vector2(5, 2), Vector2(12, 13)), 12, ui::SELECTED, ui::HEAVY);
	}
}

// The small map

Vector3 Session::get_map_place(const Vector2 &point) const {
	const Vector2 place = (Vector2(92, 92) - point) * game->town->get_map_size() / 184;
	return game->town->keep_on_map(Vector3(place.x, 0, place.y), 0.5);
}

void Session::small_map(Control *parent, const Rect2 &rect) {
	const float SIZE = 184;
	Control *panel = ui::hud_panel(parent, rect, ui::MAP_PART);
	const Rect2 inside = Rect2(8, 10, SIZE, SIZE);
	ui::image(panel, ui::hud_picture("map_background"), inside);
	Control *disc = ui::drawing(panel, inside, [SIZE](Control *c) { c->draw_circle(Vector2(SIZE, SIZE) / 2, SIZE / 2 - 1, Color(0.4, 0.45, 0.26)); });
	disc->set_clip_children_mode(CanvasItem::CLIP_CHILDREN_AND_DRAW);
	ui::image(disc, game->town->get_map(), Rect2(0, 0, SIZE, SIZE));
	ui::drawing(disc, Rect2(0, 0, SIZE, SIZE), [this, SIZE](Control *c) { c->draw_texture_rect(game->town->get_map(), Rect2(0, 0, SIZE, SIZE), false); })->set_material(game->town->make_map_darkness());
	map_marks = ui::drawing(disc, Rect2(0, 0, SIZE, SIZE), [this](Control *c) { draw_map_marks(c); });
	ui::image(panel, ui::hud_picture("map_ring"), Rect2(3, 5, 194, 194));

	Control *touches = ui::group(panel, inside);
	touches->set_mouse_filter(Control::MOUSE_FILTER_STOP);
	touches->connect("gui_input", ui::input_handler(touches, [this](const Ref<InputEvent> &event) {
		const Ref<InputEventMouseButton> click = event;
		const Ref<InputEventMouseMotion> motion = event;
		if (click.is_valid() && click->is_pressed()) {
			const Vector3 place = get_map_place(click->get_position());
			if (click->get_button_index() == MOUSE_BUTTON_RIGHT || (click->get_button_index() == MOUSE_BUTTON_LEFT && aim != NOTHING)) {
				const Aim what = get_aim();
				aim_kept = aim == PATROL && click->is_shift_pressed();
				aim = aim_kept ? PATROL : NOTHING;
				give_order({ place }, what, click->is_shift_pressed());
			} else if (click->get_button_index() == MOUSE_BUTTON_LEFT) {
				followed = nullptr;
				game->camera->go_to(place);
			}
		} else if (motion.is_valid() && motion->get_button_mask().has_flag(MOUSE_BUTTON_MASK_LEFT)) {
			game->camera->go_to(get_map_place(motion->get_position()));
		}
	}));

	// Two corners are buttons.
	const auto corner = [&](const Rect2 &area, const Rect2 &button, const String &name, const ui::Action &action, const ui::Action &right_action, const std::function<ui::Hint()> &hint) {
		ui::drawing(panel, area, [name, area, button](Control *c) {
			const bool over = Rect2(button.position - area.position, button.size).has_point(c->get_local_mouse_position());
			c->draw_texture_rect(ui::hud_picture(over && !name.ends_with("off") ? name + String("_over") : name), Rect2(Vector2(), area.size), false);
		});
		ui::IconButton touch;
		touch.bare = true;
		touch.action = action;
		touch.right_action = right_action;
		touch.hint = hint;
		ui::icon_button(panel, button, touch);
	};
	const int idle = game->town->get_idle().size();
	corner(Rect2(2, 4, 115, 115), Rect2(2, 4, 42, 42), "flare", [this] { set_aim(FLARE); }, nullptr, []() -> ui::Hint {
		return { "Send up a flare", KEY_K, "Click it, then where it goes up. Everyone on patrol runs there." };
	});
	corner(Rect2(81, 83, 115, 115), Rect2(146, 150, 50, 50), idle > 0 ? "idle" : "idle_off", [this] { select_idle(false); }, [this] { select_idle(true); }, [idle]() -> ui::Hint {
		return { "Find idle people", KEY_PERIOD, idle == 0 ? String("Everyone has something to do.") : get_people_text(idle) + (idle == 1 ? " has" : " have") + " nothing to do.", {}, "", "Click for the next one, right click for all." };
	});
	if (idle > 0) {
		ui::text(panel, itos(idle), Rect2(150, 180, 44, 18), 16, Color(1, 1, 1), ui::HEAVY, ui::RIGHT);
	}
}

void Session::draw_map_marks(Control *canvas) const {
	const float SIZE = 184, scale = SIZE / game->town->get_map_size();
	const auto spot = [&](const Vector3 &place) { return Vector2(SIZE / 2 - place.x * scale, SIZE / 2 - place.z * scale); };
	for (const PackedVector3Array &line : game->town->get_territory().get_lines()) {
		PackedVector2Array points;
		for (const Vector3 &point : line) {
			points.push_back(spot(point));
		}
		canvas->draw_colored_polygon(points, Color(get_player_color(), 0.18));
		points.push_back(points[0]);
		canvas->draw_polyline(points, get_player_color(), 1.5, true);
	}
	const Town *other = game->town->get_rival();
	for (Fighter *rival : game->town->get_seen_rivals()) { // as the player knows them
		if (rival->as_place()) {
			const bool large = rival->as_place()->node->get_kind() == "town_centre";
			canvas->draw_rect(Rect2(spot(rival->get_position()), Vector2()).grow(large ? 3.5 : 2), other->get_color());
		} else {
			canvas->draw_circle(spot(rival->get_position()), 1.8, other->get_color());
		}
	}
	const bool sees_all = game->town->get_effect("see_animals") > 0;
	for (const std::unique_ptr<Creature> &creature : game->town->creatures) { // where it is better not to go
		if (creature->is_alive() && creature->kind->is_boss() && game->town->is_known(creature->group->home)) {
			const Vector2 middle = spot(creature->group->home);
			canvas->draw_arc(middle, middle.distance_to(spot(creature->group->home + Vector3(creature->kind->area, 0, 0))), 0, Math::TAU, 32, Color::hex(0xE02A20C0), 1.2, true);
		}
	}
	for (const std::unique_ptr<CreatureGroup> &group : game->town->groups) {
		if (group->stage > 0 && group->noticed) {
			const Vector2 middle = spot(group->home);
			const Color color = Color::hex(group->is_friend() ? 0x6F9BFFFF : 0xE02A20FF);
			canvas->draw_arc(middle, game->town->get_town_size(group->stage) * scale, 0, Math::TAU, 32, color, 1.6, true);
			canvas->draw_rect(Rect2(middle - Vector2(2.5, 2.5), Vector2(5, 5)), color);
		}
	}
	for (const std::unique_ptr<Creature> &creature : game->town->creatures) { // in the colour that they have in 0 A.D.
		if (creature->source->amount > 0 && (creature->node->is_visible() || (sees_all && game->town->is_known(creature->node->get_position())))) {
			const bool dangerous = creature->is_alive() && !creature->group->is_friend() && (creature->kind->is_dangerous() || creature->stage == Creature::FIGHTING);
			canvas->draw_circle(spot(creature->node->get_position()), dangerous ? 1.8 : 1.3, Color::hex(dangerous ? 0xE02A20FF : 0xE3828DFF));
		}
	}
	const float dot = game->town->count_people() > 60 ? 1.1 : 1.8;
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (!person->inside) {
			const bool chosen = std::find(selected.people.begin(), selected.people.end(), person.get()) != selected.people.end();
			canvas->draw_circle(spot(person->node->get_position()), dot + 0.7, Color(0, 0, 0));
			canvas->draw_circle(spot(person->node->get_position()), dot, chosen ? Color(1, 1, 1) : game->town->get_color());
		}
	}
	const uint64_t age = Time::get_singleton()->get_ticks_msec() - flare_time;
	if (flare_time > 0 && age < 6000) {
		const float part = (age % 1000) / 1000.0;
		canvas->draw_arc(spot(flare), 3 + part * 14, 0, Math::TAU, 24, Color(1, 0.4, 0.2, 1 - part), 2, true);
	}
	const Vector2 size = game->get_window_size();
	PackedVector2Array view;
	for (const Vector2 &corner : { Vector2(0, 36), Vector2(size.x, 36), size, Vector2(0, size.y), Vector2(0, 36) }) {
		view.push_back(spot(game->camera->get_ground(corner)));
	}
	canvas->draw_polyline(view, Color(1, 1, 1), 1.5, true);
}

// The left panel: what people do, or who is inside a building

void Session::left_panel(Control *panel) {
	if (!selected.places.empty()) {
		std::vector<Person *> inside;
		for (const Place *place : selected.places) {
			for (Person *person : game->town->get_inside(place)) {
				inside.push_back(person);
			}
		}
		if (inside.empty()) {
			return;
		}
		ui::text(panel, "Inside", Rect2(10, 8, 186, 18), 15, ui::MUTED);
		for (size_t i = 0; i < inside.size() && i < 15; i++) {
			Person *person = inside[i];
			ui::IconButton button;
			button.picture = ui::icon(person->get_class().get_icon());
			button.action = [this, person] {
				Selection one;
				one.people = { person };
				select(one);
			};
			button.hint = [this, person]() -> ui::Hint { return { person->title, KEY_NONE, game->town->describe(person) + ".", {}, "", "Click to select them, then send them somewhere else." }; };
			Rect2 rect = get_slot(i % 5, i / 5);
			rect.position.y += 24;
			ui::icon_button(panel, rect, button);
		}
		return;
	}
	if (selected.people.empty()) {
		return;
	}
	Town *town = game->town;
	const std::vector<Person *> people = selected.people;
	const Dictionary data = Rules::data();
	const Array work = data["task_order"], trainings = data["training_order"];
	for (int i = 0; i < 15 && i < work.size() + trainings.size(); i++) {
		const String task = i < work.size() ? work[i] : trainings[i - work.size()];
		const Dictionary rules = Rules::get_task(task);
		const String lock = town->find_task_lock(task);
		ui::IconButton button;
		button.picture = ui::icon(rules["icon"]);
		button.state = lock.is_empty() ? ui::IconButton::READY : ui::IconButton::LOCKED;
		button.chosen = std::all_of(people.begin(), people.end(), [&](const Person *person) { return person->task == task && person->school_days <= 0; });
		button.action = [this, people, task, lock] {
			if (lock.is_empty() && task == "patrol") {
				orders::give(game->town, "patrol_border", people, BorderPart());
			} else if (lock.is_empty()) {
				orders::give(game->town, "set_task", people, task, orders::NONE);
			} else {
				game->town->tell(lock);
			}
			game->refresh();
		};
		button.hint = [town, people, task, rules]() -> ui::Hint {
			bool bad = false;
			const String lock = town->find_task_lock(task), fit = lock.is_empty() ? advice::describe_fit(town, people, task, bad) : String();
			const int busy = town->count_working(task);
			return { rules["name"], KEY_NONE, rules["hint"], {}, bad ? fit : lock, (bad || fit.is_empty() ? String() : fit + String(". ")) + (busy > 0 ? get_people_text(busy) + (busy == 1 ? " does" : " do") + " this now." : String()) };
		};
		ui::icon_button(panel, get_slot(i % 5, i / 5), button);
	}

	// Below, more about one of them, where 0 A.D. has the stances
	ui::hud_shade(panel, Rect2(3, 122, 200, 41));
	const bool one = people.size() == 1;
	const auto page = [&](int column, const Ref<Texture2D> &picture, const String &name, const String &about, const ui::Action &action, bool enabled) {
		ui::IconButton button;
		button.picture = picture;
		button.state = enabled ? ui::IconButton::READY : ui::IconButton::LOCKED;
		button.action = enabled ? action : ui::Action();
		button.hint = [name, about, enabled]() -> ui::Hint { return { name, KEY_NONE, about, {}, enabled ? "" : "Select only one person" }; };
		ui::icon_button(panel, Rect2(6 + column * STEP, 124, 37, 37), button);
	};
	Person *person = people[0];
	page(0, ui::icon("target"), "Class and skills", "What they know, what their class is good at, and what they can become.", [this, person] { game->open(make_class_screen(person)); }, one);
	page(1, ui::icon("wheelbarrow"), "Items", "Give them a tool, a weapon or a bag from the store.", [this, person] { game->open(make_items_screen(person)); }, one);
	page(2, ui::picture("school"), "School", "Learning for some days raises the technology of their field.", [this, person] { game->open(make_school_days_screen(person)); }, one);
}

// The middle panel: what is selected

void Session::value_row(Control *panel, float y, const std::function<String()> &name, const std::function<String()> &value, const Color &color, const std::function<float()> &share) {
	keep(ui::text(panel, name(), Rect2(105, y, 80, 14), 14), name);
	keep(ui::text(panel, value(), Rect2(150, y, 70, 14), 14, ui::TEXT, ui::BOLD, ui::RIGHT), value);
	keep(ui::bar(panel, Rect2(105, y + 15, 115, 5), color, EMPTY, share));
}

/// The golden name, what goes on below it, and a band in the player's colour.
void Session::names(Control *panel, const String &first, const std::function<String()> &second, const String &band) {
	int size = 17;
	while (size > 12 && ui::width_of(first, size, ui::HEAD) > 216) {
		size--;
	}
	ui::text(panel, first, Rect2(4, 101, 220, 18), size, ui::SELECTED, ui::HEAD, ui::CENTER);
	keep(ui::text(panel, second(), Rect2(4, 119, 220, 15), 14, ui::TEXT, ui::BODY, ui::CENTER), second);
	ui::shade(panel, Rect2(4, 137, 220, 21), BAND);
	const int small = ui::width_of(band, 14) > 214 ? 12 : 14;
	ui::text(panel, band, Rect2(4, 137, 220, 21), small, ui::TEXT, ui::BOLD, ui::CENTER);
}

void Session::middle_panel(Control *panel) {
	if (selected.count() > 1) {
		many_details(panel);
	} else if (!selected.people.empty()) {
		person_details(panel, selected.people[0]);
	} else if (!selected.places.empty()) {
		place_details(panel, selected.places[0]);
	} else if (selected.dwelling) {
		dwelling_details(panel, selected.dwelling);
	} else if (selected.rival) {
		rival_details(panel, selected.rival);
	} else {
		source_details(panel, selected.source);
	}
	commands(panel);
}

void Session::person_details(Control *panel, Person *person) {
	Town *town = game->town;
	const Dictionary data = Rules::data(), work = Rules::get_task(person->task);
	ui::framed(panel, town->get_portrait(person), Rect2(5, 5, 94, 94));
	keep(ui::bar(panel, Rect2(9, 10, 4, 84), EXPERIENCE, EMPTY, [person] { return person->is_at_highest_level() ? 1.0f : (float)person->get_level_percent() / 100; }, true));
	ui::hint(ui::group(panel, Rect2(5, 5, 94, 94)), [person]() -> ui::Hint {
		return { "Level " + itos(person->level) + (person->unit ? ", " + person->unit->get_name() : String()), KEY_NONE, person->is_at_highest_level() ? String("The highest one. Their stats are final but for a few points.") : vformat("%d%% of the way to level %d.", (int)person->get_level_percent(), person->level + 1) };
	});
	ui::shade(panel, Rect2(17, 9, 18, 18), Color(0, 0, 0, 0.7));
	ui::text(panel, itos(person->level), Rect2(17, 9, 18, 18), 15, ui::SELECTED, ui::HEAVY, ui::CENTER);
	if (!person->held.is_empty()) {
		ui::framed(panel, ui::item_picture(person->held.kind, person->held.level), Rect2(67, 67, 29, 29));
		ui::hint(ui::group(panel, Rect2(67, 67, 29, 29)), [this, person]() -> ui::Hint {
			return { person->held.get_name(), KEY_NONE, advice::describe_item(game->town, person->held, person) + ".", {}, "", "Damage is what one blow does. It grows with a better weapon, more strength and more skill." };
		});
	}
	if (!person->armour.is_empty()) {
		ui::framed(panel, ui::item_picture("armour", person->armour.level), Rect2(36, 67, 29, 29));
		ui::hint(ui::group(panel, Rect2(36, 67, 29, 29)), [this, person]() -> ui::Hint { return { person->armour.get_name(), KEY_NONE, advice::describe_item(game->town, person->armour, person) + "." }; });
	}
	ui::shade(panel, Rect2(54, 9, 42, 18), Color(0, 0, 0, 0.7));
	const auto get_blow = [town, person] { return itos(Math::round(town->get_damage(person, person->get_weapon()))); };
	keep(ui::text(panel, get_blow(), Rect2(67, 9, 27, 18), 14, ui::TEXT, ui::HEAVY, ui::RIGHT), get_blow);
	ui::image(panel, ui::icon("sword"), Rect2(55, 11, 13, 13));
	ui::hint(ui::group(panel, Rect2(54, 9, 42, 18)), [town, person]() -> ui::Hint {
		const Dictionary weapon = person->get_weapon();
		return { vformat("Damage %d", Math::round(town->get_damage(person, weapon))), KEY_NONE, vformat("One %s every %s seconds, to an enemy without defence.", String(weapon.has("shoots") ? "shot" : "blow"), String::num(weapon["seconds"], 1)) + (weapon.has("shoots") ? vformat(" They shoot %d far.", Math::round(town->get_reach(person, weapon))) : String()), {}, "", "It grows with a better weapon, more strength and more skill." };
	});

	const String skill = work.get("skill", "");
	value_row(panel, 5, [] { return String("Health"); }, [person] { return itos(Math::ceil(person->health)) + "/" + itos(person->get_stat(Fighter::HEALTH)); }, HEALTH, [person] { return (float)person->get_health_share(); });
	if (!skill.is_empty()) {
		const String name = Dictionary(Rules::get("skills")[skill])["name"];
		value_row(panel, 28, [name] { return name; }, [person, skill] { return "Level " + itos(person->get_skill_level(skill)); }, LEARNING, [person, skill] { return (float)person->get_skill_percent(skill) / 100; });
	}
	value_row(panel, 51, [person] { return person->load_amount > 0 ? person->load.capitalize() : String("Load"); }, [town, person] { return itos(person->load_amount) + "/" + itos(town->get_load(person)); }, LOAD, [town, person] { return (float)person->load_amount / MAX(town->get_load(person), 1); });

	const Array stats = data["stats"];
	const String activity = work.get("activity", "");
	for (int i = 0; i < 4; i++) {
		const Array stat = stats[i];
		const float x = 101 + i * 31, way = activity.is_empty() ? 0.0 : person->get_stat_speed(i, activity);
		ui::image(panel, ui::icon(stat[0]), Rect2(x, 79, 12, 12));
		keep(ui::text(panel, itos(person->stats[i]), Rect2(x + 12, 77, 19, 16), 12, way > 0 ? ui::GOOD : way < 0 ? ui::BAD : ui::TEXT), [person, i] { return itos(person->stats[i]); });
		const String name = stat[1];
		ui::hint(ui::group(panel, Rect2(x, 74, 31, 22)), [person, i, name, way]() -> ui::Hint {
			return { name + String(" ") + itos(person->stats[i]), KEY_NONE, way > 0 ? "It may grow with what they do now." : way < 0 ? "It falls with this training." : "It does not grow with what they do now." };
		});
	}
	names(panel, person->title, [this, person] { return game->town->describe(person); }, person->traits);
	ui::hint(ui::group(panel, Rect2(4, 137, 220, 21)), [person]() -> ui::Hint { return { "Traits", KEY_NONE, person->traits }; });
}

void Session::place_details(Control *panel, Place *place) {
	Town *town = game->town;
	const String kind = place->node->get_kind();
	const Dictionary rules = Rules::get_building(kind);
	const int level = place->node->get_level(), most = Array(rules.get("levels", Array())).size();
	ui::framed(panel, ui::picture(kind, level), Rect2(5, 5, 94, 94));
	if (place->needs_builders()) {
		value_row(panel, 5, [place] { return String(place->built ? "Upgrade" : place->moving ? "Moving" : "Building"); }, [place] { return itos(place->get_progress() * 100) + "%"; }, ui::METER, [place] { return place->get_progress(); });
	} else {
		const auto share = [town, place] { return (float)town->get_health_share(place); };
		value_row(panel, 5, [] { return String("Health"); }, [town, place] { return itos(Math::ceil(town->get_health(place) - place->harm)) + "/" + itos(town->get_health(place)); }, HEALTH, share);
	}
	const bool forge = !town->get_forge(place).is_empty();
	const auto count = [town, place, forge]() -> int {
		if (place->needs_work()) {
			return std::count_if(town->people.begin(), town->people.end(), [&](const std::unique_ptr<Person> &person) { return person->place == place && person->task == "build"; });
		}
		if (forge) {
			return town->count_smiths(place);
		}
		return std::count_if(town->people.begin(), town->people.end(), [&](const std::unique_ptr<Person> &person) { return person->place == place && (person->task != "patrol" || person->inside); });
	};
	const int room = place->needs_work() ? (int)Dictionary(Rules::get("building_work"))["most_builders"] : forge ? (int)town->get_forge(place)["people"] : town->get_most_workers(place);
	if (place->needs_work() || forge || rules.has("task")) {
		value_row(panel, 28, [place, forge] { return String(place->needs_work() ? "Builders" : forge ? "Smiths" : "People"); }, [count, room] { return itos(count()) + "/" + itos(room); }, LEARNING, [count, room] { return (float)count() / MAX(room, 1); });
	}
	if (place->built && !place->needs_work() && place->node->is_wall()) {
		value_row(panel, 28, [] { return String("Guards"); }, [town, place] { return itos(town->count_wall_guards(place)) + "/" + itos(town->get_wall_room(place)); }, LEARNING, [town, place] { return (float)town->count_wall_guards(place) / MAX(town->get_wall_room(place), 1); });
		ui::hint(ui::group(panel, Rect2(105, 28, 115, 22)), []() -> ui::Hint { return { "Guards on the wall", KEY_NONE, "Select people, press Patrol and click the wall. They walk on top of it and of every wall and gate that is linked to it, but can't get to another one. In an attack they go into its towers. The longer it is, the more have room." }; });
	}
	if (place->built) {
		const auto get = [town, place] { return town->get_resistance(place); };
		value_row(panel, 51, [] { return String("Resistance"); }, [get] { return itos(get().points); }, RESISTANCE, [get] { return get().share; });
		ui::hint(ui::group(panel, Rect2(105, 51, 115, 22)), [get]() -> ui::Hint {
			const Resistance now = get();
			const String about = now.outside ? vformat("It stands outside your border, so it has only %d%% of its resistance to capture, and only guards win back what it lost. This rises with the level of the town centre and of the military.", (int)Math::round(now.share * 100))
											 : String("How hard it is for enemies to capture this building. Inside your border it is at its strongest.");
			return { "Resistance " + itos(now.points), KEY_NONE, about, {}, "", vformat("Wins back %d a second. %s inside or on guard here, each adds 1. There are no enemies yet.", now.recovery, get_people_text(now.guards)) };
		});
	}
	const Dictionary stores = Rules::get("stores");
	if (place->built && stores.has(kind)) {
		const Dictionary store = stores[kind];
		const String resource = store.keys()[0];
		const Array by_level = store[resource], homes = rules.get("room", Array());
		const auto get_now = [level](const Array &levels) { return levels[CLAMP(level, 1, (int)levels.size()) - 1]; };
		const String keeps = vformat("Keeps %d %s", get_now(by_level), resource == "all" ? String("of each") : resource);
		if (homes.is_empty()) {
			ui::paragraph(panel, keeps, Rect2(105, 76, 115, 24), 14, ui::TEXT);
		} else {
			ui::paragraph(panel, keeps, Rect2(105, 73, 115, 14), 12, ui::TEXT);
			ui::paragraph(panel, vformat("Room for %d people", get_now(homes)), Rect2(105, 86, 115, 14), 12, ui::TEXT);
		}
	} else if (kind == "market" && place->built) {
		const Array fees = Rules::get("market")["fee"];
		const double fee = fees[CLAMP(level, 1, (int)fees.size()) - 1];
		ui::paragraph(panel, vformat("Usual rate: %d for 100", (int)Math::round(100 * (100 - fee) / (100 + fee))), Rect2(105, 76, 118, 24), 13, ui::TEXT);
	} else if (kind == "temple") {
		const auto get_text = [town] { return "Religion " + itos(town->religion) + "%"; };
		keep(ui::text(panel, get_text(), Rect2(105, 76, 115, 16), 14), get_text);
	} else if (kind == "house") {
		const Array by_level = rules["room"];
		ui::paragraph(panel, vformat("Room for %d people", by_level[CLAMP(level, 1, (int)by_level.size()) - 1]), Rect2(105, 76, 115, 24), 14, ui::TEXT);
	} else if (kind == "animal_pen" && place->built) {
		const auto get_text = [town, place] {
			const int grown = place->count_animals("", true);
			return vformat(grown > 0 ? "%d of %d" : "%d of %d animals", place->count_animals(), town->get_pen_room(place)) + (grown > 0 ? vformat(", %d grown", grown) : String());
		};
		keep(ui::text(panel, get_text(), Rect2(101, 78, 122, 16), 13), get_text);
		ui::hint(ui::group(panel, Rect2(101, 76, 122, 20)), [town, place]() -> ui::Hint {
			const double care = town->get_care(place);
			return { "Animals", KEY_NONE, vformat("They grow only while someone looks after them. One person can care for %d, someone skilled for more.", Rules::get("herding")["per_herder"]) + String(place->pasture.empty() ? " A closed fence that begins and ends at the pen makes a pasture, with room for more." : vformat(" Its pasture is %d squares big.", (int)place->pasture.size())), {},
				place->count_animals() > 0 && care < 0.05 ? "Nobody is here, so they don't grow. Select people and right click the pen" : "", place->count_animals() > 0 ? vformat("%d%% of them are cared for now.", (int)Math::round(care * 100)) : String() };
		});
	} else if (Town::is_machine(place) && place->built) {
		const auto get_text = [town, place]() -> String {
			const int crew = town->count_crew(place), needed = Town::get_least_crew(place), archers = town->count_archers(place);
			return crew < needed ? vformat("Needs %d people", needed) : place->corner < place->way.size() ? String("On its way") : place->reload > 0 ? String("Loads") : archers > 0 && place->node->get_kind() == "siege_tower" ? vformat(archers == 1 ? "%d archer" : "%d archers", archers) : String("Ready");
		};
		keep(ui::text(panel, get_text(), Rect2(105, 76, 115, 16), 14), get_text);
		ui::hint(ui::group(panel, Rect2(105, 74, 115, 20)), [town, place, about = String(rules["info"])]() -> ui::Hint {
			return { "Siege machine", KEY_NONE, about, {}, town->count_crew(place) < Town::get_least_crew(place) ? "Select people and right click it, to give it a crew" : "", vformat("Right click the ground to send it there, or an enemy to shoot at. It reaches %d far.", (int)town->get_tower_reach(place)) };
		});
	} else if (rules.has("shoots") && place->built) {
		const bool bolts = Dictionary(rules["shoots"]).has("hit"), stones = Dictionary(rules["shoots"]).has("weapon"), own = Dictionary(rules["shoots"]).has("own");
		const auto get_text = [town, place, bolts, own]() -> String {
			const int archers = town->count_archers(place), inside = town->get_inside(place).size();
			const int needed = Dictionary(Rules::get_building(place->node->get_kind())["shoots"]).get("people", 1);
			if (own) {
				return inside == 0 ? String("1 arrow") : itos(inside + 1) + " arrows";
			}
			return bolts ? (inside >= needed ? String("Ready to shoot") : vformat("Needs %d people", needed)) : archers == 1 ? String("1 archer") : itos(archers) + " archers";
		};
		keep(ui::text(panel, get_text(), Rect2(105, 76, 115, 16), 14), get_text);
		ui::hint(ui::group(panel, Rect2(105, 74, 115, 20)), [town, place, bolts, stones, own]() -> ui::Hint {
			return { "Shooting", KEY_NONE, stones ? String("It throws stones at great monsters and at buildings of enemies, but not at what is close.") : bolts ? String("Its great bow shoots at the strongest enemy it sees, but not at one who is close.") : own ? String("It shoots one arrow by itself, and one more for everyone inside, all at once. Theirs are stronger with more strength and archery skill, and with a good bow. They learn archery while they shoot. Nobody can hit them there.") : String("Everyone inside who has a bow shoots, with their own strength and skill. Nobody can hit them there."), {}, "", vformat("It reaches %d far, which the circle on the ground shows. Select people and right click it to send them in.", (int)town->get_tower_reach(place)) };
		});
	} else if (kind == "gate" && place->built) {
		const auto get_text = [place] { return String(place->shut ? "Closed" : "Open"); };
		keep(ui::text(panel, get_text(), Rect2(105, 76, 115, 16), 14), get_text);
	} else if (kind == "pavement") {
		const auto get_text = [town] { return vformat("%d of %d%%", (int)(town->get_paved_share() * 100), (int)Math::round((double)Rules::get("walking")["paved_share"] * 100)); };
		value_row(panel, 28, [] { return String("Covered"); }, get_text, LEARNING, [town] { return (float)MIN(town->get_paved_share() / (double)Rules::get("walking")["paved_share"], 1.0); });
		ui::hint(ui::group(panel, Rect2(105, 28, 115, 22)), [town]() -> ui::Hint { return { "Pavement", KEY_NONE, vformat("When it covers %d%% of your territory, your people walk %d%% faster there.", (int)Math::round((double)Rules::get("walking")["paved_share"] * 100), (int)Math::round((double)Rules::get("walking")["paved_faster"] * 100)) }; });
	}
	const String about = rules.get("info", "");
	names(panel, get_kind_name(place), [this, place, count, about] {
		return place->needs_work() && count() == 0 ? String(place->needs_builders() ? "Nobody works on it" : "Damaged. Send someone to repair it") : place->moving ? String("Moves here") : !place->built ? String("Building site") : game->town->get_resistance(place).outside ? String("Yours, outside the border") : String("Yours");
	}, most > 0 ? vformat("Level %d of %d", level, most) : String());
	ui::hint(ui::group(panel, Rect2(5, 5, 94, 94)), [this, place, about]() -> ui::Hint { return { get_kind_name(place), KEY_NONE, about }; });
}

/// Health, stats and what it can do.
void Session::creature_details(Control *panel, Creature *creature) {
	const CreatureKind &kind = *creature->kind;
	value_row(panel, 5, [] { return String("Health"); }, [creature] { return itos(Math::ceil(creature->health)) + "/" + itos(creature->get_stat(Fighter::HEALTH)); }, HEALTH, [creature] { return (float)creature->get_health_share(); });
	const Array stats = Rules::data()["stats"];
	for (int i = 1; i < 4; i++) {
		const Array stat = stats[i];
		const float x = 105 + (i - 1) * 40;
		const auto get = [creature, i] { return itos(Math::round(creature->get_stat(i))); };
		ui::image(panel, ui::icon(stat[0]), Rect2(x, 32, 13, 13));
		keep(ui::text(panel, get(), Rect2(x + 14, 30, 25, 16), 13), get);
		ui::hint(ui::group(panel, Rect2(x, 28, 38, 22)), [name = String(stat[1])]() -> ui::Hint { return { name, KEY_NONE, "With all that raises or lowers it at this moment." }; });
	}
	for (size_t i = 0; i < kind.abilities.size() && i < 6; i++) {
		const Ability *ability = kind.abilities[i];
		const Rect2 place = Rect2(105, 51 + i * 16, 118, 15);
		if (place.position.y > 90) {
			break; // the rest is in the hint of the picture
		}
		ui::text(panel, ability->name, place, ui::width_of(ability->name, 13) > 116 ? 11 : 13, ability->skill.is_empty() ? ui::TEXT : ui::SELECTED);
		ui::hint(ui::group(panel, place), [ability]() -> ui::Hint { return { ability->name, KEY_NONE, ability->about }; });
	}
	ui::hint(ui::group(panel, Rect2(5, 5, 94, 94)), [&kind]() -> ui::Hint {
		String all;
		for (const Ability *ability : kind.abilities) {
			all += ability->name + String(": ") + ability->about + String("\n");
		}
		return { kind.name, KEY_NONE, all.is_empty() ? kind.about : all.strip_edges() };
	});
	static const char *MODES[] = { "Runs", "Fights back", "Warns, then attacks", "Attacks on sight", "Sleeps until you wake it" };
	names(panel, kind.name, [&kind] { return kind.about; }, MODES[kind.mode]);
}

void Session::source_details(Control *panel, Source *source) {
	const Dictionary rules = Rules::get("nature")[source->kind];
	ui::framed(panel, get_source_picture(source), Rect2(5, 5, 94, 94));
	if (source->creature && source->creature->is_alive()) {
		creature_details(panel, source->creature);
		return;
	}
	if (!source->book.is_empty()) {
		const Dictionary book = Town::describe_book(source->book);
		ui::paragraph(panel, "Send someone to bring it home.", Rect2(105, 8, 115, 60), 14, ui::TEXT);
		names(panel, get_source_name(source), [] { return String("Lies in old ruins"); }, "Book");
		ui::hint(ui::group(panel, Rect2(5, 5, 94, 94)), [this, book]() -> ui::Hint { return { book["name"], KEY_NONE, String(book["about"]) + vformat(" It takes a school of level %d and the general level %d to read it.", book["school"], book["general"]) }; });
		return;
	}
	const String task = rules["task"], resource = source->kind == "iron_deposit" ? "Iron" : task == "mine" ? "Stone" : task == "wood" ? "Wood" : "Food";
	if (task == "fight") {
		names(panel, get_source_name(source), [] { return String("Dead"); }, "");
		return;
	}
	const int full = source->full, room = rules["workers"];
	Town *town = game->town;
	const auto count = [town, source] { return (int)std::count_if(town->people.begin(), town->people.end(), [&](const std::unique_ptr<Person> &person) { return person->source == source; }); };
	value_row(panel, 5, [resource] { return resource; }, [source, full] { return itos(Math::ceil(source->amount)) + "/" + itos(full); }, LOAD, [source, full] { return (float)source->amount / full; });
	value_row(panel, 28, [] { return String("People"); }, [count, room] { return itos(count()) + "/" + itos(room); }, LEARNING, [count, room] { return (float)count() / room; });
	const String about = source->creature ? "Dead. Hunters bring its meat home" : rules.has("days") ? "Grows back when it is used up" : "Does not come back";
	names(panel, get_source_name(source), [about] { return about; }, source->creature ? "Wild animal" : "Nature");
}

const CreatureGroup *Session::get_monster_town() const {
	const CreatureGroup *group = selected.dwelling ? selected.dwelling->group : selected.source && selected.source->creature ? selected.source->creature->group : nullptr;
	return group && group->stage > 0 ? group : nullptr;
}

/// Its health, and the town that it belongs to.
/// What can be seen of someone or something of the other town.
void Session::rival_details(Control *panel, Fighter *rival) {
	Town *other = rival->get_side();
	Person *person = rival->as_person();
	const Place *place = rival->as_place();
	const auto get_health = [other, rival, place] { return place ? other->get_health(place) * rival->get_health_share() : rival->health; };
	const auto get_full = [other, rival, place] { return place ? other->get_health(place) : rival->get_stat(Fighter::HEALTH); };
	if (get_full() > 0) {
		value_row(panel, 5, [] { return String("Health"); }, [get_health, get_full] { return itos(Math::ceil(get_health())) + "/" + itos(Math::round(get_full())); }, HEALTH, [rival] { return (float)rival->get_health_share(); });
	}
	if (person) {
		ui::framed(panel, other->get_portrait(person), Rect2(5, 5, 94, 94));
		if (!person->held.is_empty()) {
			ui::framed(panel, ui::item_picture(person->held.kind, person->held.level), Rect2(67, 67, 29, 29));
		}
		if (!person->armour.is_empty()) {
			ui::framed(panel, ui::item_picture("armour", person->armour.level), Rect2(36, 67, 29, 29));
		}
		ui::paragraph(panel, person->held.is_empty() ? String("Without a weapon") : person->held.get_name(), Rect2(105, 32, 118, 40), 14, ui::TEXT);
		names(panel, person->title, [] { return String("Of the other town"); }, "Enemy");
		return;
	}
	const String kind = place->node->get_kind();
	ui::framed(panel, ui::picture(kind, place->node->get_level()), Rect2(5, 5, 94, 94));
	names(panel, Rules::get_building(kind)["name"], [place] { return place->built ? "Level " + itos(place->node->get_level()) : String("Not finished yet"); }, "Enemy");
}

void Session::dwelling_details(Control *panel, Dwelling *dwelling) {
	const CreatureGroup *group = dwelling->group;
	const CreatureKind &kind = CreatureKind::find(group->kind);
	Town *town = game->town;
	static const std::map<String, String> NAMES = { { "home", "Home" }, { "store", "Storehouse" }, { "hall", "Great hall" }, { "wall", "Wall" }, { "gate", "Gate" }, { "tower", "Tower" } };
	ui::framed(panel, ui::hud_picture(kind.id), Rect2(5, 5, 94, 94));
	value_row(panel, 5, [] { return String("Health"); }, [dwelling] { return itos(Math::ceil(dwelling->health)) + "/" + itos(dwelling->full); }, HEALTH, [dwelling] { return (float)dwelling->get_health_share(); });
	const auto count = [town, group] { return town->count_alive(group); };
	if (group->is_friend()) {
		value_row(panel, 28, [] { return String("Loyalty"); }, [group] { return itos(Math::round(group->loyalty)) + "/100"; }, LEARNING, [group] { return (float)group->loyalty / 100; });
	}
	const auto living = [count, &kind] { return itos(count()) + " " + kind.name.to_lower() + (count() == 1 || kind.id == "lizardfolk" ? "" : "s") + " live here"; };
	keep(ui::text(panel, living(), Rect2(105, 54, 118, 16), 13), living);
	if (town->find_chief(group)) {
		ui::text(panel, "They have a chief", Rect2(105, 72, 118, 16), 13, ui::SELECTED);
	}
	names(panel, NAMES.at(dwelling->what), [group] { return Town::get_town_name(group); }, group->is_friend() ? "Your friends" : kind.mode == CreatureKind::ATTACK ? "Monsters" : "Peaceful until you attack");
	ui::hint(ui::group(panel, Rect2(5, 5, 94, 94)), [group]() -> ui::Hint { return { Town::get_town_name(group), KEY_NONE, group->is_friend() ? "They bring food every day and come when you are attacked. Keep the morale high, or they rise against you." : "It falls when its chief is dead and few of the others are left." }; });
}

/// A field for each class or kind of building, with how many there are.
void Session::many_details(Control *panel) {
	struct Kind {
		Selection members;
		Ref<Texture2D> picture;
		String name;
	};
	std::vector<Kind> kinds;
	const auto find = [&](const String &name, const Ref<Texture2D> &picture) -> Kind & {
		for (Kind &kind : kinds) {
			if (kind.name == name) {
				return kind;
			}
		}
		kinds.push_back({ {}, picture, name });
		return kinds.back();
	};
	for (Person *person : selected.people) {
		find(person->title, ui::icon(person->get_class().get_icon())).members.people.push_back(person);
	}
	for (Place *place : selected.places) {
		find(get_kind_name(place), ui::picture(place->node->get_kind(), place->node->get_level())).members.places.push_back(place);
	}
	std::stable_sort(kinds.begin(), kinds.end(), [](const Kind &a, const Kind &b) { return a.members.count() > b.members.count(); });
	for (size_t i = 0; i < kinds.size() && i < 16; i++) {
		const Kind &kind = kinds[i];
		ui::IconButton button;
		button.picture = kind.picture;
		button.count = itos(kind.members.count());
		button.action = [this, members = kind.members] {
			if (Input::get_singleton()->is_key_pressed(KEY_CTRL)) { // without them
				Selection rest = selected;
				rest.people.erase(std::remove_if(rest.people.begin(), rest.people.end(), [&](Person *person) { return std::find(members.people.begin(), members.people.end(), person) != members.people.end(); }), rest.people.end());
				rest.places.erase(std::remove_if(rest.places.begin(), rest.places.end(), [&](Place *place) { return std::find(members.places.begin(), members.places.end(), place) != members.places.end(); }), rest.places.end());
				select(rest);
			} else {
				select(members);
			}
		};
		button.hint = [name = kind.name]() -> ui::Hint { return { name, KEY_NONE, "Click to select only these.", {}, "", "Ctrl and click to leave them out." }; };
		ui::icon_button(panel, Rect2(8 + i % 4 * STEP, 6 + i / 4 * STEP, ui::BUTTON, ui::BUTTON), button);
	}
	ui::image(panel, ui::icon(selected.people.empty() ? "build" : "people"), Rect2(179, 32, 28, 28));
	ui::text(panel, itos(selected.count()), Rect2(168, 8, 50, 22), 21, ui::SELECTED, ui::HEAVY, ui::CENTER);
	if (!selected.people.empty()) { // how much they carry together
		Town *town = game->town;
		const auto get_load = [this, town] {
			int load = 0, most = 0;
			for (const Person *person : selected.people) {
				load += person->load_amount;
				most += town->get_load(person);
			}
			return (float)load / MAX(most, 1);
		};
		const auto get_health = [this] {
			double health = 0, full = 0;
			for (const Person *person : selected.people) {
				health += MAX(person->health, 0.0);
				full += person->get_stat(Fighter::HEALTH);
			}
			return (float)(health / MAX(full, 1.0));
		};
		keep(ui::bar(panel, Rect2(178, 68, 7, 88), HEALTH, EMPTY, get_health, true));
		keep(ui::bar(panel, Rect2(200, 68, 7, 88), LOAD, EMPTY, get_load, true));
	}
}

/// The small round orders at the bottom.
void Session::commands(Control *panel) {
	struct Command {
		Ref<Texture2D> picture;
		String name;
		Key key;
		String about;
		ui::Action action;
		bool chosen = false;
	};
	std::vector<Command> list;
	if (!selected.people.empty()) {
		list.push_back({ ui::icon("attack"), "Attack", KEY_T, "Then click an animal or monster, or draw a box over a group. Everyone who is selected attacks. A right click on it does the same.", [this] { set_aim(ATTACK); }, aim == ATTACK });
		list.push_back({ ui::icon("stop"), "Stop", KEY_H, "They stop and wait where they are.", [this] { stop(); } });
		list.push_back({ ui::hud_picture("repair"), "Build", KEY_J, "Then click a building site or a damaged building.", [this] { set_aim(REPAIR); }, aim == REPAIR });
		list.push_back({ ui::icon("back_to_work"), "Back to work", KEY_Y, "They go on with what they did before.", [this] { back_to_work(); } });
		list.push_back({ ui::icon("guard"), "Guard", KEY_G, "Then click a building or someone. They stay with them.", [this] { set_aim(GUARD); }, aim == GUARD });
		list.push_back({ ui::icon("patrol"), "Patrol", KEY_P, "Then click your border to have them walk all of it, or draw a box over the part they are in charge of. Or click a wall: they walk on top of it and of all that is linked to it. Or click a place: they go there and back. Hold Shift and click more places for a round.", [this] { set_aim(PATROL); }, aim == PATROL });
	} else if (!selected.places.empty()) {
		const std::vector<Place *> places = selected.places;
		if (std::any_of(places.begin(), places.end(), [this](const Place *place) { return !game->town->get_inside(place).empty(); })) {
			list.push_back({ ui::hud_picture("garrison_out"), "Let them out", KEY_U, "Those who work inside stop and come out.", [this] { unload(); } });
		}
		std::vector<Place *> gates;
		std::copy_if(places.begin(), places.end(), std::back_inserter(gates), [](const Place *place) { return place->built && place->node->get_kind() == "gate"; });
		if (!gates.empty()) {
			const auto add = [&](const Ref<Texture2D> &picture, const String &name, const String &about, GateOrder order) {
				const bool chosen = std::all_of(gates.begin(), gates.end(), [order](const Place *gate) { return gate->order == order; });
				list.push_back({ picture, name, KEY_NONE, about, [this, gates, order] {
									for (Place *gate : gates) {
										orders::give(game->town, "set_gate_order", gate, (int)order);
									}
									game->refresh();
								}, chosen });
			};
			add(ui::icon("lock"), "Close the gate", "Nobody gets through until you open it, not even your own people.", GateOrder::CLOSED);
			add(ui::hud_picture("garrison_out"), "Hold the gate open", "It stays open, also in an attack.", GateOrder::OPEN);
			add(ui::icon("shield"), "Let it close by itself", "Open, but in an attack it closes once everyone is inside, or when enemies come close. It opens again when they are gone.", GateOrder::BY_ITSELF);
		}
		if (std::any_of(places.begin(), places.end(), [](const Place *place) { return place->has_rally; })) {
			list.push_back({ ui::hud_picture("focus"), "Look at the meeting point", KEY_NONE, "Where new people go. Right click the building to remove it.", [this] {
								for (const Place *place : selected.places) {
									if (place->has_rally) {
										game->camera->go_to(place->rally);
									}
								}
							} });
		}
		if (std::any_of(places.begin(), places.end(), [](const Place *place) { return place->built && place->needs_builders(); })) {
			list.push_back({ ui::hud_picture("cancel"), "Stop the upgrade", KEY_NONE, "What it cost comes back.", [this, places] {
								for (Place *place : places) {
									if (place->built && place->needs_builders()) {
										orders::give(game->town, "stop_work", place);
									}
								}
								game->refresh();
							} });
		}
		if (Place *place = places[0]; places.size() == 1 && place->built && !Array(Rules::get("moving")["never"]).has(place->node->get_kind())) {
			const String lock = game->town->find_missing_to_move(place);
			list.push_back({ ui::icon("wheelbarrow"), "Move", KEY_NONE, lock.is_empty() ? String("Builders set it up somewhere else, for a quarter of its price. It is closed until then.") : String(lock + String(".")), [this, place, lock] {
								if (lock.is_empty()) {
									begin_moving(place);
								} else {
									game->town->tell(lock);
								}
							} });
		}
		const bool site = std::all_of(places.begin(), places.end(), [](const Place *place) { return !place->built && !place->moving; });
		const int back = Math::round(game->town->get_effect("back") * 100);
		list.push_back({ ui::hud_picture("kill"), site ? "Take it away" : "Destroy", KEY_DELETE, site ? String("What it cost comes back.") : back > 0 ? vformat("%d%% of what it cost comes back.", back) : String("What it cost does not come back."), [this] { demolish(); } });
	}
	if (const CreatureGroup *group = get_monster_town(); group && selected.people.empty() && !group->is_friend()) {
		const Array trades = Town::get_trades(group);
		for (int i = 0; i < trades.size(); i++) {
			const Dictionary offer = trades[i], cost = offer["gives"];
			const Array kinds = cost.keys();
			String price;
			for (int k = 0; k < kinds.size(); k++) {
				price += (k > 0 ? " and " : "") + itos(cost[kinds[k]]) + " " + (String)kinds[k];
			}
			const String goods = vformat("%d %ss of level %d", offer["count"], offer["item"], offer["level"]);
			list.push_back({ ui::item_picture(offer["item"], offer["level"]), "Trade: " + goods, KEY_NONE, "They want " + price + ". Send someone near their town first, but not too close.", [this, group, i] { orders::give(game->town, "trade", orders::find_number(game->town->groups, group), i); } });
		}
	}
	const float SIZE = 32, gap = 4, left = (panel->get_size().x - list.size() * (SIZE + gap) + gap) / 2;
	for (size_t i = 0; i < list.size(); i++) {
		const Command &command = list[i];
		ui::IconButton button;
		button.picture = command.picture;
		button.bare = true;
		button.chosen = command.chosen;
		button.action = command.action;
		button.hint = [command]() -> ui::Hint { return { command.name, command.key, command.about }; };
		ui::icon_button(panel, Rect2(left + i * (SIZE + gap), 164, SIZE, SIZE), button);
	}
}

// The right panel: what can be made

void Session::right_panel(Control *panel) {
	if (!selected.people.empty() && is_battle_page()) {
		battle_panel(panel);
		return;
	}
	if (!selected.people.empty()) {
		building_buttons(panel);
		item_buttons(panel, 2, game->town->find_forge());
		class_buttons(panel, 3);
		item_upgrade_button(panel, 3);
		return;
	}
	if (selected.places.empty()) {
		return;
	}
	if (Place *place = selected.places[0]; selected.places.size() == 1 && place->built && place->node->get_kind() == "siege_workshop") {
		machine_buttons(panel, place);
	}
	if (is_market_open()) {
		market_buttons(panel);
	}
	Place *forge = get_forge();
	const bool recruits = !get_recruits().empty();
	if (recruits) {
		recruit_buttons(panel);
	}
	if (forge) {
		item_buttons(panel, recruits ? 1 : 0, forge);
		melt_buttons(panel, recruits ? 2 : 1, forge);
	}
	const bool alike = std::all_of(selected.places.begin(), selected.places.end(), [this](const Place *place) { return place->node->get_kind() == selected.places[0]->node->get_kind(); });
	if (alike && selected.places[0]->node->get_kind() == "animal_pen" && selected.places[0]->built) {
		herd_buttons(panel, selected.places[0]);
	}
	if (alike && selected.places[0]->node->get_kind() == "school" && selected.places[0]->built) {
		const Array order = Rules::data()["field_order"];
		for (int i = 0; i < order.size() && i < 10; i++) {
			const String field = order[i];
			const Dictionary rules = Rules::get("fields")[field];
			ui::IconButton button;
			button.picture = ui::icon(rules["icon"]);
			button.count = itos(game->town->get_field_level(field));
			button.action = [this, field] { game->open(make_technology_screen(field)); };
			button.hint = [this, field, rules]() -> ui::Hint { return { rules["name"], KEY_NONE, vformat("Level %d, %d%% of the way to the next one.", game->town->get_field_level(field), game->town->get_field_percent(field)), {}, "", "Click to see what it opens." }; };
			ui::icon_button(panel, get_slot(i, 0), button);
		}
		ui::IconButton button;
		button.picture = ui::icon("scroll");
		button.action = [this] { game->open(make_school_days_screen()); };
		button.hint = []() -> ui::Hint { return { "Send someone to school", KEY_NONE, "Choose who learns, and for how many days." }; };
		ui::icon_button(panel, get_slot(0, 1), button);
		for (int i = 0; i < game->town->books.size() && i < 9; i++) {
			const String book = game->town->books[i];
			const Dictionary rules = Town::describe_book(book);
			ui::IconButton read;
			read.picture = rules.has("building") ? ui::picture(rules["building"]) : ui::icon(rules["icon"]);
			read.over = ui::hud_picture("upgrade");
			read.state = game->town->find_missing_to_read(book).is_empty() ? ui::IconButton::READY : ui::IconButton::LOCKED;
			read.action = [this, book] {
				orders::give(game->town, "read", book);
				game->refresh();
			};
			read.hint = [this, book, rules]() -> ui::Hint { return { "Read: " + String(rules["name"]), KEY_NONE, String(rules["about"]) + vformat(" A scholar needs %d days, anyone else %d.", Rules::get("books")["scholar_days"], Rules::get("books")["days"]), {}, game->town->find_missing_to_read(book), "Your best scholar reads it, or someone without work." }; };
			ui::icon_button(panel, get_slot(i + 1, 1), read);
		}
	}
	if (alike) {
		upgrade_button(panel, 3);
	}
}

bool Session::is_market_open() const {
	return !selected.places.empty() && std::all_of(selected.places.begin(), selected.places.end(), [](const Place *place) { return place->built && place->node->get_kind() == "market"; });
}

/// How many deals one click makes.
int Session::count_deals() const {
	return Input::get_singleton()->is_key_pressed(KEY_SHIFT) ? 5 : 1;
}

/// As in 0 A.D., the upper row chooses what to give, and a click in the lower one takes something for it.
void Session::market_buttons(Control *panel) {
	Town *town = game->town;
	const Dictionary rules = Rules::get("market");
	const int deal = rules["deal"], deals = count_deals();
	const Color DOWN = ui::BAD, UP = ui::GOOD;
	int column = 0;
	for (const char *name : RESOURCES) {
		const String resource = name;
		ui::IconButton give;
		give.picture = ui::icon(resource);
		give.chosen = resource == given;
		give.state = (int)town->stock[resource] < deal ? ui::IconButton::TOO_EXPENSIVE : ui::IconButton::READY;
		give.action = [this, resource] {
			given = resource;
			game->refresh();
		};
		give.hint = [resource, deal, town]() -> ui::Hint {
			return { "Give " + resource, KEY_NONE, "Click to choose it, then click below what you want for it.", {}, (int)town->stock[resource] < deal ? vformat("You have only %d %s", town->stock[resource], resource) : String(), "Hold Shift for 5 times as much." };
		};
		ui::icon_button(panel, get_slot(column, 0), give);

		if (resource != given) {
			ui::IconButton take;
			take.picture = ui::icon(resource);
			const String missing = town->find_missing_to_exchange(given, resource);
			take.state = missing.is_empty() ? ui::IconButton::READY : (int)town->stock[given] < deal ? ui::IconButton::TOO_EXPENSIVE : ui::IconButton::LOCKED;
			take.action = [this, resource] {
				const int wanted = count_deals();
				for (int i = 0; i < wanted; i++) {
					if (const String missing = game->town->find_missing_to_exchange(given, resource); !missing.is_empty()) {
						if (i == 0) {
							game->town->tell(missing);
						}
						break;
					}
					orders::give(game->town, "exchange", given, resource);
				}
				game->refresh();
			};
			take.hint = [this, town, resource, deal]() -> ui::Hint {
				const int now = count_deals();
				return { vformat("%d %s for %d %s", town->get_exchange(given, resource, now), resource, deal * now, given), KEY_NONE, vformat("Each time you do this, %s gets cheaper and %s dearer, so you get less.", given, resource), {}, town->find_missing_to_exchange(given, resource), "Hold Shift for 5 times as much." };
			};
			ui::icon_button(panel, get_slot(column, 1), take);
			ui::text(panel, "+" + itos(town->get_exchange(given, resource, deals)), Rect2(get_slot(column, 2).position - Vector2(0, 1), Vector2(ui::BUTTON, 18)), 16, missing.is_empty() ? ui::TEXT : ui::MUTED, ui::BOLD, ui::CENTER);
		}

		const int shift = Math::round(town->get_price_shift(resource));
		const Rect2 place = Rect2(get_slot(column, 2).position + Vector2(0, 18), Vector2(ui::BUTTON, 16));
		ui::text(panel, itos(100 + shift) + "%", place, 14, shift < 0 ? DOWN : shift > 0 ? UP : ui::MUTED, ui::BOLD, ui::CENTER);
		ui::hint(ui::group(panel, place), [town, resource, rules, deal]() -> ui::Hint {
			const double step = (double)Dictionary(rules["moves"])[resource];
			return { "Price of " + resource, KEY_NONE, vformat("It falls by %d%% for each %d that you give, and rises as much for each %d that you take.", (int)Math::round(step * deal / 100), deal, deal), {}, "", vformat("It goes back to 100%% by %d%% a day.", Array(rules["recovers"])[CLAMP(town->get_market_level(), 1, 3) - 1]) };
		});
		column++;
	}
	const float x = get_slot(5, 0).position.x + 6;
	ui::text(panel, "You give " + itos(deal * deals) + " " + given, Rect2(x, get_slot(0, 0).position.y, 170, ui::BUTTON), 16, ui::TITLE);
	ui::text(panel, "You get", Rect2(x, get_slot(0, 1).position.y, 170, ui::BUTTON), 16, ui::TITLE);
	ui::text(panel, "Price now", Rect2(x, get_slot(0, 2).position.y + 18, 170, 16), 14, ui::MUTED);
}

/// The siege machines that a workshop can make.
void Session::machine_buttons(Control *panel, Place *workshop) {
	const Dictionary all = Rules::get("buildings");
	const Array kinds = all.keys();
	int slot = 0;
	for (int i = 0; i < kinds.size(); i++) {
		const String kind = kinds[i];
		const Dictionary rules = all[kind];
		if (!rules.has("workshop")) {
			continue;
		}
		const Dictionary cost = game->town->get_build_cost(kind);
		const String missing = game->town->find_missing_to_make(workshop, kind);
		ui::IconButton button;
		button.picture = ui::picture(kind);
		button.state = missing.is_empty() ? ui::IconButton::READY : missing == game->town->find_missing(cost) ? ui::IconButton::TOO_EXPENSIVE : ui::IconButton::LOCKED;
		button.action = [this, workshop, kind] {
			const String missing = game->town->find_missing_to_make(workshop, kind);
			if (missing.is_empty()) {
				orders::give(game->town, "make_machine", workshop, kind);
			} else {
				game->town->tell(missing);
			}
			game->refresh();
		};
		button.hint = [this, workshop, kind, rules, cost]() -> ui::Hint {
			const String missing = game->town->find_missing_to_make(workshop, kind);
			return { rules["name"], KEY_NONE, rules["info"], cost, missing == game->town->find_missing(cost) ? String() : missing, "Builders make it in front of the workshop." };
		};
		ui::icon_button(panel, get_slot(slot++, 0), button);
	}
}

/// Young animals to buy, and what happens to the grown ones.
void Session::herd_buttons(Control *panel, Place *pen) {
	const Dictionary rules = Rules::get("herding"), all = rules["animals"];
	const Array kinds = all.keys();
	for (int i = 0; i < kinds.size() && i < 10; i++) {
		const String kind = kinds[i];
		const Dictionary animal = all[kind];
		Dictionary cost;
		cost["food"] = animal["food"];
		const String missing = game->town->find_missing_to_raise(pen, kind);
		const int count = pen->count_animals(kind), grown = pen->count_animals(kind, true);
		ui::IconButton button;
		button.picture = ui::hud_picture(kind);
		button.count = count > 0 ? itos(count) : String();
		button.state = missing.is_empty() ? ui::IconButton::READY : missing == game->town->find_missing(cost) ? ui::IconButton::TOO_EXPENSIVE : ui::IconButton::LOCKED;
		button.action = [this, pen, kind] {
			const int times = Input::get_singleton()->is_key_pressed(KEY_SHIFT) ? 5 : 1;
			for (int k = 0; k < times && !pen->gone; k++) {
				const String missing = game->town->find_missing_to_raise(pen, kind);
				if (!missing.is_empty()) {
					game->town->tell(missing);
					break;
				}
				orders::give(game->town, "raise_animal", pen, kind);
			}
			game->refresh();
		};
		button.hint = [this, pen, kind, animal, cost]() -> ui::Hint {
			const String missing = game->town->find_missing_to_raise(pen, kind);
			return { "Young " + String(animal["name"]).to_lower(), KEY_NONE, vformat("Gives %d food when it is grown, after %d days with someone who looks after it.", animal["meat"], animal["days"]), cost, missing == game->town->find_missing(cost) ? String() : missing, "Shift and click for 5." };
		};
		ui::icon_button(panel, get_slot(i, 0), button);
		if (grown > 0) {
			ui::IconButton use;
			use.picture = ui::hud_picture(kind);
			use.over = ui::hud_picture("upgrade");
			use.count = itos(grown);
			use.action = [this, pen, kind] {
				orders::give(game->town, "use_animal", pen, kind);
				game->refresh();
			};
			use.hint = [animal]() -> ui::Hint { return { "Use a grown " + String(animal["name"]).to_lower(), KEY_NONE, vformat("Those who work here bring its %d food to a store.", animal["meat"]) }; };
			ui::icon_button(panel, get_slot(i, 1), use);
		}
	}
	ui::IconButton keep;
	keep.picture = ui::icon("basket");
	keep.chosen = !pen->keeps_grown;
	keep.action = [this, pen] {
		orders::give(game->town, "keep_grown", pen, !pen->keeps_grown);
		game->refresh();
	};
	keep.hint = [pen]() -> ui::Hint { return { pen->keeps_grown ? "Grown animals are kept" : "Grown animals are used", KEY_NONE, pen->keeps_grown ? "They wait until you use them. Click to let the herders do it." : "The herders use them for food as soon as they are grown. Click to decide it yourself." }; };
	ui::icon_button(panel, get_slot(9, 0), keep);
}

void Session::building_buttons(Control *panel) {
	std::vector<String> kinds = advice::get_buildings();
	const int PAGES = 2;
	kinds.erase(std::remove_if(kinds.begin(), kinds.end(), [this](const String &kind) { return (int)Rules::get_building(kind)["tab"] != build_page; }), kinds.end());
	for (size_t i = 0; i < kinds.size() && i < 18; i++) {
		const String kind = kinds[i];
		const int level = advice::get_level(game->town, kind, build_level);
		const Dictionary rules = Rules::get_building(kind);
		const String lock = game->town->find_building_lock(kind);
		const bool pays = game->town->find_missing(game->town->get_least_cost(kind, level)).is_empty();
		ui::IconButton button;
		button.picture = ui::picture(kind, level);
		button.zoom = 1.2;
		const bool known = game->town->is_known(kind);
		button.count = !known ? String("?") : level > 1 ? itos(level) : String();
		button.state = !lock.is_empty() ? ui::IconButton::LOCKED : pays ? ui::IconButton::READY : ui::IconButton::TOO_EXPENSIVE;
		button.chosen = placement && placement->get_kind() == kind;
		button.action = [this, kind, level] {
			const String lock = game->town->find_building_lock(kind), missing = lock.is_empty() ? game->town->find_missing(game->town->get_least_cost(kind, level)) : lock;
			if (missing.is_empty()) {
				begin_placing(kind);
			} else {
				game->town->tell(missing);
			}
		};
		button.hint = [this, kind, rules, level]() -> ui::Hint {
			if (!game->town->is_known(kind)) {
				return { "Unknown building", KEY_NONE, "Nobody knows how to build it. A book in some old ruins may tell.", {}, "Needs its book" };
			}
			const String lock = level < build_level ? game->town->find_level_lock(kind, level + 1) : String();
			return { String(rules["name"]) + (level > 1 ? ", level " + itos(level) : String()), KEY_NONE, rules["info"], game->town->get_build_cost(kind, Building::WALL_LENGTH, false, level), game->town->find_building_lock(kind), lock.is_empty() ? lock : vformat("Level %d at once: %s.", level + 1, lock.to_lower()) };
		};
		ui::icon_button(panel, get_slot(i % 10, i / 10), button);
	}
	const auto change = [this](int way) {
		build_level = (build_level - 1 + way + 3) % 3 + 1;
		game->refresh();
	};
	ui::IconButton higher;
	higher.picture = ui::icon("build");
	higher.count = itos(build_level);
	higher.action = [change] { change(1); };
	higher.right_action = [change] { change(-1); };
	higher.hint = [this]() -> ui::Hint { return { "Build at level " + itos(build_level), KEY_NONE, "With good technology, new buildings can begin at level 2 or 3. It costs as much as building and upgrading them. Those that can't yet begin at the level they can.", {}, "", "Click for the next level, right click for the one before." }; };
	ui::icon_button(panel, get_slot(8, 1), higher);
	if (PAGES > 1) {
		ui::IconButton more;
		more.picture = ui::icon("advance");
		more.count = itos(build_page + 1);
		more.action = [this, PAGES] {
			build_page = (build_page + 1) % PAGES;
			game->refresh();
		};
		more.hint = [this]() -> ui::Hint { return { build_page == 0 ? "More to build" : "Back to the buildings", KEY_NONE, "Fences, plants, decorations and what books tell of are on the second page." }; };
		ui::icon_button(panel, get_slot(9, 1), more);
	}
}

/// A better level of what the first of them holds.
void Session::item_upgrade_button(Control *panel, int row) {
	Town *town = game->town;
	const auto here = std::find_if(selected.people.begin(), selected.people.end(), [](const Person *person) { return !person->held.is_empty() && Item{ person->held.kind, person->held.level + 1 }.exists(); });
	if (here == selected.people.end()) {
		return;
	}
	Person *person = *here;
	const Item next = { person->held.kind, person->held.level + 1 };
	const Dictionary cost = town->get_item_upgrade_cost(person->held);
	const String missing = town->find_missing_to_upgrade(person);
	ui::IconButton button;
	button.picture = ui::item_picture(next.kind, next.level);
	button.over = ui::hud_picture("upgrade");
	button.state = missing.is_empty() ? ui::IconButton::READY : missing == town->find_missing(cost) ? ui::IconButton::TOO_EXPENSIVE : ui::IconButton::LOCKED;
	button.action = [this, person] {
		const String missing = game->town->find_missing_to_upgrade(person);
		if (missing.is_empty()) {
			orders::give(game->town, "upgrade_item", person);
		} else {
			game->town->tell(missing);
		}
		game->refresh();
	};
	button.hint = [town, person, next, cost, missing]() -> ui::Hint {
		return { "Upgrade to: " + next.get_name(), KEY_NONE, "A smith makes the " + person->held.get_name().to_lower() + " a level better, and its owner gets it back. It costs only the difference.\n" + advice::describe_item(town, next, person) + ".", cost, missing == town->find_missing(cost) ? String() : missing };
	};
	ui::icon_button(panel, get_slot(9, row), button);
}

/// The classes that those who are selected can go on to.
void Session::class_buttons(Control *panel, int row) {
	struct Step {
		PersonClass next;
		std::vector<Person *> ready;
		String missing;
	};
	std::vector<Step> steps;
	for (Person *person : selected.people) {
		for (const PersonClass &next : person->get_next_classes()) {
			auto here = std::find_if(steps.begin(), steps.end(), [&](const Step &step) { return step.next.name == next.name; });
			if (here == steps.end()) {
				steps.push_back({ next, {}, "" });
				here = steps.end() - 1;
			}
			const String missing = game->town->find_missing_for(person, next);
			if (missing.is_empty()) {
				here->ready.push_back(person);
			} else {
				here->missing = missing;
			}
		}
	}
	std::stable_sort(steps.begin(), steps.end(), [](const Step &a, const Step &b) { return !a.ready.empty() && b.ready.empty(); });
	for (size_t i = 0; i < steps.size() && i < 8; i++) {
		const Step &step = steps[i];
		ui::IconButton button;
		button.picture = ui::icon(step.next.get_icon());
		button.over = ui::hud_picture("upgrade");
		button.state = step.ready.empty() ? ui::IconButton::LOCKED : ui::IconButton::READY;
		button.count = step.ready.size() > 1 ? itos(step.ready.size()) : String();
		const String need = "Needs " + step.missing;
		button.action = [this, step, need] {
			for (Person *person : step.ready) {
				if (!person->gone) {
					orders::give(game->town, "advance_class", person, step.next.name);
				}
			}
			if (step.ready.empty()) {
				game->town->tell(need);
			}
			game->refresh();
		};
		button.hint = [step, need]() -> ui::Hint {
			return { "Become " + Person::with_article(step.next.name), KEY_NONE, step.ready.empty() ? String("The next class.") : get_people_text(step.ready.size()) + (step.ready.size() == 1 ? " is" : " are") + " ready for it.", {}, step.ready.empty() ? need : String() };
		};
		ui::icon_button(panel, get_slot(i, row), button);
	}
}

Place *Session::get_forge() const {
	for (Place *place : selected.places) {
		if (place->built && !game->town->get_forge(place).is_empty()) {
			return place;
		}
	}
	return nullptr;
}

void Session::item_buttons(Control *panel, int row, Place *forge) {
	if (!forge) {
		return;
	}
	Town *town = game->town;
	const Array order = Rules::data()["item_order"];
	for (int i = 0; i < order.size() && i < 10; i++) {
		const Item item = { order[i], item_level };
		const String missing = town->find_missing_to_make(item, forge);
		const bool poor = item.exists() && missing == town->find_missing(town->get_item_cost(item));
		ui::IconButton button;
		button.picture = ui::item_picture(item.kind, item_level);
		button.state = missing.is_empty() ? ui::IconButton::READY : poor ? ui::IconButton::TOO_EXPENSIVE : ui::IconButton::LOCKED;
		button.action = [this, item, forge] {
			const String missing = game->town->find_missing_to_make(item, forge);
			if (missing.is_empty()) {
				orders::give(game->town, "order", item, selected.people);
			} else {
				game->town->tell(String(item.get_kind_rules()["name"]) + ": " + missing.to_lower());
			}
			game->refresh();
		};
		button.hint = [town, item, forge]() -> ui::Hint {
			if (!item.exists()) {
				return { item.get_kind_rules()["name"], KEY_NONE, "", {}, "There is none of this level" };
			}
			const String missing = town->find_missing_to_make(item, forge);
			const bool poor = missing == town->find_missing(town->get_item_cost(item)); // the cost shows that
			return { item.get_name(), KEY_NONE, String(item.get_kind_rules()["info"]) + "\n" + advice::describe_item(town, item) + ".\n" + advice::describe_needs(item) + ".", town->get_item_cost(item), poor ? String() : missing, vformat("%d free in the store.", town->count_items(item)) };
		};
		ui::icon_button(panel, get_slot(i, row), button);
	}
	const auto change = [this](int way) {
		item_level = (item_level - 1 + way + Item::LEVELS) % Item::LEVELS + 1;
		game->refresh();
	};
	ui::IconButton level;
	level.picture = ui::icon("anvil");
	level.count = itos(item_level);
	level.action = [change] { change(1); };
	level.right_action = [change] { change(-1); };
	level.hint = [this]() -> ui::Hint { return { "Items of level " + itos(item_level), KEY_NONE, "Better items need a better forge, more technology and stronger people.", {}, "", "Click for the next level, right click for the one before." }; };
	ui::icon_button(panel, get_slot(8, row + 1), level);
}

/// Old iron items in the store that can be melted.
void Session::melt_buttons(Control *panel, int row, Place *forge) {
	Town *town = game->town;
	int count = 0;
	const Array order = Rules::data()["item_order"];
	for (int i = 0; i < order.size(); i++) {
		for (int level = 1; level <= Item::LEVELS; level++) {
			const Item item = { order[i], level };
			if (count == 8 || !item.exists() || town->count_items(item) == 0 || !item.get_cost().has("iron") || level < (int)Dictionary(Rules::get("item_rules")["melting"])["from_level"]) {
				continue;
			}
			ui::IconButton button;
			button.picture = ui::item_picture(item.kind, level);
			button.over = ui::hud_picture("cancel");
			button.count = itos(town->count_items(item));
			button.state = town->find_missing_to_melt(item).is_empty() ? ui::IconButton::READY : ui::IconButton::LOCKED;
			button.action = [this, item] {
				const String missing = game->town->find_missing_to_melt(item);
				if (missing.is_empty()) {
					orders::give(game->town, "melt", item);
				} else {
					game->town->tell(missing);
				}
				game->refresh();
			};
			button.hint = [town, item]() -> ui::Hint { return { "Melt: " + item.get_name(), KEY_NONE, vformat("Gives %d iron back.", town->get_iron_back(item)), {}, town->find_missing_to_melt(item) }; };
			ui::icon_button(panel, get_slot(count++, row), button);
		}
	}
}

/// The people that the selected buildings can call.
std::vector<Dictionary> Session::get_recruits() const {
	std::vector<Dictionary> list;
	if (selected.places.empty() || std::any_of(selected.places.begin(), selected.places.end(), [this](const Place *place) { return !place->built || place->node->get_kind() != selected.places[0]->node->get_kind(); })) {
		return list;
	}
	const String kind = selected.places[0]->node->get_kind();
	if (kind == "town_centre" || kind == "barracks") {
		const Array all = Rules::data()[kind == "barracks" ? "soldiers" : "recruits"];
		for (int i = 0; i < all.size(); i++) {
			list.push_back(all[i]);
		}
	}
	return list;
}

String Session::find_recruit_lock(const Dictionary &kind) const {
	return game->town->find_recruit_lock(kind);
}

void Session::recruit_buttons(Control *panel) {
	static const Key KEYS[] = { KEY_Z, KEY_X, KEY_C, KEY_V, KEY_B, KEY_N, KEY_M, KEY_COMMA };
	const std::vector<Dictionary> kinds = get_recruits();
	for (size_t i = 0; i < kinds.size() && i < 10; i++) {
		const Dictionary kind = kinds[i];
		ui::IconButton button;
		button.picture = ui::picture(kind.has("building") ? kind["building"] : kind["icon"]);
		button.state = !find_recruit_lock(kind).is_empty() ? ui::IconButton::LOCKED : game->town->find_missing(Town::get_recruit_cost(kind)).is_empty() ? ui::IconButton::READY : ui::IconButton::TOO_EXPENSIVE;
		button.action = [this, i] { recruit(i, Input::get_singleton()->is_key_pressed(KEY_SHIFT)); };
		const Key key = i < std::size(KEYS) ? KEYS[i] : KEY_NONE;
		button.hint = [this, kind, key]() -> ui::Hint {
			const bool many = Input::get_singleton()->is_key_pressed(KEY_SHIFT), full = game->town->count_people() >= game->town->get_room();
			return { (many ? "5 times: " : "") + String(kind["name"]), key, String(kind.get("info", "Starts")) + (kind.has("info") ? " Starts" : "") + " with " + itos(kind["points"]) + " points, at least " + itos(PersonClass::find(kind["name"]).get_least_health()) + " of them in health. The rest is spread by chance.",
				Town::get_recruit_cost(kind, many ? 5 : 1), !find_recruit_lock(kind).is_empty() ? find_recruit_lock(kind) : full ? String("No room. Build a house or upgrade the town centre") : String(), "Shift and click for 5 at once, which goes faster than one by one." };
		};
		ui::icon_button(panel, get_slot(i, 0), button);
	}
}

void Session::upgrade_button(Control *panel, int row) {
	Place *place = selected.places[0];
	const Array levels = Rules::get_building(place->node->get_kind()).get("levels", Array());
	const int level = place->node->get_level();
	if (!place->built || place->needs_builders() || level >= levels.size()) {
		return;
	}
	const Array next = levels[level];
	const auto find_lock = [this, place]() { return game->town->find_upgrade_lock(place); };
	ui::IconButton button;
	button.picture = ui::picture(place->node->get_kind(), level + 1);
	button.zoom = 1.1;
	button.over = ui::hud_picture("upgrade");
	button.state = !find_lock().is_empty() ? ui::IconButton::LOCKED : game->town->find_missing(game->town->get_upgrade_cost(place)).is_empty() ? ui::IconButton::READY : ui::IconButton::TOO_EXPENSIVE;
	button.action = [this, level, find_lock] {
		Town *town = game->town;
		String missing = find_lock();
		for (Place *one : selected.places) { // as many of them as the town can pay
			if (!missing.is_empty() || one->node->get_level() != level || !one->built || one->needs_builders()) {
				continue;
			}
			missing = town->find_missing(town->get_upgrade_cost(one));
			if (missing.is_empty()) {
				orders::give(town, "start_upgrade", one);
			}
		}
		if (!missing.is_empty()) {
			town->tell(missing);
		}
		game->refresh();
	};
	String text = String(next[0]) + ".";
	const Array reach = Rules::get_building(place->node->get_kind()).get("territory", Array());
	if (reach.size() > level && reach[level] != reach[level - 1]) {
		text += vformat(" The border grows from %d to %d around it.", reach[level - 1], reach[level]);
	}
	button.hint = [this, place, level, text, find_lock]() -> ui::Hint { return { vformat("Upgrade to level %d", level + 1), KEY_NONE, text, game->town->get_upgrade_cost(place), find_lock(), "Builders do the work." }; };
	ui::icon_button(panel, get_slot(0, row), button);
}

/// People on the way and items in the forge, above the right panel. A click takes one back.
void Session::queue_panel(Control *parent, const Rect2 &rect) {
	Town *town = game->town;
	std::vector<ui::IconButton> list;
	std::vector<std::function<double()>> seconds;
	for (const std::unique_ptr<Recruit> &one : town->recruits) {
		const Recruit *recruit = one.get();
		if (std::find(selected.places.begin(), selected.places.end(), recruit->at) == selected.places.end()) {
			continue;
		}
		ui::IconButton button;
		button.picture = ui::picture(recruit->kind.has("building") ? recruit->kind["building"] : recruit->kind["icon"]);
		button.count = recruit->count > 1 ? itos(recruit->count) : String();
		const auto is_there = [town, recruit] { return std::any_of(town->recruits.begin(), town->recruits.end(), [recruit](const std::unique_ptr<Recruit> &other) { return other.get() == recruit; }); };
		button.progress = [recruit, is_there] { return is_there() ? recruit->get_progress() : 1.0f; };
		button.action = [this, recruit, is_there] {
			if (is_there()) {
				orders::give(game->town, "stop_recruit", orders::find_number(game->town->recruits, recruit));
				game->refresh();
			}
		};
		button.hint = [town, name = String(recruit->kind["name"])]() -> ui::Hint { return { name, KEY_NONE, "On the way. Click to stop, the cost comes back.", {}, town->count_people() >= town->get_room() ? "No room. Build a house or upgrade the town centre" : "" }; };
		seconds.push_back([recruit, is_there] { return is_there() ? recruit->seconds_left : 0.0; });
		list.push_back(button);
	}
	if (get_forge() || !selected.people.empty()) {
		for (const std::unique_ptr<Order> &one : town->orders) {
			const Order *order = one.get();
			ui::IconButton button;
			button.picture = ui::item_picture(order->item.kind, order->item.level);
			const auto is_there = [town, order] { return std::any_of(town->orders.begin(), town->orders.end(), [order](const std::unique_ptr<Order> &other) { return other.get() == order; }); };
			button.progress = [order, is_there] { return is_there() ? order->get_progress() : 1.0f; };
			button.action = [this, order, is_there] {
				if (is_there()) {
					orders::give(game->town, "stop_order", orders::find_number(game->town->orders, order));
					game->refresh();
				}
			};
			button.hint = [order, is_there, name = order->item.get_name()]() -> ui::Hint { return { name, KEY_NONE, "Click to stop, the cost comes back.", {}, is_there() && !order->maker ? "Waits for a smith. Send someone to forge" : "" }; };
			seconds.push_back([order, is_there] { return is_there() ? order->work_left : 0.0; });
			list.push_back(button);
		}
	}
	if (list.empty()) {
		return;
	}
	Control *panel = ui::hud_panel(parent, rect, ui::QUEUE_PART);
	keep(ui::drawing(panel, Rect2(3, 3, 48, 48), [first = seconds[0]](Control *c) {
		c->draw_texture_rect(ui::hud_picture("production"), Rect2(0, 0, 48, 48), false);
		const String left = itos(Math::ceil(first()));
		const Vector2 place = Vector2(24 - ui::width_of(left, 17) / 2, 30);
		c->draw_string_outline(ui::font(ui::BOLD), place, left, HORIZONTAL_ALIGNMENT_LEFT, -1, 17, 5, Color(0, 0, 0));
		c->draw_string(ui::font(ui::BOLD), place, left, HORIZONTAL_ALIGNMENT_LEFT, -1, 17);
	}));
	for (size_t i = 0; i < list.size() && i < 8; i++) {
		keep(ui::icon_button(panel, Rect2(56 + i * 40, 8, ui::BUTTON, ui::BUTTON), list[i]));
	}
	if (list.size() > 8) {
		ui::text(panel, "+" + itos(list.size() - 8), Rect2(344, 34, 38, 16), 13, ui::SELECTED, ui::HEAVY, ui::RIGHT);
	}
}
