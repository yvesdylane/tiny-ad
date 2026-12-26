// What days bring: food, morale, learning and growing.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

/// Adds percent to a [level, percent] pair. Returns true when the level rose.
bool raise(Array pair, double percent) {
	const double total = (double)pair[1] + percent;
	pair[1] = Math::fmod(total, 100.0);
	pair[0] = (int)pair[0] + (int)(total / 100);
	return total >= 100;
}

} // namespace

void Town::pass_time(double seconds) {
	const double days = seconds / (double)Rules::data()["day_seconds"];
	eat(days);
	heal(seconds);
	clear_bodies(seconds);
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
				source->amount = Dictionary(Rules::get("nature")[source->kind])["amount"];
				if (source->creature) {
					come_back(source->creature);
				} else {
					paths_changed = true; // now it is in the way
				}
			}
			show_source(source.get());
		}
	}
	const Dictionary faith = Rules::get("religion");
	religion = MAX(religion - (double)faith["lost_per_day"] * days, 0.0);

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
	const Dictionary rules = Rules::get("ration");
	const double normal = (double)rules["food_per_day"] * count_people();
	if ((int)stock["food"] < normal * (double)rules["food_low_days"]) {
		return MIN(ration, automatic_rations[2]); // food runs low
	}
	return ration;
}

double Town::get_food_per_day() const {
	return (double)Rules::get("ration")["food_per_day"] * count_people() * get_ration() / 100.0 * (1 - get_help("food", ""));
}

int Town::get_extra_meal() const {
	return (int)Rules::get("ration")["extra_meal"] * count_people();
}

void Town::give_extra_meal() {
	Dictionary cost;
	cost["food"] = get_extra_meal();
	pay(cost);
	extra_meal_given = true;
	const Dictionary rules = Rules::get("morale");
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
	const Dictionary rules = Rules::get("ration");
	const int now = get_ration();
	const double most = 2.0 * (double)rules["too_long_days"];
	low_days = CLAMP(low_days + (now < (int)rules["low_under"] ? days : -2 * days), 0.0, most);
	generous_days = CLAMP(generous_days + (now > (int)rules["too_much_over"] ? days : -2 * days), 0.0, most);
}

void Town::learn(Person *person, double days) {
	if (person->school_days > 0) {
		if (person->stage != Person::WORKING) {
			return; // still on the way
		}
		const String field = Rules::get_task(person->task)["field"];
		if (!field.is_empty()) {
			raise_field(field, get_school_percent(person, field) * days);
		} else if (person->is_scholar()) {
			const Array names = fields.keys();
			for (int i = 0; i < names.size(); i++) {
				raise_field(names[i], get_school_percent(person, names[i]) * days);
			}
		}
		if ((person->school_days -= days * (1 + get_help("school", "study"))) <= 0) {
			person->school_days = 0;
			tell("Someone is back from school");
			share_items();
			decide(person);
		}
	}
	const bool at_school = person->school_days > 0;
	if ((person->task == "idle" && !at_school) || person->stage == Person::WAITING || person->gathering || person->refusing) {
		return;
	}
	if (person->enemy && !stalks(person)) { // a real fight teaches the weapon, and the town
		const Dictionary weapon = person->get_weapon();
		String news;
		changed = person->practise(weapon["activity"], weapon["skill"], days, 1, 1, random, news) || changed;
		if (!news.is_empty()) {
			tell(news);
		}
		raise_field("military", get_school_percent(person, "military") * (double)Rules::get("fighting")["military_faster"] * days);
		return;
	}
	// School is for the field, not for the person, but those without a field learn to read.
	const Dictionary work = Rules::get_task(person->task);
	if (at_school && !String(work["field"]).is_empty()) {
		return;
	}
	const String skill = at_school ? "knowledge" : work["skill"], activity = at_school ? "study" : work["activity"];
	double speed = 1;
	const bool trains = !at_school && person->task.begins_with("train_");
	const String ground = trains ? work["workplace"] : at_school ? "" : work.get("faster_with", "");
	for (const std::unique_ptr<Place> &place : places) { // where they practise makes it faster
		if (place->built && place->node->get_kind() == ground) {
			speed = MAX(speed, (double)Array(Rules::data()["level_speed"])[place->node->get_level() - 1] * (trains ? 1.0 : (double)Rules::get("growing")["near_training_ground"]));
		}
	}
	if (trains && person->held.level > 1) { // a better weapon teaches the skill faster
		speed *= 1 + (double)Rules::get("item_rules")["skill_faster_per_level"] * (person->held.level - 1);
	}
	const bool was_ready = person->ready;
	String news;
	if (person->practise(activity, skill, days, speed, at_school && !person->is_scholar() ? 0 : 1, random, news)) {
		changed = true;
	}
	if (!news.is_empty()) {
		tell(news);
	}
	update_ready(person);
	if (!was_ready && person->ready) {
		tell("Someone can become " + Person::with_article(person->get_next_classes()[0].name));
		changed = true;
	}
	if (at_school) {
		return;
	}
	if (String(work["field"]) == "military") { // rises without school, but slowly
		raise_field("military", get_school_percent(person, "military") * days);
	} else if (person->task == "study" && person->stage == Person::WORKING && person->is_scholar()) {
		const Array names = fields.keys();
		for (int i = 0; i < names.size(); i++) {
			raise_field(names[i], get_school_percent(person, names[i]) * days);
		}
	}
}

