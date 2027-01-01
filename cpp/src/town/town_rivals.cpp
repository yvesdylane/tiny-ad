// Two towns on one map: what they share, and how they fight each other.
#include "town/computer_player.h"
#include "town/town.h"
#include "rules/rules.h"

#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/templates/hashfuncs.hpp>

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

std::vector<Place *> Town::get_own_places() const {
	std::vector<Place *> all;
	for (const std::unique_ptr<Place> &place : places) {
		all.push_back(place.get());
	}
	return all;
}

/// Of both sides.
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

Town *Town::get_rival() const {
	for (Town *town : ground->towns) {
		if (town != this) {
			return town;
		}
	}
	return nullptr;
}

/// As far from the middle of the map as the first one, and with the same people and things.
Town::~Town() = default;

/// An empty level leaves the town to a person.
void Town::set_computer(const String &level) {
	computer = level.is_empty() ? nullptr : std::make_unique<ComputerPlayer>(this, level);
}

void Town::found_rival(const Dictionary &choice) {
	Town *other = memnew(Town(ground));
	add_child(other);
	other->all_known = all_known;
	Dictionary same = land.duplicate();
	same["begin"] = -get_beginning();
	other->set_start(start_name, Dictionary(), same);
	const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load(start["scene"]);
	Node3D *model = Object::cast_to<Node3D>(scene->instantiate());
	other->settle(model, Dictionary());
	memdelete(model);
	for (const std::unique_ptr<Person> &person : people) { // now that there are two sides
		dress(person.get());
	}
	other->viewed = false;
	other->set_computer(choice.get("computer", ""));
}

bool Town::is_of_rival(const Vector3 &place) const {
	const Town *other = get_rival();
	return other && other->territory.has(place) && !territory.has(place);
}

bool Town::is_claimed(const Vector3 &place) const {
	return std::any_of(ground->towns.begin(), ground->towns.end(), [&](const Town *town) { return town->territory.has(place); });
}

Town *Town::find_nearest_town(const Vector3 &place) const {
	return *std::min_element(ground->towns.begin(), ground->towns.end(), [&](const Town *a, const Town *b) { return a->get_beginning().distance_to(place) < b->get_beginning().distance_to(place); });
}

float Town::get_distance_to_towns(const Vector3 &place) const {
	return find_nearest_town(place)->get_beginning().distance_to(place);
}

/// Each creature minds the people of one town at a time: whom it fights, where it was sent, or who is the nearest.
void Town::share_creatures() {
	if (ground->towns.size() < 2) {
		return;
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		Town *side = creature->stage == Creature::FIGHTING && creature->enemy ? creature->enemy->get_side() : nullptr;
		side = side || !creature->target ? side : creature->target->town;
		if (!side && !creature->group->base && !creature->group->raids && creature->stage != Creature::SCOUTING && creature->stage != Creature::DEAD) {
			float least = 60;
			for (const Person *person : get_all_people()) {
				if (const float away = person->get_position().distance_to(creature->get_position()); away < least && person->can_be_hurt()) {
					least = away;
					side = person->town;
				}
			}
		}
		creature->town = side ? side : creature->group->town;
	}
}

// How they fight

std::vector<Fighter *> Town::find_rivals(const Vector3 &near, float reach) const {
	std::vector<Fighter *> found;
	const Town *other = get_rival();
	if (!other) {
		return found;
	}
	for (const std::unique_ptr<Person> &person : other->people) {
		if (person->can_be_hurt() && person->get_position().distance_to(near) < reach) {
			found.push_back(person.get());
		}
	}
	for (const std::unique_ptr<Place> &place : other->places) {
		if (is_machine(place.get()) && place->get_position().distance_to(near) < reach) {
			found.push_back(place.get());
		}
	}
	return found;
}

Place *Town::find_rival_place(const Vector3 &near, float reach) const {
	const Town *other = get_rival();
	Place *best = nullptr;
	for (size_t i = 0; other && i < other->places.size(); i++) {
		Place *place = other->places[i].get();
		if (const float away = get_nearest_wall(place, near).distance_to(near); away < reach && get_health(place) > 0) {
			reach = away;
			best = place;
		}
	}
	return best;
}

