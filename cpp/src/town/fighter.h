#pragma once

#include <godot_cpp/classes/node3d.hpp>

#include <vector>

namespace godot {

struct Ability;
struct Creature;
struct Dwelling;
struct Person;
struct Place;
class Town;

/// What a skill does to someone for a while.
struct Effect {
	const Ability *from = nullptr;
	double seconds = 0; // left
	int times = 1; // how often it was given, for one that adds up
	Node3D *node = nullptr; // what one sees of it
};

/// Anyone who can fight and be hurt. People and creatures follow the same rules.
struct Fighter {
	enum Stat { HEALTH, STRENGTH, SPEED, DEFENCE };

	double health = 0; // what is left of it
	Fighter *enemy = nullptr; // whom they fight
	double blow = 0; // seconds left of the blow or shot that they began
	bool landed = true; // it has hit, or missed
	double quiet = 1000; // seconds since they last fought or were hurt
	std::vector<Vector3> way; // the corners still ahead
	size_t corner = 0;
	double look_again = 0; // seconds until they look where the enemy is now
	double stuck = 0; // seconds without a way to the enemy
	std::vector<Effect> effects;
	Vector3 thrown; // how fast something pushes them away

	virtual ~Fighter() = default;
	virtual Node3D *get_body() const = 0;
	/// With all that raises or lowers it at this moment.
	virtual double get_stat(int stat) const = 0;
	/// Their defence against a hit from behind, before the rule for that.
	virtual double get_open_defence() const { return get_stat(DEFENCE); }
	/// Alive, and not inside a building.
	virtual bool can_be_hurt() const = 0;
	/// How much farther away from the middle one can hit them.
	virtual float get_girth() const { return 0; }
	virtual Person *as_person() { return nullptr; }
	virtual Creature *as_creature() { return nullptr; }
	virtual Dwelling *as_dwelling() { return nullptr; }
	virtual Place *as_place() { return nullptr; }
	/// The town that they belong to. Nobody's for creatures and their buildings.
	virtual Town *get_side() const { return nullptr; }

	Vector3 get_position() const { return get_body()->get_position(); }
	/// The share that all effects add to a stat now.
	double get_added(int stat) const;
	/// Can't go anywhere.
	bool is_held() const;
	/// Can't strike.
	bool is_blinded() const;
	virtual double get_health_share() const { return CLAMP(health / MAX(get_stat(HEALTH), 1.0), 0.0, 1.0); }
};

/// What strikes someone.
struct Hit {
	double points = 0; // before the defence takes its part
	String weapon; // such as "sword" or "bow". Empty for claws and teeth.
	bool plain = false; // defence does not help
};

} // namespace godot
