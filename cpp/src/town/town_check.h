#pragma once

#include <godot_cpp/classes/node3d.hpp>

namespace godot {

class Town;

/// Lets tests/check_town.gd try the rules of a town without screens. Only in debug builds.
/// People and buildings are named by their number, as in the saved town.
class TownCheck : public Node3D {
	GDCLASS(TownCheck, Node3D)

public:
	void begin(const String &start, const Dictionary &saved);
	Dictionary save() const;
	void pass_days(double days);

	void set_field(const String &field, int level, double percent);
	void raise_field(const String &field, double points);
	/// Changes the class, the skills or the stats.
	void set_person(int number, const Dictionary &values);
	void set_task(const PackedInt32Array &group, const String &task);
	void send(const PackedInt32Array &group, int place);
	void send_to_school(int number, int days);
	/// Returns what is missing, or nothing when it stands now, finished at once.
	String build(const String &kind, const Vector3 &position, int level, bool finish);
	/// The same for a wall, fence or pavement.
	String draw(const String &kind, const Vector3 &from, const Vector3 &to, bool finish);
	/// Buys a young animal for a pen. Returns what is missing.
	String raise(int place, const String &kind);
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
