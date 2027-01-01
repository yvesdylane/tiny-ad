#pragma once

#include "models/citizen.h"
#include "people/item.h"
#include "people/person_class.h"
#include "town/fighter.h"
#include "town/territory.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>

#include <vector>

namespace godot {

struct Place;
struct Source;
struct Order;
struct Unit;
class Town;
struct Squad;

/// Someone who lives in the town.
///
/// Three things grow with what they do. A skill, such as axe handling, opens classes. The
/// personal level says how experienced they are in all. The stats grow by chance, until
/// the highest personal level makes them final but for a few extra points.
struct Person : Fighter {
	enum Stage { RESTING, WALKING, WORKING, WAITING, FIGHTING, STANDING };

	Citizen *node = nullptr;
	Town *town = nullptr; // where they live
	int id = 0; // the same on every computer that plays this battle
	String title = "Citizen"; // the class, a key of "classes" in the rules
	String task = "idle"; // a key of "tasks" in the rules
	int stats[4] = {}; // health, strength, speed, defence
	int class_stats[4] = {}; // when they took their class. Opposite training never goes below.
	int level = 1; // the personal level
	double experience = 0; // on the way to the next level
	int extra_points = 0; // added to the stats since the highest level
	Dictionary skills; // name: [level, percent of the way to the next one]
	Dictionary past; // activity: days spent on it
	Dictionary learnt; // skill of a class: that class
	String traits;
	double school_days = 0; // more than 0 while at school
	bool sent = false; // to school, but not by the player
	Unit *unit = nullptr; // that they belong to
	bool trains = false; // for the next class of their unit, one skill after the other
	Squad *squad = nullptr; // whom they fight together with
	int role = -1; // in a battle, one of Squad::Role. Below 0 their weapon says it.
	bool formed = false; // they stand with their squad now, and work again when it breaks up
	String book; // that they carry home
	String reads; // the book they read at school
	Item held, worn, armour; // in the hands, on the back and on the body
	bool keeps_item = false, keeps_armour = false; // the player gave it to them
	Source *chosen_source = nullptr; // the player sent them there. They look for work near it.
	Place *chosen_place = nullptr;
	Person *guarded = nullptr; // on patrol: whom they stay with
	std::vector<Vector3> patrol_stops; // on patrol: they go round these, the first is where they began
	size_t patrol_next = 0; // the stop they go to
	bool on_walls = false; // on patrol: on top of the wall of chosen_place and all that is linked to it
	BorderPart border_part; // on patrol without all these: the part of the border they are in charge of
	int border_next = -1; // the stop on it that they go to. Below 0 they still have to choose one.
	String earlier_task; // they go back to it after a building or an order. Empty when there is none.
	Source *earlier_source = nullptr;
	Place *earlier_place = nullptr;
	String last_task; // before they were stopped
	Source *last_source = nullptr;
	Place *last_place = nullptr;
	bool last_on_walls = false;
	bool ready = false; // for a new class. Looked up again as time goes on.
	bool gone = false; // dead. Kept, because a screen may still show them.

	/// Somewhere to go, and what to work at there.
	struct Step {
		Vector3 goal;
		Source *source = nullptr;
		Place *place = nullptr;
		bool patrol = false; // a stop of a patrol
	};

	std::vector<Step> steps; // that the player gave them for later

	// What they are doing at this moment. Not saved: people decide again.
	bool has_begun = false; // got to work at their task, or found that they can't
	Source *last_used = nullptr; // where they worked last at their task
	Stage stage = RESTING;
	double seconds = 0; // left of this stage
	double rate = 1; // how fast they work
	Vector3 home, facing; // where they idle, and what they look at while working
	Vector3 wall_behind; // on a wall: the end of the piece that they came from
	bool inside = false; // in a building, so nobody sees them
	bool in_open = false; // inside means at a machine that hides nobody
	bool runs = false; // home, from an enemy
	bool was_told = false; // to fight, so they go on until there is no enemy left
	Vector3 post; // where they began to fight, and don't go too far from
	Vector3 slot, spot; // in formation: their place seen from the front of the squad, and where that is now
	bool on_own = false; // in formation, but the player told them something else for now
	bool walled = false, steadied = false; // behind a shield wall, and beside others
	bool flanks = false, baits = false; // goes round the enemy, or draws them in
	int detour = 0; // the corner on the way round. 3 when they are behind the enemy
	double steps_back = 0, back_again = 0; // seconds that an archer steps back, and until they can again
	bool recovers = false; // fell back, and stays away until their wounds are better
	bool cuts = false; // takes meat, with a knife
	bool at_once = false; // on the way to what the player just told them. Even their load comes later.
	bool breaks_off = false; // that order took them out of a fight, so they don't hit back
	bool put_down = false; // their load lies beside them while they work
	bool delivering = false, gathering = false, refusing = false;
	String load; // the resource they carry
	int load_amount = 0;
	double skin = 0; // leather that comes with the meat they carry
	Source *source = nullptr;
	Place *place = nullptr;
	Place *store = nullptr; // where they bring their load
	Order *order = nullptr; // that they forge
	String trouble; // why they wait

