#include "screens/hud.h"

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/style_box_empty.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/templates/hash_map.hpp>

#include <vector>

namespace ui {

namespace {

const Color RESOURCE_RED = Color(1, 0, 0, 0.35);
const Color HINT_BACK = Color::hex(0x1C140CF2), KEY_COLOR = Color::hex(0xFFC04DFF);

HashMap<uint64_t, std::function<Hint()>> &hints() {
	static HashMap<uint64_t, std::function<Hint()>> all;
	return all;
}

/// By place, because a panel that is built again under a still mouse gets no news of it.
bool is_over(const Control *control) {
	return Rect2(Vector2(), control->get_size()).has_point(control->get_local_mouse_position());
}

/// A button without a look of its own. draw makes it.
Button *bare_button(Node *parent, const Rect2 &rect, const std::function<void(Button *)> &draw) {
	Button *button = memnew(Button);
	button->set_focus_mode(Control::FOCUS_NONE);
	Ref<StyleBoxEmpty> nothing;
	nothing.instantiate();
	for (const char *state : { "normal", "hover", "pressed", "hover_pressed", "disabled" }) {
		button->add_theme_stylebox_override(state, nothing);
	}
	button->set_position(rect.position);
	button->set_size(rect.size);
	button->connect("draw", handler(button, [button, draw] { draw(button); }));
	parent->add_child(button);
	return button;
}

void draw_outlined(Control *canvas, const String &value, const Rect2 &rect, int size, const Color &color = Color(1, 1, 1)) {
	const Ref<Font> face = font(BOLD);
	const float height = face->get_ascent(size);
	const Vector2 place = Vector2(rect.get_center().x - width_of(value, size) / 2, rect.get_center().y + height * 0.38);
	canvas->draw_string_outline(face, place, value, HORIZONTAL_ALIGNMENT_LEFT, -1, size, 5, Color(0, 0, 0));
	canvas->draw_string(face, place, value, HORIZONTAL_ALIGNMENT_LEFT, -1, size, color);
}

/// Breaks a text into lines that are not wider than this.
PackedStringArray wrap(const String &value, int size, float width, FontKind kind) {
	PackedStringArray lines;
	for (const String &part : value.split("\n")) {
		String line;
		for (const String &word : part.split(" ")) {
			const String longer = line.is_empty() ? word : line + String(" ") + word;
			if (!line.is_empty() && width_of(longer, size, kind) > width) {
				lines.push_back(line);
				line = word;
			} else {
				line = longer;
			}
		}
		lines.push_back(line);
	}
	return lines;
}

} // namespace

Ref<Texture2D> hud_picture(const String &name) {
	return load_texture("res://assets/ui/session/" + name + ".png");
}

String key_name(Key key) {
	if (key == KEY_PERIOD) {
		return ".";
	}
	if (key == KEY_DELETE) {
		return "Delete";
	}
	if (key == KEY_SLASH || key == KEY_COMMA || key == KEY_BRACKETLEFT || key == KEY_BRACKETRIGHT) { // as on an American keyboard
		return String::chr(key);
	}
	const DisplayServer *display = DisplayServer::get_singleton();
	const Key label = key >= KEY_A && key <= KEY_Z ? display->keyboard_get_keycode_from_physical(key) : key;
	return OS::get_singleton()->get_keycode_string(label == KEY_NONE ? key : label);
}

void hint(Control *over, const std::function<Hint()> &get) {
	hints()[over->get_instance_id()] = get;
}

void forget_hints() {
	hints().clear();
}

void clean_hints() {
	std::vector<uint64_t> gone;
	for (const KeyValue<uint64_t, std::function<Hint()>> &entry : hints()) {
		const Node *node = Object::cast_to<Node>(ObjectDB::get_instance(entry.key));
		if (!node || node->is_queued_for_deletion()) {
			gone.push_back(entry.key);
		}
	}
	for (const uint64_t id : gone) {
		hints().erase(id);
	}
}

void draw_hint(Control *canvas, const Vector2 &mouse, const Dictionary &stock) {
	const Control *over = nullptr;
	const std::function<Hint()> *get = nullptr;
	for (const KeyValue<uint64_t, std::function<Hint()>> &entry : hints()) {
		const Control *control = Object::cast_to<Control>(ObjectDB::get_instance(entry.key));
		if (control && control->is_visible_in_tree() && is_over(control)) {
			over = control;
			get = &entry.value;
		}
	}
	if (!over) {
		return;
	}
	const Hint hint = (*get)();
	if (hint.title.is_empty()) {
		return;
	}
	const float WIDTH = 300, EDGE = 9;
	const int BIG = 17, NORMAL = 16, SMALL = 14;
	const PackedStringArray about = hint.about.is_empty() ? PackedStringArray() : wrap(hint.about, NORMAL, WIDTH, BODY);
	const PackedStringArray missing = hint.missing.is_empty() ? PackedStringArray() : wrap(hint.missing, NORMAL, WIDTH, BOLD);
	const PackedStringArray more = hint.more.is_empty() ? PackedStringArray() : wrap(hint.more, SMALL, WIDTH, BODY);
	const String key = hint.key == KEY_NONE ? String() : "[" + key_name(hint.key) + "]";
	float width = width_of(hint.title, BIG) + (key.is_empty() ? 0 : width_of(key, NORMAL) + 8);
	bool costs = false;
	float cost_width = 0;
	for (const char *name : { "food", "wood", "stone", "iron" }) {
		if ((int)hint.cost.get(name, 0) > 0) {
			costs = true;
			cost_width += 28 + width_of(itos(hint.cost[name]), NORMAL);
		}
	}
	width = MAX(width, cost_width);
	const auto widen = [&](const PackedStringArray &lines, int size, FontKind kind) {
		for (const String &line : lines) {
			width = MAX(width, width_of(line, size, kind));
		}
	};
	widen(about, NORMAL, BODY);
	widen(missing, NORMAL, BOLD);
	widen(more, SMALL, BODY);
	const Vector2 size = Vector2(width + 2 * EDGE, 2 * EDGE + 18 + about.size() * 18 + (costs ? 23 : 0) + missing.size() * 18 + (more.is_empty() ? 0 : 4 + more.size() * 16));

	// Above the button in the lower half of the window, below it in the upper half.
	const Rect2 button = over->get_global_rect();
	const Vector2 window = canvas->get_size();
	const bool low = button.position.y > window.y / 2;
	Vector2 place = Vector2(mouse.x - (low ? size.x / 2 : 0), low ? MIN(button.position.y - size.y - 8, mouse.y - size.y - 12) : button.get_end().y + 8);
	place = place.clamp(Vector2(4, 4), (window - size - Vector2(4, 4)).max(Vector2(4, 4)));
	const Rect2 area = Rect2(place.round(), size.ceil());
	canvas->draw_rect(area, HINT_BACK);
	canvas->draw_rect(area.grow(-0.5), Color::hex(0xD8AE4AFF), false, 1);
	Vector2 pen = area.position + Vector2(EDGE, EDGE + 14);
	const auto write = [&](const String &value, int size, FontKind kind, const Color &color) {
		canvas->draw_string(font(kind), pen, value, HORIZONTAL_ALIGNMENT_LEFT, -1, size, color);
	};
	write(hint.title, BIG, BOLD, SELECTED);
	if (!key.is_empty()) {
		canvas->draw_string(font(BOLD), pen + Vector2(width_of(hint.title, BIG) + 8, 0), key, HORIZONTAL_ALIGNMENT_LEFT, -1, NORMAL, KEY_COLOR);
	}
	pen.y += 18;
	for (const String &line : about) {
		write(line, NORMAL, BODY, TEXT);
		pen.y += 18;
	}
	if (costs) {
		float x = pen.x;
		for (const char *name : { "food", "wood", "stone", "iron" }) {
			const int price = hint.cost.get(name, 0);
			if (price > 0) {
				canvas->draw_texture_rect(icon(name), Rect2(x, pen.y - 15, 20, 20), false);
				canvas->draw_string(font(BOLD), Vector2(x + 21, pen.y), itos(price), HORIZONTAL_ALIGNMENT_LEFT, -1, NORMAL, (int)stock.get(name, 0) >= price ? TEXT : BAD);
				x += 28 + width_of(itos(price), NORMAL);
			}
		}
		pen.y += 23;
	}
	for (const String &line : missing) {
		write(line, NORMAL, BOLD, BAD);
		pen.y += 18;
	}
	pen.y += 2;
	for (const String &line : more) {
		write(line, SMALL, BODY, MUTED);
		pen.y += 16;
	}
}

void draw_frame(Control *canvas, const Rect2 &rect) {
	const Ref<Texture2D> flat = hud_picture("line_horizontal"), upright = hud_picture("line_vertical");
	const Vector2 end = rect.get_end();
	for (const float x : { rect.position.x, end.x - 4 }) {
		canvas->draw_texture_rect(upright, Rect2(x, rect.position.y + 2, 4, rect.size.y - 4), false);
	}
	for (const float y : { rect.position.y, end.y - 4 }) {
		canvas->draw_texture_rect(flat, Rect2(rect.position.x + 1, y, rect.size.x - 2, 4), false);
	}
}

Control *hud_panel(Node *parent, const Rect2 &rect, Part part) {
	Control *control = drawing(parent, rect, [part](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size()), inside = area.grow(-3);
		if (part == MAP_PART) {
			c->draw_rect(area, Color(0, 0, 0));
		} else if (part == QUEUE_PART) {
			c->draw_texture_rect(hud_picture("panels"), inside, false, Color(0.8, 0.8, 0.8));
			c->draw_texture_rect(hud_picture("shade"), inside, false);
		} else {
			c->draw_texture_rect(hud_picture("panels"), inside, false);
		}
		draw_frame(c, area);
	});
	control->set_mouse_filter(Control::MOUSE_FILTER_STOP);
	return control;
}

