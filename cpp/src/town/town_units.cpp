// Units: people of one line, such as woodcutters or swordsmen, who get their tasks together, take the
// next class of their line by themselves, and send one to school when their field waits for it.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>
#include <map>

using namespace godot;

String Unit::get_name() const {
	return line + String(" ") + itos(number);
}

Array Unit::get_paths(const String &line) {
	return Dictionary(Rules::get("unit_lines")[line])["paths"];
}

/// Where the best of someone's skills in a field stands, with the way to the next level.
static double get_best_skill(const Person *person, const Array &skills) {
	double best = 0;
	for (int i = 0; i < skills.size(); i++) {
		best = MAX(best, person->get_skill_level(skills[i]) + person->get_skill_percent(skills[i]) / 100);
	}
	return best;
}

std::vector<Person *> Town::get_members(const Unit *unit) const {
	std::vector<Person *> members;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->unit == unit) {
			members.push_back(person.get());
		}
	}
	return members;
}

Unit *Town::form_unit(const String &line, const std::vector<Person *> &group) {
	int number = 1;
	while (std::any_of(units.begin(), units.end(), [&](const std::unique_ptr<Unit> &unit) { return unit->line == line && unit->number == number; })) {
		number++;
	}
	units.push_back(std::make_unique<Unit>());
	Unit *unit = units.back().get();
	unit->line = line;
	unit->number = number;
	std::vector<Person *> idle;
	for (Person *person : group) {
		if (!person->gone) {
			person->unit = unit;
			if (person->is_idle()) {
				idle.push_back(person);
			}
		}
	}
	forget_empty_units();
	take_classes();
	train(idle);
	return unit;
}

/// Those who have nothing to do take up what most of the unit does.
void Town::join(const std::vector<Person *> &group, Unit *unit) {
	std::map<String, int> tasks;
	int training = 0;
	const std::vector<Person *> members = get_members(unit);
	for (const Person *person : members) {
		tasks[person->task]++;
		training += person->trains;
	}
	// When the whole unit fights together, they do too.
	Squad *squad = members.empty() ? nullptr : members[0]->squad;
	if (!std::all_of(members.begin(), members.end(), [&](const Person *member) { return member->squad == squad; })) {
		squad = nullptr;
	}
	std::vector<Person *> idle;
	for (Person *person : group) {
		if (!person->gone && person->unit != unit) {
			person->unit = unit;
			if (squad && !person->squad) {
				person->squad = squad;
			}
			if (person->is_idle()) {
				idle.push_back(person);
			}
		}
	}
	forget_empty_units();
	take_classes();
	if (idle.empty() || tasks.empty()) {
		return;
	}
	const String task = std::max_element(tasks.begin(), tasks.end(), [](const auto &a, const auto &b) { return a.second < b.second; })->first;
	if (training * 2 > (int)members.size()) {
		train(idle);
	} else if (task == "patrol") {
		patrol_border(idle);
	} else if (Rules::get_task(task).has("activity") && task != "man" && find_task_lock(task).is_empty()) {
		set_task(idle, task);
	}
}

void Town::leave_units(const std::vector<Person *> &group) {
	for (Person *person : group) {
		person->unit = nullptr;
		person->trains = false;
		update_ready(person);
	}
	forget_empty_units();
}

void Town::set_path(Unit *unit, int path) {
	unit->path = path;
	take_classes();
}

void Town::set_key(const std::vector<Unit *> &chosen, int key) {
	for (const std::unique_ptr<Unit> &unit : units) {
		if (std::find(chosen.begin(), chosen.end(), unit.get()) != chosen.end()) {
			unit->key = key;
		} else if (unit->key == key) {
			unit->key = -1;
		}
	}
}

/// Kept, because a screen may still show them.
void Town::forget_empty_units() {
	for (size_t i = units.size(); i > 0; i--) {
		const Unit *unit = units[i - 1].get();
		if (std::none_of(people.begin(), people.end(), [unit](const std::unique_ptr<Person> &person) { return person->unit == unit; })) {
			disbanded.push_back(std::move(units[i - 1]));
			units.erase(units.begin() + i - 1);
		}
	}
	changed = true;
}

/// The next class on the path of their unit. Someone whose class is only on another path of the line goes on
/// with that one, such as a footman among the hunters. Who has a class of another line keeps it.
String Town::find_next_class(const Person *person) const {
	if (!person->unit) {
		return "";
	}
	const Array paths = Unit::get_paths(person->unit->line), path = paths[person->unit->path];
	if (const int here = path.find(person->title); here >= 0) {
		return here + 1 < path.size() ? (String)path[here + 1] : String();
	}
	if (person->get_class().get_tier() == 0) {
		return path[0];
	}
	for (int i = 0; i < paths.size(); i++) {
		const Array other = paths[i];
		if (const int here = other.find(person->title); here >= 0 && here + 1 < other.size()) {
			return other[here + 1];
		}
	}
	return "";
}

/// The task that teaches what someone in a unit still lack for their next class, or else what the line is best at.
String Town::find_practice(const Person *person) const {
	const Array path = Array(Unit::get_paths(person->unit->line))[person->unit->path];
	const String goal = find_next_class(person);
	const PersonClass next = PersonClass::find(!goal.is_empty() ? goal : path.has(person->title) ? person->title : (String)path.back());
	const Dictionary needs = next.get_needs();
	const Array names = needs.keys();
	String skill = next.get_main_skill();
	for (int i = names.size() - 1; i >= 0; i--) {
		if (!goal.is_empty() && person->get_skill_level(names[i]) < (int)needs[names[i]]) {
			skill = names[i];
		}
	}
	const Array tasks = Rules::get("practise").get(skill, Array());
	return tasks.is_empty() ? String() : next.get_tier() > 1 ? (String)tasks.back() : (String)tasks[0];
}

