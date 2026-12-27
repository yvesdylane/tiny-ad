#include "world/town_paths.h"

#include <algorithm>

using namespace godot;

namespace {

const float SQUARE = 1.5;
const float DIAGONAL = 1.4142, EAGER = 1.15;
const float SHOULDER = 0.7; // how far from a wall people keep

} // namespace

void TownPaths::begin(float reach) {
	half = Math::ceil(reach / SQUARE);
	closed.assign(4 * half * half, 0);
	regions.clear();
}

Vector2i TownPaths::get_square(const Vector3 &place) const {
	return Vector2i(CLAMP((int)Math::floor(place.x / SQUARE), -half, half - 1), CLAMP((int)Math::floor(place.z / SQUARE), -half, half - 1));
}

Vector3 TownPaths::get_place(const Vector2i &square) const {
	return Vector3((square.x + 0.5) * SQUARE, 0, (square.y + 0.5) * SQUARE);
}

void TownPaths::close(const Vector2i &square) {
	closed[get_number(square)] = 1;
	regions.clear();
}

void TownPaths::close(const Transform3D &transform, const AABB &box) {
	const Transform3D inverse = transform.affine_inverse();
	const Rect2 area = Rect2(box.position.x, box.position.z, box.size.x, box.size.z).grow(SHOULDER);
	const float reach = Vector2(area.position).abs().max(area.get_end().abs()).length();
	const Vector2i low = get_square(transform.origin - Vector3(reach, 0, reach)), high = get_square(transform.origin + Vector3(reach, 0, reach));
	for (int y = low.y; y <= high.y; y++) {
		for (int x = low.x; x <= high.x; x++) {
			const Vector3 inside = inverse.xform(get_place(Vector2i(x, y)));
			if (area.has_point(Vector2(inside.x, inside.z))) {
				close(Vector2i(x, y));
			}
		}
	}
}

void TownPaths::close_spot(const Vector3 &place) {
	close(get_square(place));
}

Vector2i TownPaths::find_open_square(const Vector2i &near) const {
	Vector2i best = near;
	int closest = 1 << 30;
	for (int ring = 0; ring < 24 && closest == 1 << 30; ring++) {
		for (int y = -ring; y <= ring; y++) {
			for (int x = -ring; x <= ring; x += (y == -ring || y == ring) ? 1 : MAX(2 * ring, 1)) {
				const Vector2i square = near + Vector2i(x, y);
				if (is_inside(square) && !closed[get_number(square)] && x * x + y * y < closest) {
					closest = x * x + y * y;
					best = square;
				}
			}
		}
	}
	return best;
}

Vector3 TownPaths::get_open_place(const Vector3 &near) const {
	const Vector2i square = get_square(near), open = find_open_square(square);
	return open == square ? near : get_place(open);
}

bool TownPaths::is_clear(const Vector3 &from, const Vector3 &to) const {
	const int steps = Math::ceil(from.distance_to(to) / (SQUARE * 0.4));
	for (int i = 1; i <= steps; i++) {
		if (closed[get_number(get_square(from.lerp(to, (float)i / steps)))]) {
			return false;
		}
	}
	return true;
}

std::vector<Vector3> TownPaths::find(const Vector3 &from, const Vector3 &to) const {
	std::vector<Vector3> way;
	Vector3 here = get_open_place(from);
	const Vector3 goal = get_reachable_place(get_open_place(to), get_square(here));
	if (here != from) { // someone stands where a building came
		way.push_back(here);
	}
	if (is_clear(here, goal)) {
		way.push_back(goal);
		return way;
	}
	const std::vector<Vector2i> squares = find_squares(get_square(here), get_square(goal));
	if (squares.empty()) {
		return way;
	}
	// Only the corners matter: go on to the last square that can be reached in a straight line.
	for (size_t i = 1; i < squares.size(); i++) {
		if (i + 1 < squares.size() && is_clear(here, get_place(squares[i + 1]))) {
			continue;
		}
		here = get_place(squares[i]);
		way.push_back(here);
	}
	if (!way.empty()) {
		way.back() = goal;
	}
	return way;
}