Control *top_ribbon(Node *parent, float width) {
	Control *control = drawing(parent, Rect2(-3, 0, width + 6, 36), [](Control *c) {
		c->draw_texture_rect(hud_picture("stone"), Rect2(Vector2(), c->get_size()), true, Color(0.55, 0.5, 0.45));
		c->draw_texture_rect(hud_picture("ribbon"), Rect2(Vector2(), c->get_size()), false, Color(1, 1, 1, 0.85));
		for (const float y : { 0.0f, 32.0f }) {
			c->draw_texture_rect(hud_picture("line_horizontal"), Rect2(0, y, c->get_size().x, 4), false);
		}
	});
	control->set_mouse_filter(Control::MOUSE_FILTER_STOP);
	return control;
}

Control *icon_button(Node *parent, const Rect2 &rect, const IconButton &what) {
	Button *button = bare_button(parent, rect, [what](Button *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size());
		const bool over = is_over(c), usable = what.state == IconButton::READY;
		if (!what.bare) {
			c->draw_texture_rect(hud_picture("button"), area, false);
			if (over && usable) {
				c->draw_rect(area.grow(-1), Color(1, 0.86, 0.5, 0.55));
			}
		}
		const Rect2 inside = what.bare ? area : area.grow(-3 * area.size.x / BUTTON);
		const float light = what.state == IconButton::LOCKED ? 0.42 : c->is_pressed() && usable ? 0.75 : what.bare && over ? 1.35 : 1.0;
		if (what.picture.is_valid()) {
			const Vector2 full = what.picture->get_size();
			const float scale = MIN(full.x / inside.size.x, full.y / inside.size.y) / what.zoom;
			c->draw_texture_rect_region(what.picture, inside, Rect2((full - inside.size * scale) / 2, inside.size * scale), Color(light, light, light));
		}
		if (what.state == IconButton::TOO_EXPENSIVE) {
			c->draw_rect(inside, RESOURCE_RED);
		}
		if (what.over.is_valid()) {
			c->draw_texture_rect(what.over, inside, false, Color(light, light, light));
		}
		if (what.progress) {
			const float left = CLAMP(1 - what.progress(), 0.0f, 1.0f);
			c->draw_rect(Rect2(inside.position + Vector2(0, inside.size.y * (1 - left)), Vector2(inside.size.x, inside.size.y * left)), Color(0, 1, 0, 0.42));
		}
		if (what.chosen) {
			c->draw_texture_rect(hud_picture("corners"), inside, false);
		}
		if (!what.count.is_empty()) {
			draw_outlined(c, what.count, area, 17);
		}
	});
	if (what.action) {
		button->connect("pressed", handler(button, what.action));
	}
	if (what.right_action) {
		button->connect("gui_input", input_handler(button, [action = what.right_action](const Ref<InputEvent> &event) {
			const Ref<InputEventMouseButton> click = event;
			if (click.is_valid() && click->is_pressed() && click->get_button_index() == MOUSE_BUTTON_RIGHT) {
				action();
			}
		}));
	}
	if (what.hint) {
		hint(button, what.hint);
	}
	return button;
}

