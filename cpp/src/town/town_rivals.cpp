// Two towns on one map: what they share, and how they fight each other.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

Ground::Ground() = default;
Ground::~Ground() = default;

Town::Town() :
		Town(std::make_shared<Ground>()) {}

Town::Town(const std::shared_ptr<Ground> &shared) :
		ground(shared), sources(shared->sources), groups(shared->groups), creatures(shared->creatures), dwellings(shared->dwellings), rubble(shared->rubble), random(shared->random), world(shared->world) {
	if (random.is_null()) { // not in Ground(), as no other object can be made before the base of this one
		random.instantiate();
		random->randomize();
	}
	ground->towns.push_back(this);
}

double Place::get_stat(int stat) const {
	return stat == HEALTH ? town->get_health(this) : stat == DEFENCE ? (double)Rules::get("monster_towns")["defence"] : 0;
}

double Place::get_health_share() const {
	return town->get_health_share(this);
}

/// Long walls are thin, and from the corner of a house its middle is farther away.
float Place::get_girth() const {
	const Vector2 plot = Town::get_plot(node);
	return node->is_line() ? plot.y / 2 + 0.5f : plot.length() / 2;
}

std::vector<Place *> Town::get_all_places() const {
	std::vector<Place *> all;
	for (const Town *town : ground->towns) {
		for (const std::unique_ptr<Place> &place : town->places) {
			all.push_back(place.get());
		}
	}
	return all;
}

std::vector<Person *> Town::get_all_people() const {
	std::vector<Person *> all;
	for (const Town *town : ground->towns) {
		for (const std::unique_ptr<Person> &person : town->people) {
			all.push_back(person.get());
		}
	}
	return all;
}

void Town::change_land(bool map_too) {
	for (Town *town : ground->towns) {
		town->paths_changed = true;
		town->map_changed = town->map_changed || map_too;
	}
}

void Town::change_map() {
	for (Town *town : ground->towns) {
		town->map_changed = true;
	}
}
