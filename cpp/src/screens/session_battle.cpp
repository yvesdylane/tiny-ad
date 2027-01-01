// What the player decides about a battle: how a group stands, behaves and fights, and how much of the town comes.
#include "game/game.h"
#include "rules/rules.h"
#include "screens/session.h"
#include "town/orders.h"

#include <godot_cpp/classes/input.hpp>

#include <algorithm>

using namespace godot;

namespace {

const float STEP = ui::BUTTON + 1;
const Color RED = Color::hex(0xE0402AFF), CLOTH = Color::hex(0x2450B8FF);
const float DRAWN = 14; // so far the mouse moves before it draws a front

Dictionary get_rules() {
	return Rules::get("squads");
}

/// The value that all of them have, or -2.
template <typename Get>
int get_common(const std::vector<Person *> &people, const Get &get) {
	const int first = people.empty() ? -2 : get(people[0]);
	return std::all_of(people.begin(), people.end(), [&](const Person *person) { return get(person) == first; }) ? first : -2;
}

void draw_bell(Control *canvas, const Color &color) {
	const PackedVector2Array bell = { Vector2(22, 9), Vector2(28, 12), Vector2(30, 20), Vector2(31, 27), Vector2(35, 32), Vector2(9, 32), Vector2(13, 27), Vector2(14, 20), Vector2(16, 12) };
	canvas->draw_colored_polygon(bell, color);
	canvas->draw_circle(Vector2(22, 34.5), 3, color);
	canvas->draw_circle(Vector2(22, 8), 2.4, color);
}

} // namespace

/// When most of them are soldiers, guards or in a group, they are there to fight. The player can turn to the other page.
bool Session::is_battle_page() const {
	if (page != BY_ITSELF) {
		return page == BATTLE;
	}
	const int fighters = std::count_if(selected.people.begin(), selected.people.end(), [](const Person *person) { return person->is_soldier() || person->squad || person->task == "patrol" || person->task.begins_with("train_"); });
	return fighters * 2 > (int)selected.people.size();
}

/// The two pages for people, as tabs on top of the right panel.
void Session::page_tabs(Control *parent, const Vector2 &corner) {
	const bool battle = is_battle_page();
	const auto tab = [&](float x, float width, const String &icon, const String &name, const String &about, Page value, bool chosen) {
		const Rect2 rect = Rect2(corner + Vector2(x, 0), Vector2(width, 30));
		Control *place = ui::hud_panel(parent, rect, ui::QUEUE_PART);
		if (chosen) {
			ui::shade(place, Rect2(3, 3, width - 6, 24), Color(ui::SELECTED, 0.25));
		}
		ui::image(place, ui::icon(icon), Rect2(6, 4, 22, 22));
		ui::text(place, name, Rect2(32, 0, width - 36, 30), 16, chosen ? ui::SELECTED : ui::TEXT);
		ui::touch(place, Rect2(0, 0, width, 30), [this, value] {
			page = value;
			game->refresh();
		});
		ui::hint(place, [name, about]() -> ui::Hint { return { name, KEY_NONE, about }; });
	};
	tab(0, 96, "attack", "Battle", "How they stand, how aggressive they are, their plan, and what each of them does in a fight.", BATTLE, battle);
	tab(100, 92, "build", "Build", "Buildings, items and the next class.", BUILD, !battle);
}

