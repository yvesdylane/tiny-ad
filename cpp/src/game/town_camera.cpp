#include "game/town_camera.h"

#include <godot_cpp/classes/input_event_magnify_gesture.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/input_event_screen_drag.hpp>
#include <godot_cpp/classes/input_event_screen_touch.hpp>
#include <godot_cpp/classes/viewport.hpp>

using namespace godot;

namespace {

const float PITCH = 0.583; // radians below the horizon
const float TAP_REACH = 9; // a finger that moves less than this is a tap
const float PERSON_REACH = 24;
const float SMALL_REACH = 22; // of a touch beside a bush or a deposit
const float NO_HIT = 1e9;

} // namespace

void TownCamera::_notification(int what) {
	if (what == NOTIFICATION_READY) {
		set_fov(38);
		set_far(900);
		set_near(1);
		update();
	}
}

void TownCamera::update() {
	set_position(focus + Vector3(0, Math::sin(PITCH), -Math::cos(PITCH)) * distance);
	set_rotation(Vector3(-PITCH, Math::PI, 0));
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
	distance = CLAMP(distance * factor, 32.0f, MAX(130.0f, reach * 2.0f));
	update();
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
			zoom(0.92);
		} else if (button->get_button_index() == MOUSE_BUTTON_WHEEL_DOWN) {
			zoom(1.08);
		} else if (button->get_button_index() == MOUSE_BUTTON_LEFT) {
			const bool released = pressed && !button->is_pressed();
			pressed = button->is_pressed();
			if (pressed) {
				moved = two_fingers = fingers.size() > 1;
				start = button->get_position();
			}
			return !released || two_fingers ? NOTHING : moved ? DROP : TAP;
		}
	} else if (motion.is_valid() && (motion->get_button_mask().has_flag(MOUSE_BUTTON_MASK_RIGHT) || motion->get_button_mask().has_flag(MOUSE_BUTTON_MASK_MIDDLE))) {
		move(motion->get_position() - motion->get_relative(), motion->get_position());
	} else if (motion.is_valid() && pressed && fingers.size() < 2 && !(two_fingers && holding)) {
		if (!moved && motion->get_position().distance_to(start) < TAP_REACH) {
			return NOTHING;
		}
		if (!holding) {
			move(moved ? motion->get_position() - motion->get_relative() : start, motion->get_position());
		}
		moved = true;
		return two_fingers ? NOTHING : DRAG;
	}
	return NOTHING;
}

void TownCamera::look_at_place(const Vector3 &place, float panel_height) {
	const Vector2 size = get_viewport()->get_visible_rect().size;
	const Vector2 seen = get_screen(place);
	const Rect2 open = Rect2(60, 80, size.x - 120, size.y - panel_height - 100);
	const Vector2 wanted = seen.clamp(open.position, open.get_end());
	target = focus + get_ground(seen) - get_ground(wanted);
	target.y = 0;
}

void TownCamera::glide(double delta) {
	if (focus.distance_to(target) > 0.05) {
		focus = focus.lerp(target, 1 - Math::exp(-8 * delta));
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
