// What days bring: food, morale, learning and growing.
#include "town.h"

#include <algorithm>

using namespace godot;

namespace {

Dictionary get_rules(const char *name) {
	return Town::data()[name];
}

/// Adds percent to a [level, percent] pair. Returns true when the level rose.
bool raise(Array pair, double percent) {
	const double total = (double)pair[1] + percent;
	pair[1] = Math::fmod(total, 100.0);
	pair[0] = (int)pair[0] + (int)(total / 100);
	return total >= 100;
}

} // namespace

void Town::pass_time(double seconds) {
	const double days = seconds / (double)data()["day_seconds"];
	eat(days);
	for (size_t i = 0; i < people.size(); i++) {
		Person *person = people[i].get();
		if (person->stage == Person::WORKING) {
			work_steadily(person, seconds);
		}
		learn(person, days);
	}
	for (const std::unique_ptr<Source> &source : sources) {
		if (source->days_to_grow > 0) {
			source->days_to_grow -= days;
			if (source->days_to_grow <= 0) {
				source->days_to_grow = 0;
				source->amount = Dictionary(get_rules("nature")[source->kind])["amount"];
			}
			show_source(source.get());
		}
	}
	const Dictionary faith = get_rules("religion");
	religion = MAX(religion - (double)faith["lost_per_day"] * days, 0.0);
	tools = MAX(tools - MIN(tools, (double)count_people()) / (double)get_rules("tools")["last_days"] * days, 0.0);

	int levels = 0;
	const Array names = fields.keys();
	for (int i = 0; i < names.size(); i++) {
		levels += get_field_level(names[i]);
	}
	general_level = MAX((int)Math::round(levels / (double)MAX(names.size(), 1)), 1);
	if ((day_time += days) >= 1) {
		day_time -= 1;
		day++;
		begin_day();
	}
	update_morale();
}

int Town::get_ration() const {
	const Dictionary rules = get_rules("ration");
	const double normal = (double)rules["food_per_day"] * count_people();
	if ((int)stock["food"] < normal * (double)rules["food_low_days"]) {
		return MIN(ration, automatic_rations[2]); // food runs low
	}
	return ration;
}

double Town::get_food_per_day() const {
	return (double)get_rules("ration")["food_per_day"] * count_people() * get_ration() / 100.0;
}

int Town::get_extra_meal() const {
	return (int)get_rules("ration")["extra_meal"] * count_people();
}

void Town::give_extra_meal() {
	Dictionary cost;
	cost["food"] = get_extra_meal();
	pay(cost);
	extra_meal_given = true;
	const Dictionary rules = get_rules("morale");
	food_part = MIN(food_part + (double)rules["extra_meal"], (double)rules["good_food"] + (double)rules["extra_meal"]);
	update_morale();
}

void Town::eat(double days) {
	eaten += get_food_per_day() * days;
	const int whole = eaten;
	eaten -= whole;
	const int there = stock["food"];
	stock["food"] = MAX(there - whole, 0);
	if (there - whole < 0 || (there == 0 && hungry_days > 0)) {
		if (hungry_days == 0) {
			tell("There is no food left. People go hungry");
			changed = true;
		}
		hungry_days += days;
	} else if (there > 0) {
		hungry_days = 0;
	}
	// How long the ration has been too small or too big. It is forgotten twice as fast.
	const Dictionary rules = get_rules("ration");
	const int now = get_ration();
	const double most = 2.0 * (double)rules["too_long_days"];
	low_days = CLAMP(low_days + (now < (int)rules["low_under"] ? days : -2 * days), 0.0, most);
	generous_days = CLAMP(generous_days + (now > (int)rules["too_much_over"] ? days : -2 * days), 0.0, most);
}

int Town::get_skill_level(const Person *person, const String &skill) {
	return Array(person->skills.get(skill, Array::make(0, 0)))[0];
}

String Town::get_trained_skill(const Person *person) {
	const Dictionary weapons = get_rules("soldier_skills");
	if (person->task == "patrol" && weapons.has(person->title)) { // the one they are best at
		const Array list = weapons[person->title];
		String best = list[0];
		double most = -1;
		for (int i = 0; i < list.size(); i++) {
			const Array pair = person->skills.get(list[i], Array::make(0, 0));
			const double value = (int)pair[0] * 100 + (double)pair[1];
			if (value > most) {
				most = value;
				best = list[i];
			}
		}
		return best;
	}
	return Dictionary(get_rules("tasks")[person->task]).get("skill", "");
}

