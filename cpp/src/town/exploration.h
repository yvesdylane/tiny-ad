#pragma once

#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <utility>
#include <vector>

namespace godot {

/// What the player knows of the map, in small squares. As in 0 A.D., a place is unknown at first, then in
/// view of someone, and after that known but not in view.
class Exploration {
public:
	/// Width of the map. Nothing is known then.
	void begin(float width);
	/// Forgets what is in view, before all that see something are added again.
	void close_eyes();
	/// Everything around a place is in view, and known from now on.
	void see(const Vector3 &center, float radius);
	/// The same for one square, by the middle of it.
	void see_square(int number) {
		grown = grown || known[number] <= 127;
		seen[number] = known[number] = 255;
	}
	/// Known, but not in view.
	void explore(const Vector3 &center, float radius);

	bool is_known(const Vector3 &place) const { return get(known, place) > 127; }
	bool is_seen(const Vector3 &place) const { return get(seen, place) > 127; }
	/// Whether there is more known since this was asked last.
	bool has_grown() { return std::exchange(grown, false); }
	/// The part of a round map that is known.
	float get_known_share() const;

	int count_squares() const { return known.size(); }
	Vector3 get_middle(int number) const;

	/// What is known, to save it.
	PackedByteArray save() const;
	void restore(const PackedByteArray &saved);

	/// The picture that darkens the map: red where it is known, green where it is in view.
	Ref<ImageTexture> get_picture();
	/// How many units the picture is wide.
	float get_width() const { return side * SQUARE; }
	/// Lets the picture change slowly to what is known and seen now.
	void fade(double delta);

private:
	static constexpr float SQUARE = 4;

	/// Returns whether a square crossed the half, from where on it counts.
	bool paint(std::vector<uint8_t> &squares, const Vector3 &center, float radius) const;
	uint8_t get(const std::vector<uint8_t> &squares, const Vector3 &place) const;
	Ref<Image> draw() const;

	int side = 0;
	bool grown = false;
	float map_width = 0;
	std::vector<uint8_t> known, seen; // 255 when it is, and less at an edge
	std::vector<uint8_t> shown; // both, as the picture has them now
	Ref<ImageTexture> picture;
};

} // namespace godot
