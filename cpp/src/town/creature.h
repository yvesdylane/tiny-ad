#pragma once

#include "models/creature_model.h"
#include "models/world_model.h"
#include "town/creature_kind.h"
#include "town/fighter.h"

#include <vector>

namespace godot {

struct Source;

/// Creatures of one kind that live together.
struct CreatureGroup {
	String kind;
	Vector3 home; // the middle of where they live. Those that run move it when they are chased away.
	int size = 0; // with the dead ones
};

/// An animal or monster around the town. Its meat is a Source, which can be taken once it is dead.
struct Creature : Fighter {
	enum Stage { GRAZING, WALKING, FLEEING, WARNING, FIGHTING, DEAD };

	CreatureModel *node = nullptr;
	Source *source = nullptr;
	CreatureGroup *group = nullptr;
	const CreatureKind *kind = nullptr;
	Stage stage = GRAZING;
	double breath = 0; // seconds that it can still run fast
	double seconds = 0; // left of grazing or lying dead, or how long it has warned
	double calm = 0; // seconds in which it leaves people alone, after a chase
	double added[4] = {}, added_damage = 0; // shares that its traits add now
	std::vector<double> waits; // seconds until it can use each of its abilities again

	bool is_alive() const { return stage != DEAD; }

	Node3D *get_body() const override { return node; }
	double get_stat(int stat) const override { return kind->stats[stat] * (1 + added[stat]); }
	bool can_be_hurt() const override { return is_alive(); }
	float get_girth() const override { return kind->girth; }
	Creature *as_creature() override { return this; }
};

/// On its way to someone.
struct Arrow {
	ItemModel *node = nullptr;
	Fighter *target = nullptr, *archer = nullptr;
	Vector3 from; // where it was shot
	Hit hit;
	double age = 0, seconds = 1; // of its flight
};

} // namespace godot
