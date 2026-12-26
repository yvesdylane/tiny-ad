#pragma once

#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <vector>

namespace godot {

/// A part of the border, as seen from the middle of the town. It stays the same side when the border grows.
struct BorderPart {
	float from = 0, span = Math::TAU; // radians, from +x towards +z

	bool is_whole() const { return span >= Math::TAU; }
	bool operator==(const BorderPart &other) const { return from == other.from && span == other.span; }
	/// How far a direction is into this part, or below 0 outside it.
	float find(float direction) const;
	/// "north" or "south-west", as on the small map. Empty for the whole border.
	String get_side() const;
};

/// The ground that the town controls. As in 0 A.D. each building reaches some way around it. The town centre
/// holds it all together: other buildings only count when they stand on ground that the town controls already.
/// What the border goes all around belongs to the town too.
class Territory {
public:
	struct Area {
		Vector2 center;
		float radius;
	};

	/// Roots are town centres and camps, the first of them is the middle. Half is where the map ends.
	void set(const std::vector<Area> &roots, std::vector<Area> others, float half);
	bool is_empty() const { return areas.empty(); }
	bool has(const Vector3 &place) const;
	Vector3 get_middle() const { return middle; }

	/// Closed lines, with the inside always at the same hand.
	const std::vector<PackedVector3Array> &get_lines() const { return lines; }
	/// From the border to the inside, for a point of a closed line.
	static Vector3 get_inwards(const PackedVector3Array &line, int number);

	float get_area() const;
	float get_distance_to_border(const Vector3 &place) const;
	float get_direction(const Vector3 &place) const;
	/// The part that has all these places of the border.
	BorderPart find_part(const std::vector<Vector3> &border) const;
	/// Where guards go one after another, to begin again after the last. A part is walked to and fro.
	std::vector<Vector3> get_route(const BorderPart &part) const;

private:
	/// How far a place is inside, or below 0 outside.
	float get_depth(const Vector2 &place) const;
	void draw_lines();
	void place_stops();

	std::vector<Area> areas;
	std::vector<PackedVector3Array> lines;
	std::vector<Vector3> stops; // along all outer lines
	Vector3 middle;
	float half = 0;
};

} // namespace godot
