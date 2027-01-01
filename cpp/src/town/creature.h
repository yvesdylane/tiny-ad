#pragma once

#include "models/creature_model.h"
#include "models/world_model.h"
#include "town/creature_kind.h"
#include "town/fighter.h"

#include <vector>

namespace godot {

struct Place;
struct Source;
class Town;

/// Creatures of one kind that live together.
struct CreatureGroup {
	String kind;
	Town *town = nullptr; // the one that it deals with: the nearest, or who attacked it last
	Vector3 home; // the middle of where they live. Those that run move it when they are chased away.
	int size = 0; // with the dead ones
	Node3D *lair = nullptr, *treasure = nullptr;
	Dictionary hoard; // what they stole. Whoever kills the last of them gets it.
	int next_raid = 0; // the day
	bool raids = false; // now
	bool noticed = false; // the town was told what lives there
	int cut = 0; // trees in the area of a boss that sleeps
	int revenge = 0; // the day on which a dragon comes to the town. -1 after that
	Vector3 raided; // where, while they do
	int stage = 0; // of the town that they built: 1 camp, 2 village, 3 stronghold. 0 for none
	float turn = 0; // where its gate looks
	int grows = 0; // days until the next one is born there
	int anger = 0; // about the buildings near it
	double loyalty = 0; // of a town that joined the player's. 0 for all others
	bool leaves = false; // its town fell, and those who are left run away
	CreatureGroup *base = nullptr; // the town that sent them on a raid
	double raid_seconds = 0;
	int kills = 0; // people whom a raid killed
	double sated = 0; // seconds in which they hunt no other creatures
	bool found = false; // they know where the player's town is, and can come
	bool scouting = false; // some of them search for it
	int next_scout = 0; // the day
	PackedVector3Array seen; // where their scouts have been
	bool roams = false; // the town was told that it left its lair

	bool is_friend() const { return loyalty > 0; }

	/// The middle of what they defend now.
	Vector3 get_ground() const { return raids ? raided : home; }
};

/// An animal or monster around the town. Its meat is a Source, which can be taken once it is dead.
struct Creature : Fighter {
	enum Stage { GRAZING, WALKING, FLEEING, WARNING, FIGHTING, RAIDING, SCOUTING, DEAD };

	CreatureModel *node = nullptr;
	Source *source = nullptr;
	CreatureGroup *group = nullptr;
	const CreatureKind *kind = nullptr;
	Town *town = nullptr; // whose people it minds now
	Stage stage = GRAZING;
	bool chief = false;
	double breath = 0; // seconds that it can still run fast
	double seconds = 0; // left of grazing or lying dead, or how long it has warned
	double calm = 0; // seconds in which it leaves people alone, after a chase
	double added[4] = {}, added_damage = 0; // shares that its traits add now
	bool fresh = true; // has not hit anyone yet in this fight
	double acts = 0; // seconds that it needs to use a skill
	double backs = 0, back_again = 0; // seconds that it steps back, and until it can again
	double soars = 0; // seconds that it flies away, to dive
	bool dives = false; // the next blow comes from above
	int arrows = 1; // of its next shot
	bool in_air = false;
	float lift = 0; // how high it is
	String loot; // the resource it stole
	int loot_amount = 0;
	Node3D *load = nullptr; // what one sees of the loot
	const Ability *casts = nullptr; // the skill that it is using
	double casts_in = 0; // seconds until that works
	double aloft = 0; // seconds that it stays in the air
	Place *target = nullptr; // the building that it breaks
	double duel = 0; // seconds that it has fought another creature
	double unhurt = 0; // seconds since someone hit it
	bool slain = false; // by another creature
	PackedVector3Array tour; // where it has been as a scout
	double away = 0; // seconds that it has been one
	bool news = false, returns = false; // it saw the town, and it is on its way home
	std::vector<double> waits; // seconds until it can use each of its abilities again

	static constexpr double CHIEF[4] = { 3, 1.5, 1, 1.3 }; // how much more a chief has of each stat

	/// Too high for anything but arrows.
	bool is_out_of_reach() const { return lift > 2.5; }
	bool is_alive() const { return stage != DEAD; }

	Node3D *get_body() const override { return node; }
	double get_stat(int stat) const override { return kind->stats[stat] * (chief ? CHIEF[stat] : 1.0) * MAX(1 + added[stat] + get_added(stat), 0.1); }
	bool can_be_hurt() const override { return is_alive(); }
	float get_girth() const override { return kind->girth; }
	Creature *as_creature() override { return this; }
};

/// Some creatures on their way to the town, and what came of it.
struct Invasion {
	std::vector<const Creature *> left; // those who are alive
	int size = 0, beaten = 0, kills = 0; // how many came, how many the town killed, and how many people they did
	bool kept_out = false, robbed = false, ruined = false; // they found no way in, got what they wanted, destroyed a building
};

/// A home, storehouse, hall, wall, gate or tower that monsters built.
struct Dwelling : Fighter {
	Node3D *node = nullptr;
	CreatureGroup *group = nullptr;
	String what; // such as "home"
	int number = 0; // in the plan of the town
	double full = 1, defence = 0, girth = 0;
	double reload = 0; // seconds until a tower shoots again
	double burning = 0; // seconds that fire arrows still burn it
	Node3D *flame = nullptr;

	Node3D *get_body() const override { return node; }
	double get_stat(int stat) const override { return stat == HEALTH ? full : stat == DEFENCE ? defence : 0; }
	bool can_be_hurt() const override { return health > 0; }
	float get_girth() const override { return girth; }
	Dwelling *as_dwelling() override { return this; }
};

/// On its way to someone.
struct Arrow {
	Node3D *node = nullptr;
	const Ability *ability = nullptr; // of a rock that a giant threw
	String ore; // what that is
	Fighter *target = nullptr, *archer = nullptr;
	Vector3 from; // where it was shot
	Hit hit;
	int goes_through = 0; // how many behind the first one it can hit
	float splash = 0; // how far around it a stone hurts the others
	double age = 0, seconds = 1; // of its flight
};

/// Ground that burns, and everyone on it.
struct Blaze {
	const Ability *ability = nullptr;
	Creature *by = nullptr;
	Vector3 place;
	double seconds = 0, next = 0; // left, and until it hurts again
	Node3D *node = nullptr;
};

/// Something that is only seen for a moment, such as the fire from a dragon's mouth.
struct Flash {
	Node3D *node = nullptr;
	double seconds = 0;
};

} // namespace godot
