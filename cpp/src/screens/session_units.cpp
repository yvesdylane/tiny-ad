// The unit tree at the right edge: every line, such as woodcutters or swordsmen, with its units.
#include "game/game.h"
#include "rules/rules.h"
#include "screens/advice.h"
#include "screens/session.h"
#include "town/orders.h"

#include <godot_cpp/classes/time.hpp>

#include <algorithm>
#include <map>

using namespace godot;

namespace {

const float TOP = 44, BELOW = 170; // room for the bar and the panels at the bottom
const float DETAILS = 78; // the part below the tree, about the chosen units
const float ROOT = 44, NAME = 142; // the width of the citizen and of a line
const float PLUS = 17;
const Color BRANCH = Color::hex(0xA88A45FF);

bool is_in(const std::vector<Person *> &people, const Person *person) {
	return std::find(people.begin(), people.end(), person) != people.end();
}

String count_people(int count) {
	return count == 1 ? String("1 person") : itos(count) + " people";
}

/// "2 woodcutters, 1 citizen", the most frequent first
String count_classes(const std::vector<Person *> &people) {
	std::map<String, int> classes;
	for (const Person *person : people) {
		classes[person->title]++;
	}
	std::vector<std::pair<String, int>> list(classes.begin(), classes.end());
	std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
	PackedStringArray parts;
	for (const auto &[title, count] : list) {
		parts.push_back(itos(count) + String(" ") + (count == 1 ? title.to_lower() : advice::get_plural(title)));
	}
	return String(", ").join(parts);
}

String describe_tasks(const std::vector<Person *> &people) {
	std::map<String, int> tasks;
	for (const Person *person : people) {
		tasks[person->school_days > 0 ? String("At school") : person->enemy ? String("Fights") : String(Rules::get_task(person->task)["list"])]++;
	}
	PackedStringArray parts;
	for (const auto &[task, count] : tasks) {
		parts.push_back(task + String(": ") + itos(count));
	}
	return String(", ").join(parts);
}

/// "Woodcutter, then heavy axe soldier"
String describe_path(const Array &path) {
	String text = path[0];
	for (int i = 1; i < path.size(); i++) {
		text += ", then " + String(path[i]).to_lower();
	}
	return text;
}

} // namespace

/// Those of a unit who get its orders. Whoever is at school stays there, unless everyone is.
std::vector<Person *> Session::get_present(const Unit *unit) const {
	const std::vector<Person *> all = game->town->get_members(unit);
	std::vector<Person *> present;
	std::copy_if(all.begin(), all.end(), std::back_inserter(present), [](const Person *person) { return person->school_days <= 0; });
	return present.empty() ? all : present;
}

/// The units that are selected as a whole.
std::vector<Unit *> Session::get_chosen_units() const {
	std::vector<Unit *> chosen;
	for (const std::unique_ptr<Unit> &unit : game->town->units) {
		const std::vector<Person *> members = get_present(unit.get());
		if (!members.empty() && std::all_of(members.begin(), members.end(), [this](const Person *person) { return is_in(selected.people, person); })) {
			chosen.push_back(unit.get());
		}
	}
	return chosen;
}

/// Whether everyone who is selected came with their whole unit.
bool Session::are_only_units() const {
	const std::vector<Unit *> chosen = get_chosen_units();
	return !selected.people.empty() && std::all_of(selected.people.begin(), selected.people.end(), [&](const Person *person) { return std::find(chosen.begin(), chosen.end(), person->unit) != chosen.end(); });
}

/// Adds units to those that are chosen, or leaves them out when they are chosen already.
void Session::toggle_units(const std::vector<Unit *> &units) {
	const std::vector<Unit *> chosen = get_chosen_units();
	const bool out = std::all_of(units.begin(), units.end(), [&](Unit *unit) { return std::find(chosen.begin(), chosen.end(), unit) != chosen.end(); });
	Selection next;
	if (are_only_units()) {
		next.people = selected.people;
	}
	for (const Unit *unit : units) {
		next.people.erase(std::remove_if(next.people.begin(), next.people.end(), [unit](const Person *person) { return person->unit == unit; }), next.people.end());
		if (!out) {
			const std::vector<Person *> members = get_present(unit);
			next.people.insert(next.people.end(), members.begin(), members.end());
		}
	}
	select(next);
}

void Session::click_unit(Unit *unit) {
	const uint64_t now = Time::get_singleton()->get_ticks_msec();
	const bool twice = last_unit == unit && now - last_unit_time < 400;
	last_unit = unit;
	last_unit_time = now;
	if (!twice) {
		toggle_units({ unit });
		return;
	}
	Selection only;
	only.people = get_present(unit);
	select(only);
	show_selection();
}

