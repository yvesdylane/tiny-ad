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

void LinkCheck::begin(const String &start, const Dictionary &choice, int side, const String &computer) {
	first = memnew(Town);
	first->all_known = true;
	first->begin(start, Dictionary(), choice);
	add_child(first);
	own = first->ground->towns[side];
	if (own != first) {
		first->set_viewed(false);
		own->set_viewed(true);
	}
	for (Town *town : first->ground->towns) {
		town->set_computer(computer);
	}
}

void LinkCheck::play(const String &computer) {
	begin(link.get_start(), link.get_choice(), link.is_host() ? 0 : 1, computer);
	link.play(own);
}

void LinkCheck::play_alone(const String &start, const Dictionary &choice, int side, const String &computer) {
	begin(start, choice, side, computer);
}

void LinkCheck::pass_turn(int steps) {
	for (int i = 0; i < steps; i++) {
		first->advance(1 / 60.0);
	}
}

void LinkCheck::give_to(int side, const Array &order) {
	orders::carry_out(first->ground->towns[side], order);
}

void LinkCheck::look_from(int side) {
	own = first->ground->towns[side];
}

PackedStringArray LinkCheck::describe() const {
	PackedStringArray lines = { "chance " + String::num_int64(first->ground->random->get_state()) };
	for (const Town *town : first->ground->towns) {
		for (const std::unique_ptr<Person> &person : town->people) {
			lines.push_back(vformat("person %d %s %s at %s health %s enemy %s", person->id, person->title, town->describe(person.get()), person->get_position(), person->health, person->enemy ? person->enemy->get_position() : Vector3()));
		}
		for (const std::unique_ptr<Place> &place : town->places) {
			lines.push_back(vformat("place %d %s harm %s work %s", place->id, place->node->get_kind(), place->harm, place->work_left));
		}
		lines.push_back(vformat("stock %s", town->stock));
	}
	for (const std::unique_ptr<Creature> &creature : first->creatures) {
		lines.push_back(vformat("%s at %s stage %d health %s", creature->kind->name, creature->get_position(), (int)creature->stage, creature->health));
	}
	return lines;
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
	ClassDB::bind_method(D_METHOD("play_alone", "start", "choice", "side", "computer"), &LinkCheck::play_alone);
	ClassDB::bind_method(D_METHOD("pass_turn", "steps"), &LinkCheck::pass_turn);
	ClassDB::bind_method(D_METHOD("give_to", "side", "order"), &LinkCheck::give_to);
	ClassDB::bind_method(D_METHOD("look_from", "side"), &LinkCheck::look_from);
	ClassDB::bind_method(D_METHOD("describe"), &LinkCheck::describe);
}
