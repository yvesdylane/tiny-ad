#include "town/territory.h"

#include <godot_cpp/variant/rect2.hpp>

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

/// Inside when a way out crosses the line an odd number of times.
bool is_inside(const PackedVector3Array &line, const Vector3 &place) {
	bool inside = false;
	for (int i = 0, k = line.size() - 1; i < line.size(); k = i++) {
		const Vector3 a = line[i], b = line[k];
		if ((a.z > place.z) != (b.z > place.z) && place.x < (b.x - a.x) * (place.z - a.z) / (b.z - a.z) + a.x) {
			inside = !inside;
		}
	}
	return inside;
}

float get_distance(const PackedVector3Array &line, const Vector3 &place) {
	float least = 1e9;
	for (const Vector3 &point : line) { // they are near to each other
		least = MIN(least, point.distance_to(place));
	}
	return least;
}

float get_direction(const Vector3 &from, const Vector3 &place) {
	return Math::fposmod(Math::atan2(place.z - from.z, place.x - from.x), (float)Math::TAU);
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
	middles.clear();
	for (const Area &root : roots) {
		middles.push_back(Vector3(root.center.x, 0, root.center.y));
	}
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
	return std::any_of(lines.begin(), lines.end(), [&](const PackedVector3Array &line) { return is_inside(line, place); });
}

Vector3 Territory::get_middle(const Vector3 &near) const {
	const auto best = std::min_element(middles.begin(), middles.end(), [&](const Vector3 &a, const Vector3 &b) { return a.distance_to(near) < b.distance_to(near); });
	return best == middles.end() ? Vector3() : *best;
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
	if (areas.empty()) {
		return;
	}
	Rect2 ground = Rect2(areas[0].center, Vector2()); // much smaller than a large map
	for (const Area &area : areas) {
		ground = ground.merge(Rect2(area.center, Vector2()).grow(area.radius));
	}
	const int size = Math::ceil(ground.size.x / SQUARE) + 3, rows = Math::ceil(ground.size.y / SQUARE) + 3;
	const Vector2 start = ground.get_center() - Vector2(size - 1, rows - 1) * SQUARE / 2;
	const Vector3 corner_place = Vector3(start.x, 0, start.y);
	std::vector<float> depths(size * rows);
	for (int y = 0; y < rows; y++) {
		for (int x = 0; x < size; x++) {
			depths[y * size + x] = get_depth(Vector2(corner_place.x + x * SQUARE, corner_place.z + y * SQUARE));
		}
	}
	// Each side of a square has a number: twice that of its first corner, and one more when it goes down.
	std::vector<int> next(2 * size * rows, -1);
	for (int y = 0; y + 1 < rows; y++) {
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
	rounds.clear();
	for (const PackedVector3Array &line : lines) {
		const auto inside = std::find_if(middles.begin(), middles.end(), [&](const Vector3 &one) { return is_inside(line, one); });
		const Vector3 middle = inside == middles.end() ? get_middle() : *inside;
		const int count = line.size(), first = stops.size();
		int begin = 0;
		float length = 0;
		for (int i = 0; i < count; i++) {
			length += line[i].distance_to(line[(i + 1) % count]);
			begin = get_direction(middle, line[i]) < get_direction(middle, line[begin]) ? i : begin;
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
		rounds.push_back({ first, (int)stops.size() - first });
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
		least = MIN(least, get_distance(line, place));
	}
	return least;
}

int Territory::find_line(const Vector3 &town) const {
	int best = -1;
	float least = 1e9;
	for (size_t i = 0; i < lines.size(); i++) {
		const float away = is_inside(lines[i], town) ? -1 : get_distance(lines[i], town);
		if (away < least) {
			least = away;
			best = i;
		}
	}
	return best;
}

bool Territory::is_in(const BorderPart &part, size_t line, const Vector3 &point) const {
	return part.is_whole() || ((int)line == find_line(part.town) && part.find(get_direction(part.town, point)) >= 0);
}

BorderPart Territory::find_part(const std::vector<Vector3> &border) const {
	std::vector<Vector3> most; // those on the same line
	for (const PackedVector3Array &line : lines) {
		std::vector<Vector3> on_line;
		std::copy_if(border.begin(), border.end(), std::back_inserter(on_line), [&](const Vector3 &point) { return line.has(point); });
		most = on_line.size() > most.size() ? on_line : most;
	}
	if (most.empty()) {
		return BorderPart();
	}
	BorderPart part;
	part.town = get_middle(most[most.size() / 2]);
	std::vector<float> directions;
	for (const Vector3 &place : most) {
		directions.push_back(get_direction(part.town, place));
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
	// All around one of several towns is a part too, so that its guards stay there.
	const float span = widest > 0.35 ? Math::TAU - widest + 2 * more : lines.size() > 1 ? Math::TAU - 0.001 : Math::TAU;
	if (span < Math::TAU) {
		part.from = Math::fposmod(directions[first] - more, (float)Math::TAU);
		part.span = span;
	}
	return part;
}

std::vector<Vector3> Territory::get_route(const BorderPart &part) const {
	const int line = part.is_whole() ? -1 : find_line(part.town);
	if (line < 0 || rounds[line].count == 0) {
		return stops;
	}
	const Round round = rounds[line];
	const auto get_stop = [&](int number) { return stops[round.first + number % round.count]; };
	const auto is_mine = [&](int number) { return part.find(get_direction(part.town, get_stop(number))) >= 0; };
	// They stay in the order of the line. The part begins after the longest way outside it.
	int begin = 0, longest = 0, outside = 0, inside = 0;
	for (int i = 0; i < 2 * round.count; i++) {
		if (!is_mine(i)) {
			outside++;
			continue;
		}
		inside++;
		if (outside > longest) {
			longest = outside;
			begin = i;
		}
		outside = 0;
	}
	if (inside == 0) { // a very small part
		const float wanted = part.from + part.span / 2;
		const auto away = [&](const Vector3 &stop) { return Math::abs(Math::angle_difference(wanted, get_direction(part.town, stop))); };
		const auto first = stops.begin() + round.first;
		return { *std::min_element(first, first + round.count, [&](const Vector3 &a, const Vector3 &b) { return away(a) < away(b); }) };
	}
	std::vector<Vector3> route;
	for (int i = 0; i < round.count; i++) {
		if (is_mine(begin + i)) {
			route.push_back(get_stop(begin + i));
		}
	}
	if (longest == 0) { // all around a town
		return route;
	}
	for (int i = (int)route.size() - 2; i > 0; i--) { // and back
		route.push_back(route[i]);
	}
	return route;
}

Round Territory::get_round(const BorderPart &part, int stop) const {
	if (part.is_whole()) {
		const auto mine = std::find_if(rounds.begin(), rounds.end(), [&](const Round &round) { return round.has(stop); });
		return mine == rounds.end() ? Round{ 0, (int)stops.size() } : *mine;
	}
	return { 0, (int)get_route(part).size() };
}
