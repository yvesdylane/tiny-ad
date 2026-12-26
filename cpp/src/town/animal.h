#pragma once

#include "models/animal_model.h"
#include "models/world_model.h"

#include <vector>

namespace godot {

struct Source;

/// Animals of one kind that live together.
struct Herd {
	String kind;
	Vector3 home; // the middle of where they graze. It moves when they are chased away.
};

/// One that lives around the town. Its meat is a Source, which can be taken once it is dead.
struct Animal {
	enum Stage { GRAZING, WALKING, FLEEING, DEAD };

	AnimalModel *node = nullptr;
	Source *source = nullptr;
	Herd *herd = nullptr;
	Stage stage = GRAZING;
	double health = 0;
	double breath = 0; // seconds that it can still run fast
	double seconds = 0; // left of grazing
	std::vector<Vector3> way; // the corners still ahead
	size_t corner = 0;

	bool is_alive() const { return stage != DEAD; }
	Dictionary get_rules() const;
	double get_stat(int number) const { return Array(get_rules()["stats"])[number]; }
};

/// On its way to an animal.
struct Arrow {
	ItemModel *node = nullptr;
	Animal *target = nullptr;
	Vector3 from; // where it was shot
	double damage = 0;
	double age = 0, seconds = 1; // of its flight
};

} // namespace godot
