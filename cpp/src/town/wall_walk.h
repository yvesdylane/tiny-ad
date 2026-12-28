#pragma once

#include <godot_cpp/variant/vector3.hpp>

#include <memory>
#include <vector>

namespace godot {

struct Place;

/// The top of the walls, where guards walk. Walls and gates whose ends touch are linked, also through a
/// tower, and nobody gets from one to another that is not. It is made anew each time someone asks, so it
/// always fits the walls that stand.
///
/// Inside a piece, x goes along it from its first end to its second one. All ways are on top of the walls.
class WallWalk {
public:
	struct Piece {
		Place *place = nullptr;
		int joints[2] = {};
		int run = 0; // pieces with the same number are linked
	};
	struct Joint {
		Vector3 place; // on the ground
		Place *tower = nullptr;
		std::vector<int> pieces;
	};

	explicit WallWalk(const std::vector<std::unique_ptr<Place>> &places);

	std::vector<Piece> pieces;
	std::vector<Joint> joints;

	/// The piece of a wall or gate, or one that is joined to a tower. -1 when there is none.
	int find(const Place *place) const;
	/// The piece that someone up there stands on, or -1.
	int find_under(const Vector3 &position) const;
	/// How many people have room on everything that is linked to a piece.
	int get_room(int piece) const;

	float get_length(int piece) const;
	float get_x(int piece, const Vector3 &position) const;
	/// A place on top. lane is how far to the inside of the middle.
	Vector3 get_top(int piece, float x, float lane = 0) const;
	/// Out over the wall.
	Vector3 get_front(int piece) const;
	/// Where a ladder stands on a piece. Gates have none.
	bool has_ladder(int piece) const;
	float get_ladder_x(int piece) const;
	Vector3 get_ladder_foot(int piece) const;

	/// How far it is from a place on a piece to every joint, and through which piece one gets there.
	struct Ways {
		int piece = -1;
		float x = 0;
		std::vector<float> lengths;
		std::vector<int> through;
	};
	Ways measure(int piece, float x) const;
	float get_length_to(const Ways &ways, int piece, float x) const;
	std::vector<Vector3> get_way_to_joint(const Ways &ways, int joint) const;
	std::vector<Vector3> get_way_to(const Ways &ways, int piece, float x, float lane = 0) const;

	/// Adds the way along a piece from one x to another.
	void go(std::vector<Vector3> &way, int piece, float from, float to, float lane = 0) const;
	/// Where a joint is on a piece.
	float get_end(int piece, int joint) const;
	int get_other_joint(int piece, int joint) const { return pieces[piece].joints[pieces[piece].joints[0] == joint ? 1 : 0]; }

private:
	Vector3 get_place(int piece, const Vector3 &inside) const;
};

} // namespace godot
