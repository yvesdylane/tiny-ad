#pragma once

#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include <vector>

namespace godot {

/// Finds ways around the buildings. The town is cut into squares, and those with
/// something on them are closed.
class TownPaths {
public:
	/// reach: from the middle to the sides.
	void begin(float reach);
	/// Closes the squares below a box, which is given in the space of the transform.
	void close(const Transform3D &transform, const AABB &box);
	void close_spot(const Vector3 &place);

	/// The corners of the way, without the start. Ends on the open square nearest to the goal.
	std::vector<Vector3> find(const Vector3 &from, const Vector3 &to) const;
	/// Finds what can be reached from the edge of the map. The rest is inside walls.
	void find_outside();
	bool is_outside(const Vector3 &place) const;
	Vector3 get_open_place(const Vector3 &near) const;

private:
	Vector2i get_square(const Vector3 &place) const;
	Vector3 get_place(const Vector2i &square) const;
	Vector2i find_open_square(const Vector2i &near) const;
	bool is_inside(const Vector2i &square) const { return square.x >= -half && square.y >= -half && square.x < half && square.y < half; }
	int get_number(const Vector2i &square) const { return (square.y + half) * 2 * half + square.x + half; }
	void close(const Vector2i &square);
	void find_regions() const;
	Vector3 get_reachable_place(const Vector3 &place, const Vector2i &from) const;
	std::vector<Vector2i> find_squares(const Vector2i &from, const Vector2i &to) const;
	bool is_clear(const Vector3 &from, const Vector3 &to) const;

	int half = 0;
	// By square
	std::vector<uint8_t> closed, outside;
	mutable std::vector<int> regions; // empty until someone needs them
	mutable std::vector<float> lengths; // of find_squares(), kept because making them anew takes time
	mutable std::vector<uint8_t> steps;
};

} // namespace godot
