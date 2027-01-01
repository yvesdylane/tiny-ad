#pragma once

#include <godot_cpp/variant/variant.hpp>

#include <vector>

namespace godot {

/// What a person is: Citizen, Woodcutter, Archer... An entry of "classes" in data/classes.json.
/// It is only read here, so a new class for the game needs no C++.
class PersonClass {
public:
	enum Fit { OPPOSITE, FAR, NEAR, OWN };

	static PersonClass find(const String &name);
	/// Every class that a person of this class can go on to.
	static const std::vector<PersonClass> &get_after(const String &name);
	static void free_library();

	String name;
	Dictionary rules;

	String get_icon() const { return rules.get("icon", "people"); }
	int get_tier() const { return rules.get("tier", 0); }
	bool is_soldier() const { return rules.get("soldier", false); }
	bool is_rider() const { return name == "Cavalry" || Array(rules.get("from", Array())).has("Cavalry"); }
	/// The skills it takes, and their levels. The first is the main one.
	Dictionary get_needs() const { return rules.get("needs", Dictionary()); }
	String get_main_skill() const;
	String get_building() const { return rules.get("building", ""); }
	int get_building_level() const { return rules.get("building_level", 1); }

	/// How well an activity suits this class, and how much more or less they gain from it.
	Fit get_fit(const String &activity) const;
	double get_gain(const String &activity) const;
	/// The health that someone who begins in this class has at least.
	int get_least_health() const;
	/// The stat that opposite training costs, or -1.
	int get_lowered_stat() const { return rules.get("opposite_lowers", -1); }
	/// The skills this class learns by chance.
	Array get_lessons() const { return rules.get("learns", Array()); }
	Array get_lesson_levels() const { return rules.get("learns_at", Array()); }
};

} // namespace godot
