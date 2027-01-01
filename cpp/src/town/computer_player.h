#pragma once

#include "town/town.h"

namespace godot {

/// Plays a town against the player. It only gives orders that a player can give too, pays the same for
/// everything, and waits for the same levels. What it does and when is in data/battle.json.
class ComputerPlayer {
public:
	/// level is one of "levels" in data/battle.json.
	ComputerPlayer(Town *town, const String &level);

	void advance(double delta);
	String get_level() const { return level; }
	int count_attacks() const { return attacks; }
	bool is_attacking() const { return attacking; }

private:
	void think();

	// The town
	void recruit();
	void send_to_work();
	void look_after_sites();
	void build();
	bool build_one(const String &kind);
	bool upgrade_one(const String &kind, int level);
	bool find_spot(const String &kind, Vector3 &spot) const;
	Vector3 find_anchor(const String &kind) const;
	void forge();
	bool forge_for(const String &kind, const std::vector<Person *> &users);
	int count_places(const String &kind, int level = 1) const;
	std::vector<Person *> choose_builders(int count) const;

	// The army
	double get_wanted_army() const;
	void call_up();
	void defend();
	void march();
	std::vector<Person *> get_workers() const;
	std::vector<Person *> get_army() const;

	Town *town;
	String level;
	Dictionary rules; // for every level
	Dictionary own; // of this level
	double waits = 0; // seconds until it thinks again
	Dictionary lacks; // what the next building waits for
	int attacks = 0;
	double next_attack = 0; // the day
	bool attacking = false;
	int sent = 0; // in this attack
};

} // namespace godot
