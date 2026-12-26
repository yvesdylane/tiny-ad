#pragma once

#include <godot_cpp/classes/a_star_grid2d.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <vector>

namespace godot {

/// Finds ways around the buildings. The town is cut into squares, and those with
/// something on them are closed.
class TownPaths {
public:
	void begin(float map_size);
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
	bool is_clear(const Vector3 &from, const Vector3 &to) const;

	Ref<AStarGrid2D> grid;
	int half = 0;
	std::vector<uint8_t> outside; // by square
};

} // namespace godot
