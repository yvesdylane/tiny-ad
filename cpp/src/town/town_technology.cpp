// What the town knows: how its fields grow by work, school and first times, and what they open.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>
#include <functional>
#include <numeric>

using namespace godot;

namespace {

int get_most_level() {
	return Array(Rules::data()["level_points"]).size() + 1;
}

/// What someone has to do before the field goes on to this level. Empty when a full bar is enough.
Dictionary get_wall(int level) {
	return Rules::get("walls").get(itos(level), Dictionary());
}

} // namespace

/// Works out the general level again, and what is open now.
void Town::update_technology() {
	int points = 0;
	const Array names = fields.keys();
	for (int i = 0; i < names.size(); i++) {
		points += get_field_level(names[i]) - 1;
	}
	const Array needed = Rules::data()["general_points"];
	general_level = 1;
	while (general_level < needed.size() && points >= (int)needed[general_level]) {
		general_level++;
	}
	effects.clear();
	for (int i = 0; i < names.size(); i++) {
		const Array levels = Dictionary(Rules::get("fields").get(names[i], Dictionary())).get("opens", Array());
		for (int level = 2; level <= get_field_level(names[i]) && level - 2 < levels.size(); level++) {
			const Array things = levels[level - 2];
			for (int k = 0; k < things.size(); k++) {
				const Dictionary thing = things[k], does = thing.get("does", Dictionary());
				if (does.is_empty() || !find_missing_level(thing.get("needs", Dictionary())).is_empty()) {
					continue;
				}
				const Array what = does.keys();
				for (int j = 0; j < what.size(); j++) {
					effects[what[j]] = get_effect(what[j]) + (double)does[what[j]];
				}
			}
		}
	}
}

double Town::get_effect(const String &effect) const {
	return effects.get(effect, 0);
}

int Town::get_points_to_next_general() const {
	int points = 0;
	const Array names = fields.keys(), needed = Rules::data()["general_points"];
	for (int i = 0; i < names.size(); i++) {
		points += get_field_level(names[i]) - 1;
	}
	return general_level < needed.size() ? (int)needed[general_level] - points : 0;
}

String Town::find_missing_level(const Dictionary &needs) const {
	const Array names = needs.keys();
	PackedStringArray missing;
	for (int i = 0; i < names.size(); i++) {
		const String name = names[i];
		if (Rules::get("buildings").has(name)) {
			if (!has_building(name, needs[name])) {
				missing.push_back(vformat("a %s of level %d", String(Rules::get_building(name)["name"]).to_lower(), needs[name]));
			}
			continue;
		}
		const bool general = name == "general";
		if ((general ? general_level : get_field_level(name)) < (int)needs[name]) {
			missing.push_back(vformat("%s technology %d", general ? String("general") : String(Dictionary(Rules::get("fields")[name])["name"]).to_lower(), needs[name]));
		}
	}
	return missing.is_empty() ? String() : "Needs " + String(" and ").join(missing);
}

int Town::get_field_points(const String &field) const {
	const Array points = Rules::data()["level_points"];
	const int level = get_field_level(field);
	return level <= points.size() ? (int)points[level - 1] : 0;
}

void Town::raise_field(const String &field, double points) {
	const int needed = get_field_points(field);
	if (!fields.has(field) || needed == 0) {
		return;
	}
	Array state = fields[field];
	const bool was_full = (double)state[1] >= 100;
	state[1] = (double)state[1] + 100 * points / needed;
	pass_levels(field);
	if (!was_full && (double)state[1] >= 100) {
		tell_of_wall(field);
	}
}

/// The first time brings many points, the second a share of them, and later ones hardly any.
void Town::raise_field_by_making(const String &field, const String &what, int level) {
	const Dictionary rules = Rules::get("first_times");
	const Array by_level = rules[field];
	const String key = vformat("%s %s %d", field, what, level);
	const int before = made.get(key, 0);
	const double first = by_level[CLAMP(level, 1, (int)by_level.size()) - 1], again = Dictionary(rules["again_points"])[field];
	made[key] = before + 1;
	raise_field(field, before == 0 ? first : before == 1 ? MAX(first * (double)rules["second"], again) : again);
}

/// Goes on to the next level when the bar is full and nothing stands in the way. The points above it are kept.
void Town::pass_levels(const String &field) {
	Array state = fields[field];
	bool rose = false;
	while (get_field_points(field) > 0 && (double)state[1] >= 100 && get_study_left(field) <= 0) {
		const double more = ((double)state[1] - 100) / 100 * get_field_points(field);
		state[0] = (int)state[0] + 1;
		state[1] = 0.0;
		studied.erase(field);
		rose = true;
		if (get_field_points(field) > 0) {
			state[1] = 100 * more / get_field_points(field);
		}
	}
	if (rose) {
		const int general = general_level;
		update_technology();
		tell(String(Dictionary(Rules::get("fields")[field])["name"]) + " is now level " + itos(get_field_level(field)));
		if (general_level > general) {
			tell("The general level is now " + itos(general_level));
		}
		changed = true;
	}
}

