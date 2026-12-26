#include "world/town_paths.h"

using namespace godot;

namespace {

const float SQUARE = 1.5;
const float SHOULDER = 0.7; // how far from a wall people keep

} // namespace

void TownPaths::begin(float map_size) {
	half = Math::ceil(map_size * 0.7 / SQUARE);
	grid.instantiate();
	grid->set_region(Rect2i(-half, -half, 2 * half, 2 * half));
	grid->set_diagonal_mode(AStarGrid2D::DIAGONAL_MODE_ONLY_IF_NO_OBSTACLES);
	grid->update();
}

Vector2i TownPaths::get_square(const Vector3 &place) const {
	return Vector2i(CLAMP((int)Math::floor(place.x / SQUARE), -half, half - 1), CLAMP((int)Math::floor(place.z / SQUARE), -half, half - 1));
}

Vector3 TownPaths::get_place(const Vector2i &square) const {
	return Vector3((square.x + 0.5) * SQUARE, 0, (square.y + 0.5) * SQUARE);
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
				grid->set_point_solid(Vector2i(x, y));
			}
		}
	}
}

void TownPaths::close_spot(const Vector3 &place) {
	grid->set_point_solid(get_square(place));
}

Vector2i TownPaths::find_open_square(const Vector2i &near) const {
	Vector2i best = near;
	int closest = 1 << 30;
	for (int ring = 0; ring < 24 && closest == 1 << 30; ring++) {
		for (int y = -ring; y <= ring; y++) {
			for (int x = -ring; x <= ring; x += (y == -ring || y == ring) ? 1 : MAX(2 * ring, 1)) {
				const Vector2i square = near + Vector2i(x, y);
				if (grid->is_in_boundsv(square) && !grid->is_point_solid(square) && x * x + y * y < closest) {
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
		if (grid->is_point_solid(get_square(from.lerp(to, (float)i / steps)))) {
			return false;
		}
	}
	return true;
}

std::vector<Vector3> TownPaths::find(const Vector3 &from, const Vector3 &to) const {
	std::vector<Vector3> way;
	const Vector3 goal = get_open_place(to);
	Vector3 here = get_open_place(from);
	if (here != from) { // someone stands where a building came
		way.push_back(here);
	}
	if (is_clear(here, goal)) {
		way.push_back(goal);
		return way;
	}
	const TypedArray<Vector2i> squares = grid->get_id_path(get_square(here), get_square(goal), true);
	// Only the corners matter: go on to the last square that can be reached in a straight line.
	for (int i = 1; i < squares.size(); i++) {
		if (i + 1 < squares.size() && is_clear(here, get_place(squares[i + 1]))) {
			continue;
		}
		here = get_place(squares[i]);
		way.push_back(here);
	}
	if (!way.empty() && squares.size() > 0 && Vector2i(squares.back()) == get_square(goal)) {
		way.back() = goal;
	}
	return way;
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
			if (!grid->is_in_boundsv(other)) {
				continue;
			}
			uint8_t &seen = outside[(other.y + half) * width + other.x + half];
			if (!seen && !grid->is_point_solid(other)) {
				seen = 1;
				next.push_back(other);
			}
		}
	}
}

bool TownPaths::is_outside(const Vector3 &place) const {
	const Vector2i square = get_square(place);
	return outside.empty() || outside[(square.y + half) * 2 * half + square.x + half];
}