void Town::learn(Person *person, double days) {
	if (person->school_days > 0) {
		if (person->stage != Person::WORKING) {
			return; // still on the way
		}
		const String field = Dictionary(get_rules("tasks")[person->task])["field"];
		if (!field.is_empty()) {
			raise_field(field, get_school_percent(person, field) * days);
		} else if (person->title == "Scholar" || person->title == "Administrator") {
			const Array names = fields.keys();
			for (int i = 0; i < names.size(); i++) {
				raise_field(names[i], get_school_percent(person, names[i]) * days);
			}
		}
		if ((person->school_days -= days) <= 0) {
			person->school_days = 0;
			tell("Someone is back from school");
			changed = true;
			decide(person);
		}
	}
	const bool at_school = person->school_days > 0;
	if ((person->task == "idle" && !at_school) || person->stage == Person::WAITING || person->gathering || person->refusing) {
		return;
	}
	const bool reads = at_school && String(Dictionary(get_rules("tasks")[person->task])["field"]).is_empty();
	const String skill = at_school ? (reads ? "knowledge" : "") : get_trained_skill(person);
	if (skill.is_empty()) {
		return;
	}
	const Dictionary rules = get_rules("growing");
	double speed = 1;
	if (!at_school && (person->task == "patrol" || person->task == "hunt")) { // where they practise makes it faster
		const String ground = skill == "archery" ? "archery_range" : skill == "riding" ? "stable" : "barracks";
		for (const std::unique_ptr<Place> &place : places) {
			if (place->built && place->node->get_kind() == ground) {
				speed = MAX(speed, 1.25 * (double)Array(data()["level_speed"])[place->node->get_level() - 1]);
			}
		}
	}
	if (!person->skills.has(skill)) {
		person->skills[skill] = Array::make(0, 0);
	}
	const bool was_ready = is_ready_to_advance(person);
	const Array pair = person->skills[skill];
	if (raise(pair, 100 * speed * days / ((double)rules["skill_days"] * ((int)pair[0] + 1)))) {
		changed = true;
		if (!was_ready && is_ready_to_advance(person)) {
			tell("Someone can become a " + String(get_next_class(person)["name"]).to_lower());
		}
	}
	const Array grows = Dictionary(get_rules("skills")[skill])["grows"];
	for (int i = 0; i < 4; i++) {
		person->stat_progress[i] += (int)grows[i] * days * speed / (double)rules["stat_days"];
		if (person->stat_progress[i] >= 1) {
			person->stat_progress[i] -= 1;
			person->stats[i]++;
		}
	}
	if (at_school) {
		return;
	}
	if (person->task == "patrol") { // the military level rises without school, but slowly
		raise_field("military", get_school_percent(person, "military") * days);
	} else if (person->task == "study" && person->stage == Person::WORKING && (person->title == "Scholar" || person->title == "Administrator")) {
		const Array names = fields.keys();
		for (int i = 0; i < names.size(); i++) {
			raise_field(names[i], get_school_percent(person, names[i]) * days);
		}
	}
}

double Town::get_school_percent(const Person *person, const String &field) const {
	const Dictionary school = get_rules("school"), work = get_rules("tasks")[person->task];
	const Array by_level = school["percent_per_day"];
	double percent = by_level[0]; // for scholars, who raise every field
	if (String(work["field"]) == field) {
		const String skill = get_trained_skill(person);
		percent = by_level[get_skill_level(person, skill) < 2 ? 1 : 2];
	}
	if (field == "military") {
		percent /= (double)school["military_slower"];
	}
	return percent / get_field_level(field);
}

void Town::raise_field(const String &field, double percent) {
	if (raise(fields[field], percent)) {
		tell(String(Dictionary(get_rules("fields")[field])["name"]) + " is now level " + itos(get_field_level(field)));
		changed = true;
	}
}

void Town::send_to_school(Person *person, int days) {
	person->school_days = days;
	person->gathering = false;
	decide(person);
}

void Town::call_back(Person *person) {
	person->school_days = 0;
	decide(person);
}

Dictionary Town::get_next_class(const Person *person) {
	Dictionary best;
	double most = -1;
	const auto consider = [&](const Dictionary &next) {
		const Array pair = person->skills.get(next["skill"], Array::make(0, 0));
		const double value = (int)pair[0] * 100 + (double)pair[1];
		if (value > most) {
			most = value;
			best = next;
		}
	};
	if (person->title == "Citizen") {
		const Dictionary all = get_rules("next_class");
		const Array skills = person->skills.keys();
		for (int i = 0; i < skills.size(); i++) {
			if (all.has(skills[i])) {
				Dictionary next = Dictionary(all[skills[i]]).duplicate();
				next["skill"] = skills[i];
				consider(next);
			}
		}
	} else {
		const Array all = get_rules("later_class").get(person->title, Array());
		for (int i = 0; i < all.size(); i++) {
			consider(all[i]);
		}
	}
	return best;
}

