#pragma once

#include "town/town.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/templates/hash_map.hpp>

namespace godot {

/// Looks down on the town. As in 0 A.D., the arrows, W, A, S, D, the middle mouse button and
/// the edges of the window move it, the wheel zooms, Q and E turn it. Two fingers move and zoom it too.
class TownCamera : public Camera3D {
	GDCLASS(TownCamera, Camera3D)

public:
	TownCamera();

	enum Gesture { NOTHING, TAP, DRAG, DROP, CANCEL };

	/// Follows the left button or a touch. Tells when it was a tap, or a move of one finger that began on an empty
	/// place: DRAG while it moves, then DROP, or CANCEL when a second finger comes.
	Gesture handle(const Ref<InputEvent> &event);
	/// Whether the button is held down and the mouse has moved. Panels may keep the end of that from handle().
	bool is_dragging() const { return pressed && moved && !two_fingers; }
	void let_go() { pressed = false; }
	/// Where the finger came down.
	Vector2 get_start() const { return start; }

	/// How far from the middle it can look, in a square or in a circle.
	void set_reach(float value, bool round) {
		reach = value;
		is_round = round;
	}
	void set_view(const Vector3 &place, float from) {
		focus = target = place;
		distance = target_distance = from;
	}
	void go_to(const Vector3 &place) { target = place; }
	Vector3 get_place() const { return target; }
	/// Moves with the keys that are held down, and with the mouse at an edge of the window.
	/// Returns true when it moved.
	bool steer(double delta, const Vector2 &mouse, bool use_edges);
	void turn(float angle) { target_yaw += angle; }
	void turn_back();
	void glide(double delta);

	Vector3 get_ground(const Vector2 &point) const;
	Vector2 get_screen(const Vector3 &place) const { return unproject_position(place); }

	/// What is at a point of the screen: a building or something in nature, and someone in front of it.
	struct Sight {
		Person *person = nullptr;
		Place *place = nullptr;
		Source *source = nullptr; // a tree, bush or deposit
		Dwelling *dwelling = nullptr; // of monsters
		Fighter *rival = nullptr; // someone or a building of the other town
		float away = 1e9; // from the camera to the building or source
	};
	Sight see(const Town *town, const Vector2 &point) const;
	/// The mouse was moved, so what is pointed at is meant exactly. A finger is less exact.
	void use_mouse() { touching = false; }

protected:
	static void _bind_methods() {}
	void _notification(int what);

private:
	Sight find_model(const Town *town, const Vector2 &point) const;
	Person *find_person(const Town *town, const std::vector<Fighter *> &rivals, const Vector2 &point, float behind) const;
	void move(const Vector2 &from, const Vector2 &to);
	Vector3 keep_on_map(const Vector3 &place) const;
	void zoom(float factor);
	void turn_or_zoom(const Ref<InputEventMouseButton> &wheel, int way);
	void update();

	Vector3 focus, target; // where it looks, and where it glides to
	float distance = 90, target_distance = 90; // from the camera to what it looks at
	float yaw = 0, target_yaw = 0, pitch, target_pitch; // radians
	float reach = 90;
	bool is_round = false;
	HashMap<int, Vector2> fingers;
	bool pressed = false, moved = false;
	bool touching = false; // the last was a finger, not the mouse
	bool two_fingers = false; // since the first came down
	Vector2 start;
};

} // namespace godot
