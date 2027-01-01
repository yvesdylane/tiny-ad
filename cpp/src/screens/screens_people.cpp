#include "game/game.h"
#include "rules/rules.h"
#include "town/orders.h"

#include <algorithm>

using namespace godot;

namespace {

Dictionary get_task(const Person *person) {
	return Rules::get_task(person->task);
}

// What someone knows, what their class is good at, and what it can teach them.
class ClassScreen : public Dialog {
public:
	explicit ClassScreen(Person *person) :
			person(person) {}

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
class SchoolDaysScreen : public Dialog {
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
		const double per_day = worker ? 100 * town->get_school_points(person, field) / MAX(town->get_field_points(field), 1) : scholar ? 100 * town->get_school_points(person, "farming") / MAX(town->get_field_points("farming"), 1) : person->get_skill_speed("knowledge", "study");
		const int to = Math::round(from + per_day * (away ? person->school_days : stay));
		const int now = worker ? town->get_field_level(field) : (int)reading[0];
		const bool opens = worker && town->can_open_level(person, field), stuck = worker && !opens && town->get_wall_skill(field) > 0;
		const int study_left = worker ? (int)Math::ceil(town->get_study_left(field) / town->get_school_speed(person)) : 0;
		ui::box(panel, Rect2(448, 158, 342, 114));
		ui::text(panel, worker ? String(Dictionary(fields[field])["name"]) : scholar ? String("All fields") : String("Knowledge"), Rect2(463, 171, 160, 19), 18);
		ui::text(panel, to >= 100 && stuck ? String("full, but waits") : to >= 100 ? "reaches level " + itos(now + 1) : scholar ? "up to +" + itos(to) + "%" : itos(from) + "% to " + itos(to) + "%",
				Rect2(595, 171, 180, 19), 18, ui::GOOD, ui::BOLD, ui::RIGHT);
		ui::meter(panel, Rect2(463, 198, 312, 14), from, ui::METER, to);
		const Array notes = school["notes"];
		ui::paragraph(panel, away ? "At school. Back in " + itos(Math::ceil(person->school_days)) + " days." + (opens ? vformat(" Level %d needs %d more days of study.", now + 1, study_left) : String()) : opens ? vformat("Skilled enough to open level %d. It takes %d more days of study, and a full bar.", now + 1, study_left) : stuck ? vformat("Raises the field, but level %d also needs %s of skill %d to study.", now + 1, Dictionary(fields[field])["who"], town->get_wall_skill(field)) : worker ? String(notes[level < 2 ? 1 : 2]) : scholar ? String(notes[0]) : String("Knowledge level 2 makes a scholar, who raises every field."), Rect2(463, 222, 312, 44));

		const int places = town->count_school_places(), used = town->count_students();
		ui::text(panel, "Places at school", Rect2(448, 286, 200, 16), 16, ui::MUTED, ui::BODY);
		ui::text(panel, used > 0 ? itos(used) + " of " + itos(places) + " used" : itos(places) + " free", Rect2(640, 286, 150, 16), 16, ui::TEXT, ui::BOLD, ui::RIGHT);
		const Rect2 rect = Rect2(448, 318, 342, 50);
		if (away) {
			ui::button(panel, "Call back to work", rect, ui::BROWN, [this] {
				orders::give(game->town, "call_back", person);
				game->refresh();
			});
		} else if (person->task == "study") {
			ui::message(panel, "Studies there already", rect);
		} else if (used >= places) {
			ui::message(panel, places == 0 ? "Needs a school" : "The school is full", rect);
		} else {
			ui::button(panel, "Send to school", rect, ui::GOLDEN, [this, stay] {
				orders::give(game->town, "send_to_school", person, stay);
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

Screen *make_class_screen(Person *person) {
	return new ClassScreen(person);
}
Screen *make_school_days_screen(Person *person) {
	return new SchoolDaysScreen(person);
}

} // namespace godot