	SubViewport *portrait = nullptr;
	Citizen *model = nullptr; // in the portrait
	Camera3D *painter = nullptr;

	Node3D *get_body() const override { return node; }
	double get_stat(int stat) const override;
	bool can_be_hurt() const override { return !gone && (!inside || in_open); }
	double get_open_defence() const override;
	Person *as_person() override { return this; }
	Town *get_side() const override { return town; }

	/// On top of a wall or a ladder, where only arrows and those with wings come.
	bool is_up() const { return !inside && get_position().y > 0.3; }

	bool is_idle() const { return task == "idle" && school_days <= 0 && !gone && !enemy && !formed && !recovers; }
	PersonClass get_class() const { return PersonClass::find(title); }
	bool is_scholar() const { return title == "Scholar" || title == "Administrator"; }

	int get_skill_level(const String &skill) const;
	double get_skill_percent(const String &skill) const;
	/// How many percent of a level this skill gains in a day.
	double get_skill_speed(const String &skill, const String &activity) const;
	bool is_at_highest_level() const;
	/// How far they are to the next personal level, in percent.
	double get_level_percent() const;
	/// The points that a stat gains in a day of an activity, on average. Below 0 when it falls.
	double get_stat_speed(int stat, const String &activity) const;

	/// What they learnt does this much, such as 0.15 more "work". Adds the traits that do the same.
	double get_bonus(const char *effect) const;

	/// What their skill makes of a weapon. 1 for a tool.
	double get_weapon_factor(const Item &item) const;
	/// How well they work or hit with an item in their hands, for a share that says how well it suits.
	/// With a weapon it also depends on their skill.
	double get_use(const Dictionary &uses) const;

	/// How they fight with what they hold, or by hand: an entry of "weapons" in data/creatures.json.
	Dictionary get_weapon() const;
	/// What one blow or shot of theirs does to someone without defence.
	double get_damage(const Dictionary &weapon) const { return get_damage(weapon, held); }
	double get_damage(const Dictionary &weapon, const Item &item) const;
	/// How far they hit or shoot with it. Better bows and more skill shoot farther.
	double get_reach(const Dictionary &weapon) const { return get_reach(weapon, held); }
	double get_reach(const Dictionary &weapon, const Item &item) const;
	/// Whether they fight back when they are hurt, and help others. The rest run home.
	bool is_brave() const;
	bool is_soldier() const;

	/// What it takes to use an item and they don't have, such as "Needs 30 strength". Empty when they can.
	String find_missing_for(const Item &item) const;

	/// Lets them do something for a while. boost makes only the skill grow faster,
	/// and experience_share counts for the personal level.
	/// Returns true when a level rose or a skill of the class was learnt, and tells about the latter.
	bool practise(const String &activity, const String &skill, double days, double boost, double experience_share, const Ref<RandomNumberGenerator> &random, String &news);
	/// The classes they can go on to, the nearest first. For a citizen only those they have begun to learn for.
	std::vector<PersonClass> get_next_classes() const;
	bool has_skills_for(const PersonClass &next) const;
	void take_class(const PersonClass &next, const Ref<RandomNumberGenerator> &random, String &news);
	/// The chance of each skill that they don't know yet, when their class learns one.
	std::vector<double> get_lesson_chances() const;
	/// Gives someone new their stats: enough health for their class, and the rest by chance.
	void spread_points(int points, const Ref<RandomNumberGenerator> &random);
	/// Brings the stats of a save from before 2026-12-26 to the size they have now.
	void enlarge_old_stats();
	/// Sets what a save from before the personal levels does not have.
	void guess_level();

	/// "an archer", "a miner"
	static String begin_sentence(const String &text);
	static String with_article(const String &name);

private:
	bool gain_experience(double amount);
	bool learn_lessons(const Ref<RandomNumberGenerator> &random, String &news);
};

} // namespace godot
