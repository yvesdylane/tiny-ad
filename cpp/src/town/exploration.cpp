#include "town/exploration.h"

#include <algorithm>
#include <cstring>

using namespace godot;

namespace {

const double FADE = 0.7; // seconds from dark to bright

} // namespace

void Exploration::begin(float width) {
	map_width = width;
	side = Math::ceil(width * 1.05 / SQUARE);
	known.assign(side * side, 0);
	seen.assign(side * side, 0);
	shown.clear();
	picture.unref();
	grown = true;
}

void Exploration::close_eyes() {
	std::fill(seen.begin(), seen.end(), 0);
}

void Exploration::see(const Vector3 &center, float radius) {
	paint(seen, center, radius);
	explore(center, radius);
}

void Exploration::explore(const Vector3 &center, float radius) {
	grown = paint(known, center, radius) || grown;
}

bool Exploration::paint(std::vector<uint8_t> &squares, const Vector3 &center, float radius) const {
	bool crossed = false;
	const float x = center.x / SQUARE + side / 2.0f - 0.5f, y = center.z / SQUARE + side / 2.0f - 0.5f, reach = radius / SQUARE;
	for (int row = MAX((int)Math::ceil(y - reach - 1), 0); row <= MIN((int)(y + reach + 1), side - 1); row++) {
		for (int column = MAX((int)Math::ceil(x - reach - 1), 0); column <= MIN((int)(x + reach + 1), side - 1); column++) {
			const float inside = reach - Math::sqrt((column - x) * (column - x) + (row - y) * (row - y)); // squares from the edge
			uint8_t &square = squares[row * side + column];
			const uint8_t light = CLAMP(inside + 0.5f, 0.0f, 1.0f) * 255;
			crossed = crossed || (square <= 127 && light > 127);
			square = MAX(square, light);
		}
	}
	return crossed;
}

uint8_t Exploration::get(const std::vector<uint8_t> &squares, const Vector3 &place) const {
	const int column = Math::floor(place.x / SQUARE + side / 2.0f), row = Math::floor(place.z / SQUARE + side / 2.0f);
	return column < 0 || row < 0 || column >= side || row >= side ? 0 : squares[row * side + column];
}

Vector3 Exploration::get_middle(int number) const {
	return Vector3(number % side + 0.5f - side / 2.0f, 0, number / side + 0.5f - side / 2.0f) * SQUARE;
}

float Exploration::get_known_share() const {
	int all = 0, count = 0;
	for (int i = 0; i < count_squares(); i++) {
		if (get_middle(i).length() < map_width * 0.47) {
			all++;
			count += known[i] > 127;
		}
	}
	return all > 0 ? (float)count / all : 0;
}

PackedByteArray Exploration::save() const {
	PackedByteArray saved; // one bit for each square
	saved.resize((known.size() + 7) / 8);
	saved.fill(0);
	uint8_t *bytes = saved.ptrw();
	for (size_t i = 0; i < known.size(); i++) {
		bytes[i / 8] |= (known[i] > 127) << (i % 8);
	}
	return saved;
}

void Exploration::restore(const PackedByteArray &saved) {
	if (saved.size() != (int64_t)(known.size() + 7) / 8) {
		return; // from before the map was dark
	}
	for (size_t i = 0; i < known.size(); i++) {
		known[i] = saved[i / 8] >> (i % 8) & 1 ? 255 : 0;
	}
}

Ref<Image> Exploration::draw() const {
	PackedByteArray pixels;
	pixels.resize(shown.size());
	std::memcpy(pixels.ptrw(), shown.data(), shown.size());
	return Image::create_from_data(side, side, false, Image::FORMAT_RG8, pixels);
}

Ref<ImageTexture> Exploration::get_picture() {
	if (picture.is_null()) {
		shown.resize(known.size() * 2);
		for (size_t i = 0; i < known.size(); i++) {
			shown[2 * i] = known[i];
			shown[2 * i + 1] = seen[i];
		}
		picture = ImageTexture::create_from_image(draw());
	}
	return picture;
}

void Exploration::fade(double delta) {
	if (picture.is_null()) {
		return; // nobody looks, as in the tests
	}
	const int step = CLAMP((int)Math::ceil(255 * delta / FADE), 1, 255);
	bool changed = false;
	for (size_t i = 0; i < shown.size(); i++) {
		const int goal = i % 2 ? seen[i / 2] : known[i / 2], now = shown[i];
		if (goal != now) {
			shown[i] = CLAMP(goal, now - step, now + step);
			changed = true;
		}
	}
	if (changed) {
		picture->update(draw());
	}
}
