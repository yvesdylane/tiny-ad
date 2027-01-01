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

protected:
	static void _bind_methods();

private:
	Link link;
	Town *first = nullptr, *own = nullptr;
};

} // namespace godot
