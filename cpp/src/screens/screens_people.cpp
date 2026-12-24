#include "game/game.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

Dictionary get_task(const Person *person) {
	return Rules::get_task(person->task);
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
		const Dictionary data = Rules::data(), work = get_task(person);
		ui::framed(panel, game->town->get_portrait(person), Rect2(52, 186, 72, 72));
		int title_size = 18;
		while (title_size > 12 && ui::width_of(person->title, title_size, ui::HEAD) > 94) {
			title_size--;
		}
		ui::text(panel, person->title, Rect2(136, 185, 94, 20), title_size, ui::TITLE, ui::HEAD);
		keep(ui::text(panel, get_state(), Rect2(136, 211, 94, 15), 15, ui::MUTED, ui::BODY), [this] { return get_state(); });
		ui::text(panel, person->school_days > 0 ? String("At school") : String(work["name"]), Rect2(136, 229, 90, 17), 17);
		ui::text(panel, "Level " + itos(person->level), Rect2(136, 250, 60, 15), 15, ui::TITLE);
		keep(ui::live_meter(panel, Rect2(192, 253, 32, 9), [this] { return (float)person->get_level_percent(); }));
		ui::button(panel, "Change task", Rect2(52, 276, 170, 44), ui::BROWN, [this] { game->open(make_task_screen({ person })); }, 17);
		ui::button(panel, "School", Rect2(52, 326, 82, 44), ui::BROWN, [this] { game->open(make_school_days_screen(person)); }, 17);
		Button *items = ui::button(panel, "", Rect2(140, 326, 82, 44), ui::BROWN, [this] { game->open(make_items_screen(person)); });
		if (person->held.is_empty()) {
			ui::text(items, "Items", Rect2(0, 0, 82, 44), 17, ui::TEXT, ui::BOLD, ui::CENTER);
		} else {
			ui::framed(items, ui::item_picture(person->held.kind, person->held.level), Rect2(9, 6, 32, 32));
			ui::text(items, itos(person->held.level), Rect2(43, 0, 34, 44), 18, ui::TITLE, ui::HEAVY, ui::CENTER);
		}

		ui::divider(panel, 234, 186, 184);
		const Array stats = data["stats"];
		const String trained = work.get("skill", ""), activity = work.get("activity", "");
		const Dictionary all_skills = data["skills"], doing = Rules::get("activities").get(activity, Dictionary());
		bool growing = false;
		for (int i = 0; i < 4; i++) {
			const Array stat = stats[i];
			const float y = 186 + i * 41.7;
			ui::framed(panel, ui::icon(stat[0]), Rect2(248, y, 34, 34));
			ui::text(panel, stat[1], Rect2(291, y + 8, 80, 16), 16);
			const auto get_points = [this, i] { return itos(person->stats[i]); };
			keep(ui::text(panel, get_points(), Rect2(369, y + 7, 30, 19), 19, ui::TITLE, ui::HEAVY, ui::RIGHT), get_points);
			if (person->get_stat_speed(i, activity) < 0) {
				triangle(panel, Vector2(371, y + 13), ui::BAD);
				growing = true;
			} else if (person->get_stat_speed(i, activity) > 0) {
				const String size = Array(doing["grows"])[i];
				for (int k = size == "major" ? 3 : size == "medium" ? 2 : 1; k > 0; k--) {
					triangle(panel, Vector2(379 - k * 8, y + 13), size == "tiny" ? Color(ui::GOOD, 0.45) : ui::GOOD);
				}
				growing = true;
			}
		}
		if (growing) {
			triangle(panel, Vector2(248, 356), ui::GOOD);
			ui::text(panel, "may grow with this work", Rect2(262, 353, 140, 15), 14, ui::MUTED, ui::BODY);
		} else if (person->is_at_highest_level()) {
			ui::text(panel, "Level 10: stats are final", Rect2(248, 353, 156, 15), 15, ui::MUTED, ui::BODY);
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
		for (size_t i = 0; i < skills.size() && i < 2; i++) {
			const Dictionary about = all_skills[skills[i]];
			const Array skill = person->skills[skills[i]];
			const float y = 186 + i * 50;
			ui::framed(panel, ui::icon(about["icon"]), Rect2(420, y, 36, 36));
			const String level = "Level " + itos(skill[0]);
			const int size = ui::width_of(String(about["name"]) + "  " + level, 16) > 112 ? 14 : 16;
			ui::text(panel, about["name"], Rect2(466, y + 3, 70, 16), size);
			ui::text(panel, level, Rect2(518, y + 3, 60, 16), size, ui::TITLE, ui::BOLD, ui::RIGHT);
			keep(ui::live_meter(panel, Rect2(466, y + 24, 112, 10), [this, name = skills[i]] { return (float)person->get_skill_percent(name); }));
		}
		ui::button(panel, "Class and skills", Rect2(420, 288, 158, 40), ui::BROWN, [this] { game->open(make_class_screen(person)); }, 17);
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
	/// Points up for a stat that grows, down in red for one that falls.
	static void triangle(Control *parent, Vector2 position, const Color &color) {
		ui::drawing(parent, Rect2(position, Vector2(7, 9)), [color](Control *c) {
			const bool falls = color == ui::BAD;
			c->draw_colored_polygon({ Vector2(0, falls ? 0 : 9), Vector2(3.5, falls ? 9 : 0), Vector2(7, falls ? 0 : 9) }, color);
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

	/// A class this person can become, the nearest first. The arrow shows the others.
	void show_next(Control *panel) {
		const std::vector<PersonClass> all = person->get_next_classes();
		if (all.empty()) {
			ui::paragraph(panel, person->title == "Citizen" ? "Work leads to a class. Give this citizen a task." : person->get_class().get_tier() > 1 ? "This is the highest class." : "There is no class after this one yet.", Rect2(604, 186, 188, 60), 15);
			return;
		}
		const PersonClass next = all[option % all.size()];
		const String missing = game->town->find_missing_for(person, next);
		ui::framed(panel, ui::icon(next.get_icon()), Rect2(604, 186, 56, 56));
		// A long single word can't go on to a second line, so it gets smaller.
		const bool too_wide = ui::width_of(next.name, 17, ui::HEAD) > 124, two_lines = too_wide && next.name.contains(" ");
		ui::paragraph(panel, next.name, Rect2(670, 185, 126, 40), too_wide && !two_lines ? 14 : 17, ui::TITLE, ui::HEAD);
		ui::paragraph(panel, missing.is_empty() ? "Ready" : "Next class", Rect2(670, two_lines ? 230 : 210, 124, 20), 15);
		if (all.size() > 1) {
			ui::button(panel, vformat("Other class, %d of %d", option % all.size() + 1, all.size()), Rect2(604, 256, 188, 36), ui::BROWN, [this] {
				option++;
				game->refresh();
			}, 15);
		}
		if (missing.is_empty()) {
			ui::button(panel, "Advance", Rect2(604, 320, 188, 50), ui::GOLDEN, [this, next] {
				game->town->advance_class(person, next);
				option = 0;
				game->refresh();
			}, 20, "advance");
		} else {
			show_lock(panel, "Needs " + missing);
		}
	}

	static void show_lock(Control *panel, const String &note) {
		ui::image(panel, ui::icon("lock"), Rect2(604, 326, 32, 32));
		const bool one_line = ui::width_of(note, 16, ui::BODY) < 148;
		ui::paragraph(panel, note, Rect2(644, one_line ? 333 : note.length() > 34 ? 304 : 324, 150, 70), 16, ui::TEXT);
	}

	Person *person;
	int option = 0; // of the classes they can become
};

// What someone knows, what their class is good at, and what it can teach them.
class ClassScreen : public Screen {
public:
	explicit ClassScreen(Person *person) :
			person(person) {}

	bool is_town_running() const override { return false; }

	void build() override {
		Control *panel = full_panel("Class and skills");
		const PersonClass mine = person->get_class();
		const Dictionary all_skills = Rules::get("skills"), growing = Rules::get("growing");

		ui::framed(panel, game->town->get_portrait(person), Rect2(54, 72, 72, 72));
		ui::paragraph(panel, person->title, Rect2(138, 70, 130, 44), ui::width_of(person->title, 18, ui::HEAD) > 128 && !person->title.contains(" ") ? 15 : 18, ui::TITLE, ui::HEAD);
		static const char *TIERS[] = { "No class yet", "First class", "Advanced class" };
		ui::text(panel, String(TIERS[mine.get_tier()]) + (mine.is_soldier() ? ", soldier" : ""), Rect2(138, ui::width_of(person->title, 18, ui::HEAD) > 128 ? 118 : 96, 140, 16), 15, ui::MUTED, ui::BODY);
		ui::text(panel, "Level " + itos(person->level), Rect2(54, 158, 80, 18), 18, ui::TITLE);
		ui::meter(panel, Rect2(134, 162, 128, 12), person->get_level_percent());
		const int extra = growing["extra_points"];
		ui::paragraph(panel, person->is_at_highest_level() ? vformat("The stats are final. Training placed %d of %d extra points.", person->extra_points, extra)
														   : String("Work gives experience, more when it suits the class. At level 10 the stats are final."),
				Rect2(54, 184, 212, 60), 15);
		ui::paragraph(panel, get_suited(mine), Rect2(54, 250, 212, 120), 15, ui::TEXT);

		ui::divider(panel, 282, 72, 296);
		ui::text(panel, "What they can do", Rect2(298, 72, 200, 18), 16, ui::TITLE, ui::HEAD);
		const Array names = person->skills.keys();
		if (names.is_empty()) {
			ui::paragraph(panel, "Nothing yet. People learn by doing a task.", Rect2(298, 102, 190, 50), 15);
		}
		const float step = MIN(46.0f, 268.0f / MAX(names.size(), 1));
		for (int i = 0; i < names.size(); i++) {
			const String name = names[i];
			const Dictionary about = all_skills[name];
			const float y = 102 + i * step, size = MIN(step - 6, 34.0f);
			ui::framed(panel, ui::icon(about["icon"]), Rect2(298, y, size, size));
			ui::text(panel, about["name"], Rect2(342, y, 90, 15), 15);
			ui::text(panel, itos(person->get_skill_level(name)), Rect2(440, y, 48, 15), 15, ui::TITLE, ui::HEAVY, ui::RIGHT);
			ui::meter(panel, Rect2(342, y + size - 9, 146, 8), person->get_skill_level(name) >= (int)growing["most_skill_level"] ? 100 : person->get_skill_percent(name));
		}

		ui::divider(panel, 504, 72, 296);
		show_lessons(panel, mine);
	}

private:
	/// Such as "Best at bow training. Worst at shield training, which costs speed."
	static String get_suited(const PersonClass &mine) {
		if (mine.get_tier() == 0) {
			return "A citizen learns everything equally well. Work leads to a class.";
		}
		const Dictionary activities = Rules::get("activities");
		const Array names = activities.keys();
		PackedStringArray best, worst;
		String own, opposite;
		for (int i = 0; i < names.size(); i++) {
			const PersonClass::Fit fit = mine.get_fit(names[i]);
			const String name = String(Dictionary(activities[names[i]])["name"]).to_lower();
			if (fit == PersonClass::OWN) {
				best.push_back(name);
				own = names[i];
			} else if (fit == PersonClass::OPPOSITE) {
				worst.push_back(name);
				opposite = names[i];
			}
		}
		String text = "Grows " + itos(Math::round(mine.get_gain(own) * 100 - 100)) + "% faster from " + String(" and ").join(best) + ".";
		if (!worst.is_empty()) {
			const Array stat = Array(Rules::data()["stats"])[mine.get_lowered_stat()];
			text += " " + String(" and ").join(worst).left(1).to_upper() + String(" and ").join(worst).substr(1) + " gives " + itos(Math::round(mine.get_gain(opposite) * 100)) + "% and costs " + String(stat[1]).to_lower() + ".";
		}
		return text;
	}

	void show_lessons(Control *panel, const PersonClass &mine) {
		ui::text(panel, "Skills of the class", Rect2(520, 72, 220, 18), 16, ui::TITLE, ui::HEAD);
		const Array lessons = mine.get_lessons(), levels = mine.get_lesson_levels();
		if (lessons.is_empty()) {
			ui::paragraph(panel, "Each class has its own skills. People learn them by chance, and what they did before makes some likelier.", Rect2(520, 102, 270, 80), 15);
			return;
		}
		const String main = String(Dictionary(Rules::get("skills")[mine.get_main_skill()])["about"]);
		ui::paragraph(panel, vformat("One at %s level %d and one at level %d, by chance.", main, levels[0], levels[1]), Rect2(520, 94, 270, 36), 14);
		const std::vector<double> chances = person->get_lesson_chances();
		const bool more = person->learnt.values().count(mine.name) < levels.size();
		const float step = MIN(52.0f, 210.0f / lessons.size());
		for (int i = 0; i < lessons.size(); i++) {
			const Dictionary lesson = lessons[i];
			const float y = 134 + i * step;
			const bool known = person->learnt.has(lesson["name"]);
			ui::box(panel, Rect2(520, y, 270, step - 4), known);
			ui::text(panel, lesson["name"], Rect2(530, y + 2, 150, 15), 15, known ? ui::TITLE : more ? ui::TEXT : ui::MUTED);
			if (known || more) {
				ui::text(panel, known ? String("Knows it") : itos(Math::round(chances[i] * 100)) + "% likely", Rect2(690, y + 2, 92, 14), 14, known ? ui::GOOD : ui::MUTED, ui::BODY, ui::RIGHT);
			}
			ui::text(panel, lesson["effect"], Rect2(530, y + 17, 254, 13), 13, ui::MUTED, ui::BODY);
		}
		Array shown;
		for (int i = 0; i < lessons.size(); i++) {
			shown.push_back(Dictionary(lessons[i])["name"]);
		}
		PackedStringArray before; // from the class they had, unless it is in the list above
		const Array known = person->learnt.keys();
		for (int i = 0; i < known.size(); i++) {
			if (person->learnt[known[i]] != Variant(mine.name) && !shown.has(known[i])) {
				before.push_back(known[i]);
			}
		}
		if (!before.is_empty()) {
			ui::text(panel, "Also knows: " + String(", ").join(before), Rect2(520, 351, 270, 15), 15);
		}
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
		const Dictionary school = Rules::data()["school"], fields = Rules::get("fields");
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
			ui::text(panel, other->school_days > 0 ? String("At school") : field.is_empty() ? String(other->is_scholar() ? "Raises all fields" : "Learns to read") : "Raises " + String(Dictionary(fields[field])["name"]).to_lower(),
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
		const bool worker = !field.is_empty(), scholar = !worker && person->is_scholar();
		const Array reading = person->skills.get("knowledge", Array::make(0, 0));
		const int from = worker ? town->get_field_percent(field) : scholar ? 0 : (int)reading[1];
		const double per_day = worker ? town->get_school_percent(person, field) : scholar ? (double)Array(school["percent_per_day"])[0] : person->get_skill_speed("knowledge", "study");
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

	/// The level that counts at school. It is at least 1 for someone from a field.
	static int get_level(const Person *who) { return MAX(who->get_skill_level(get_task(who).get("skill", "")), 1); }

	Person *person;
	std::vector<Person *> people;
	int length = 1;
};

} // namespace

namespace godot {

Screen *make_person_screen(Person *person) {
	return new PersonScreen(person);
}
Screen *make_class_screen(Person *person) {
	return new ClassScreen(person);
}
Screen *make_school_days_screen(Person *person) {
	return new SchoolDaysScreen(person);
}

} // namespace godot
