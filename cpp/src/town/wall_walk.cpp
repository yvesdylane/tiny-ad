#include "town/wall_walk.h"

#include "rules/rules.h"
#include "town/town.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const float SAME_END = 1.0, IN_TOWER = 1.5; // how near an end is to another one, or to the middle of its tower
const float BELOW = 4; // how far someone may be from a piece that they stand on

Dictionary get_rules() {
	return Rules::get("wall_walk");
}

/// The height and the place across the wall of its walk, at the level of a piece.
Vector2 get_level(const char *name, const Place *place) {
	const Array levels = get_rules()[name];
	const Array values = levels[CLAMP(place->node->get_level(), 1, (int)levels.size()) - 1];
	return Vector2(values[0], values[1]);
}

} // namespace

WallWalk::WallWalk(const std::vector<std::unique_ptr<Place>> &places) {
	for (const std::unique_ptr<Place> &one : places) {
		Place *place = one.get();
		if (!place->built || place->gone || !place->node->is_wall()) {
			continue;
		}
		Piece piece;
		piece.place = place;
		piece.run = pieces.size();
		for (int k = 0; k < 2; k++) {
			const Vector3 end = place->node->get_position() + Vector3(place->node->get_length() * (k - 0.5), 0, 0).rotated(UP, place->node->get_rotation().y);
			auto here = std::find_if(joints.begin(), joints.end(), [&](const Joint &joint) { return joint.place.distance_to(end) < SAME_END; });
			if (here == joints.end()) {
				joints.push_back({ end });
				here = joints.end() - 1;
			}
			piece.joints[k] = here - joints.begin();
			here->pieces.push_back(pieces.size());
		}
		pieces.push_back(piece);
	}
	for (const std::unique_ptr<Place> &place : places) {
		if (!place->built || place->gone || place->node->get_kind() != "wall_tower") {
			continue;
		}
		for (Joint &joint : joints) {
			if (joint.place.distance_to(place->node->get_position()) < IN_TOWER) {
				joint.tower = place.get();
			}
		}
	}
	const auto link = [&](int a, int b) {
		const int from = pieces[a].run, to = pieces[b].run;
		for (Piece &piece : pieces) {
			piece.run = piece.run == from ? to : piece.run;
		}
	};
	for (const Joint &joint : joints) {
		for (const int piece : joint.pieces) {
			link(piece, joint.pieces[0]);
		}
	}
}

int WallWalk::find(const Place *place) const {
	for (size_t i = 0; i < pieces.size(); i++) {
		if (pieces[i].place == place) {
			return i;
		}
	}
	for (const Joint &joint : joints) {
		if (joint.tower == place && place) {
			return joint.pieces[0];
		}
	}
	return -1;
}

int WallWalk::find_under(const Vector3 &position) const {
	int best = -1;
	float least = BELOW;
	for (size_t i = 0; i < pieces.size(); i++) {
		const float half = get_length(i) / 2;
		const Vector3 top = get_top(i, CLAMP(get_x(i, position), -half, half));
		const float away = Vector2(top.x - position.x, top.z - position.z).length();
		if (away < least) {
			least = away;
			best = i;
		}
	}
	return best;
}

int WallWalk::get_room(int piece) const {
	double length = 0;
	for (size_t i = 0; i < pieces.size(); i++) {
		length += pieces[i].run == pieces[piece].run ? get_length(i) : 0.0f;
	}
	return MAX((int)(length / (double)get_rules()["apart"] + 0.1), 1);
}

float WallWalk::get_length(int piece) const {
	return pieces[piece].place->node->get_length();
}

Vector3 WallWalk::get_place(int piece, const Vector3 &inside) const {
	const Building *node = pieces[piece].place->node;
	return Vector3(node->get_position().x, 0, node->get_position().z) + inside.rotated(UP, node->get_rotation().y);
}

float WallWalk::get_x(int piece, const Vector3 &position) const {
	const Building *node = pieces[piece].place->node;
	return (position - node->get_position()).rotated(UP, -node->get_rotation().y).x;
}

Vector3 WallWalk::get_top(int piece, float x, float lane) const {
	const Place *place = pieces[piece].place;
	Vector2 walk = get_level("walls", place);
	if (place->node->get_kind() == "gate") { // steps lead from the height of the wall to its bridge
		const Vector2 bridge = get_level("gates", place);
		const Array halves = get_rules()["bridges"];
		const float end = get_length(piece) / 2, half = (double)halves[CLAMP(place->node->get_level(), 1, (int)halves.size()) - 1] * get_length(piece) / Building::WALL_LENGTH;
		walk = bridge.lerp(walk, CLAMP((Math::abs(x) - half) / MAX(end - half, 0.1f), 0.0f, 1.0f));
	}
	return get_place(piece, Vector3(x, walk.x, walk.y + lane));
}