/// A sword does little to a wall, and a ram a lot. Those who can come to defend it.
void Town::hurt(Place *place, const Hit &hit, Fighter *by) {
	const Dictionary hits = Rules::get("monster_towns")["hits"];
	if (by) {
		by->quiet = 0;
	}
	Person *person = by ? by->as_person() : nullptr;
	Fighter *enemy = person && person->inside ? (Fighter *)person->place : by; // the crew of a machine is safe inside
	if (enemy && enemy->can_be_hurt() && enemy->get_side() != this) {
		call_help(place->get_position(), enemy);
	}
	if (alarm_quiet <= 0 && get_health(place) > 0) {
		tell("Enemies attack your " + String(Rules::get_building(place->node->get_kind())["name"]).to_lower());
		alarm_quiet = Rules::get("fighting")["alarm_every"];
	}
	damage(place, hit.points * 100 / (100 + place->get_stat(Fighter::DEFENCE)) * (double)hits.get(hit.weapon, hits["other"]));
	if (place->gone && person) {
		person->town->beat_rival(place);
	}
}

/// What a town learns from a won fight against the other one.
void Town::beat_rival(Fighter *who) {
	raise_field_by_making("military", who->as_person() ? "enemy" : "enemy building");
	comfort(Dictionary(Rules::get("morale")["enemy_town"])["beaten"]);
}

// What the player sees of it

const Color RED = Color(0.72, 0.08, 0.06); // as strong as the blue of the first town

Color Town::get_color() const {
	return is_first() ? Color(0.3, 0.5, 1.0) : Color(1.0, 0.25, 0.2);
}

/// Clothes show the side, as in 0 A.D. Not in a story, where there is only one.
void Town::dress(Person *person) const {
	if (!get_rival()) {
		return;
	}
	const float shade = 0.75 + person->id % 5 * 0.08; // so that they don't look all the same
	person->node->set_team_color(is_first() ? person->node->get_team_color() : RED);
	person->node->set_clothes_color(is_first() ? Color(0.16, 0.28, 0.72) * shade : Color(0.72, 0.13, 0.11) * shade);
}

/// The flags and banners of the second town are red.
void Town::dress(Building *building) const {
	if (!is_first()) {
		building->set_team_color(RED);
	}
}

/// Whether the player can see someone of this town there.
bool Town::is_in_view(const Vector3 &place) const {
	const Town *other = get_rival();
	return viewed || !other || other->exploration.is_seen(place);
}

void Town::set_viewed(bool value) {
	viewed = value;
	if (viewed) {
		for (const std::unique_ptr<Person> &person : people) {
			person->node->set_visible(!person->inside || person->in_open);
		}
		for (const std::unique_ptr<Place> &place : places) {
			place->node->set_layers(1);
		}
		update_sight();
	}
}

/// People of the other town are there only while someone sees them. Its buildings stay where they were found.
void Town::show_rivals() {
	Town *other = get_rival();
	if (!other) {
		return;
	}
	for (const std::unique_ptr<Person> &person : other->people) {
		person->node->set_visible((!person->inside || person->in_open) && exploration.is_seen(person->get_position()));
	}
	bool wall = false;
	for (const std::unique_ptr<Place> &place : other->places) {
		place->discovered = place->discovered || exploration.is_seen(get_nearest_wall(place.get(), get_beginning())) || exploration.is_seen(place->get_position());
		const bool shown = is_machine(place.get()) ? exploration.is_seen(place->get_position()) : place->discovered;
		place->node->set_layers(shown ? 1 : 4);
		wall = wall || (shown && place->node->is_wall());
	}
	if (other->posts) {
		other->posts->set_visible(wall);
	}
}

std::vector<Fighter *> Town::get_seen_rivals() const {
	std::vector<Fighter *> seen;
	if (const Town *other = get_rival()) {
		for (const std::unique_ptr<Person> &person : other->people) {
			if (person->can_be_hurt() && person->node->is_visible()) {
				seen.push_back(person.get());
			}
		}
		for (const std::unique_ptr<Place> &place : other->places) {
			const bool shown = is_machine(place.get()) ? exploration.is_seen(place->get_position()) : place->discovered;
			if (shown && !place->gone) {
				seen.push_back(place.get());
			}
		}
	}
	return seen;
}

/// A number that is the same on two computers as long as they play the same battle.
int64_t Town::measure_state() const {
	uint32_t sum = hash_murmur3_one_64(random->get_state());
	const auto add = [&](const Fighter *one) {
		const Vector3 here = one->get_position();
		sum = hash_murmur3_one_float(here.x, hash_murmur3_one_float(here.z, hash_murmur3_one_double(one->health, sum)));
	};
	for (const Town *town : ground->towns) {
		for (const std::unique_ptr<Person> &person : town->people) {
			add(person.get());
		}
		for (const std::unique_ptr<Place> &place : town->places) {
			sum = hash_murmur3_one_double(place->harm, hash_murmur3_one_double(place->work_left, sum));
		}
		for (const char *name : RESOURCES) {
			sum = hash_murmur3_one_32((int)town->stock[name], sum);
		}
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		add(creature.get());
	}
	return sum;
}