/// The squares of a short way, with both ends. Empty when there is none. It looks first where the goal is
/// (the A* method), a bit too eagerly, which is much quicker and hardly longer.
std::vector<Vector2i> TownPaths::find_squares(const Vector2i &from, const Vector2i &to) const {
	enum : uint8_t { DONE = 8 }; // more than all directions
	static const Vector2i STEPS[] = { Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1), Vector2i(1, 1), Vector2i(1, -1), Vector2i(-1, 1), Vector2i(-1, -1) };
	struct Open {
		float expected; // the length of a way through it
		int number;
		bool operator<(const Open &other) const { return expected > other.expected; } // the shortest is on top
	};
	const auto guess = [&](const Vector2i &square) {
		const int x = Math::abs(square.x - to.x), y = Math::abs(square.y - to.y);
		return EAGER * (MAX(x, y) + (DIAGONAL - 1) * MIN(x, y));
	};
	const int width = 2 * half, start = get_number(from), end = get_number(to);
	lengths.assign(width * width, 1e9);
	steps.assign(width * width, 0);
	std::vector<Open> open = { { guess(from), start } };
	lengths[start] = 0;
	while (!open.empty()) {
		std::pop_heap(open.begin(), open.end());
		const int number = open.back().number;
		open.pop_back();
		if (number == end) {
			break;
		}
		if (steps[number] & DONE) {
			continue;
		}
		steps[number] |= DONE;
		const Vector2i here = Vector2i(number % width - half, number / width - half);
		for (int i = 0; i < 8; i++) {
			const Vector2i next = here + STEPS[i];
			if (!is_inside(next)) {
				continue;
			}
			const int other = get_number(next);
			// Nobody squeezes through between two corners.
			if (closed[other] || (i > 3 && (closed[get_number(Vector2i(next.x, here.y))] || closed[get_number(Vector2i(here.x, next.y))]))) {
				continue;
			}
			const float length = lengths[number] + (i > 3 ? DIAGONAL : 1.0f);
			if (length < lengths[other] && !(steps[other] & DONE)) {
				lengths[other] = length;
				steps[other] = i;
				open.push_back({ length + guess(next), other });
				std::push_heap(open.begin(), open.end());
			}
		}
	}
	std::vector<Vector2i> way;
	if (lengths[end] > 1e8) {
		return way;
	}
	for (Vector2i square = to; square != from; square -= STEPS[steps[get_number(square)] & 7]) {
		way.push_back(square);
	}
	way.push_back(from);
	std::reverse(way.begin(), way.end());
	return way;
}

/// Two squares have the same region when a way leads from one to the other.
void TownPaths::find_regions() const {
	const int width = 2 * half;
	regions.assign(width * width, 0);
	std::vector<int> next;
	int region = 0;
	for (int start = 0; start < width * width; start++) {
		if (closed[start] || regions[start]) {
			continue;
		}
		regions[start] = ++region;
		next.push_back(start);
		while (!next.empty()) {
			const int here = next.back(), x = here % width;
			next.pop_back();
			for (const int other : { x > 0 ? here - 1 : -1, x + 1 < width ? here + 1 : -1, here - width, here + width }) {
				if (other >= 0 && other < width * width && !closed[other] && !regions[other]) {
					regions[other] = region;
					next.push_back(other);
				}
			}
		}
	}
}

/// The place itself, or the nearest one to it that can be reached. To look for a way that is not there takes long.
Vector3 TownPaths::get_reachable_place(const Vector3 &place, const Vector2i &from) const {
	if (regions.empty()) {
		find_regions();
	}
	const int region = regions[get_number(from)];
	const Vector2i goal = get_square(place);
	if (region == 0 || regions[get_number(goal)] == region) {
		return place;
	}
	Vector2i best = from;
	int closest = 1 << 30;
	for (int ring = 1; ring < 2 * half && ring * ring < closest; ring++) {
		for (int y = -ring; y <= ring; y++) {
			for (int x = -ring; x <= ring; x += (y == -ring || y == ring) ? 1 : 2 * ring) {
				const Vector2i square = goal + Vector2i(x, y);
				if (x * x + y * y < closest && is_inside(square) && regions[get_number(square)] == region) {
					closest = x * x + y * y;
					best = square;
				}
			}
		}
	}
	return get_place(best);
}

void TownPaths::find_outside() {
	const int width = 2 * half;
	outside.assign(width * width, 0);
	std::vector<Vector2i> next = { Vector2i(-half, -half) };
	outside[0] = 1;
	while (!next.empty()) {
		const Vector2i square = next.back();
		next.pop_back();
		for (const Vector2i &step : { Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1) }) {
			const Vector2i other = square + step;
			if (!is_inside(other)) {
				continue;
			}
			uint8_t &seen = outside[get_number(other)];
			if (!seen && !closed[get_number(other)]) {
				seen = 1;
				next.push_back(other);
			}
		}
	}
}

bool TownPaths::is_outside(const Vector3 &place) const {
	return outside.empty() || outside[get_number(get_square(place))];
}