void Town::tell_of_wall(const String &field) {
	if (is_studied(field) || find_student(field)) {
		return;
	}
	const Dictionary wall = get_wall(get_field_level(field) + 1), rules = Rules::get("fields")[field];
	if (!wall.is_empty() && get_study_left(field) > 0) {
		tell(vformat("%s is ready for level %d, but %s of skill %d must study at school", rules["name"], get_field_level(field) + 1, rules["who"], wall["skill"]), "wall " + field);
	}
}

int Town::get_wall_skill(const String &field) const {
	return get_field_points(field) > 0 ? (int)get_wall(get_field_level(field) + 1).get("skill", 0) : 0;
}

double Town::get_study_left(const String &field) const {
	return get_wall_skill(field) > 0 ? MAX((double)get_wall(get_field_level(field) + 1)["days"] - (double)studied.get(field, 0), 0.0) : 0.0;
}

bool Town::can_open_level(const Person *person, const String &field) const {
	const int skill = get_wall_skill(field);
	const Dictionary rules = Rules::get("fields").get(field, Dictionary());
	if (skill == 0 || !Array(rules["classes"]).has(person->title)) {
		return false;
	}
	const Array skills = rules["skills"];
	for (int i = 0; i < skills.size(); i++) {
		if (person->get_skill_level(skills[i]) >= skill) {
			return true;
		}
	}
	return false;
}

/// How many times faster a school of this level teaches.
double Town::get_school_speed(const Person *person) const {
	const Array speeds = Rules::get("school")["speed"];
	int level = 1;
	for (const std::unique_ptr<Place> &place : places) { // the one where they are, or the best
		if (place->built && place->node->get_kind() == "school") {
			if (person->place == place.get()) {
				return speeds[CLAMP(place->node->get_level(), 1, (int)speeds.size()) - 1];
			}
			level = MAX(level, place->node->get_level());
		}
	}
	return speeds[CLAMP(level, 1, (int)speeds.size()) - 1];
}

double Town::get_school_points(const Person *person, const String &field) const {
	const Dictionary rules = Rules::get("field_work"), work = Rules::get_task(person->task);
	double points = 0;
	if (String(work["field"]) == field) {
		points = Dictionary(Rules::get("fields")[field])["school"];
		points *= person->get_skill_level(work.get("skill", "")) >= (int)rules["skilled_from"] ? (double)rules["skilled"] : 1.0;
	} else { // scholars raise every field
		points = (double)rules["scholar"] * (field == "military" ? (double)rules["scholar_military"] : 1.0) * (1 + person->get_bonus("technology")) * (has_building("library") ? (double)Rules::get_building("library")["scholars"] : 1.0);
	}
	return points * get_school_speed(person);
}

/// A day at school, for the field of a student or for all fields of a scholar.
void Town::study(Person *person, double days) {
	const String field = Rules::get_task(person->task)["field"];
	if (field.is_empty()) {
		const Array names = fields.keys();
		for (int i = 0; i < names.size() && person->is_scholar(); i++) {
			raise_field(names[i], get_school_points(person, names[i]) * days);
		}
		return;
	}
	raise_field(field, get_school_points(person, field) * days);
	if (!can_open_level(person, field)) {
		return;
	}
	for (const std::unique_ptr<Person> &other : people) { // two of them are not faster than one
		if (other.get() == person) {
			break;
		}
		if (other->school_days > 0 && other->stage == Person::WORKING && String(Rules::get_task(other->task)["field"]) == field && can_open_level(other.get(), field)) {
			return;
		}
	}
	studied[field] = (double)studied.get(field, 0) + days * get_school_speed(person);
	if (get_study_left(field) <= 0) {
		pass_levels(field);
	}
}

/// Whoever is at their task raises its field, but only the best of them count. A real fight teaches the military much faster.
void Town::raise_fields_by_work(double days) {
	const Dictionary rules = Rules::get("field_work"), all = Rules::get("fields");
	const Array names = fields.keys();
	for (int i = 0; i < names.size(); i++) {
		std::vector<double> shares;
		for (const std::unique_ptr<Person> &person : people) {
			const bool fights = person->enemy && !stalks(person.get());
			const bool away = person->school_days > 0 || person->gathering || person->refusing || person->stage == Person::WAITING || person->stage == Person::RESTING;
			const Dictionary work = Rules::get_task(person->task);
			const String field = fights ? String("military") : String(work["field"]);
			if ((away && !fights) || field != String(names[i]) || has_nothing_to_do(person.get())) {
				continue;
			}
			const String skill = fights ? person->get_weapon()["skill"] : work.get("skill", "");
			const double share = person->get_skill_level(skill) >= (int)rules["skilled_from"] ? (double)rules["skilled"] : 1.0;
			shares.push_back(share * (fights ? (double)Rules::get("fighting")["military_faster"] : 1.0));
		}
		std::sort(shares.begin(), shares.end(), std::greater<double>());
		shares.resize(MIN(shares.size(), (size_t)(int)rules["most_workers"]));
		const double sum = std::accumulate(shares.begin(), shares.end(), 0.0);
		if (sum > 0) {
			raise_field(names[i], sum * (double)Dictionary(all[names[i]])["work"] * days);
		}
	}
}
