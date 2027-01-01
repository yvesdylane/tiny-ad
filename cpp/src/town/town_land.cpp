// The land around the town on the maps that a new game is played on: its forests, bushes, deposits and grass.
#include "rules/rules.h"
#include "town/town.h"

#include <algorithm>

using namespace godot;

namespace {

const float PIECE = 100 * 100; // the land that the numbers of a map count for
const float BETWEEN_TREES = 4.7; // so that people can walk through a forest
const float ROUND_PART = 0.47; // of the size of the map. Everything is inside this circle.

const float TOWN_ROOM = 80; // between where a town begins and that circle

} // namespace

/// Reads what the player chose for a new game, or what a saved one was begun with.
void Town::choose_map(const Dictionary &choice, const Dictionary &saved) {
	land = saved.is_empty() ? choice.duplicate() : Dictionary(saved.get("land", Dictionary())).duplicate();
	if (!land.has("map")) {
		return; // a story from when there was only one small map
	}
	Dictionary map = Dictionary(Rules::get("maps").get(land["map"], Dictionary())).duplicate();
	Dictionary towns = Dictionary(map.get("towns", Dictionary())).duplicate(true);
	const Array peoples = towns.keys();
	for (int i = 0; i < peoples.size(); i++) {
		Array stages = towns[peoples[i]];
		for (int k = 0; k < stages.size(); k++) {
			stages[k] = MIN((int)stages[k] + (int)start.get("towns_grown", 0), 3);
		}
	}
	map["towns"] = towns;
	map.merge(Dictionary(map.get("with", Dictionary())).get(start_name, Dictionary()), true);
	if (!land.has("size")) {
		land["size"] = (int)map["size"] + (int)start.get("more_land", 0);
		land["seed"] = random->randi();
		const Array begin = map.get("begin", Array::make(0, 0)); // on any side, so that no two games are the same
		const float size = land["size"], away = MIN(size * random->randf_range(begin[0], begin[1]), size * ROUND_PART - TOWN_ROOM);
		if (map.has("players")) {
			land["sides"] = map["players"];
		}
		land["begin"] = Vector3(away, 0, 0).rotated(Vector3(0, 1, 0), random->randf_range(0, Math::TAU));
	}
	start["map_size"] = land["size"];
	start["creatures"] = map.get("creatures", Dictionary());
	start["towns"] = map["towns"];
	start["land"] = map.get("land", Dictionary());
	start["wall"] = map.get("wall", 0);
}

bool Town::is_on_map(const Vector3 &place, float share) const {
	const float reach = get_map_size() * share;
	return is_round() ? Vector2(place.x, place.z).length() < reach : MAX(Math::abs(place.x), Math::abs(place.z)) < reach;
}

Vector3 Town::keep_on_map(const Vector3 &place, float share) const {
	const float reach = get_map_size() * share;
	return is_round() ? Vector3(place.x, 0, place.z).limit_length(reach) : Vector3(CLAMP(place.x, -reach, reach), 0, CLAMP(place.z, -reach, reach));
}

