#pragma once

#include "town/creature.h"

#include <godot_cpp/classes/random_number_generator.hpp>

#include <memory>
#include <vector>

namespace godot {

class Town;
struct Source;

/// What all towns of a map have in common: the land, and who lives on it. In a story there is only one town, and two
/// in a battle between two sides.
struct Ground {
	Ground();
	~Ground();

	Ref<RandomNumberGenerator> random; // the only chance in the game, so that two computers can play the same battle
	Node3D *world = nullptr; // all models stand in it
	std::vector<std::unique_ptr<Source>> sources;
	std::vector<std::unique_ptr<CreatureGroup>> groups;
	std::vector<std::unique_ptr<Creature>> creatures;
	std::vector<std::unique_ptr<Dwelling>> dwellings;
	std::vector<std::unique_ptr<Dwelling>> rubble; // gone, but someone may still aim at them
	std::vector<Town *> towns; // the first one owns the others
	double looked = 0; // seconds since the creatures looked around
	int last_id = 0; // of people and places. Orders name them by it.
};

} // namespace godot
