#pragma once

#include "town/fighter.h"

#include <vector>

namespace godot {

/// People who stand and fight together, as the player chose them. The numbers are those of "squads" in data/battle.json.
///
/// It has a place on the ground, the middle of its front, which walks. Everyone in formation keeps to their own
/// spot around it, and goes from there for the enemies that the plan, the behaviour and their role allow.
struct Squad {
	enum Formation { ALONE, LINE, WALL, LOOSE, MARCH };
	enum Behaviour { VIOLENT, AGGRESSIVE, DEFENSIVE, STAND_GROUND, PASSIVE };
	enum Plan { HOLD, TOGETHER, DRAW_IN, GO_ROUND };
	enum Role { BY_WEAPON = -1, FRONT, COVER, DISTANCE, FOLLOW, FLANK };

	int number = 1; // on its flag
	int formation = ALONE, behaviour = DEFENSIVE, plan = HOLD;
	bool on_call = true; // comes when others need help
	Vector3 post; // where they were sent, and go back to
	float turn = 0; // where they look
	float width = 0; // of the front, when the player drew it

	// Not saved
	Vector3 place;
	float goal_turn = 0;
	std::vector<Vector3> way;
	size_t corner = 0;
	std::vector<Fighter *> targets; // that the player told them to attack
	bool met = false; // the enemy is close
	bool baited = false; // the enemy comes after the archers
	bool retreats = false;
	bool called = false, stood = false; // by an alarm, and whether they stood in formation before it
	Vector3 earlier_post;
	float earlier_turn = 0;
	double looks = 0, waits = 0, met_for = 0; // seconds
	int64_t shape = 0; // another one when they have to take new spots
};

} // namespace godot
