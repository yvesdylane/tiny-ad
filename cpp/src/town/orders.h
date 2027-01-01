#pragma once

#include "town/town.h"

/// Everything that a player can tell a town, as plain values: the name of the order and what it is about.
/// People and buildings go by their id, which is the same on every computer that plays a battle. So an order
/// can be carried out at once, or sent to a friend first and carried out by both at the same moment.
///
/// A new order needs an entry in orders.cpp. It has to check all it gets there: time may have passed, and a
/// friend's computer may send anything.
namespace orders {

using namespace godot;

inline Variant pack(const Variant &value) { return value; }
inline Variant pack(const String &value) { return value; }
inline Variant pack(const char *value) { return String(value); }
inline Variant pack(const Vector3 &value) { return value; }
inline Variant pack(int value) { return value; }
inline Variant pack(bool value) { return value; }
inline Variant pack(float value) { return value; }
inline Variant pack(double value) { return value; }
inline Variant pack(const Person *person) { return person ? person->id : -1; }
inline Variant pack(const Place *place) { return place ? place->id : -1; }
inline Variant pack(const Item &item) { return Array::make(item.kind, item.level); }
inline Variant pack(const BorderPart &part) { return Array::make(part.town, part.from, part.span); }
Variant pack(const std::vector<Person *> &group);
Variant pack(const std::vector<Place *> &group);

/// What has no id goes by its place in the list of the town.
template <class T>
int find_number(const std::vector<std::unique_ptr<T>> &list, const T *one) {
	for (size_t i = 0; i < list.size() && one; i++) {
		if (list[i].get() == one) {
			return i;
		}
	}
	return -1;
}
Variant pack_enemies(const Town *town, const std::vector<Fighter *> &enemies);

const int NONE = -1; // no person, building or resource

template <class... A>
Array make(const char *name, const A &...about) {
	Array order;
	order.push_back(name);
	(order.push_back(pack(about)), ...);
	return order;
}

/// Does nothing when the order makes no sense or is not possible any more. Returns false when it is no order at all.
bool carry_out(Town *town, const Array &order);

/// Gives an order to the player's town: at once, or through the friend who plays against them.
void send(Town *town, const Array &order);
template <class... A>
void give(Town *town, const char *name, const A &...about) {
	send(town, make(name, about...));
}

} // namespace orders
