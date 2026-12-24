#include "game.h"

#include <algorithm>

using namespace godot;

namespace {

Dictionary get_task(const Person *person) {
	return Dictionary(Town::data()["tasks"])[person->task];
}

// One person: what they do, what they are good at, what they can become.
class PersonScreen : public Screen {
public:
	explicit PersonScreen(Person *person) :
			person(person) {}

	void build() override {
		if (person->gone) {
			game->back();
			return;
		}
		top_bar();
		Control *panel = bottom_panel(212);
		const Dictionary data = Town::data(), work = get_task(person);
		ui::framed(panel, game->town->get_portrait(person), Rect2(52, 186, 72, 72));
		int title_size = 18;
		while (title_size > 12 && ui::width_of(person->title, title_size, ui::HEAD) > 94) {
			title_size--;
		}
		ui::text(panel, person->title, Rect2(136, 185, 94, 20), title_size, ui::TITLE, ui::HEAD);
		keep(ui::text(panel, get_state(), Rect2(136, 211, 94, 15), 15, ui::MUTED, ui::BODY), [this] { return get_state(); });
		ui::text(panel, person->school_days > 0 ? String("At school") : String(work["name"]), Rect2(136, 229, 90, 17), 17);
		ui::button(panel, "Change task", Rect2(52, 276, 170, 44), ui::BROWN, [this] { game->open(make_idle_screen(person)); }, 17);
		ui::button(panel, "Send to school", Rect2(52, 326, 170, 44), ui::BROWN, [this] { game->open(make_school_days_screen(person)); }, 17);

		ui::divider(panel, 234, 186, 184);
		const Array stats = data["stats"];
		const String trained = Town::get_trained_skill(person);
		const Dictionary all_skills = data["skills"], training = all_skills.get(trained, Dictionary());
		const Array grows = training.get("grows", Array::make(0, 0, 0, 0));
		bool growing = false;
		for (int i = 0; i < 4; i++) {
			const Array stat = stats[i];
			const float y = 186 + i * 41.7;
			ui::framed(panel, ui::icon(stat[0]), Rect2(248, y, 34, 34));
			ui::text(panel, stat[1], Rect2(291, y + 8, 80, 16), 16);
			const auto get_points = [this, i] { return itos(person->stats[i]); };
			keep(ui::text(panel, get_points(), Rect2(369, y + 7, 30, 19), 19, ui::TITLE, ui::HEAVY, ui::RIGHT), get_points);
			const int triangles = grows[i];
			growing = growing || triangles > 0;
			for (int k = 0; k < triangles; k++) {
				triangle(panel, Vector2(367 - k * 12, y + 14));
			}
		}
		if (growing) {
			triangle(panel, Vector2(248, 356));
			ui::text(panel, "grows with " + String(training.get("with", "this work")), Rect2(262, 353, 140, 15), 15, ui::MUTED, ui::BODY);
		}

		ui::divider(panel, 406, 186, 184);
		std::vector<String> skills; // the best first, but always the one in training
		const Array names = person->skills.keys();
		for (int i = 0; i < names.size(); i++) {
			skills.push_back(names[i]);
		}
		const auto get_value = [&](const String &name) {
			const Array skill = person->skills[name];
			return (name == trained ? 1e6 : 0) + (int)skill[0] * 100 + (double)skill[1];
		};
		std::sort(skills.begin(), skills.end(), [&](const String &a, const String &b) { return get_value(a) > get_value(b); });
		if (skills.empty()) {
			ui::paragraph(panel, "No skills yet. People learn by doing a task.", Rect2(420, 186, 158, 60), 15);
		}
		for (size_t i = 0; i < skills.size() && i < 3; i++) {
			const Dictionary about = all_skills[skills[i]];
			const Array skill = person->skills[skills[i]];
			const float y = 186 + i * 50;
			ui::framed(panel, ui::icon(about["icon"]), Rect2(420, y, 36, 36));
			const String level = "Level " + itos(skill[0]);
			const int size = ui::width_of(String(about["name"]) + "  " + level, 16) > 112 ? 14 : 16;
			ui::text(panel, about["name"], Rect2(466, y + 3, 70, 16), size);
			ui::text(panel, level, Rect2(518, y + 3, 60, 16), size, ui::TITLE, ui::BOLD, ui::RIGHT);
			keep(ui::live_meter(panel, Rect2(466, y + 24, 112, 10), [skill] { return (float)(double)skill[1]; }));
		}
		ui::text(panel, "Traits:", Rect2(420, 337, 50, 15), 15, ui::MUTED, ui::BODY);
		// The traits begin after the label and go on below it.
		const float label = ui::width_of("Traits: ", 15, ui::BODY);
		const PackedStringArray words = person->traits.split(" ");
		String first, second;
		for (const String &word : words) {
			if (second.is_empty() && ui::width_of(first + word, 15) < 160 - label) {
				first += word + String(" ");
			} else {
				second += word + String(" ");
			}
		}
		ui::text(panel, first, Rect2(420 + label, 337, 160 - label, 15), 15);
		ui::text(panel, second, Rect2(420, 355, 160, 15), 15);

		ui::divider(panel, 590, 186, 184);
		show_next(panel);
	}

