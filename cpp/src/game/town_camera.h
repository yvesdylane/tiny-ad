#pragma once

#include "town/town.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/templates/hash_map.hpp>

namespace godot {

/// Looks down on the town. Drag moves it, two fingers or the mouse wheel zoom.
class TownCamera : public Camera3D {
	GDCLASS(TownCamera, Camera3D)

public:
	enum Gesture { NOTHING, TAP, DRAG };

	/// Follows a touch. Tells when it was a tap, or a move of one finger that began on an empty place.
	Gesture handle(const Ref<InputEvent> &event);
	/// When true, one finger does not move the camera, because it moves something else.
	bool holding = false;

	void set_reach(float value) { reach = value; }
	void set_view(const Vector3 &place, float from) {
		focus = target = place;
		distance = from;
	}
	/// Glides until this place is in the middle of the part of the screen above a panel.
	void look_at_place(const Vector3 &place, float panel_height);
	void go_to(const Vector3 &place) { target = place; }
	void glide(double delta);

	Vector3 get_ground(const Vector2 &point) const;
	Vector2 get_screen(const Vector3 &place) const { return unproject_position(place); }
	Person *find_person(const Town *town, const Vector2 &point) const;
	Place *find_place(const Town *town, const Vector2 &point) const;

protected:
	static void _bind_methods() {}
	void _notification(int what);

private:
	void move(const Vector2 &from, const Vector2 &to);
	void zoom(float factor);
	void update();

	Vector3 focus, target; // where it looks, and where it glides to
	float distance = 90; // from the camera to what it looks at
	float reach = 90;
	HashMap<int, Vector2> fingers;
	bool pressed = false, moved = false;
	Vector2 start;
};

} // namespace godot
