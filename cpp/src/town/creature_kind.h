#pragma once

#include <godot_cpp/variant/variant.hpp>

#include <vector>

namespace godot {

/// What a creature can do besides its blows. An entry of "abilities" in data/creatures.json.
struct Ability {
	enum When { ALWAYS, FIGHTING, HURT, GROUP, ALONE, MANY };

	String id, name, about;
	String skill; // what it does when it is used. Empty for a trait, which works by itself.
	When when = ALWAYS;
	double value = 0; // for some of these
	double stats[4] = {}; // shares that a trait adds
	double damage = 0;
	double again = 0; // seconds between two uses. 0 for once in a fight.
	Dictionary rules; // all of it, for the numbers that only one skill has
};

/// An animal or monster as data/creatures.json describes it.
struct CreatureKind {
	enum Mode { RUN, DEFEND, WARN, ATTACK };

	String id, name, about;
	double stats[4] = {}; // health, strength, speed, defence
	Mode mode = RUN;
	int least = 1, most = 1; // in a group
	float sight = 0, shy = 0, near = 0, flight = 20, roam = 9, chase = 40;
	double patience = 0, breath = 10;
	double blow = 1; // seconds
	float reach = 2, girth = 0, together = 0;
	double gives_up = 2; // more than all of them: never
	bool only_if_more = false;
	double steps[2] = { 2, 4 };
	float ring = 2;
	float away[2] = {}; // from the buildings
	std::vector<const Ability *> abilities;

	/// Whether people have something to fear from it.
	bool is_dangerous() const { return mode == WARN || mode == ATTACK; }

	static const CreatureKind &find(const String &id);
	static void free_library();
};

} // namespace godot