/// Plants everything that people can take from. It is saved, so this happens only once.
void Town::grow_land() {
	const Dictionary rules = start.get("land", Dictionary());
	if (!is_round() || rules.is_empty()) {
		return;
	}
	const float inner = start["land_from"], outer = get_map_size() * ROUND_PART;
	const float pieces = Math::PI * (outer * outer - inner * inner) / PIECE;
	std::vector<Vector3> taken; // what is there already, or was planted here
	for (const std::unique_ptr<Source> &source : sources) {
		taken.push_back(source->node->get_position());
	}
	const Vector3 town = get_beginning();
	const bool shared = ground->towns.size() > 1; // then each half is the other one turned round, so that it is the same for both
	const auto find_spot = [&]() { // anywhere on the map
		return Vector3(outer * Math::sqrt(random->randf()), 0, 0).rotated(Vector3(0, 1, 0), random->randf_range(0, Math::TAU));
	};
	const auto has_room_at = [&](const Vector3 &spot, float apart) {
		for (const Town *one : ground->towns) {
			const Vector3 begin = one->get_beginning();
			if ((Math::abs(spot.x - begin.x) < 7 && spot.z < begin.z) || spot.distance_to(begin) <= inner) { // on its road, or in it
				return false;
			}
		}
		return spot.length() < outer && std::none_of(taken.begin(), taken.end(), [&](const Vector3 &other) { return Math::abs(other.x - spot.x) < apart && other.distance_to(spot) < apart; });
	};
	const auto has_room = [&](const Vector3 &spot, float apart) {
		return has_room_at(spot, apart) && (!shared || (spot.length() * 2 > apart && has_room_at(-spot, apart)));
	};
	const auto plant = [&](const String &kind, const Vector3 &spot) {
		const int variant = 1 + random->randi() % 3;
		const float turn = random->randf_range(0, Math::TAU);
		for (const Vector3 &place : { spot, -spot }) {
			add_nature(kind, variant, place, turn + (place == spot ? 0 : Math::PI));
			taken.push_back(place);
			if (!shared) {
				break;
			}
		}
	};
	const float part = shared ? 0.5 : 1; // everything is planted twice
	// Deposits come first, as they need the most room, and one of each is never far.
	for (const char *kind : { "stone", "iron" }) {
		const int count = Math::ceil((int)rules[kind] * part);
		for (int i = 0; i < count; i++) {
			for (int tries = 0; tries < 60; tries++) {
				const float far = Math::lerp(inner, outer, MIN((i + 1.5f) / count, 1.0f));
				const Vector3 spot = i < 2 ? town + Vector3(random->randf_range(inner, far), 0, 0).rotated(Vector3(0, 1, 0), random->randf_range(0, Math::TAU)) : find_spot();
				if (has_room(spot, tries < 40 ? 30 : 12)) {
					plant(String(kind) + "_deposit", spot);
					break;
				}
			}
		}
	}
	for (int i = 0; i < (int)(pieces * part * (double)rules["bushes"]); i++) {
		const Vector3 middle = find_spot();
		for (int k = random->randi_range(3, 6); k > 0; k--) {
			const Vector3 spot = middle + Vector3(random->randf_range(1, 8), 0, 0).rotated(Vector3(0, 1, 0), random->randf_range(0, Math::TAU));
			if (has_room(spot, 4)) {
				plant("berry_bush", spot);
			}
		}
	}
	const Array kinds = rules["kinds"], trees = rules["trees"];
	const auto find_kind = [&]() { return (String)kinds[random->randi() % kinds.size()]; };
	for (int i = 0; i < (int)(pieces * part * (double)rules["forests"]); i++) {
		const Vector3 middle = find_spot();
		const int count = random->randi_range(trees[0], trees[1]);
		const float width = BETWEEN_TREES * 0.8 * Math::sqrt((float)count), turn = random->randf_range(0, Math::PI), flat = random->randf_range(0.6, 1);
		for (int k = 0; k < count; k++) {
			for (int tries = 0; tries < 8; tries++) { // a long or round one, closer in its middle
				const Vector3 from = Vector3(width * Math::pow(random->randf(), 0.6), 0, 0).rotated(Vector3(0, 1, 0), random->randf_range(0, Math::TAU));
				const Vector3 spot = middle + Vector3(from.x / flat, 0, from.z * flat).rotated(Vector3(0, 1, 0), turn);
				if (has_room(spot, BETWEEN_TREES)) {
					plant(find_kind(), spot);
					break;
				}
			}
		}
	}
	for (int i = 0; i < (int)(pieces * part * (double)rules["single"]); i++) {
		if (const Vector3 spot = find_spot(); has_room(spot, 8)) {
			plant(find_kind(), spot);
		}
	}
	change_land(false);
}

/// Grass, stones and old stumps. Nobody takes from them, so only the seed is saved.
void Town::strew_scenery() {
	if (!is_round()) {
		return;
	}
	Ref<RandomNumberGenerator> same;
	same.instantiate();
	same->set_seed(land["seed"]);
	const float inner = start["land_from"], outer = get_map_size() * ROUND_PART;
	const float pieces = Math::PI * (outer * outer - inner * inner) / PIECE;
	const Vector3 town = get_beginning();
	const float least = town == Vector3() ? inner : 0; // so that older stories keep theirs
	const struct {
		const char *kind;
		float count;
	} KINDS[] = { { "grass", 14 }, { "rock", 0.7 }, { "tree_stump", 0.5 } };
	for (const auto &one : KINDS) {
		for (int i = 0; i < (int)(pieces * one.count); i++) {
			NatureObject *node = memnew(NatureObject);
			node->set_kind(one.kind);
			node->set_variant(1 + same->randi() % 2);
			const float away = Math::sqrt(same->randf_range(least * least, outer * outer));
			node->set_position(Vector3(away, 0, 0).rotated(Vector3(0, 1, 0), same->randf_range(0, Math::TAU)));
			node->set_rotation(Vector3(0, same->randf_range(0, Math::TAU), 0));
			if (get_distance_to_towns(node->get_position()) < inner) { // the scene has its own there
				memdelete(node);
				continue;
			}
			world->add_child(node);
		}
	}
	change_land(false);
}