double Town::get_school_percent(const Person *person, const String &field) const {
	const Dictionary school = Rules::get("school"), work = Rules::get_task(person->task);
	const Array by_level = school["percent_per_day"];
	double percent = by_level[0]; // for scholars, who raise every field
	if (String(work["field"]) == field) {
		percent = by_level[person->get_skill_level(work.get("skill", "")) < 2 ? 1 : 2];
	} else {
		percent *= 1 + person->get_bonus("technology");
	}
	if (field == "military") {
		percent /= (double)school["military_slower"];
	}
	return percent / get_field_level(field);
}

void Town::raise_field(const String &field, double percent) {
	if (raise(fields[field], percent)) {
		tell(String(Dictionary(Rules::get("fields")[field])["name"]) + " is now level " + itos(get_field_level(field)));
		changed = true;
	}
}

void Town::send_to_school(Person *person, int days) {
	person->school_days = days;
	person->gathering = false;
	person->keeps_item = false;
	share_items();
	decide(person);
}

void Town::call_back(Person *person) {
	person->school_days = 0;
	share_items();
	decide(person);
}

double Town::get_help(const char *effect, const String &task) const {
	double most = 0;
	for (const std::unique_ptr<Person> &person : people) {
		if (!person->learnt.is_empty() && (task.is_empty() || person->task == task)) {
			most = MAX(most, person->get_bonus(effect));
		}
	}
	return most;
}

String Town::find_missing_for(const Person *person, const PersonClass &next) const {
	const Dictionary needs = next.get_needs(), skills = Rules::get("skills");
	const Array names = needs.keys();
	PackedStringArray missing;
	for (int i = 0; i < names.size(); i++) {
		if (person->get_skill_level(names[i]) < (int)needs[names[i]]) {
			missing.push_back(vformat("%s level %d", Dictionary(skills[names[i]])["about"], needs[names[i]]));
		}
	}
	const String building = next.get_building();
	if (!building.is_empty() && !has_building(building, next.get_building_level())) {
		const String name = Person::with_article(Rules::get_building(building)["name"]);
		missing.push_back(next.get_building_level() > 1 ? vformat("%s at level %d", name, next.get_building_level()) : name);
	}
	return String(" and ").join(missing);
}

/// Whether they can take a new class now. The map asks every frame, so it is remembered.
void Town::update_ready(Person *person) {
	person->ready = false;
	for (const PersonClass &next : PersonClass::get_after(person->title)) {
		person->ready = person->ready || (person->has_skills_for(next) && find_missing_for(person, next).is_empty());
	}
}

void Town::advance_class(Person *person, const PersonClass &next) {
	if (!person->gone && find_missing_for(person, next).is_empty()) {
		String news;
		person->take_class(next, random, news);
		if (!news.is_empty()) {
			tell(news);
		}
		update_ready(person);
		update_morale();
	}
}

bool Town::is_in_revolt() const {
	return morale < (int)Rules::get("morale")["revolt_under"];
}

int Town::get_morale_part(const String &part) const {
	const Dictionary rules = Rules::get("morale");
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
			levels += person->title == "Administrator" ? person->get_skill_level("knowledge") : 0;
		}
		return MIN(levels * (int)rules["administrator_per_level"], (int)rules["administrator_most"]);
	}
	return Dictionary(start["morale_parts"]).get(part, 0);
}

void Town::update_morale() {
	int total = Rules::get("morale")["start"];
	for (const char *part : { "food", "battles", "losses", "administrator", "religion" }) {
		total += get_morale_part(part);
	}
	morale = CLAMP(total, 0, 100);
}

void Town::begin_day() {
	const Dictionary rules = Rules::get("morale");
	extra_meal_given = false;
	const double too_long = Rules::get("ration")["too_long_days"];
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

	const Dictionary hunger = Rules::get("hunger");
	if (hungry_days > (double)hunger["deadly_after_days"] && random->randf() < (double)hunger["chance_of_death"] && !people.empty()) {
		// The weakest go first.
		Person *weakest = people[0].get();
		for (const std::unique_ptr<Person> &person : people) {
			weakest = person->stats[0] < weakest->stats[0] ? person.get() : weakest;
		}
		die(weakest, "Someone died of hunger");
	}
	share_items(); // some have grown strong enough for better ones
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
	person->health = 0;
	person->enemy = nullptr;
	set_inside(person, false);
	person->way.clear();
	person->source = nullptr;
	person->place = nullptr;
	leave_order(person);
	add_item(person->held); // the others can use them
	add_item(person->worn);
	person->held = person->worn = Item();
	person->load_amount = 0;
	show_items(person);
	person->node->set_animation("death"); // and lies there until the town is opened again
	losses += (double)Rules::get("morale")["death"] * (1 - religion / 200);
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
	for (Notice &notice : notices) {
		if (notice.text == text) {
			notice.seconds_left = 6;
			return;
		}
	}
	notices.push_back({ text, 6 });
	if (notices.size() > 3) {
		notices.erase(notices.begin());
	}
}