void Session::battle_panel(Control *panel) {
	Town *town = game->town;
	const std::vector<Person *> people = selected.people;
	const Dictionary rules = get_rules();
	const Squad *squad = town->find_squad(people);
	const int formation = get_common(people, [](const Person *person) { return person->squad ? person->squad->formation : (int)Squad::ALONE; });
	const int behaviour = get_common(people, [](const Person *person) { return person->squad ? person->squad->behaviour : (int)Squad::DEFENSIVE; });
	const int plan = get_common(people, [](const Person *person) { return person->squad ? person->squad->plan : (int)Squad::HOLD; });
	const int role = get_common(people, [](const Person *person) { return Town::get_role(person); });
	const bool by_weapon = std::all_of(people.begin(), people.end(), [](const Person *person) { return person->role == Squad::BY_WEAPON; });

	const auto row = [&](int number, const String &name, const String &list, int chosen, const String &more, const String &lock, const std::function<void(int)> &choose) {
		const float y = 6 + number * STEP;
		ui::text(panel, name, Rect2(10, y, 76, ui::BUTTON), 15, ui::TITLE);
		const Array all = rules[list];
		for (int i = 0; i < all.size(); i++) {
			const Dictionary one = all[i];
			ui::IconButton button;
			button.picture = ui::icon(one["icon"]);
			button.chosen = i == chosen;
			button.state = lock.is_empty() ? ui::IconButton::READY : ui::IconButton::LOCKED;
			button.action = [this, i, choose, lock] {
				if (lock.is_empty()) {
					choose(i);
				} else {
					game->town->tell(lock);
				}
				game->refresh();
			};
			button.hint = [one, more, lock, name]() -> ui::Hint { return { name + String(": ") + String(one["name"]).to_lower(), KEY_NONE, one["about"], {}, lock, more }; };
			ui::icon_button(panel, Rect2(88 + i * STEP, y, ui::BUTTON, ui::BUTTON), button);
		}
	};
	row(0, "Formation", "formations", formation, "Everyone who is selected becomes one group. Hold the right button and draw a line on the ground for where they stand, how wide, and where they look.", "", [this, people](int i) { orders::give(game->town, "set_formation", people, i); });
	row(1, "Behaviour", "behaviours", behaviour, "", "", [this, people](int i) { orders::give(game->town, "set_behaviour", people, i); });
	row(2, "Plan", "plans", plan, "What they do when you tell them to attack.", formation == Squad::ALONE ? "Choose a formation first" : "", [this, people](int i) { orders::give(game->town, "set_plan", people, i); });
	row(3, "Role", "roles", role, by_weapon ? "Their weapon chose it." : "You chose it. Click it again and their weapon chooses.", "", [this, people, role, by_weapon](int i) { orders::give(game->town, "set_role", people, i == role && !by_weapon ? (int)Squad::BY_WEAPON : i); });

	// At the right: the group, and what it does at once
	const float x = 290, width = 104;
	Control *right = ui::group(panel, Rect2(x, 0, width, 166));
	const auto button = [&](float y, const String &name, const ui::Hint &about, const ui::Action &action) {
		const Rect2 rect = Rect2(0, y, width, 27);
		ui::stone_button(right, name, rect, action);
		ui::hint(ui::group(right, rect), [about] { return about; });
	};
	ui::text(right, squad ? vformat("Group %d", squad->number) : people.size() == 1 ? String("1 person") : itos(people.size()) + " people", Rect2(0, 5, width, 20), 17, ui::SELECTED, ui::HEAVY, ui::CENTER);
	button(28, "Fall back", { "Fall back", KEY_NONE, "They leave the fight and run to the town centre. When you select only some of a group, such as those who are badly hurt, they stay there until their wounds are better.", {}, "", "Nobody leaves a fight by themselves." }, [this, people] {
		orders::give(game->town, "fall_back", people);
		game->refresh();
	});
	const int on_call = get_common(people, [](const Person *person) { return person->squad ? (int)person->squad->on_call : 1; });
	button(59, on_call == 0 ? "On call: no" : "On call: yes", { "On call", KEY_NONE, "Whether this group leaves its place when people are attacked somewhere else. Say no for those who guard a gate." }, [this, people, on_call] {
		orders::give(game->town, "set_on_call", people, on_call == 0);
		game->refresh();
	});
	const Squad *part = !squad && !people.empty() ? people[0]->squad : nullptr;
	if (part && std::all_of(people.begin(), people.end(), [part](const Person *person) { return person->squad == part; })) {
		button(90, "Whole group", { "Select the whole group", KEY_NONE, vformat("You selected %d of the %d people of group %d.", (int)people.size(), (int)town->get_members(part).size(), part->number), {}, "", "A click on its flag does the same." }, [this, part] { select_squad(part); });
	} else if (squad && std::any_of(people.begin(), people.end(), [](const Person *person) { return person->formed; })) {
		button(90, "Break up", { "Break up", KEY_Y, "They leave the formation and go back to what they did before. The group keeps its choices." }, [this] { back_to_work(); });
	}
	const auto describe = [this, squad]() -> String {
		if (!squad) {
			return "";
		}
		if (squad->retreats) {
			return "Falls back";
		}
		if (squad->called) {
			return "Helps others";
		}
		if (squad->met || !squad->targets.empty()) {
			return squad->met ? "In battle" : "Attacks";
		}
		const std::vector<Person *> members = game->town->get_members(squad);
		const int formed = std::count_if(members.begin(), members.end(), [](const Person *person) { return person->formed; });
		return formed == 0 ? "At other work" : squad->way.empty() ? "Ready" : "Walks";
	};
	keep(ui::text(right, describe(), Rect2(0, 121, width, 18), 15, ui::GOOD, ui::BOLD, ui::CENTER), describe);
	const auto count_walled = [people]() -> String {
		const int walled = std::count_if(people.begin(), people.end(), [](const Person *person) { return person->walled; });
		return walled > 0 ? itos(walled) + " protected" : String();
	};
	keep(ui::text(right, count_walled(), Rect2(0, 140, width, 16), 13, ui::MUTED, ui::BODY, ui::CENTER), count_walled);
}

