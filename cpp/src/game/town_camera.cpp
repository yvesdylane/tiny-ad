#include "game/town_camera.h"

#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_magnify_gesture.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/input_event_screen_drag.hpp>
#include <godot_cpp/classes/input_event_screen_touch.hpp>
#include <godot_cpp/classes/viewport.hpp>

using namespace godot;

namespace {

const float PITCH = 0.61; // radians below the horizon, 35 degrees as in 0 A.D.
const float LEAST_PITCH = 0.45, MOST_PITCH = 1.4;
const float TAP_REACH = 6; // a mouse that moves less than this is a click
const float EDGE = 3; // the part of the window at its sides that moves the camera
const float SCROLL = 1.1; // of the distance, in a second
const float TURN = 1.6; // radians in a second
const float PERSON_REACH = 24;
const float SMALL_REACH = 22; // of a touch beside a bush or a deposit
const float NO_HIT = 1e9;

} // namespace

TownCamera::TownCamera() :
		pitch(PITCH), target_pitch(PITCH) {}

void TownCamera::_notification(int what) {
	if (what == NOTIFICATION_READY) {
		set_fov(38);
		set_far(900);
		set_near(1);
		update();
	}
}

void TownCamera::update() {
	set_position(focus + Vector3(0, Math::sin(pitch), -Math::cos(pitch)).rotated(Vector3(0, 1, 0), yaw) * distance);
	set_rotation(Vector3(-pitch, Math::PI + yaw, 0));
}

Vector3 TownCamera::get_ground(const Vector2 &point) const {
	const Vector3 from = project_ray_origin(point), way = project_ray_normal(point);
	const float length = way.y < -0.03 ? -from.y / way.y : 900; // the horizon is far, not endless
	const Vector3 hit = from + way * length;
	return Vector3(hit.x, 0, hit.z);
}

void TownCamera::move(const Vector2 &from, const Vector2 &to) {
	focus += get_ground(from) - get_ground(to);
	focus.x = CLAMP(focus.x, -reach, reach);
	focus.z = CLAMP(focus.z, -reach, reach);
	target = focus;
	update();
}

void TownCamera::zoom(float factor) {
	target_distance = CLAMP(target_distance * factor, 24.0f, MAX(130.0f, reach * 2.0f));
}

bool TownCamera::steer(double delta, const Vector2 &mouse, bool use_edges) {
	const Input *input = Input::get_singleton();
	const auto held = [&](Key key) { return input->is_physical_key_pressed(key); };
	const bool turning = held(KEY_CTRL);
	const Vector2 size = get_viewport()->get_visible_rect().size;
	const auto at_edge = [&](bool near) { return use_edges && near; };
	Vector2 way;
	way.x = (held(KEY_RIGHT) || (held(KEY_D) && !turning) || at_edge(mouse.x >= size.x - EDGE)) - (held(KEY_LEFT) || (held(KEY_A) && !turning) || at_edge(mouse.x < EDGE));
	way.y = (held(KEY_UP) || held(KEY_W) || at_edge(mouse.y < EDGE)) - (held(KEY_DOWN) || (held(KEY_S) && !turning) || at_edge(mouse.y >= size.y - EDGE));
	target_yaw += (held(KEY_E) - held(KEY_Q)) * TURN * delta;
	if (turning) { // with Ctrl the same keys turn it
		target_yaw += way.x * TURN * delta;
		target_pitch = CLAMP(target_pitch - way.y * TURN * delta, (double)LEAST_PITCH, (double)MOST_PITCH);
		return false;
	}
	if (way == Vector2()) {
		return false;
	}
	way = way.normalized() * target_distance * SCROLL * delta;
	target += Vector3(-way.x, 0, way.y).rotated(Vector3(0, 1, 0), yaw);
	target.x = CLAMP(target.x, -reach, reach);
	target.z = CLAMP(target.z, -reach, reach);
	return true;
}

void TownCamera::turn_back() {
	yaw = Math::wrapf(yaw, (float)-Math::PI, (float)Math::PI);
	target_yaw = 0;
	target_pitch = PITCH;
}

/// A step of the wheel. With Shift it turns.
void TownCamera::turn_or_zoom(const Ref<InputEventMouseButton> &wheel, int way) {
	if (!wheel->is_pressed()) {
		return;
	}
	if (wheel->is_shift_pressed()) {
		turn(0.15 * way);
	} else {
		zoom(Math::pow(1.14f, (float)way));
	}
}

