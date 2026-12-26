#include "people/person_check.h"
#include "people/person.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void PersonCheck::_bind_methods() {
	ClassDB::bind_static_method("PersonCheck", D_METHOD("live", "person", "steps", "seed"), &PersonCheck::live);
}

Dictionary PersonCheck::live(const Dictionary &source, const Array &steps, int seed) {
	Ref<RandomNumberGenerator> random;
	random.instantiate();
	random->set_seed(seed);
	Person person;
	person.title = source.get("name", "Citizen");
	person.traits = source.get("traits", "");
	person.level = source.get("level", 1);
	person.skills = Dictionary(source.get("skills", Dictionary())).duplicate(true);
	const Array stats = source.get("stats", Array::make(75, 25, 25, 25)), class_stats = source.get("class_stats", stats);
	for (int i = 0; i < 4; i++) {
		person.stats[i] = stats[i];
		person.class_stats[i] = class_stats[i];
	}
	if (source.has("points")) {
		person.spread_points(source["points"], random);
	}
	if (source.get("old", false)) {
		person.enlarge_old_stats();
	}
	if (source.get("guess", false)) {
		person.guess_level();
	}
	String news;
	for (int i = 0; i < steps.size(); i++) {
		const Array step = steps[i];
		if (step[0] == String("class")) {
			person.take_class(PersonClass::find(step[1]), random, news);
			continue;
		}
		const double SLICE = 1 / 20.0; // of a day. The game takes smaller steps.
		for (double left = step[2]; left > SLICE / 2; left -= SLICE) {
			person.practise(step[0], step[1], SLICE, 1, 1, random, news);
		}
	}
	Dictionary result;
	result["name"] = person.title;
	result["stats"] = Array::make(person.stats[0], person.stats[1], person.stats[2], person.stats[3]);
	result["skills"] = person.skills;
	result["level"] = person.level;
	result["experience"] = person.experience;
	result["extra_points"] = person.extra_points;
	result["learnt"] = person.learnt;
	result["chances"] = Array();
	for (const double chance : person.get_lesson_chances()) {
		Array(result["chances"]).push_back(chance);
	}
	Array next;
	for (const PersonClass &one : person.get_next_classes()) {
		next.push_back(one.name);
	}
	result["next"] = next;
	return result;
}
