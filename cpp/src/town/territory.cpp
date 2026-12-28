#include "town/territory.h"

#include <algorithm>

using namespace godot;

namespace {

const float SQUARE = 2.5; // the border is looked for in squares of this size
const float STEP = 12; // between two stops of a guard
const float INSIDE = 2.5; // guards walk this far from the border

/// Whether a line goes around the ground of the town, and not around a hole in it.
bool goes_around(const PackedVector3Array &line) {
	float area = 0;
	for (int i = 0; i < line.size(); i++) {
		const Vector3 a = line[i], b = line[(i + 1) % line.size()];
		area += a.x * b.z - b.x * a.z;
	}
	return area > 0;
}

} // namespace

float BorderPart::find(float direction) const {
	const float into = Math::fposmod(direction - from, (float)Math::TAU);
	return into <= span ? into : -1;
}

String BorderPart::get_side() const {
	static const char *SIDES[] = { "west", "north-west", "north", "north-east", "east", "south-east", "south", "south-west" };
	const float middle = Math::fposmod(from + span / 2, (float)Math::TAU);
	return is_whole() ? String() : String(SIDES[(int)Math::round(middle / (Math::TAU / 8)) % 8]);
}

void Territory::set(const std::vector<Area> &roots, std::vector<Area> others, float value) {
	areas = roots;
	half = value;
	middle = roots.empty() ? Vector3() : Vector3(roots[0].center.x, 0, roots[0].center.y);
	lines.clear();
	// One building may bring the ground of the next. When no more come, those that the border goes around are looked for.
	for (bool grows = true, drawn = false; grows || !drawn;) {
		if (!grows) {
			draw_lines();
			drawn = true;
		}
		const auto outside = std::partition(others.begin(), others.end(), [this](const Area &area) { return has(Vector3(area.center.x, 0, area.center.y)); });
		grows = outside != others.begin();
		if (grows) {
			areas.insert(areas.end(), others.begin(), outside);
			others.erase(others.begin(), outside);
			lines.clear();
			drawn = false;
		}
	}
	place_stops();
}

bool Territory::has(const Vector3 &place) const {
	if (get_depth(Vector2(place.x, place.z)) > 0) {
		return true;
	}
	for (const PackedVector3Array &line : lines) { // inside when a way out crosses the line an odd number of times
		bool inside = false;
		for (int i = 0, k = line.size() - 1; i < line.size(); k = i++) {
			const Vector3 a = line[i], b = line[k];
			if ((a.z > place.z) != (b.z > place.z) && place.x < (b.x - a.x) * (place.z - a.z) / (b.z - a.z) + a.x) {
				inside = !inside;
			}
		}
		if (inside) {
			return true;
		}
	}
	return false;
}

float Territory::get_depth(const Vector2 &place) const {
	float depth = -1e9;
	for (const Area &area : areas) {
		depth = MAX(depth, area.radius - area.center.distance_to(place));
	}
	return MIN(depth, half - MAX(Math::abs(place.x), Math::abs(place.y)));
}

/// Looks where the depth is 0 on the sides of each square, and joins these points to lines.
void Territory::draw_lines() {
	float reach = 0; // of the ground, which is much smaller than a large map
	for (const Area &area : areas) {
		reach = MAX(reach, MAX(Math::abs(area.center.x - middle.x), Math::abs(area.center.y - middle.z)) + area.radius);
	}
	const int size = Math::ceil(2 * reach / SQUARE) + 3;
	const float start = -SQUARE * (size - 1) / 2;
	const Vector3 corner_place = middle + Vector3(start, 0, start);
	std::vector<float> depths(size * size);
	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			depths[y * size + x] = get_depth(Vector2(corner_place.x + x * SQUARE, corner_place.z + y * SQUARE));
		}
	}
	// Each side of a square has a number: twice that of its first corner, and one more when it goes down.
	std::vector<int> next(2 * size * size, -1);
	for (int y = 0; y + 1 < size; y++) {
		for (int x = 0; x + 1 < size; x++) {
			const int corner = y * size + x;
			const int corners[] = { corner, corner + 1, corner + size + 1, corner + size };
			const int sides[] = { 2 * corner, 2 * (corner + 1) + 1, 2 * (corner + size), 2 * corner + 1 };
			for (int i = 0; i < 4; i++) {
				if (depths[corners[i]] <= 0 || depths[corners[(i + 1) % 4]] > 0) {
					continue;
				}
				int k = (i + 1) % 4; // the border leaves where the corners are inside again
				while (depths[corners[(k + 1) % 4]] <= 0) {
					k = (k + 1) % 4;
				}
				next[sides[i]] = sides[k];
			}
		}
	}
	for (size_t first = 0; first < next.size(); first++) {
		PackedVector3Array line;
		for (int side = first; next[side] >= 0;) {
			const int a = side / 2, b = side % 2 ? a + size : a + 1;
			const float share = depths[a] / (depths[a] - depths[b]);
			line.push_back(corner_place + Vector3(a % size + (side % 2 ? 0 : share), 0, a / size + (side % 2 ? share : 0)) * SQUARE);
			const int following = next[side];
			next[side] = -1;
			side = following;
		}
		if (line.size() > 2 && goes_around(line)) {
			lines.push_back(line);
		}
	}
}

