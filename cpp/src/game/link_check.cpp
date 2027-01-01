#include "game/link_check.h"
#include "town/orders.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void LinkCheck::host(const String &start, const Dictionary &choice) {
	link.host(start, choice);
}

void LinkCheck::join(const String &address) {
	link.join(address);
}

Dictionary LinkCheck::poll(double delta) {
	static const char *STATES[] = { "alone", "hosting", "joining", "met", "playing" };
	link.poll(delta);
	Dictionary now;
	now["state"] = STATES[link.get_state()];
	now["trouble"] = link.get_trouble();
	Array found;
	for (const Link::Found &one : link.get_found()) {
		found.push_back(Array::make(one.address, one.start, one.map, one.wealth, one.fits));
	}
	now["found"] = found;
	now["waiting"] = link.get_waiting();
	return now;
}

void LinkCheck::start() {
	link.start();
}

void LinkCheck::play(const String &computer) {
	first = memnew(Town);
	first->all_known = true;
	first->begin(link.get_start(), Dictionary(), link.get_choice());
	add_child(first);
	own = first->ground->towns[link.is_host() ? 0 : 1];
	if (own != first) {
		first->set_viewed(false);
		own->set_viewed(true);
	}
	for (Town *town : first->ground->towns) {
		town->set_computer(computer);
	}
	link.play(own);
}

void LinkCheck::advance(double delta) {
	link.advance(delta);
}

void LinkCheck::give(const Array &order) {
	orders::send(own, order);
}

Dictionary LinkCheck::look() const {
	Dictionary now;
	PackedInt64Array people, places;
	for (const std::unique_ptr<Person> &person : own->people) {
		people.push_back(person->id);
	}
	Array kinds;
	for (const std::unique_ptr<Place> &place : own->places) {
		places.push_back(place->id);
		kinds.push_back(place->node->get_kind());
	}
	now["people"] = people;
	now["places"] = places;
	now["kinds"] = kinds;
	now["sources"] = (int)own->sources.size();
	now["begins"] = own->get_beginning();
	now["day"] = own->day + own->day_time;
	now["tasks"] = own->count_working("wood");
	now["state"] = own->measure_state();
	now["ration"] = own->ration;
	now["stock"] = own->stock;
	return now;
}

void LinkCheck::leave() {
	link.leave();
}

void LinkCheck::_bind_methods() {
	ClassDB::bind_method(D_METHOD("host", "start", "choice"), &LinkCheck::host);
	ClassDB::bind_method(D_METHOD("join", "address"), &LinkCheck::join);
	ClassDB::bind_method(D_METHOD("poll", "delta"), &LinkCheck::poll);
	ClassDB::bind_method(D_METHOD("start"), &LinkCheck::start);
	ClassDB::bind_method(D_METHOD("play", "computer"), &LinkCheck::play);
	ClassDB::bind_method(D_METHOD("advance", "delta"), &LinkCheck::advance);
	ClassDB::bind_method(D_METHOD("give", "order"), &LinkCheck::give);
	ClassDB::bind_method(D_METHOD("look"), &LinkCheck::look);
	ClassDB::bind_method(D_METHOD("leave"), &LinkCheck::leave);
}