	void draw_marks(Control *canvas) override {
		const Vector3 place = person->node->get_position();
		if (!game->camera->is_position_behind(place)) {
			PackedVector2Array ring;
			for (int i = 0; i <= 32; i++) {
				ring.push_back(game->camera->get_screen(place + Vector3(1.6, 0, 0).rotated(Vector3(0, 1, 0), i * Math::TAU / 32)));
			}
			canvas->draw_polyline(ring, ui::SELECTED, 2, true);
		}
	}

private:
	static void triangle(Control *parent, Vector2 position) {
		ui::drawing(parent, Rect2(position, Vector2(10, 9)), [](Control *c) {
			c->draw_colored_polygon({ Vector2(0, 9), Vector2(5, 0), Vector2(10, 9) }, ui::GOOD);
		});
	}

	/// What they are doing, in a word or two.
	String get_state() const {
		if (person->refusing) {
			return "Refuses to work";
		}
		if (person->stage == Person::WAITING) {
			return "Has to wait";
		}
		if (person->gathering) {
			return "Called together";
		}
		if (person->load_amount > 0) {
			return "Brings " + itos(person->load_amount) + " " + person->load;
		}
		return person->stage == Person::WALKING ? "On the way" : person->stage == Person::WORKING ? "At work" : "Task";
	}

	/// The class this person can become. The path follows the best skill.
	void show_next(Control *panel) {
		const Dictionary next = Town::get_next_class(person), skills = Town::data()["skills"];
		if (next.is_empty()) {
			ui::paragraph(panel, person->title == "Citizen" ? "Work leads to a class. Give this citizen a task." : "The next classes are not decided yet.", Rect2(604, 186, 188, 60), 15);
			return;
		}
		const String skill = Dictionary(skills[next["skill"]])["about"], lock = game->town->find_class_lock(next);
		const int level = Town::get_skill_level(person, next["skill"]);
		const bool ready = game->town->is_ready_to_advance(person);
		show_class(panel, next, ready ? "Ready: " + skill + " is at level " + itos(level) : String("Next class"));
		if (ready) {
			ui::button(panel, "Advance", Rect2(604, 320, 188, 50), ui::GOLDEN, [this] {
				game->town->advance_class(person);
				game->refresh();
			}, 20, "advance");
		} else {
			show_lock(panel, level >= (int)next["level"] ? lock : "Needs " + skill + " level " + String(next["level"]) + (lock.is_empty() ? String() : " and" + lock.substr(5)));
		}
	}

	static void show_class(Control *panel, const Dictionary &next, const String &note) {
		ui::framed(panel, ui::picture(next.has("building") ? next["building"] : next["icon"]), Rect2(604, 186, 56, 56));
		// A long single word can't go on to a second line, so it gets smaller.
		const String name = next["name"];
		const bool too_wide = ui::width_of(name, 17, ui::HEAD) > 124, two_lines = too_wide && name.contains(" ");
		ui::paragraph(panel, name, Rect2(670, 185, 126, 40), too_wide && !two_lines ? 14 : 17, ui::TITLE, ui::HEAD);
		ui::paragraph(panel, note, Rect2(670, two_lines ? 230 : 210, 124, 50), 15);
	}

	static void show_lock(Control *panel, const String &note) {
		ui::image(panel, ui::icon("lock"), Rect2(604, 330, 32, 32));
		const bool one_line = ui::width_of(note, 16, ui::BODY) < 148;
		ui::paragraph(panel, note, Rect2(644, one_line ? 337 : note.length() > 34 ? 318 : 328, 150, 56), 16, ui::TEXT);
	}

	Person *person;
};

// Sending someone to school for some days.
class SchoolDaysScreen : public Screen {
public:
	explicit SchoolDaysScreen(Person *person) :
			person(person) {}

	bool is_town_running() const override { return false; }

