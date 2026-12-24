#pragma once

#include "town/town.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/templates/hash_map.hpp>

namespace godot {

/// Looks down on the town. Two fingers move and zoom it, or the right mouse button and the
/// wheel. One finger moves it too, unless a screen uses that for something else.
class TownCamera : public Camera3D {
	GDCLASS(TownCamera, Camera3D)

public:
	enum Gesture { NOTHING, TAP, DRAG, DROP, CANCEL };

	/// Follows a touch. Tells when it was a tap, or a move of one finger that began on an empty
	/// place: DRAG while it moves, then DROP, or CANCEL when a second finger comes.
	Gesture handle(const Ref<InputEvent> &event);
	/// When true, one finger does not move the camera, because it moves something else.
	bool holding = false;
	/// Where the finger came down.
	Vector2 get_start() const { return start; }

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
	/// A tree, bush or deposit, unless a building is in front of it.
	Source *find_source(const Town *town, const Vector2 &point) const;

protected:
	static void _bind_methods() {}
	void _notification(int what);

private:
	/// How far away a model is that was touched, or a very big number.
	float get_hit(const WorldModel *model, const Vector2 &point) const;
	void move(const Vector2 &from, const Vector2 &to);
	void zoom(float factor);
	void update();

	Vector3 focus, target; // where it looks, and where it glides to
	float distance = 90; // from the camera to what it looks at
	float reach = 90;
	HashMap<int, Vector2> fingers;
	bool pressed = false, moved = false;
	bool two_fingers = false; // since the first came down
	Vector2 start;
};

} // namespace godot