TownCamera::Gesture TownCamera::handle(const Ref<InputEvent> &event) {
	const Ref<InputEventScreenTouch> touch = event;
	const Ref<InputEventScreenDrag> drag = event;
	const Ref<InputEventMagnifyGesture> pinch = event;
	const Ref<InputEventMouseButton> button = event;
	const Ref<InputEventMouseMotion> motion = event;
	if (touch.is_valid()) {
		if (touch->is_pressed()) {
			fingers[touch->get_index()] = touch->get_position();
			if (fingers.size() > 1) {
				const bool dragging = pressed && moved && !two_fingers;
				moved = two_fingers = true;
				return dragging ? CANCEL : NOTHING;
			}
		} else {
			fingers.erase(touch->get_index());
		}
	} else if (drag.is_valid()) {
		if (fingers.size() == 2 && fingers.has(drag->get_index())) {
			Vector2 other;
			for (const KeyValue<int, Vector2> &finger : fingers) {
				if (finger.key != drag->get_index()) {
					other = finger.value;
				}
			}
			const Vector2 before = fingers[drag->get_index()], now = drag->get_position();
			zoom(before.distance_to(other) / MAX(now.distance_to(other), 20.0f));
			move((before + other) / 2, (now + other) / 2);
		}
		fingers[drag->get_index()] = drag->get_position();
	} else if (pinch.is_valid()) {
		zoom(1 / pinch->get_factor());
	} else if (button.is_valid()) {
		if (button->get_button_index() == MOUSE_BUTTON_WHEEL_UP) {
			turn_or_zoom(button, -1);
		} else if (button->get_button_index() == MOUSE_BUTTON_WHEEL_DOWN) {
			turn_or_zoom(button, 1);
		} else if (button->get_button_index() == MOUSE_BUTTON_LEFT) {
			const bool released = pressed && !button->is_pressed();
			pressed = button->is_pressed();
			if (pressed) {
				moved = two_fingers = fingers.size() > 1;
				start = button->get_position();
			}
			return !released || two_fingers ? NOTHING : moved ? DROP : TAP;
		}
	} else if (motion.is_valid() && motion->get_button_mask().has_flag(MOUSE_BUTTON_MASK_MIDDLE)) {
		move(motion->get_position() - motion->get_relative(), motion->get_position());
	} else if (motion.is_valid() && pressed && fingers.size() < 2 && !two_fingers) {
		if (!moved && motion->get_position().distance_to(start) < TAP_REACH) {
			return NOTHING;
		}
		moved = true;
		return DRAG;
	}
	return NOTHING;
}

void TownCamera::glide(double delta) {
	const float share = 1 - Math::exp(-10 * delta);
	if (focus.distance_to(target) > 0.02 || Math::abs(distance - target_distance) > 0.02 || Math::abs(yaw - target_yaw) > 0.0005 || Math::abs(pitch - target_pitch) > 0.0005) {
		focus = focus.lerp(target, share);
		distance = Math::lerp(distance, target_distance, share);
		yaw = Math::lerp(yaw, target_yaw, share);
		pitch = Math::lerp(pitch, target_pitch, share);
		update();
	}
}

Person *TownCamera::find_person(const Town *town, const Vector2 &point) const {
	Person *nearest = nullptr;
	float best = PERSON_REACH;
	for (const std::unique_ptr<Person> &person : town->people) {
		const Vector3 place = person->node->get_position();
		if (person->inside || is_position_behind(place)) {
			continue;
		}
		// Near the line from the feet to the mark above the head.
		const Vector2 feet = get_screen(place), head = get_screen(place + Vector3(0, 6, 0));
		const float share = CLAMP((point.y - feet.y) / MIN(head.y - feet.y, -1.0f), 0.0f, 1.0f);
		const float away = point.distance_to(feet.lerp(head, share));
		if (away < best) {
			best = away;
			nearest = person.get();
		}
	}
	return nearest;
}

float TownCamera::get_hit(const WorldModel *model, const Vector2 &point) const {
	const Vector3 from = project_ray_origin(point);
	const Transform3D place = model->get_global_transform(), inverse = place.affine_inverse();
	Vector3 hit;
	bool inside;
	const bool touched = model->is_visible() && model->get_bounds().find_intersects_ray(inverse.xform(from), inverse.basis.xform(project_ray_normal(point)), inside, &hit);
	return touched ? from.distance_to(place.xform(hit)) : NO_HIT;
}

Place *TownCamera::find_place(const Town *town, const Vector2 &point) const {
	Place *nearest = nullptr;
	float best = NO_HIT;
	for (const std::unique_ptr<Place> &place : town->places) {
		if (const float away = get_hit(place->node, point); away < best) {
			best = away;
			nearest = place.get();
		}
	}
	return nearest;
}

Source *TownCamera::find_source(const Town *town, const Vector2 &point) const {
	const Place *place = find_place(town, point);
	Source *nearest = nullptr, *beside = nullptr;
	float best = place ? get_hit(place->node, point) : NO_HIT, least = SMALL_REACH;
	for (const std::unique_ptr<Source> &source : town->sources) {
		const NatureObject *node = source->node;
		if (const float away = get_hit(node, point); away < best) {
			best = away;
			nearest = source.get();
		}
		const Vector3 middle = node->get_global_transform().xform(node->get_bounds().get_center());
		if (node->is_visible() && !is_position_behind(middle) && get_screen(middle).distance_to(point) < least) {
			least = get_screen(middle).distance_to(point);
			beside = source.get();
		}
	}
	return nearest || place ? nearest : beside;
}