String Town::find_class_lock(const Dictionary &next) const {
	return next.has("building") && !has_building(next["building"]) ? "Needs a " + String(Dictionary(get_rules("buildings")[next["building"]])["name"]).to_lower() : String();
}

bool Town::is_ready_to_advance(const Person *person) const {
	const Dictionary next = get_next_class(person);
	return !next.is_empty() && !person->gone && get_skill_level(person, next["skill"]) >= (int)next["level"] && find_class_lock(next).is_empty();
}

void Town::advance_class(Person *person) {
	if (is_ready_to_advance(person)) {
		person->title = get_next_class(person)["name"];
		update_morale();
	}
}

bool Town::is_in_revolt() const {
	return morale < (int)get_rules("morale")["revolt_under"];
}

int Town::get_morale_part(const String &part) const {
	const Dictionary rules = get_rules("morale");
	if (part == "food") {
		return Math::round(food_part);
	}
	if (part == "losses") {
		return Math::round(losses);
	}
	if (part == "religion") {
		return Math::round(religion * (double)rules["religion_share"]);
	}
	if (part == "administrator") {
		int levels = 0;
		for (const std::unique_ptr<Person> &person : people) {
			levels += person->title == "Administrator" ? get_skill_level(person.get(), "knowledge") : 0;
		}
		return MIN(levels * (int)rules["administrator_per_level"], (int)rules["administrator_most"]);
	}
	return Dictionary(start["morale_parts"]).get(part, 0);
}

void Town::update_morale() {
	int total = get_rules("morale")["start"];
	for (const char *part : { "food", "battles", "losses", "administrator", "religion" }) {
		total += get_morale_part(part);
	}
	morale = CLAMP(total, 0, 100);
}

void Town::begin_day() {
	const Dictionary rules = get_rules("morale");
	extra_meal_given = false;
	const double too_long = get_rules("ration")["too_long_days"];
	const bool bad = low_days > too_long;
	const double wanted = hungry_days > 0 ? rules["no_food"] : bad ? rules["bad_food"] : rules["good_food"];
	const double down = hungry_days > 0 ? rules["no_food_step"] : rules["bad_food_step"];
	const double held = 1 - religion / 200; // faith makes morale fall more slowly
	if (food_part > wanted) {
		food_part = MAX(food_part - down * held, wanted);
	} else {
		food_part = MIN(food_part + (double)rules["good_food_step"], wanted);
	}
	good_food_days = hungry_days > 0 || bad ? 0 : good_food_days + 1;
	losses = MIN(losses + (double)rules["forget_deaths"], 0.0);
	update_morale();

	const Dictionary hunger = get_rules("hunger");
	if (hungry_days > (double)hunger["deadly_after_days"] && random->randf() < (double)hunger["chance_of_death"] && !people.empty()) {
		// The weakest go first.
		Person *weakest = people[0].get();
		for (const std::unique_ptr<Person> &person : people) {
			weakest = person->stats[0] < weakest->stats[0] ? person.get() : weakest;
		}
		die(weakest, "Someone died of hunger");
	}
	const bool revolt = is_in_revolt();
	if (revolt) {
		tell("People revolt! Raise the morale", "revolt");
	}
	for (const std::unique_ptr<Person> &person : people) {
		const bool refuses = revolt && random->randf() < (double)rules["refuse_in_revolt"];
		if (refuses != person->refusing) {
			person->refusing = refuses;
			decide(person.get());
		}
	}
	changed = true;
}

void Town::die(Person *person, const String &how) {
	tell(how);
	person->gone = true;
	person->way.clear();
	person->source = nullptr;
	person->place = nullptr;
	hold(person, "food", 0);
	person->node->set_animation("death"); // and lies there until the town is opened again
	losses += (double)get_rules("morale")["death"] * (1 - religion / 200);
	const auto here = std::find_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other.get() == person; });
	dead.push_back(std::move(*here));
	people.erase(here);
	update_morale();
	changed = true;
}

void Town::tell(const String &text, const String &key) {
	if (!key.is_empty()) { // not the same thing every few seconds
		if (day - (int)told.get(key, -100) < 8) {
			return;
		}
		told[key] = day;
	}
	notices.push_back({ text, 6 });
	if (notices.size() > 3) {
		notices.erase(notices.begin());
	}
}