void Session::select_squad(const Squad *squad) {
	Selection whole;
	whole.people = game->town->get_members(squad);
	select(whole);
}

// The alarm

/// The bell at the right edge. Beside it are the three levels, while there is an alarm or the player looks at them.
void Session::alarm_bell(Control *parent) {
	Town *town = game->town;
	const int level = town->get_alarm();
	const float x = game->get_window_size().x - 46, top = 92;
	ui::IconButton bell;
	bell.chosen = level > 0;
	bell.action = [this] {
		alarm_open = !alarm_open;
		game->refresh();
	};
	bell.hint = [town]() -> ui::Hint { return { "Alarm", KEY_NONE, town->get_alarm() == 0 ? "All is quiet. When people are attacked, the alarm says how much of the town comes to help. You can also ring it yourself." : vformat("The alarm is at level %d.", town->get_alarm()), {}, "", "Click to see the levels." }; };
	ui::icon_button(parent, Rect2(x, top, 44, 44), bell);
	ui::drawing(parent, Rect2(x, top, 44, 44), [level](Control *c) { draw_bell(c, level > 0 ? RED : ui::TITLE); });
	if (level == 0 && !alarm_open) {
		return;
	}
	static const char *ABOUT[] = { "Everyone goes back to what they did.", "Those who are attacked fight alone. You only get a message.", "The nearest groups on call come in their formation, until they are strong enough. Without an enemy, all of them come to the town centre.", "All groups on call come, and those who don't fight go to the town centre. Bosses and big raids always give this level." };
	Control *panel = ui::hud_panel(parent, Rect2(x - 224, top + 2, 220, 40), ui::QUEUE_PART);
	ui::text(panel, "Alarm", Rect2(10, 0, 54, 40), 17, level > 0 ? ui::BAD : ui::TITLE);
	for (int i = 1; i <= 4; i++) {
		const int value = i % 4; // the end comes last
		const Rect2 rect = Rect2(66 + (i - 1) * 36, 6, value > 0 ? 32 : 40, 28);
		const bool now = value > 0 && value == level;
		if (now) {
			ui::shade(panel, rect.grow(2), RED);
		}
		ui::stone_button(panel, value == 0 ? String("End") : itos(value), rect, [this, value] {
			orders::give(game->town, "set_alarm", value);
			alarm_open = value > 0;
			game->refresh();
		}, value > 0 || level > 0);
		ui::hint(ui::group(panel, rect), [value, now]() -> ui::Hint { return { value == 0 ? String("End the alarm") : vformat("Alarm level %d", value), KEY_NONE, ABOUT[value], {}, "", now ? "The level now." : "" }; });
	}
}

// Drawn over the town

/// Where the flag of a group is on the screen, or nothing when nobody of it stands in formation.
bool Session::find_flag(const Squad *squad, Rect2 &flag) const {
	Vector3 middle;
	int count = 0;
	for (const Person *person : game->town->get_members(squad)) {
		if (person->formed && !person->inside) {
			middle += person->get_position();
			count++;
		}
	}
	if (count == 0) {
		return false;
	}
	const Vector3 top = middle / count + Vector3(0, 7, 0);
	if (game->camera->is_position_behind(top)) {
		return false;
	}
	flag = Rect2(game->camera->get_screen(top) - Vector2(13, 18), Vector2(26, 20));
	return true;
}

void Session::draw_flags(Control *canvas) const {
	for (const std::unique_ptr<Squad> &squad : game->town->squads) {
		Rect2 flag;
		if (!find_flag(squad.get(), flag) || !canvas->get_rect().intersects(flag)) {
			continue;
		}
		const bool chosen = game->town->find_squad(selected.people) == squad.get();
		const Vector2 foot = flag.position + Vector2(0, flag.size.y + 12);
		canvas->draw_line(foot, flag.position - Vector2(0, 3), Color::hex(0x1A1208FF), 5);
		canvas->draw_line(foot, flag.position - Vector2(0, 2), Color::hex(0x9A6A35FF), 2.6);
		canvas->draw_rect(flag, squad->met ? RED : CLOTH);
		canvas->draw_rect(flag, chosen ? ui::SELECTED : Color(0, 0, 0, 0.8), false, chosen ? 2 : 1);
		const String number = itos(squad->number);
		canvas->draw_string(ui::font(ui::HEAVY), flag.position + Vector2((flag.size.x - ui::width_of(number, 15, ui::HEAVY)) / 2, 15), number, HORIZONTAL_ALIGNMENT_LEFT, -1, 15, ui::TEXT);
	}
}

