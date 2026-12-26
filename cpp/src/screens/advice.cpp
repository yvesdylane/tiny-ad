#include "screens/advice.h"
#include "rules/rules.h"

#include <algorithm>

namespace advice {

namespace {

String get_item_name(const Dictionary &work) {
	return String(Dictionary(Rules::get("items")[Dictionary(work["items"]).keys().back()])["name"]).to_lower();
}

} // namespace

String find_building_lock(const Town *town, const String &kind, int level) {
	const Dictionary building = Rules::get_building(kind);
	if (!town->is_known(kind)) {
		return "Nobody knows how to build it. A book may tell";
	}
	if (!building.has("once") && !building.has("early") && !town->has_building("town_centre")) {
		return "Needs a town centre";
	}
	const String missing = town->find_missing_level(building.get("needs", Dictionary()));
	return missing.is_empty() ? town->find_level_lock(kind, level) : missing;
}

int get_level(const Town *town, const String &kind, int wanted) {
	while (wanted > 1 && !town->find_level_lock(kind, wanted).is_empty()) {
		wanted--;
	}
	return wanted;
}

std::vector<String> get_buildings(const Town *town) {
	const Dictionary buildings = Rules::get("buildings");
	const Array kinds = buildings.keys();
	const bool centre = std::any_of(town->places.begin(), town->places.end(), [](const std::unique_ptr<Place> &place) { return place->node->get_kind() == "town_centre"; }); // also a site
	std::vector<String> list;
	for (int i = 0; i < kinds.size(); i++) {
		const Dictionary building = buildings[kinds[i]];
		if (building.has("tab") && !(building.has("once") && centre)) {
			list.push_back(kinds[i]);
		}
	}
	return list;
}

String find_task_lock(const Town *town, const String &task) {
	const Dictionary work = Rules::get_task(task);
	if (work.has("needs") && !town->has_building(work["needs"])) {
		return work["locked"];
	}
	const bool trains = Dictionary(Rules::get("activities")[work.get("activity", "")]).get("training", false);
	return !trains || !work.has("items") || town->has_item_for(task) ? String() : vformat("Needs %s. Order one at the forge", Person::with_article(get_item_name(work)));
}

String describe_fit(const Town *town, const std::vector<Person *> &people, const String &task, bool &bad) {
	const Dictionary work = Rules::get_task(task);
	const String activity = work["activity"];
	bad = true;
	for (const Person *person : people) {
		const PersonClass mine = person->get_class();
		if (mine.get_fit(activity) == PersonClass::OPPOSITE) {
			const Array stat = Array(Rules::data()["stats"])[mine.get_lowered_stat()];
			return "Opposite to " + Person::with_article(mine.name) + ": costs " + String(stat[1]).to_lower();
		}
	}
	int weak = 0;
	String missing;
	for (const Person *person : people) {
		if (const String one = Town::find_weakness(person, task); !one.is_empty()) {
			missing = one;
			weak++;
		}
	}
	if (weak > 0) {
		return people.size() == 1 ? "Too weak for this weapon: " + missing.to_lower() : vformat("%d of them can't use the weapon yet", weak);
	}
	if (work.has("items") && !town->has_item_for(task)) {
		return vformat("There is no free %s. Bare hands are very slow", get_item_name(work));
	}
	bad = false;
	if (people.size() != 1 || people[0]->title == "Citizen") {
		return "";
	}
	const int more = Math::round(people[0]->get_class().get_gain(activity) * 100 - 100);
	const String name = Person::with_article(people[0]->title);
	return more > 0 ? vformat("Suits %s: grows %d%% faster", name, more) : more < 0 ? vformat("Does not suit %s: grows %d%% slower", name, -more) : String();
}

String describe_item(const Town *town, const Item &item, const Person *person) {
	const Dictionary rules = Rules::get("item_rules"), kind = item.get_kind_rules();
	if (item.get_extra_load() > 0) {
		return vformat("Carries %d%% more", Math::round(item.get_extra_load() * town->get_item_bonus() * 100));
	}
	if (item.get_stops() > 0) {
		return vformat("Stops %d%% of every hit", Math::round(item.get_stops() * town->get_item_bonus() * 100)) + (item.get_slower() > 0 ? vformat(", walks %d%% slower", Math::round(item.get_slower() * 100)) : String());
	}
	PackedStringArray parts;
	const bool weapon = kind.has("skill"), helps = kind.has("tool") || item.kind == "lance" || item.kind == "bow";
	if (helps) {
		const int pace = Math::round((double)Array(rules["pace"])[item.level - 1] * (person ? person->get_weapon_factor(item) : 1.0) * town->get_item_bonus() * 100);
		parts.push_back(vformat(weapon ? "Hunts at %d%%" : "Works at %d%%", pace));
	}
	if (person && person->held == item) { // with their own strength and skill
		const Dictionary way = person->get_weapon();
		parts.push_back(vformat("Damage %d", Math::round(town->get_damage(person, way))));
		if (way.has("shoots")) {
			parts.push_back(vformat("Shoots %d far", Math::round(town->get_reach(person, way))));
		}
	} else {
		parts.push_back(vformat("Damage %d", Math::round(item.get_damage() * town->get_item_bonus())));
		if (item.get_reach() > 0) {
			parts.push_back(vformat("Shoots %d far", Math::round(item.get_reach() * (1 + town->get_effect("arrows")))));
		}
	}
	return String(". ").join(parts);
}

String describe_needs(const Item &item) {
	const Dictionary needs = item.get_needs();
	const Array names = needs.keys();
	PackedStringArray list;
	for (int i = 0; i < names.size(); i++) {
		list.push_back(String(needs[names[i]]) + " " + String(names[i]));
	}
	return list.is_empty() ? String("Anyone can use it") : "Needs " + String(" and ").join(list);
}

String get_plural(const String &title) {
	const String name = title.to_lower();
	return name == "cavalry" ? name : name.ends_with("man") ? name.trim_suffix("man") + "men" : String(name + String("s"));
}

} // namespace advice
