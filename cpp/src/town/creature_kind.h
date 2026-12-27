#pragma once

#include <godot_cpp/variant/variant.hpp>

#include <vector>

namespace godot {

/// What a creature can do besides its blows. An entry of "abilities" in data/creatures.json.
struct Ability {
	enum When { ALWAYS, FIGHTING, HURT, GROUP, ALONE, MANY, EACH, GANG, HOME, FLYING, LOADED, FIRST, HIT, KILL };

	String id, name, about;
	String skill; // what it does when it is used. Empty for a trait, which works by itself.
	When when = ALWAYS;
	double value = 0; // for some of these
	double stats[4] = {}; // shares that a trait adds
	double damage = 0;
	Dictionary less; // the share that hits with a weapon lose, such as { "bow": 0.7 }
	double heals = 0, pulse = 0; // shares of its health: in each second, and each time that again is over
	double again = 0; // seconds between two uses. 0 for once in a fight.
	double seconds = 0; // that its effect lasts
	bool holds = false, blinds = false; // what the effect does besides the stats
	String picture; // what one sees of the effect: a file name below assets/animals
	Dictionary rules; // all of it, for the numbers that only one skill has
};

/// An animal or monster as data/creatures.json describes it.
struct CreatureKind {
	enum Mode { RUN, DEFEND, WARN, ATTACK, SLEEP };

	String id, name, about;
	double stats[4] = {}; // health, strength, speed, defence
	Mode mode = RUN;
	int least = 1, most = 1; // in a group
	float sight = 0, shy = 0, near = 0, flight = 20, roam = 9, chase = 40;
	double patience = 0, breath = 10;
	double blow = 1; // seconds
	float reach = 2, girth = 0, together = 0;
	int leather = 0; // its skin
	double gives_up = 2; // more than all of them: never
	float keeps = 0; // steps back from those who come nearer
	bool shoots = false, flies = false, steals = false;
	bool only_if_more = false;
	double steps[2] = { 2, 4 };
	float ring = 2;
	float away[2] = {}; // from the buildings
	String lair; // the model of the place where they live: a file name below assets/animals
	int raid_from = 0, raid_every = 0; // days. They come to the town for food. 0 for never
	int raid_eats = 0; // food, each of them
	double raid_if = 0; // the town has at least this much
	Array hunts; // the kinds that it attacks, or "all"
	float realm = 0; // the part of the map around its home through which a boss roams. 0 when it stays in its area
	int roams_from = 0; // the day
	float area = 0; // that a boss rules, around its home. 0 for all others
	int heads = 1; // how many enemies a blow hits
	double breaks = 0; // how much harder it hits buildings. 0 when it leaves them alone
	int revenge = 0; // days after which it comes to the town, when someone hurt it and got away
	Dictionary wakes; // what someone must do near it
	Dictionary brings; // what is in its area, and what the town gets for beating it
	std::vector<const Ability *> abilities;

	bool is_boss() const { return area > 0; }
	/// Whether people have something to fear from it.
	bool is_dangerous() const { return mode == WARN || mode == ATTACK; }

	static const CreatureKind &find(const String &id);
	static void free_library();
};

} // namespace godot
