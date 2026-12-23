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
		top_bar();
		Control *panel = bottom_panel(212);
		const Dictionary data = Town::data(), work = get_task(person);
		ui::framed(panel, game->town->get_portrait(person), Rect2(52, 186, 72, 72));
		int title_size = 18;
		while (title_size > 12 && ui::width_of(person->title, title_size, ui::HEAD) > 94) {
			title_size--;
		}
		ui::text(panel, person->title, Rect2(136, 185, 94, 20), title_size, ui::TITLE, ui::HEAD);
		ui::text(panel, "Task", Rect2(136, 211, 90, 15), 15, ui::MUTED, ui::BODY);
		ui::text(panel, person->school_days > 0 ? String("At school") : String(work["name"]), Rect2(136, 229, 90, 17), 17);
		ui::button(panel, "Change task", Rect2(52, 276, 170, 44), ui::BROWN, [this] { game->open(make_idle_screen(person)); }, 17);
		ui::button(panel, "Send to school", Rect2(52, 326, 170, 44), ui::BROWN, [this] { game->open(make_school_days_screen(person)); }, 17);

		ui::divider(panel, 234, 186, 184);
		const Array stats = data["stats"], grows = work["grows"];
		bool growing = false;
		for (int i = 0; i < 4; i++) {
			const Array stat = stats[i];
			const float y = 186 + i * 41.7;
			ui::framed(panel, ui::icon(stat[0]), Rect2(248, y, 34, 34));
			ui::text(panel, stat[1], Rect2(291, y + 8, 80, 16), 16);
			ui::text(panel, itos(person->stats[i]), Rect2(369, y + 7, 30, 19), 19, ui::TITLE, ui::HEAVY, ui::RIGHT);
			const int triangles = grows[i];
			growing = growing || triangles > 0;
			for (int k = 0; k < triangles; k++) {
				triangle(panel, Vector2(367 - k * 12, y + 14));
			}
		}
		if (growing) {
			triangle(panel, Vector2(248, 356));
			ui::text(panel, "grows with " + String(work.get("grows_with", "this work")), Rect2(262, 353, 140, 15), 15, ui::MUTED, ui::BODY);
		}

		ui::divider(panel, 406, 186, 184);
		const Dictionary skill_names = data["skills"];
		const Array skills = person->skills.keys();
		String best;
		for (int i = 0; i < skills.size() && i < 3; i++) {
			const Array names = skill_names[skills[i]], skill = person->skills[skills[i]];
			const float y = 186 + i * 50;
			ui::framed(panel, ui::icon(names[0]), Rect2(420, y, 36, 36));
			ui::text(panel, names[1], Rect2(466, y + 3, 60, 16), 16);
			ui::text(panel, "Level " + String(skill[0]), Rect2(518, y + 3, 60, 16), 16, ui::TITLE, ui::BOLD, ui::RIGHT);
			ui::meter(panel, Rect2(466, y + 24, 112, 10), skill[1]);
			if (best.is_empty() || (int)skill[0] > (int)Array(person->skills[best])[0]) {
				best = skills[i];
			}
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
		show_next(panel, best);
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

	/// The class this person can become. The path follows the best skill.
	void show_next(Control *panel, const String &best) {
		const Dictionary data = Town::data(), later = data["later_class"];
		if (person->title == "Citizen" && !best.is_empty()) {
			const Dictionary next = Dictionary(data["next_class"])[best];
			const String skill = Array(Dictionary(data["skills"])[best])[2];
			const int level = Array(person->skills[best])[0];
			const bool ready = level >= (int)next["level"];
			show_class(panel, next, ready ? "Ready: " + skill + " is at level " + itos(level) : String("Next class"));
			if (ready) {
				ui::button(panel, "Advance", Rect2(604, 320, 188, 50), ui::GOLDEN, [this, next] {
					person->title = next["name"];
					game->refresh();
				}, 20, "advance");
			} else {
				show_lock(panel, "Needs " + skill + " level " + String(next["level"]));
			}
		} else if (later.has(person->title)) {
			const Dictionary next = later[person->title];
			show_class(panel, next, "Next class");
			show_lock(panel, next["needs"]);
		} else {
			ui::paragraph(panel, "The next classes are not decided yet.", Rect2(604, 186, 188, 60), 15);
		}
	}

	static void show_class(Control *panel, const Dictionary &next, const String &note) {
		ui::framed(panel, ui::picture(next.has("building") ? next["building"] : next["icon"]), Rect2(604, 186, 56, 56));
		ui::paragraph(panel, next["name"], Rect2(670, 185, 126, 40), 17, ui::TITLE, ui::HEAD);
		const bool two_lines = ui::width_of(next["name"], 17, ui::HEAD) > 124;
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
			if (other->task != "idle") {
				ui::text(panel, ", level " + itos(level), Rect2(119 + ui::width_of(name, 17), y + 19, 100, 17), 17, ui::TITLE);
			}
			const String field = work["field"];
			ui::text(panel, other->school_days > 0 ? String("At school") : "Raises " + (level == 0 ? String("all fields") : String(Dictionary(fields[field])["name"]).to_lower()),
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
		const int level = get_level(person), stay = days[length];
		const String field = get_task(person)["field"];
		const int from = level == 0 ? (int)school["all_fields_percent"] : town->get_field_percent(field);
		const int to = Math::round(from + (float)Array(school["percent_per_day"])[MIN(level, 2)] * stay);
		ui::box(panel, Rect2(448, 158, 342, 114));
		ui::text(panel, level == 0 ? String("All fields") : String(Dictionary(fields[field])["name"]), Rect2(463, 171, 160, 19), 18);
		ui::text(panel, to >= 100 ? "reaches level " + itos(town->get_field_level(field) + 1) : itos(from) + "% to " + itos(to) + "%",
				Rect2(595, 171, 180, 19), 18, ui::GOOD, ui::BOLD, ui::RIGHT);
		ui::meter(panel, Rect2(463, 198, 312, 14), from, ui::METER, to);
		ui::paragraph(panel, away ? "At school. Back in " + itos(person->school_days) + " days." : String(Array(school["notes"])[MIN(level, 2)]), Rect2(463, 222, 312, 44));

		const int places = town->count_school_places(), used = town->count_students();
		ui::text(panel, "Places at school", Rect2(448, 286, 200, 16), 16, ui::MUTED, ui::BODY);
		ui::text(panel, used > 0 ? itos(used) + " of " + itos(places) + " used" : itos(places) + " free", Rect2(640, 286, 150, 16), 16, ui::TEXT, ui::BOLD, ui::RIGHT);
		const Rect2 rect = Rect2(448, 318, 342, 50);
		if (away) {
			ui::button(panel, "Call back to work", rect, ui::BROWN, [this] {
				person->school_days = 0;
				game->town->set_task(person, person->task);
				game->refresh();
			});
		} else if (used >= places) {
			ui::message(panel, places == 0 ? "Needs a school" : "The school is full", rect);
		} else {
			ui::button(panel, "Send to school", rect, ui::GOLDEN, [this, stay] {
				const String before = person->task;
				game->town->set_task(person, "study"); // walks there
				person->task = before;
				person->school_days = stay;
				game->refresh();
			}, 20);
		}
	}

private:
	/// Those who work come first. The one we came for is always there.
	void find_people() {
		for (const bool idle : { false, true }) {
			for (const std::unique_ptr<Person> &other : game->town->people) {
				if ((other->task == "idle") == idle && people.size() < 5) {
					people.insert(people.begin() + (idle ? people.size() : 0), other.get());
				}
			}
		}
		if (!person) {
			person = people[0];
		} else if (std::find(people.begin(), people.end(), person) == people.end()) {
			people[0] = person;
		}
	}

	static int get_level(const Person *who) {
		const Dictionary work = get_task(who);
		if (String(work["field"]).is_empty()) {
			return 0; // raises every field, slowly
		}
		return MAX((int)Array(who->skills.get(work["skill"], Array::make(1, 0)))[0], 1);
	}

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