void Session::join_unit(Unit *unit) {
	if (!selected.people.empty()) {
		orders::give(game->town, "join", selected.people, orders::find_number(game->town->units, unit));
		game->refresh();
	}
}

void Session::unit_tree(Control *parent) {
	const Vector2 window = game->get_window_size();
	ui::IconButton open;
	open.picture = ui::hud_picture("groups");
	open.chosen = tree_open;
	open.action = [this] {
		tree_open = !tree_open;
		game->refresh();
	};
	open.hint = [this]() -> ui::Hint { return { "Units", KEY_L, "Put people in units, such as woodcutters or swordsmen. They take the next class of their line by themselves, and a whole unit gets its tasks at once.", {}, "", vformat("%d units now.", (int)game->town->units.size()) }; };
	ui::icon_button(parent, Rect2(window.x - 46, TOP, 44, 44), open);
	if (!tree_open) {
		return;
	}

	Town *town = game->town;
	const Dictionary lines = Rules::get("unit_lines");
	const Array names = lines.keys();
	const std::vector<Person *> people = selected.people;
	const std::vector<Unit *> chosen = get_chosen_units();
	const int rows = names.size() + 1;
	const float step = CLAMP(Math::floor((window.y - TOP - BELOW - DETAILS - 12) / rows), 21.0f, 40.0f), size = step - 3, widest = MAX(size, 34.0f);
	std::map<String, std::vector<Unit *>> by_line;
	size_t most = 0;
	for (const std::unique_ptr<Unit> &unit : town->units) {
		std::vector<Unit *> &list = by_line[unit->line];
		list.push_back(unit.get());
		most = MAX(most, list.size());
	}
	const float first = 14 + ROOT + 18, units_at = first + NAME + 18;
	const float room = CLAMP(most * (widest + PLUS + 6) + size, 200.0f, 420.0f);
	const float width = units_at + room + 10;
	Control *panel = ui::hud_panel(parent, Rect2(window.x - 50 - width, TOP, width, rows * step + 12 + DETAILS), ui::QUEUE_PART);
	const auto get_y = [step](int row) { return 7 + row * step; };

	// The branches, from the citizen to the lines, and from each line to its units
	const float root = get_y(rows / 2) + step / 2;
	ui::drawing(panel, Rect2(Vector2(), panel->get_size()), [=](Control *c) {
		const float trunk = 10 + ROOT + 11;
		c->draw_line(Vector2(10 + ROOT, root), Vector2(trunk, root), BRANCH, 2);
		c->draw_line(Vector2(trunk, get_y(0) + size / 2), Vector2(trunk, get_y(rows - 1) + size / 2), BRANCH, 2);
		for (int i = 0; i < rows; i++) {
			const float y = get_y(i) + size / 2;
			c->draw_line(Vector2(trunk, y), Vector2(first, y), BRANCH, 2);
		}
	});
	ui::IconButton citizen;
	citizen.picture = ui::icon("people");
	citizen.hint = []() -> ui::Hint { return { "Citizen", KEY_NONE, "Everyone begins as one. The line of their unit says what they become. What they work at doesn't change that." }; };
	ui::icon_button(panel, Rect2(10, root - ROOT / 2, ROOT, ROOT), citizen);
	ui::text(panel, "Citizen", Rect2(4, root + ROOT / 2, ROOT + 14, 16), 14, ui::TITLE, ui::BOLD, ui::CENTER);

	const auto line_button = [&](int row, const String &name, const Ref<Texture2D> &picture, bool all, const ui::Action &action, const std::function<ui::Hint()> &hint) {
		const float y = get_y(row);
		Control *place = ui::group(panel, Rect2(first, y, NAME, size));
		ui::drawing(place, Rect2(0, 0, NAME, size), [all](Control *c) {
			c->draw_rect(Rect2(Vector2(), c->get_size()), Color(0, 0, 0, 0.45));
			c->draw_rect(Rect2(Vector2(), c->get_size()).grow(-0.5), all ? ui::SELECTED : BRANCH, false, all ? 2 : 1);
		});
		ui::image(place, picture, Rect2(3, 3, size - 6, size - 6));
		ui::text(place, name, Rect2(size + 4, 0, NAME - size - 6, size), 16);
		ui::touch(place, Rect2(0, 0, NAME, size), action);
		ui::hint(place, hint);
	};
	const auto plus = [&](const Rect2 &rect, const ui::Action &action, const ui::Hint &about) {
		ui::stone_button(panel, "+", rect, action);
		ui::hint(ui::group(panel, rect), [about] { return about; });
	};

	// Those without a unit
	std::vector<Person *> free;
	for (const std::unique_ptr<Person> &person : town->people) {
		if (!person->unit) {
			free.push_back(person.get());
		}
	}
	const bool all_free = !free.empty() && people.size() == free.size() && std::all_of(people.begin(), people.end(), [](const Person *person) { return !person->unit; });
	line_button(0, "No unit: " + itos(free.size()), ui::icon("people"), all_free, [this, free] {
		Selection next;
		std::copy_if(free.begin(), free.end(), std::back_inserter(next.people), [](const Person *person) { return !person->gone; });
		select(next); }, [free]() -> ui::Hint { return { "Without a unit", KEY_NONE, free.empty() ? String("Everyone is in a unit.") : count_classes(free) + ". They only take a class when you say so.", {}, "", free.empty() ? String() : describe_tasks(free) + ". Click to select them." }; });
	if (std::any_of(people.begin(), people.end(), [](const Person *person) { return person->unit != nullptr; })) {
		plus(Rect2(units_at, get_y(0), size, size), [this, people] {
			orders::give(game->town, "leave_units", people);
			game->refresh(); }, { "Out of their unit", KEY_NONE, count_people(people.size()) + " will be in no unit. They go on with what they do." });
	}

	for (int i = 0; i < names.size(); i++) {
		const String line = names[i];
		const Dictionary rules = lines[line];
		const std::vector<Unit *> &units = by_line[line];
		const float y = get_y(i + 1);
		const bool all = !units.empty() && std::all_of(units.begin(), units.end(), [&](Unit *unit) { return std::find(chosen.begin(), chosen.end(), unit) != chosen.end(); });
		line_button(i + 1, line, ui::icon(rules["icon"]), all, [this, units] {
			if (!units.empty()) {
				toggle_units(units);
			} }, [line, count = (int)units.size()]() -> ui::Hint {
			const Array paths = Unit::get_paths(line);
			PackedStringArray list;
			for (int k = 0; k < paths.size(); k++) {
				list.push_back(describe_path(paths[k]));
			}
			return { line, KEY_NONE, "They become: " + String(". Or: ").join(list) + ".", {}, "", count > 0 ? "Click to select all of its units." : "Select people, then click + to make a unit." };
		});

		// The more units there are, the narrower they get.
		const float extra = people.empty() ? 6 : PLUS + 6;
		const float wide = units.empty() ? size : CLAMP((room - size) / units.size() - extra, 18.0f, widest);
		float x = units_at;
		for (Unit *unit : units) {
			const std::vector<Person *> members = town->get_members(unit);
			const Array path = Unit::get_paths(line)[unit->path];
			std::map<String, int> classes;
			for (const Person *person : members) {
				classes[person->title]++;
			}
			const auto most_of = std::max_element(classes.begin(), classes.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
			ui::IconButton button;
			button.picture = most_of == classes.end() ? ui::icon("people") : ui::icon(PersonClass::find(most_of->first).get_icon());
			button.count = itos(members.size());
			button.chosen = std::find(chosen.begin(), chosen.end(), unit) != chosen.end();
			button.action = [this, unit] { click_unit(unit); };
			button.right_action = [this, unit] { join_unit(unit); };
			button.hint = [this, unit]() -> ui::Hint { return describe_unit(unit); };
			const Rect2 rect = Rect2(x, y, wide, size);
			ui::icon_button(panel, rect, button);
			ui::text(panel, itos(unit->number), Rect2(x + 4, y + 1, 14, 13), 12, ui::SELECTED, ui::HEAVY);
			const float done = members.empty() ? 0 : (float)std::count_if(members.begin(), members.end(), [&](const Person *person) { return person->title == (String)path.back(); }) / members.size();
			ui::bar(panel, Rect2(x + 4, y + size - 6, wide - 8, 3), ui::METER_GREEN, Color(0.15, 0.13, 0.1), [done] { return done; });
			const bool part = !button.chosen && std::any_of(people.begin(), people.end(), [unit](const Person *person) { return person->unit == unit; });
			if (part) { // some of them are selected
				ui::drawing(panel, rect, [](Control *c) { c->draw_rect(Rect2(Vector2(), c->get_size()).grow(-1), ui::SELECTED, false, 1); });
			}
			if (std::any_of(people.begin(), people.end(), [unit](const Person *person) { return person->unit != unit; })) {
				plus(Rect2(x + wide + 1, y, PLUS, size), [this, unit] { join_unit(unit); }, { "Put them in " + unit->get_name(), KEY_NONE, count_people(people.size()) + " will belong to it. The idle ones take up its work.", {}, "", "A person is in one unit at a time." });
			}
			x += wide + extra;
		}
		if (!people.empty()) {
			plus(Rect2(x, y, size, size), [this, line, people] {
				orders::give(game->town, "form_unit", line, people);
				game->refresh(); }, { "New unit: " + line, KEY_NONE, "Makes one of the " + count_people(people.size()) + " who are selected. The idle ones begin to train for it.", {}, "", "A person is in one unit at a time." });
		} else if (units.empty()) {
			ui::text(panel, "no units", Rect2(x, y, 100, size), 14, ui::MUTED, ui::BODY);
		}
	}
	unit_details(panel, Rect2(8, rows * step + 12, width - 16, DETAILS - 8));
}

ui::Hint Session::describe_unit(const Unit *unit) const {
	const Town *town = game->town;
	const std::vector<Person *> members = town->get_members(unit);
	if (members.empty()) {
		return {};
	}
	// The one who is closest to it, by what is still missing
	String next;
	for (const Person *person : members) {
		if (const String goal = town->find_next_class(person); !goal.is_empty()) {
			next = vformat("%s becomes %s with %s.", Person::begin_sentence(Person::with_article(person->title)), Person::with_article(goal), town->find_missing_for(person, PersonClass::find(goal)).to_lower());
			break;
		}
	}
	return { unit->get_name(), unit->key >= 0 ? Key(KEY_0 + unit->key) : KEY_NONE, count_classes(members) + ". " + describe_tasks(members) + ". " + (next.is_empty() ? String("Everyone has the last class.") : next), {}, "",
		"Click to add it to the chosen units or leave it out, twice to look at it. Right click puts those who are selected in it. Ctrl and a number makes that key call it." };
}

/// What the chosen units become, and the button to train them.
void Session::unit_details(Control *panel, const Rect2 &area) {
	Town *town = game->town;
	ui::shade(panel, area, Color(0, 0, 0, 0.35));
	Control *place = ui::group(panel, area);
	const float width = area.size.x;
	const std::vector<Unit *> chosen = get_chosen_units();
	if (chosen.empty()) {
		ui::paragraph(place, selected.people.empty() ? String("Select people on the map, then click + to make a unit of them or to add them to one. Or click a unit to give it a task.") : count_people(selected.people.size()) + (selected.people.size() == 1 ? " is" : " are") + " selected. Click the last + of a line for a new unit, or the + beside a unit to add them to it.", Rect2(8, 8, width - 16, 60), 16, ui::MUTED);
		return;
	}
	const bool one = chosen.size() == 1;
	int count = 0;
	for (const Unit *unit : chosen) {
		count += town->get_members(unit).size();
	}
	ui::text(place, one ? chosen[0]->get_name() : itos(chosen.size()) + " units", Rect2(8, 4, 170, 22), 18, ui::TITLE, ui::HEAD);
	const std::vector<Person *> people = selected.people;
	const bool training = std::all_of(people.begin(), people.end(), [](const Person *person) { return person->trains; });
	ui::text(place, count_people(count) + (training ? ", in training" : ""), Rect2(180, 4, width - 188, 22), 15, ui::MUTED, ui::BODY, ui::RIGHT);
	if (one) {
		Unit *unit = chosen[0];
		const Array paths = Unit::get_paths(unit->line);
		float x = 8;
		for (int i = 0; i < paths.size(); i++) {
			const Array path = paths[i];
			const float wide = path.size() * 38 + (path.size() - 1) * 10;
			for (int k = 0; k < path.size(); k++) {
				ui::IconButton button;
				button.picture = ui::icon(PersonClass::find(path[k]).get_icon());
				button.chosen = i == unit->path;
				button.action = [this, unit, i] {
					orders::give(game->town, "set_path", orders::find_number(game->town->units, unit), i);
					game->refresh();
				};
				button.hint = [path, now = i == unit->path]() -> ui::Hint { return { describe_path(path), KEY_NONE, now ? "What the people of this unit become. There they stop." : "Click to choose what the people of this unit become. There they stop." }; };
				ui::icon_button(place, Rect2(x + k * 48, 28, 38, 38), button);
				if (k > 0) {
					ui::text(place, ">", Rect2(x + k * 48 - 10, 28, 10, 38), 16, BRANCH, ui::HEAVY, ui::CENTER);
				}
			}
			x += wide;
			if (i + 1 < paths.size()) {
				ui::text(place, "or", Rect2(x, 28, 24, 38), 14, ui::MUTED, ui::BODY, ui::CENTER);
				x += 24;
			}
		}
	}
	const Rect2 rect = Rect2(width - 110, 32, 102, 30);
	ui::stone_button(place, "Train", rect, [this, people] {
		orders::give(game->town, "train", people);
		game->refresh();
	});
	ui::hint(ui::group(place, rect), []() -> ui::Hint { return { "Train", KEY_NONE, "Everyone practises what they still lack for their next class, one skill after the other, until you give them another task. Weapons need a building to train in, and a weapon from the forge." }; });
}
