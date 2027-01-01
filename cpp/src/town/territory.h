#pragma once

#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <vector>

namespace godot {

/// A part of the border, as seen from the middle of a town. It stays the same side when the border grows.
struct BorderPart {
	Vector3 town; // only for a part that is not whole
	float from = 0, span = Math::TAU; // radians, from +x towards +z

	bool is_whole() const { return span >= Math::TAU; }
	/// Whether it is all around one of several towns.
	bool is_around_town() const { return !is_whole() && span > Math::TAU - 0.01; }
	bool operator==(const BorderPart &other) const { return from == other.from && span == other.span && (is_whole() || town == other.town); }
	/// How far a direction is into this part, or below 0 outside it.
	float find(float direction) const;
	/// "north" or "south-west", as on the small map. Empty for the whole border.
	String get_side() const;
};

/// Some stops in a route that lead back to their first one.
struct Round {
	int first = 0, count = 0;

	bool has(int stop) const { return stop >= first && stop < first + count; }
	int get_next(int stop) const { return first + (stop - first + 1) % count; }
};

/// The ground that the player controls. As in 0 A.D. each building reaches some way around it. Town centres
/// hold it all together: other buildings only count when they stand on ground that is controlled already.
/// Town centres that are far from each other have their own ground each, with its own border.
/// What the border goes all around belongs to the town too.
class Territory {
public:
	struct Area {
		Vector2 center;
		float radius;
	};

	/// Roots are town centres and camps, the first of them is the main one. Half is where the map ends.
	void set(const std::vector<Area> &roots, std::vector<Area> others, float half);
	bool is_empty() const { return areas.empty(); }
	bool has(const Vector3 &place) const;
	/// Of the first town.
	Vector3 get_middle() const { return middles.empty() ? Vector3() : middles[0]; }
	/// Of the town nearest to a place.
	Vector3 get_middle(const Vector3 &near) const;
	/// Of all towns. Empty when there is none.
	const std::vector<Vector3> &get_middles() const { return middles; }

	/// Closed lines, with the inside always at the same hand.
	const std::vector<PackedVector3Array> &get_lines() const { return lines; }
	/// From the border to the inside, for a point of a closed line.
	static Vector3 get_inwards(const PackedVector3Array &line, int number);

	float get_area() const;
	float get_distance_to_border(const Vector3 &place) const;
	/// Whether a point of a line belongs to a part.
	bool is_in(const BorderPart &part, size_t line, const Vector3 &point) const;
	/// The part that has all these points of the lines. Of several lines, the one with the most of them counts.
	BorderPart find_part(const std::vector<Vector3> &border) const;
	/// Where guards go. A part is walked to and fro.
	std::vector<Vector3> get_route(const BorderPart &part) const;
	/// The stops that a guard goes to one after another: those around one town, or all of a part.
	Round get_round(const BorderPart &part, int stop) const;

private:
	/// How far a place is inside, or below 0 outside.
	float get_depth(const Vector2 &place) const;
	/// The line around a town, or the nearest one. Below 0 when there is none.
	int find_line(const Vector3 &town) const;
	void draw_lines();
	void place_stops();

	std::vector<Area> areas;
	std::vector<PackedVector3Array> lines;
	std::vector<Vector3> stops; // along all lines
	std::vector<Round> rounds; // for each line, its stops
	std::vector<Vector3> middles;
	float half = 0;
};

} // namespace godot