Vector3 WallWalk::get_front(int piece) const {
	return Vector3(0, 0, -1).rotated(UP, pieces[piece].place->node->get_rotation().y);
}

bool WallWalk::has_ladder(int piece) const {
	return pieces[piece].place->node->get_kind() == "wall";
}

float WallWalk::get_ladder_x(int piece) const {
	return pieces[piece].place->node->is_short() ? get_length(piece) * 0.3 : 0.0; // a short one has a buttress in its middle
}

Vector3 WallWalk::get_ladder_foot(int piece) const {
	return get_place(piece, Vector3(get_ladder_x(piece), 0, get_rules()["foot"]));
}

float WallWalk::get_end(int piece, int joint) const {
	return get_length(piece) * (pieces[piece].joints[0] == joint ? -0.5 : 0.5);
}

WallWalk::Ways WallWalk::measure(int piece, float x) const {
	Ways ways;
	ways.piece = piece;
	ways.x = x;
	ways.lengths.assign(joints.size(), 1e9);
	ways.through.assign(joints.size(), -1);
	for (const int joint : pieces[piece].joints) {
		ways.lengths[joint] = Math::abs(get_end(piece, joint) - x);
		ways.through[joint] = piece;
	}
	std::vector<bool> done(joints.size(), false);
	while (true) {
		int nearest = -1;
		for (size_t i = 0; i < joints.size(); i++) {
			if (!done[i] && ways.lengths[i] < 1e8 && (nearest < 0 || ways.lengths[i] < ways.lengths[nearest])) {
				nearest = i;
			}
		}
		if (nearest < 0) {
			return ways;
		}
		done[nearest] = true;
		for (const int next : joints[nearest].pieces) {
			const int other = get_other_joint(next, nearest);
			const float length = ways.lengths[nearest] + get_length(next);
			if (length < ways.lengths[other]) {
				ways.lengths[other] = length;
				ways.through[other] = next;
			}
		}
	}
}

float WallWalk::get_length_to(const Ways &ways, int piece, float x) const {
	float least = piece == ways.piece ? Math::abs(x - ways.x) : 1e9;
	for (const int joint : pieces[piece].joints) {
		least = MIN(least, ways.lengths[joint] + Math::abs(get_end(piece, joint) - x));
	}
	return least;
}

void WallWalk::go(std::vector<Vector3> &way, int piece, float from, float to, float lane) const {
	if (pieces[piece].place->node->get_kind() == "gate") { // where its steps begin and end
		const Array halves = get_rules()["bridges"];
		const float half = (double)halves[CLAMP(pieces[piece].place->node->get_level(), 1, (int)halves.size()) - 1] * get_length(piece) / Building::WALL_LENGTH;
		for (const float edge : { from < to ? -half : half, from < to ? half : -half }) {
			if ((edge - from) * (to - edge) > 0) {
				way.push_back(get_top(piece, edge, lane));
			}
		}
	}
	way.push_back(get_top(piece, to, lane));
}

std::vector<Vector3> WallWalk::get_way_to_joint(const Ways &ways, int joint) const {
	std::vector<int> passed = { joint }; // from the end to the beginning
	std::vector<int> used = { ways.through[joint] };
	while (used.back() >= 0 && !(used.back() == ways.piece && Math::is_equal_approx(ways.lengths[passed.back()], (float)Math::abs(get_end(ways.piece, passed.back()) - ways.x)))) {
		passed.push_back(get_other_joint(used.back(), passed.back()));
		used.push_back(ways.through[passed.back()]);
	}
	std::vector<Vector3> way;
	for (size_t i = passed.size(); i > 0; i--) {
		const int piece = used[i - 1];
		if (piece >= 0) {
			if (i < passed.size()) {
				way.push_back(get_top(piece, get_end(piece, passed[i])));
			}
			go(way, piece, i == passed.size() ? ways.x : get_end(piece, passed[i]), get_end(piece, passed[i - 1]));
		}
	}
	return way;
}

std::vector<Vector3> WallWalk::get_way_to(const Ways &ways, int piece, float x, float lane) const {
	std::vector<Vector3> way;
	const Piece &goal = pieces[piece];
	const auto get_through = [&](int joint) { return ways.lengths[joint] + Math::abs(get_end(piece, joint) - x); };
	const int joint = get_through(goal.joints[0]) < get_through(goal.joints[1]) ? goal.joints[0] : goal.joints[1];
	if (piece == ways.piece && Math::abs(x - ways.x) <= get_through(joint)) {
		go(way, piece, ways.x, x, lane);
		return way;
	}
	way = get_way_to_joint(ways, joint);
	way.push_back(get_top(piece, get_end(piece, joint), lane));
	go(way, piece, get_end(piece, joint), x, lane);
	return way;
}
