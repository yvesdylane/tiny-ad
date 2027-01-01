#pragma once

#include <godot_cpp/classes/node3d.hpp>

namespace godot {

class Town;

/// Lets tests/check_town.gd try the rules of a town without screens. Only in debug builds.
/// People and buildings are named by their number, as in the saved town.
class TownCheck : public Node3D {
	GDCLASS(TownCheck, Node3D)

public:
	void begin(const String &start, const Dictionary &saved, const Dictionary &choice);
	Dictionary save() const;
	bool is_known(const Vector3 &place) const;
	void pass_days(double days);
	/// Goes on with the other town of a battle between two.
	void change_side();
	/// Lets the computer play this town.
	void set_computer(const String &level);
	int64_t measure_state() const;
	/// They attack someone of the other town, by their number, or a building of it.
	void attack_rival(const PackedInt32Array &group, int person, int place);

	void set_field(const String &field, int level, double percent);
	void raise_field(const String &field, double points);
	/// Changes the class, the skills or the stats.
	void set_person(int number, const Dictionary &values);
	void set_task(const PackedInt32Array &group, const String &task);
	void send(const PackedInt32Array &group, int place);
	/// Sends them to a tree, bush, deposit or animal, by its name in the scene.
	void send_to_source(const PackedInt32Array &group, const String &name);
	void gather(const PackedInt32Array &group, const Vector3 &goal);
	void patrol(const PackedInt32Array &group, const Vector3 &goal);
	/// Sends them up on a wall, by its number.
	void patrol_wall(const PackedInt32Array &group, int place, bool later);
	/// How many guards a wall has, and how many have room on all that is linked to it.
	Array look_at_wall(int place) const;
	void send_to_school(int number, int days);
	void call_back(int number);
	/// Makes a unit, and returns its place in the list of the saved town.
	int form_unit(const String &line, const PackedInt32Array &group);
	void join(const PackedInt32Array &group, int unit);
	void leave_units(const PackedInt32Array &group);
	void set_path(int unit, int path);
	void train(const PackedInt32Array &group);
	/// Groups that fight together. what has some of "formation", "behaviour", "plan", "role" and "on_call".
	void fight_together(const PackedInt32Array &group, const Dictionary &what);
	void march(const PackedInt32Array &group, const Vector3 &goal, bool drawn, float turn, float width);
	void fall_back(const PackedInt32Array &group);
	void back_to_work(const PackedInt32Array &group);
	/// They attack the living creature of this kind that is nearest to them.
	void attack_kind(const PackedInt32Array &group, const String &kind);
	double compare(const PackedInt32Array &group, const String &kind) const;
	void set_alarm(int level);
	/// One hit on someone, from a creature that stands at this place.
	void strike_person(int number, const Vector3 &from, const String &weapon, double points);
	void turn_person(int number, float turn);
	void set_auto_school(const String &field, bool goes);
	/// Returns what is missing, or nothing when it stands now, finished at once.
	String build(const String &kind, const Vector3 &position, int level, bool finish);
	/// The same for a wall, fence or pavement.
	String draw(const String &kind, const Vector3 &from, const Vector3 &to, bool finish);
	/// Buys a young animal for a pen. Returns what is missing.
	String raise(int place, const String &kind);
	/// Changes one deal at the market. Returns what is missing.
	String exchange(const String &give, const String &take);
	void add_book(const String &book, const Vector3 &position);
	/// Sends them all for the book that lies at a place. Only one goes.
	void fetch(const PackedInt32Array &group, const Vector3 &position);
	/// Returns what is missing.
	String read(const String &book);
	/// 0 by itself, 1 open, 2 closed.
	void set_gate_order(int place, int order);
	/// Puts an enemy somewhere, who goes for someone.
	void bring_enemy(const String &kind, const Vector3 &position, int victim);
	void clear_enemies();
	/// Whether a place lies inside the border.
	bool is_mine(const Vector3 &position) const;
	/// Whether walls go all around the middle of the town.
	bool is_enclosed();
	bool can_walk(const Vector3 &from, const Vector3 &to);
	/// Puts a herd somewhere, that does what it wants.
	void add_herd(const String &kind, int count, const Vector3 &position);
	/// Kills those who search for the town.
	void kill_scouts();
	/// Lets the first living one of a kind go for the first living one of another.
	void set_on(const String &kind, const String &other);
	/// Lets a stone giant throw a rock at someone.
	void throw_rock(int victim);
	/// Makes a town of monsters around a place, at a stage from 1 to 3, with everyone who belongs there.
	void add_monster_town(const String &kind, int stage, const Vector3 &position);
	/// Kills all but some of a town of monsters. Its chief dies first.
	void thin_out(int town, int left);
	/// Hits every building of a kind in a town of monsters.
	void strike(int town, const String &what, const String &weapon, double points);
	/// Sends people to break the nearest building of a kind.
	/// One hit on the first living creature.
	void hit(const String &weapon, double points);
	void attack(const PackedInt32Array &group, int town, const String &what);
	/// Sends a machine to break the nearest building of a kind in a town of monsters.
	void besiege(int machine, int town, const String &what);
	void raid(int town);
	/// Hurts everyone who is on a raid.
	void hit_raiders(double points);
	/// Buys what a town of monsters offers.
	void trade(int town, int offer);
	void place_person(int number, const Vector3 &position);
	/// Returns what is missing, or nothing when its site stands there, or the machine itself.
	String make_machine(int workshop, const String &kind, bool finish);
	/// Sends a machine somewhere, or after the living creature with this number.
	void drive(int place, const Vector3 &goal, int creature);
	/// Kills someone.
	void kill(int number);
	String upgrade(int place, bool finish);
	String move(int place, const Vector3 &position, bool finish);
	void remove(int place, bool lost);
	/// Takes health from a building, which falls when nothing is left.
	void damage(int place, double points);
	String order(const String &kind, int level);
	String upgrade_item(int number);
	/// Numbers about the town, the people and the buildings that a saved town does not have.
	Dictionary look() const;

protected:
	static void _bind_methods();

private:
	Town *town = nullptr;
};

} // namespace godot