void Territory::place_stops() {
	stops.clear();
	for (const PackedVector3Array &line : lines) {
		const int count = line.size();
		int begin = 0;
		float length = 0;
		for (int i = 0; i < count; i++) {
			length += line[i].distance_to(line[(i + 1) % count]);
			begin = get_direction(line[i]) < get_direction(line[begin]) ? i : begin;
		}
		const float step = length / MAX((int)Math::round(length / STEP), 1);
		float left = step / 2;
		for (int i = 0; i < count; i++) {
			const int here = (begin + i) % count;
			if ((left -= line[here].distance_to(line[(here + 1) % count])) <= 0) {
				left += step;
				stops.push_back(line[here] + get_inwards(line, here) * INSIDE);
			}
		}
	}
}

Vector3 Territory::get_inwards(const PackedVector3Array &line, int number) {
	const int count = line.size();
	const Vector3 way = line[(number + 1) % count] - line[(number + count - 1) % count];
	return Vector3(-way.z, 0, way.x).normalized();
}

float Territory::get_area() const {
	float area = 0;
	for (const PackedVector3Array &line : lines) {
		for (int i = 0; i < line.size(); i++) {
			const Vector3 a = line[i], b = line[(i + 1) % line.size()];
			area += (a.x * b.z - b.x * a.z) / 2;
		}
	}
	return Math::abs(area);
}

float Territory::get_distance_to_border(const Vector3 &place) const {
	float least = 1e9;
	for (const PackedVector3Array &line : lines) {
		for (const Vector3 &point : line) { // they are near to each other
			least = MIN(least, point.distance_to(place));
		}
	}
	return least;
}

float Territory::get_direction(const Vector3 &place) const {
	return Math::fposmod(Math::atan2(place.z - middle.z, place.x - middle.x), (float)Math::TAU);
}

BorderPart Territory::find_part(const std::vector<Vector3> &border) const {
	std::vector<float> directions;
	for (const Vector3 &place : border) {
		directions.push_back(get_direction(place));
	}
	if (directions.empty()) {
		return BorderPart();
	}
	std::sort(directions.begin(), directions.end());
	// The part begins after the widest gap.
	const size_t count = directions.size();
	size_t first = 0;
	float widest = 0;
	for (size_t i = 0; i < count; i++) {
		const float gap = directions[i] - directions[(i + count - 1) % count] + (i == 0 ? (float)Math::TAU : 0.0f);
		if (gap > widest) {
			widest = gap;
			first = i;
		}
	}
	const float more = 0.03;
	BorderPart part;
	if (widest > 0.35) { // else all around
		part.from = Math::fposmod(directions[first] - more, (float)Math::TAU);
		part.span = Math::TAU - widest + 2 * more;
	}
	return part;
}

std::vector<Vector3> Territory::get_route(const BorderPart &part) const {
	if (part.is_whole() || stops.empty()) {
		return stops;
	}
	std::vector<std::pair<float, Vector3>> found;
	for (const Vector3 &stop : stops) {
		if (const float into = part.find(get_direction(stop)); into >= 0) {
			found.push_back({ into, stop });
		}
	}
	if (found.empty()) { // a very small part
		const float wanted = part.from + part.span / 2;
		const auto away = [&](const Vector3 &stop) { return Math::abs(Math::angle_difference(wanted, get_direction(stop))); };
		return { *std::min_element(stops.begin(), stops.end(), [&](const Vector3 &a, const Vector3 &b) { return away(a) < away(b); }) };
	}
	std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	std::vector<Vector3> route;
	for (const auto &stop : found) {
		route.push_back(stop.second);
	}
	for (int i = (int)found.size() - 2; i > 0; i--) { // and back
		route.push_back(found[i].second);
	}
	return route;
}
