#pragma once

#include "game/link.h"

#include <godot_cpp/classes/node3d.hpp>

#include <memory>

namespace godot {

/// Lets tests/check_link.gd play a battle between two copies of the game without screens. Only in debug builds.
class LinkCheck : public Node3D {
	GDCLASS(LinkCheck, Node3D)

public:
	void host(const String &start, const Dictionary &choice);
	void join(const String &address);
	/// Reads what has come. state is "alone", "hosting", "joining", "met" or "playing".
	Dictionary poll(double delta);
	void start();
	/// Begins the battle that both agreed on. The computer gives orders too, for both towns, when there is a level.
	void play(const String &computer);
	void advance(double delta);
	/// An order as in town/orders.h, for the own town.
	void give(const Array &order);
	/// The numbers that orders use.
	Dictionary look() const;
	void leave();

	/// The same battle without a link, seen from one side. Two copies must have the same one, also with different sides.
	void play_alone(const String &start, const Dictionary &choice, int side, const String &computer);
	void pass_turn(int steps);
	/// An order for one of the two towns.
	void give_to(int side, const Array &order);
	void look_from(int side);
	/// Everything that measure_state() counts, to find what differs.
	PackedStringArray describe() const;

protected:
	static void _bind_methods();

private:
	void begin(const String &start, const Dictionary &choice, int side, const String &computer);

	Link link;
	Town *first = nullptr, *own = nullptr;
};

} // namespace godot