	void build() override {
		Town *town = game->town;
		Control *panel = full_panel("Send to school");
		if (people.empty()) {
			find_people();
		}
		const Dictionary school = Town::data()["school"], fields = Town::data()["fields"];
		for (size_t i = 0; i < people.size(); i++) {
			Person *other = people[i];
			const Dictionary work = get_task(other);
			const int level = get_level(other);
			const float y = 72 + i * 60.5;
			ui::box(panel, Rect2(54, y, 370, 54), other == person);
			ui::framed(panel, town->get_portrait(other), Rect2(61, y + 4, 46, 46));
			const String name = work["list"];
			ui::text(panel, name, Rect2(119, y + 19, 150, 17), 17);
			if (!String(work["field"]).is_empty()) {
				ui::text(panel, ", level " + itos(level), Rect2(119 + ui::width_of(name, 17), y + 19, 100, 17), 17, ui::TITLE);
			}
			const String field = work["field"];
			ui::text(panel, other->school_days > 0 ? String("At school") : field.is_empty() ? String(is_scholar(other) ? "Raises all fields" : "Learns to read") : "Raises " + String(Dictionary(fields[field])["name"]).to_lower(),
					Rect2(250, y + 19, 161, 16), 16, ui::MUTED, ui::BODY, ui::RIGHT);
			ui::touch(panel, Rect2(54, y, 370, 54), [this, other] {
				person = other;
				game->refresh();
			});
		}

		ui::text(panel, "For how long", Rect2(448, 72, 200, 19), 17, ui::TITLE, ui::HEAD);
		const Array days = school["days"];
		PackedStringArray names;
		for (int i = 0; i < days.size(); i++) {
			names.push_back(String(days[i]) + " days");
		}
		const bool away = person->school_days > 0;
		ui::choices(panel, names, Rect2(448, 100, 342, 44), length, [this](int i) {
			if (person->school_days == 0) {
				length = i;
				game->refresh();
			}
		});
		// Three kinds of students: someone from a field, a scholar, and someone who learns to read.
		const int level = get_level(person), stay = days[length];
		const String field = get_task(person)["field"];
		const bool worker = !field.is_empty(), scholar = !worker && is_scholar(person);
		const Array reading = person->skills.get("knowledge", Array::make(0, 0));
		const int from = worker ? town->get_field_percent(field) : scholar ? 0 : (int)reading[1];
		const double per_day = worker ? town->get_school_percent(person, field) : scholar ? (double)Array(school["percent_per_day"])[0]
																					 : 100.0 / ((double)Dictionary(Town::data()["growing"])["skill_days"] * ((int)reading[0] + 1));
		const int to = Math::round(from + per_day * (away ? person->school_days : stay));
		const int now = worker ? town->get_field_level(field) : (int)reading[0];
		ui::box(panel, Rect2(448, 158, 342, 114));
		ui::text(panel, worker ? String(Dictionary(fields[field])["name"]) : scholar ? String("All fields") : String("Knowledge"), Rect2(463, 171, 160, 19), 18);
		ui::text(panel, to >= 100 ? "reaches level " + itos(now + 1) : scholar ? "up to +" + itos(to) + "%" : itos(from) + "% to " + itos(to) + "%",
				Rect2(595, 171, 180, 19), 18, ui::GOOD, ui::BOLD, ui::RIGHT);
		ui::meter(panel, Rect2(463, 198, 312, 14), from, ui::METER, to);
		const Array notes = school["notes"];
		ui::paragraph(panel, away ? "At school. Back in " + itos(Math::ceil(person->school_days)) + " days." : worker ? String(notes[level < 2 ? 1 : 2]) : scholar ? String(notes[0]) : String("Knowledge level 2 makes a scholar, who raises every field."), Rect2(463, 222, 312, 44));

		const int places = town->count_school_places(), used = town->count_students();
		ui::text(panel, "Places at school", Rect2(448, 286, 200, 16), 16, ui::MUTED, ui::BODY);
		ui::text(panel, used > 0 ? itos(used) + " of " + itos(places) + " used" : itos(places) + " free", Rect2(640, 286, 150, 16), 16, ui::TEXT, ui::BOLD, ui::RIGHT);
		const Rect2 rect = Rect2(448, 318, 342, 50);
		if (away) {
			ui::button(panel, "Call back to work", rect, ui::BROWN, [this] {
				game->town->call_back(person);
				game->refresh();
			});
		} else if (person->task == "study") {
			ui::message(panel, "Studies there already", rect);
		} else if (used >= places) {
			ui::message(panel, places == 0 ? "Needs a school" : "The school is full", rect);
		} else {
			ui::button(panel, "Send to school", rect, ui::GOLDEN, [this, stay] {
				game->town->send_to_school(person, stay);
				game->refresh();
			}, 20);
		}
	}

private:
	/// Students come first, then those who work. The one we came for is always there.
	void find_people() {
		for (const std::unique_ptr<Person> &other : game->town->people) {
			people.push_back(other.get());
		}
		const auto get_order = [](const Person *who) { return who->school_days > 0 ? 0 : who->task == "study" ? 1 : who->task != "idle" ? 2 : 3; };
		std::stable_sort(people.begin(), people.end(), [&](const Person *a, const Person *b) { return get_order(a) < get_order(b); });
		if (!person) {
			person = people[0];
		}
		const size_t place = std::find(people.begin(), people.end(), person) - people.begin();
		if (place > 4) {
			people[4] = person;
		}
		people.resize(MIN(people.size(), (size_t)5));
	}

	static bool is_scholar(const Person *who) { return who->title == "Scholar" || who->title == "Administrator"; }

	/// The level that counts at school. It is at least 1 for someone from a field.
	static int get_level(const Person *who) { return MAX(Town::get_skill_level(who, get_task(who).get("skill", "")), 1); }

	Person *person;
	std::vector<Person *> people;
	int length = 1;
};

} // namespace

namespace godot {

Screen *make_person_screen(Person *person) {
	return new PersonScreen(person);
}
Screen *make_school_days_screen(Person *person) {
	return new SchoolDaysScreen(person);
}

} // namespace godot
