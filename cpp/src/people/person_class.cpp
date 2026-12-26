#include "people/person_class.h"
#include "rules/rules.h"

#include <godot_cpp/templates/hash_map.hpp>

using namespace godot;

namespace {

HashMap<String, std::vector<PersonClass>> after; // asked for often, so kept

} // namespace

PersonClass PersonClass::find(const String &name) {
	return { name, Rules::get("classes").get(name, Dictionary()) };
}

const std::vector<PersonClass> &PersonClass::get_after(const String &name) {
	if (after.is_empty()) {
		const Dictionary all = Rules::get("classes");
		const Array names = all.keys();
		for (int i = 0; i < names.size(); i++) {
			after[names[i]];
		}
		for (int i = 0; i < names.size(); i++) {
			const PersonClass next = find(names[i]);
			const Array from = next.rules.get("from", Array());
			for (int k = 0; k < from.size(); k++) {
				after[from[k]].push_back(next);
			}
		}
	}
	return after[name];
}

void PersonClass::free_library() {
	after.clear();
}

String PersonClass::get_main_skill() const {
	const Array skills = get_needs().keys();
	return skills.is_empty() ? String() : String(skills[0]);
}

PersonClass::Fit PersonClass::get_fit(const String &activity) const {
	const auto has = [&](const char *list) { return Array(rules.get(list, Array())).has(activity); };
	return has("own") ? OWN : has("opposite") ? OPPOSITE : has("near") || get_tier() == 0 ? NEAR : FAR;
}

double PersonClass::get_gain(const String &activity) const {
	static const char *NAMES[] = { "opposite", "far", "near", "own" };
	return Rules::get("gains")[NAMES[get_fit(activity)]];
}

int PersonClass::get_least_health() const {
	return Rules::get("least_health")[is_soldier() ? "soldier" : get_tier() == 0 ? "citizen" : "worker"];
}
