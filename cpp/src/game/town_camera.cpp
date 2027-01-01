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
const float FARTHEST = 360; // from the ground. Large maps are not seen whole
const float TURN = 1.6; // radians in a second
const float SHOULDER = 0.8; // half as wide as people are
const float MOUSE = 4, FINGER = 16; // how far beside something still counts as on it
const float HIDDEN = 1.5; // people this far behind a wall or tree are not touched through it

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
	focus = keep_on_map(focus);
	target = focus;
	update();
}

Vector3 TownCamera::keep_on_map(const Vector3 &place) const {
	return is_round ? place.limit_length(reach) : place.clamp(Vector3(-reach, place.y, -reach), Vector3(reach, place.y, reach));
}

void TownCamera::zoom(float factor) {
	target_distance = CLAMP(target_distance * factor, 24.0f, CLAMP(reach * 2, 130.0f, FARTHEST));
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
	target = keep_on_map(target);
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
		touching = true;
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

/// Someone of this town, or of the other one among the rivals.
Person *TownCamera::find_person(const Town *town, const std::vector<Fighter *> &rivals, const Vector2 &point, float behind) const {
	Person *nearest = nullptr;
	float best = 1;
	const Vector3 eye = get_position(), right = get_transform().basis.get_column(0);
	std::vector<Person *> all;
	for (const std::unique_ptr<Person> &person : town->people) {
		all.push_back(person.get());
	}
	for (Fighter *rival : rivals) {
		if (Person *person = rival->as_person()) {
			all.push_back(person);
		}
	}
	for (Person *person : all) {
		const Vector3 place = person->node->get_position();
		if (person->inside || is_position_behind(place) || eye.distance_to(place) > behind + HIDDEN) {
			continue;
		}
		// Near the line from the feet to the head.
		const Vector2 feet = get_screen(place), head = get_screen(place + Vector3(0, person->node->get_head_height() + 0.4, 0));
		const float width = feet.distance_to(get_screen(place + right * SHOULDER)) + (touching ? FINGER : MOUSE);
		const Vector2 up = head - feet;
		const float share = CLAMP((point - feet).dot(up) / MAX(up.length_squared(), 1.0f), 0.0f, 1.0f);
		const float away = point.distance_to(feet + up * share) / width;
		if (away < best) {
			best = away;
			nearest = person;
		}
	}
	return nearest;
}

/// The nearest building, tree, bush, deposit or animal that is really at this point of the screen, not just near it.
TownCamera::Sight TownCamera::find_model(const Town *town, const Vector2 &point) const {
	const Vector3 from = project_ray_origin(point), way = project_ray_normal(point);
	Sight found;
	const auto is_nearer = [&found](float away) {
		const bool nearer = away >= 0 && away < found.away;
		found.away = nearer ? away : found.away;
		return nearer;
	};
	const Vector3 ground = get_ground(point);
	std::vector<Place *> places;
	for (const std::unique_ptr<Place> &place : town->places) {
		places.push_back(place.get());
	}
	for (Fighter *rival : town->get_seen_rivals()) {
		if (Place *place = rival->as_place()) {
			places.push_back(place);
		}
	}
	for (Place *place : places) {
		const AABB box = place->node->get_bounds();
		const Vector3 inside = place->node->get_global_transform().affine_inverse().xform(ground);
		// The ground between its walls belongs to a building too.
		const bool on_floor = Rect2(box.position.x, box.position.z, box.size.x, box.size.z).has_point(Vector2(inside.x, inside.z));
		if (is_nearer(place->node->find_hit(from, way)) || (on_floor && is_nearer(from.distance_to(ground)))) {
			found.place = place;
		}
	}
	for (const std::unique_ptr<Source> &source : town->sources) {
		if (town->is_known(source->node->get_position()) && is_nearer(source->find_hit(from, way))) {
			found.source = source.get();
			found.place = nullptr;
		}
	}
	for (const std::unique_ptr<Dwelling> &dwelling : town->dwellings) {
		if (dwelling->health <= 0 || !dwelling->node->is_visible()) {
			continue;
		}
		const AABB box = Object::cast_to<MeshInstance3D>(dwelling->node)->get_aabb();
		const Transform3D inverse = dwelling->node->get_global_transform().affine_inverse();
		const Vector3 start = inverse.xform(from), line = inverse.basis.xform(way);
		if (box.intersects_ray(start, line) && is_nearer(MAX((box.get_center() - start).dot(line), 0.0f))) {
			found.dwelling = dwelling.get();
			found.place = nullptr;
			found.source = nullptr;
		}
	}
	if (found.place && found.place->town != town) {
		found.rival = found.place;
		found.place = nullptr;
	}
	return found;
}

TownCamera::Sight TownCamera::see(const Town *town, const Vector2 &point) const {
	Sight found = find_model(town, point);
	if (Person *person = find_person(town, town->get_seen_rivals(), point, found.away); person && person->town != town) {
		found.rival = person;
	} else {
		found.person = person;
		found.rival = person ? nullptr : found.rival;
	}
	const float reach = touching ? FINGER : MOUSE;
	for (int i = 0; i < 8 && !found.place && !found.source && !found.dwelling && !found.rival; i++) { // just beside something thin or small
		const Sight beside = find_model(town, point + Vector2(reach, 0).rotated(i * Math::TAU / 8));
		found.source = beside.source;
		found.place = beside.place && Building::is_gate(beside.place->node->get_kind()) ? beside.place : nullptr; // between its doors
	}
	return found;
}