/// Whether a click is on the flag of a group.
const Squad *Session::find_flag_at(const Vector2 &point) const {
	for (const std::unique_ptr<Squad> &squad : game->town->squads) {
		Rect2 flag;
		if (find_flag(squad.get(), flag) && flag.grow(3).has_point(point)) {
			return squad.get();
		}
	}
	return nullptr;
}

/// Whether everyone who is selected stands in one formation, so that the player can draw their front.
bool Session::can_draw_front() const {
	const Squad *squad = game->town->find_squad(selected.people);
	return squad && squad->formation != Squad::ALONE;
}

/// The front that the right button draws. Seen from behind them, it goes from the left to the right.
bool Session::get_front(Vector3 &middle, float &turn, float &width) const {
	if (front_start.distance_to(front_end) < DRAWN) {
		return false;
	}
	const Vector3 from = game->camera->get_ground(front_start), to = game->camera->get_ground(front_end), ahead = (to - from).rotated(Vector3(0, 1, 0), Math::PI / 2);
	middle = (from + to) / 2;
	turn = Math::atan2(-ahead.x, -ahead.z);
	width = from.distance_to(to);
	return width > 2;
}

void Session::draw_front(Control *canvas) const {
	Vector3 middle;
	float turn = 0, width = 0;
	if (!drawing_front || !get_front(middle, turn, width)) {
		return;
	}
	const TownCamera *camera = game->camera;
	for (const Vector3 &spot : game->town->plan_spots(selected.people, middle, turn, width)) {
		if (!camera->is_position_behind(spot)) {
			PackedVector2Array ring;
			for (int i = 0; i <= 12; i++) {
				ring.push_back(camera->get_screen(spot + Vector3(0.9, 0, 0).rotated(Vector3(0, 1, 0), i * Math::TAU / 12)));
			}
			canvas->draw_polyline(ring, Color(0, 0, 0, 0.6), 4, true);
			canvas->draw_polyline(ring, ui::SELECTED, 2, true);
		}
	}
	const Vector3 ahead = Vector3(0, 0, -1).rotated(Vector3(0, 1, 0), turn), side = ahead.rotated(Vector3(0, 1, 0), Math::PI / 2);
	const Vector3 tip = middle + ahead * 8;
	if (!camera->is_position_behind(tip) && !camera->is_position_behind(middle)) { // where they look
		canvas->draw_line(camera->get_screen(middle + ahead * 2), camera->get_screen(tip - ahead * 2), ui::SELECTED, 4, true);
		canvas->draw_colored_polygon({ camera->get_screen(tip), camera->get_screen(tip - ahead * 2.6 + side * 1.6), camera->get_screen(tip - ahead * 2.6 - side * 1.6) }, ui::SELECTED);
	}
}

/// Before an attack: how strong those under the mouse look beside the people who are selected.
void Session::draw_comparison(Control *canvas) const {
	Creature *creature = hover.source ? hover.source->creature : nullptr;
	Fighter *enemy = creature ? (Fighter *)creature : hover.rival && hover.rival->as_person() ? hover.rival : nullptr;
	if (!enemy || !enemy->can_be_hurt() || (creature && (!creature->is_alive() || creature->group->is_friend() || creature->kind->mode == CreatureKind::RUN)) || selected.people.empty() || dragging || drawing_front) {
		return;
	}
	const double share = game->town->compare(selected.people, enemy);
	const String text = share < 0.5 ? "Much weaker than your group" : share < 0.8 ? "Weaker than your group" : share <= 1.2 ? "About as strong as your group" : share < 2 ? "Stronger than your group" : "Much stronger than your group";
	const Color color = share < 0.8 ? ui::GOOD : share <= 1.2 ? ui::SELECTED : ui::BAD;
	const Vector2 corner = game->get_mouse() + Vector2(20, 14);
	const Rect2 sign = Rect2(corner, Vector2(ui::width_of(text, 16) + 16, 24));
	canvas->draw_rect(sign, Color(0, 0, 0, 0.72));
	canvas->draw_rect(sign, Color(color, 0.8), false, 1);
	canvas->draw_string(ui::font(ui::BOLD), corner + Vector2(8, 17), text, HORIZONTAL_ALIGNMENT_LEFT, -1, 16, color);
}