void stone_button(Node *parent, const String &value, const Rect2 &rect, const Action &action, bool enabled) {
	Button *button = bare_button(parent, rect, [value, enabled](Button *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size());
		const bool over = enabled && is_over(c);
		c->draw_texture_rect(hud_picture(over ? "menu_button_over" : "menu_button"), area, false, c->is_pressed() ? Color(0.75, 0.75, 0.75) : Color(1, 1, 1));
		c->draw_rect(area.grow(-0.5), Color::hex(0x5E4F2BFF), false, 1);
		draw_outlined(c, value, area, 17, enabled ? TEXT : Color(0.6, 0.6, 0.6));
	});
	if (enabled) {
		button->connect("pressed", handler(button, action));
	}
}

Control *bar(Node *parent, const Rect2 &rect, const Color &full, const Color &empty, const std::function<float()> &share, bool upright) {
	return drawing(parent, rect, [=](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size());
		const float part = CLAMP(share(), 0.0f, 1.0f);
		c->draw_rect(area.grow(1), Color(0, 0, 0, 0.7));
		c->draw_rect(area, empty);
		c->draw_rect(upright ? Rect2(0, area.size.y * (1 - part), area.size.x, area.size.y * part) : Rect2(0, 0, area.size.x * part, area.size.y), full);
		c->draw_texture_rect(hud_picture(upright ? "bar_light_vertical" : "bar_light"), area, false);
	});
}

void hud_shade(Node *parent, const Rect2 &rect) {
	drawing(parent, rect, [](Control *c) {
		const Vector2 size = c->get_size();
		c->draw_texture_rect(hud_picture("shade"), Rect2(0, 0, size.x, size.y - 4), false);
		c->draw_texture_rect(hud_picture("shade_edge"), Rect2(0, size.y - 5, size.x, 5), false);
	});
}

} // namespace ui