String Town::find_task_lock(const String &task) const {
	const Dictionary work = Rules::get_task(task);
	if (work.has("needs") && !has_building(work["needs"])) {
		return work["locked"];
	}
	const bool training = Dictionary(Rules::get("activities")[work.get("activity", "")]).get("training", false);
	if (!training || !work.has("items") || has_item_for(task)) {
		return "";
	}
	const String item = Dictionary(Rules::get("items")[Dictionary(work["items"]).keys().back()])["name"];
	return vformat("Needs %s. Order one at the forge", Person::with_article(item.to_lower()));
}

void Town::train(const std::vector<Person *> &group) {
	practise(group, true);
}

/// Gives everyone the task that teaches what they lack. Who can't do it yet goes on with what they do.
void Town::practise(const std::vector<Person *> &group, bool told_by_player) {
	std::map<String, std::vector<Person *>> starting;
	for (Person *person : group) {
		if (person->gone || !person->unit) {
			continue;
		}
		person->trains = true;
		const String task = find_practice(person);
		if (task.is_empty() || (task == person->task && person->school_days <= 0)) {
			continue;
		}
		String lock = find_task_lock(task);
		if (lock.is_empty() && task.begins_with("train_")) {
			lock = find_weakness(person, task);
		}
		if (lock.is_empty()) {
			starting[task].push_back(person);
		} else {
			tell(vformat("%s can't %s yet: %s", person->unit->get_name(), String(Rules::get_task(task)["name"]).to_lower(), lock.substr(0, 1).to_lower() + lock.substr(1)), told_by_player ? String() : "practise " + person->unit->get_name());
		}
	}
	for (const auto &[task, some] : starting) {
		if (task == "patrol") {
			patrol_border(some);
		} else {
			set_task(some, task, nullptr, nullptr, told_by_player);
		}
		for (Person *person : some) {
			person->trains = true; // a new task ends it
		}
	}
}

/// Everyone in a unit who has what the next class of its path needs takes it.
void Town::take_classes() {
	for (const std::unique_ptr<Person> &person : people) {
		const String next = find_next_class(person.get());
		if (!next.is_empty() && find_missing_for(person.get(), PersonClass::find(next)).is_empty()) {
			const String before = Person::with_article(person->title);
			advance_class(person.get(), PersonClass::find(next));
			tell(vformat("%s: %s is now %s", person->unit->get_name(), before, Person::with_article(next)));
			changed = true;
		}
		update_ready(person.get());
	}
}

int Town::count_field_workers(const String &field) const {
	return std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return String(Rules::get_task(person->task)["field"]) == field; });
}

/// Whether someone who can open the next level of a field is at school for it.
bool Town::is_studied(const String &field) const {
	return std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) {
		return person->school_days > 0 && person->reads.is_empty() && String(Rules::get_task(person->task)["field"]) == field && can_open_level(person.get(), field);
	});
}

/// Who should go to school by themselves, so that a field reaches its next level: the least skilled
/// of those who are good enough, because the best ones bring more at work.
Person *Town::find_student(const String &field) const {
	const Dictionary rules = Rules::get("auto_school");
	if (get_field_percent(field) < 100 || get_study_left(field) <= 0 || stays_from_school.has(field) || under_attack || day - (int)called_back.get(field, -100) < (int)rules["wait_days"] || count_students() >= count_school_places() || count_field_workers(field) < (int)rules["least_workers"] || is_studied(field)) {
		return nullptr;
	}
	const Array skills = Dictionary(Rules::get("fields")[field])["skills"];
	Person *found = nullptr;
	for (const std::unique_ptr<Person> &person : people) {
		const bool busy = person->school_days > 0 || person->formed || person->enemy || person->runs || person->gathering || person->refusing;
		if (!busy && String(Rules::get_task(person->task)["field"]) == field && can_open_level(person.get(), field) && (!found || get_best_skill(person.get(), skills) < get_best_skill(found, skills))) {
			found = person.get();
		}
	}
	return found;
}

void Town::set_auto_school(const String &field, bool goes) {
	called_back.erase(field);
	if (goes) {
		stays_from_school.erase(field);
	} else {
		stays_from_school[field] = true;
	}
}

void Town::send_students() {
	const Array names = fields.keys();
	for (int i = 0; i < names.size(); i++) {
		if (Person *student = find_student(names[i])) {
			send_to_school(student, get_study_left(names[i]) / get_school_speed(student) + 0.05);
			student->sent = true;
			tell(vformat("%s goes to school, for %s level %d", Person::begin_sentence(Person::with_article(student->title)), String(Dictionary(Rules::get("fields")[names[i]])["name"]).to_lower(), get_field_level(names[i]) + 1));
			changed = true;
		}
	}
}

/// The player needs someone who went to school by themselves. Nobody else goes for a while.
void Town::leave_school(Person *person) {
	if (person->sent && person->school_days > 0) {
		called_back[Rules::get_task(person->task)["field"]] = day;
	}
	person->sent = false;
	person->school_days = 0;
}

void Town::look_after_units() {
	take_classes();
	send_students();
	std::vector<Person *> learners;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->trains && person->earlier_task.is_empty() && person->school_days <= 0 && !person->enemy && !person->runs && !person->gathering && !person->formed && !person->refusing && !under_attack) {
			learners.push_back(person.get());
		}
	}
	practise(learners, false);
}
