#include "screens/ui_kit.h"
#include "rules/rules.h"
#include "screens/hud.h"

#include <godot_cpp/classes/atlas_texture.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/font_variation.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/style_box_empty.hpp>
#include <godot_cpp/classes/style_box_texture.hpp>
#include <godot_cpp/classes/text_server.hpp>
#include <godot_cpp/classes/text_server_manager.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/callable_custom.hpp>

#include <memory>

namespace ui {

namespace {

const int CELL = 128, COLUMNS = 8; // of icons.png, see tools/build_ui_art.py
const int BUILDING_CELL = 240, BUILDING_COLUMNS = 8; // of buildings.jpg
const char *BUILDING_ORDER[] = { "town_centre", "house", "farm", "field", "storehouse", "woodcutter", "blacksmith", "school",
	"temple", "barracks", "archery_range", "stable", "watchtower", "wall", "wall_tower", "gate",
	"animal_pen", "fence", "fence_gate", "pavement", "flag", "fountain", "decorative_tree", "fruit_bush", "planted_tree", "house_of_healing", "library", "bolt_tower", "fortress", "siege_workshop", "stone_tower", "market" };

const char *ITEM_ORDER[] = { "axe", "hammer", "pickaxe", "farm_tool", "lance", "sword", "bow", "shield", "bag", "armour" }; // of items.jpg

struct Library {
	HashMap<String, Ref<Texture2D>> textures; // by path, icon name, or building kind and level
	HashMap<int, Ref<Font>> fonts;
	Ref<StyleBox> buttons[2], pressed[2], nothing;
	Dictionary icon_numbers;
};
std::unique_ptr<Library> shared;

Library &library() {
	if (!shared) {
		shared = std::make_unique<Library>();
		shared->icon_numbers = JSON::parse_string(FileAccess::get_file_as_string("res://assets/ui/icons.json"));
	}
	return *shared;
}

class FunctionCallable : public CallableCustom {
public:
	using Function = std::function<void(const Variant **, int)>;

	FunctionCallable(Object *owner, const Function &function) :
			owner(owner->get_instance_id()), function(function) {}

	uint32_t hash() const override { return hash_murmur3_one_64((uint64_t)this); }
	String get_as_text() const override { return "function"; }
	CompareEqualFunc get_compare_equal_func() const override {
		return [](const CallableCustom *a, const CallableCustom *b) { return a == b; };
	}
	CompareLessFunc get_compare_less_func() const override {
		return [](const CallableCustom *a, const CallableCustom *b) { return a < b; };
	}
	bool is_valid() const override { return ObjectDB::get_instance(owner) != nullptr; }
	ObjectID get_object() const override { return owner; }
	void call(const Variant **arguments, int count, Variant &result, GDExtensionCallError &error) const override {
		error.error = GDEXTENSION_CALL_OK;
		const Function copy = function; // the action may free the button that holds this
		copy(arguments, count);
	}

private:
	ObjectID owner;
	Function function;
};

Ref<Texture2D> cut(const String &key, const String &sheet, const Rect2 &region) {
	if (const Ref<Texture2D> *existing = library().textures.getptr(key)) {
		return *existing;
	}
	Ref<AtlasTexture> part;
	part.instantiate();
	part->set_atlas(load_texture(sheet));
	part->set_region(region);
	part->set_filter_clip(true);
	library().textures[key] = part;
	return part;
}

Ref<StyleBox> button_box(Look look, bool pressed) {
	Library &shared = library();
	Ref<StyleBox> &box = (pressed ? shared.pressed : shared.buttons)[look];
	if (box.is_null()) {
		Ref<StyleBoxTexture> made;
		made.instantiate();
		made->set_texture(load_texture(look == BROWN ? "res://assets/ui/button_brown.png" : "res://assets/ui/button_gold.png"));
		if (look == BROWN) {
			made->set_texture_margin_all(8);
		}
		made->set_content_margin_all(0);
		if (pressed) {
			made->set_modulate(Color(0.72, 0.72, 0.72));
		}
		box = made;
	}
	return box;
}

/// The part of a texture that fills a rectangle of this size without stretching.
Rect2 cover(const Ref<Texture2D> &texture, const Vector2 &size) {
	const Vector2 full = texture->get_size();
	const float scale = MIN(full.x / size.x, full.y / size.y);
	return Rect2((full - size * scale) / 2, size * scale);
}

Label *label(Node *parent, const String &value, int size, const Color &color, FontKind kind, Align align) {
	Label *label = memnew(Label);
	label->set_text(value);
	label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	label->add_theme_font_override("font", font(kind));
	label->add_theme_font_size_override("font_size", size);
	label->add_theme_color_override("font_color", color);
	if (color != DARK) {
		label->add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.9));
		label->add_theme_constant_override("shadow_offset_x", 0);
		label->add_theme_constant_override("shadow_offset_y", 1);
		label->add_theme_constant_override("shadow_outline_size", 2);
	}
	label->set_horizontal_alignment((HorizontalAlignment)align);
	parent->add_child(label);
	return label;
}

} // namespace

void free_library() {
	forget_hints();
	shared.reset();
}

Callable handler(Object *owner, const Action &action) {
	const FunctionCallable::Function function = [action](const Variant **, int) { action(); };
	return Callable(memnew(FunctionCallable(owner, function)));
}

Callable input_handler(Object *owner, const std::function<void(const Ref<InputEvent> &)> &action) {
	const FunctionCallable::Function function = [action](const Variant **arguments, int count) {
		if (count > 0) {
			action(*arguments[0]);
		}
	};
	return Callable(memnew(FunctionCallable(owner, function)));
}

Ref<Texture2D> load_texture(const String &path) {
	if (const Ref<Texture2D> *existing = library().textures.getptr(path)) {
		return *existing;
	}
	const Ref<Texture2D> texture = ResourceLoader::get_singleton()->load(path);
	library().textures[path] = texture;
	return texture;
}

Ref<Font> font(FontKind kind) {
	static const char *FILES[] = { "AlegreyaSans-Medium", "AlegreyaSans-Bold", "Cinzel", "AlegreyaSans-ExtraBold" };
	Ref<Font> &font = library().fonts[kind];
	if (font.is_null()) {
		font = ResourceLoader::get_singleton()->load(String("res://assets/ui/fonts/") + FILES[kind] + ".ttf");
		TextServer *server = Object::cast_to<TextServer>(*TextServerManager::get_singleton()->get_primary_interface());
		Ref<FontVariation> variation;
		variation.instantiate();
		variation->set_base_font(font);
		Dictionary values;
		if (kind == HEAD) { // this file holds every weight
			values[server->name_to_tag("wght")] = 700;
			variation->set_variation_opentype(values);
		} else { // numbers as tall as capitals
			values[server->name_to_tag("lnum")] = 1;
			variation->set_opentype_features(values);
		}
		font = variation;
	}
	return font;
}

float width_of(const String &text, int size, FontKind kind) {
	return font(kind)->get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x;
}

Ref<Texture2D> icon(const String &name) {
	const int number = library().icon_numbers.get(name, -1);
	ERR_FAIL_COND_V_MSG(number < 0, Ref<Texture2D>(), "No such icon: " + name);
	return cut(name, "res://assets/ui/icons.png", Rect2(number % COLUMNS * CELL, number / COLUMNS * CELL, CELL, CELL));
}

Ref<Texture2D> item_picture(const String &kind, int level) {
	for (size_t row = 0; row < std::size(ITEM_ORDER); row++) {
		if (kind == ITEM_ORDER[row]) {
			const int column = (CLAMP(level, 1, 6) - 1) / 2;
			return cut(kind + String(" item ") + itos(column), "res://assets/ui/items.jpg", Rect2(column * CELL, row * CELL, CELL, CELL));
		}
	}
	ERR_FAIL_V_MSG(Ref<Texture2D>(), "No picture of this item: " + kind);
}

Ref<Texture2D> picture(const String &name, int level) {
	if (Dictionary(Rules::get("buildings").get(name, Dictionary())).has("workshop")) { // a siege machine
		return hud_picture(name);
	}
	for (size_t i = 0; i < std::size(BUILDING_ORDER); i++) {
		if (name == BUILDING_ORDER[i] && !library().icon_numbers.has(name)) {
			const int number = (int)i * 3 + CLAMP(level, 1, 3) - 1;
			return cut(name + itos(level), "res://assets/ui/buildings.jpg",
					Rect2(number % BUILDING_COLUMNS * BUILDING_CELL, number / BUILDING_COLUMNS * BUILDING_CELL, BUILDING_CELL, BUILDING_CELL));
		}
	}
	return icon(name);
}

Control *group(Node *parent, const Rect2 &rect) {
	Control *control = memnew(Control);
	control->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	control->set_position(rect.position);
	control->set_size(rect.size);
	parent->add_child(control);
	return control;
}

Control *drawing(Node *parent, const Rect2 &rect, const std::function<void(Control *)> &draw) {
	Control *control = group(parent, rect);
	control->connect("draw", handler(control, [control, draw] { draw(control); }));
	return control;
}

void shade(Node *parent, const Rect2 &rect, const Color &color) {
	drawing(parent, rect, [color](Control *c) { c->draw_rect(Rect2(Vector2(), c->get_size()), color); });
}

Control *panel(Node *parent, const Rect2 &rect) {
	Control *control = drawing(parent, rect, [](Control *c) {
		// The frame keeps its width, and the stone inside repeats instead of stretching.
		const Ref<Texture2D> stone = load_texture("res://assets/ui/panel.png");
		const Vector2 size = c->get_size(), tile = Vector2(500, 244);
		for (float y = 0; y < size.y; y += tile.y) {
			for (float x = 0; x < size.x; x += tile.x) {
				const Vector2 part = Vector2(MIN(tile.x, size.x - x), MIN(tile.y, size.y - y));
				c->draw_texture_rect_region(stone, Rect2(Vector2(x, y), part), Rect2(Vector2(6, 6), part));
			}
		}
		static const uint32_t LINES[] = { 0x0B0906FF, 0x5E4F2BFF, 0xA88A45FF, 0x5E4F2BFF, 0x0B0906FF, 0x17130CFF };
		for (int i = 0; i < 6; i++) {
			c->draw_rect(Rect2(Vector2(i + 0.5, i + 0.5), size - Vector2(2 * i + 1, 2 * i + 1)), Color::hex(LINES[i]), false, 1);
		}
	});
	control->set_mouse_filter(Control::MOUSE_FILTER_STOP);
	return control;
}

void box(Node *parent, const Rect2 &rect, bool selected) {
	drawing(parent, rect, [selected](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size());
		c->draw_rect(area, Color(0, 0, 0, 0.38));
		c->draw_rect(area.grow(-0.5), Color::hex(0x5C4B28FF), false, 1);
		if (selected) {
			c->draw_rect(area.grow(0.5), SELECTED, false, 3);
		}
	});
}

void divider(Node *parent, float x, float y, float height) {
	drawing(parent, Rect2(x - 1, y, 4, height), [](Control *c) {
		c->draw_rect(Rect2(Vector2(), c->get_size()), Color(0, 0, 0));
		c->draw_rect(Rect2(1, 0, 2, c->get_size().y), Color::hex(0x6E5A30FF));
	});
}

Label *text(Node *parent, const String &value, const Rect2 &rect, int size, const Color &color, FontKind kind, Align align) {
	Label *made = label(parent, value, size, color, kind, align);
	const float height = font(kind)->get_height(size);
	made->set_position(Vector2(rect.position.x, rect.get_center().y - height / 2));
	made->set_size(Vector2(rect.size.x, height));
	return made;
}

Label *paragraph(Node *parent, const String &value, const Rect2 &rect, int size, const Color &color, FontKind kind, Align align) {
	Label *made = label(parent, value, size, color, kind, align);
	made->set_autowrap_mode(TextServer::AUTOWRAP_WORD);
	const float extra = size * 1.2 - font(kind)->get_height(size); // the design's lines are 1.2 times the size apart
	made->add_theme_constant_override("line_spacing", Math::round(extra));
	made->set_position(rect.position);
	made->set_size(rect.size);
	return made;
}

void image(Node *parent, const Ref<Texture2D> &texture, const Rect2 &rect, const Color &tint) {
	drawing(parent, rect, [texture, tint](Control *c) {
		if (texture.is_valid()) {
			c->draw_texture_rect(texture, Rect2(Vector2(), c->get_size()), false, tint);
		}
	});
}

void framed(Node *parent, const Ref<Texture2D> &texture, const Rect2 &rect, bool selected, float brightness) {
	drawing(parent, rect, [=](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size());
		c->draw_rect(area.grow(1), Color(0, 0, 0));
		c->draw_rect(area, GOLD);
		c->draw_rect(area.grow(-2), Color(0, 0, 0));
		const Rect2 inside = area.grow(-3);
		if (texture.is_valid()) {
			c->draw_texture_rect_region(texture, inside, cover(texture, inside.size), Color(brightness, brightness, brightness));
		}
		if (selected) {
			c->draw_rect(area.grow(2.5), SELECTED, false, 3);
		}
	});
}

void meter(Node *parent, const Rect2 &rect, float percent, const Color &color, float second_percent) {
	drawing(parent, rect, [=](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size()), inside = area.grow(-1);
		c->draw_rect(area, Color::hex(0x8A7340FF));
		c->draw_rect(inside, Color::hex(0x0E0B07FF));
		if (second_percent > percent) {
			c->draw_rect(Rect2(inside.position, Vector2(inside.size.x * MIN(second_percent, 100) / 100, inside.size.y)), METER_GREEN);
		}
		c->draw_rect(Rect2(inside.position, Vector2(inside.size.x * CLAMP(percent, 0, 100) / 100, inside.size.y)), color);
	});
}

Control *live_meter(Node *parent, const Rect2 &rect, const std::function<float()> &percent) {
	return drawing(parent, rect, [percent](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size()), inside = area.grow(-1);
		c->draw_rect(area, Color::hex(0x8A7340FF));
		c->draw_rect(inside, Color::hex(0x0E0B07FF));
		c->draw_rect(Rect2(inside.position, Vector2(inside.size.x * CLAMP(percent(), 0, 100) / 100, inside.size.y)), METER);
	});
}

Label *amount(Node *parent, const String &icon_name, const String &value, Vector2 position, float size, const Color &color, int font_size) {
	image(parent, icon(icon_name), Rect2(position, Vector2(size, size)));
	return text(parent, value, Rect2(position.x + size + 3, position.y, 60, size), font_size, color);
}

Button *button(Node *parent, const String &value, const Rect2 &rect, Look look, const Action &action, int size, const String &icon_name) {
	Button *button = memnew(Button);
	button->set_text(icon_name.is_empty() ? value : String());
	button->set_focus_mode(Control::FOCUS_NONE);
	button->add_theme_stylebox_override("normal", button_box(look, false));
	button->add_theme_stylebox_override("hover", button_box(look, false));
	button->add_theme_stylebox_override("pressed", button_box(look, true));
	button->add_theme_stylebox_override("hover_pressed", button_box(look, true));
	button->add_theme_font_override("font", font(BOLD));
	button->add_theme_font_size_override("font_size", size);
	for (const char *state : { "font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color" }) {
		button->add_theme_color_override(state, look == BROWN ? TEXT : DARK);
	}
	button->set_position(rect.position);
	button->connect("pressed", handler(button, action));
	parent->add_child(button);
	if (value.contains("\n")) {
		button->add_theme_constant_override("line_spacing", 0);
	}
	button->set_size(rect.size);
	if (!icon_name.is_empty()) { // the icon and the text together are in the middle
		const float side = 34, gap = 7, left = (rect.size.x - side - gap - width_of(value, size)) / 2;
		image(button, icon(icon_name), Rect2(left, (rect.size.y - side) / 2, side, side));
		text(button, value, Rect2(left + side + gap, 0, rect.size.x, rect.size.y), size, look == BROWN ? TEXT : DARK);
	}
	return button;
}

void close_button(Node *parent, Vector2 position, const Action &action) {
	Button *made = button(parent, "", Rect2(position, Vector2(44, 44)), BROWN, action);
	drawing(made, Rect2(0, 0, 44, 44), [](Control *c) {
		for (const float side : { 1.0f, -1.0f }) {
			c->draw_line(Vector2(22 - 6 * side, 16), Vector2(22 + 6 * side, 28), TITLE, 2.6, true);
		}
	});
}

void touch(Node *parent, const Rect2 &rect, const Action &action) {
	Library &shared = library();
	if (shared.nothing.is_null()) {
		shared.nothing = Ref<StyleBoxEmpty>(memnew(StyleBoxEmpty));
	}
	Button *button = memnew(Button);
	button->set_focus_mode(Control::FOCUS_NONE);
	for (const char *state : { "normal", "hover", "pressed", "hover_pressed" }) {
		button->add_theme_stylebox_override(state, shared.nothing);
	}
	button->set_position(rect.position);
	button->set_size(rect.size);
	button->connect("pressed", handler(button, action));
	parent->add_child(button);
}

void choice(Node *parent, const String &value, const Rect2 &rect, bool chosen, const Action &action, int size) {
	drawing(parent, rect, [chosen](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size());
		c->draw_rect(area, chosen ? CHOSEN : Color(0, 0, 0, 0.38));
		c->draw_rect(area.grow(-0.5), Color::hex(0x5C4B28FF), false, 1);
	});
	text(parent, value, rect, size, chosen ? Color(1, 1, 1) : MUTED, BOLD, CENTER);
	touch(parent, rect, action);
}

void choices(Node *parent, const PackedStringArray &names, const Rect2 &rect, int chosen, const std::function<void(int)> &action) {
	const float gap = 4, width = (rect.size.x - gap * (names.size() - 1)) / names.size();
	for (int i = 0; i < names.size(); i++) {
		choice(parent, names[i], Rect2(rect.position + Vector2(i * (width + gap), 0), Vector2(width, rect.size.y)), i == chosen,
				[action, i] { action(i); });
	}
}

void message(Node *parent, const String &value, const Rect2 &rect, int size) {
	Control *area = drawing(parent, rect, [](Control *c) {
		const Rect2 area = Rect2(Vector2(), c->get_size());
		c->draw_rect(area, Color(0, 0, 0, 0.45));
		c->draw_rect(area.grow(-0.5), Color::hex(0x6E5A30FF), false, 1);
	});
	area->set_mouse_filter(Control::MOUSE_FILTER_STOP); // a touch must not reach the town behind
	text(parent, value, rect, size, MUTED, BOLD, CENTER);
}

void slider(Node *parent, const Rect2 &rect, float from, float to, float step, float value, const std::function<void(float)> &changed) {
	const float HANDLE = 24;
	std::shared_ptr<float> current = std::make_shared<float>(value);
	Control *control = drawing(parent, rect, [=](Control *c) {
		const Vector2 size = c->get_size();
		const Rect2 track = Rect2(0, size.y / 2 - 6, size.x, 12);
		c->draw_rect(track, GOLD);
		c->draw_rect(track.grow(-2), Color::hex(0x0E0B07FF));
		const float x = (*current - from) / (to - from) * (size.x - HANDLE);
		const Rect2 handle = Rect2(x, size.y / 2 - 18, HANDLE, 36);
		c->draw_rect(handle.grow(1), GOLD);
		c->draw_rect(handle, Color::hex(0x1A1208FF));
		c->draw_texture_rect_region(load_texture("res://assets/ui/button_gold.png"), handle.grow(-2), Rect2(100, 3, 40, 22));
	});
	control->set_mouse_filter(Control::MOUSE_FILTER_STOP);
	control->connect("gui_input", input_handler(control, [=](const Ref<InputEvent> &event) {
		const Ref<InputEventMouseButton> click = event;
		const Ref<InputEventMouseMotion> motion = event;
		if ((click.is_valid() && click->is_pressed() && click->get_button_index() == MOUSE_BUTTON_LEFT) ||
				(motion.is_valid() && motion->get_button_mask().has_flag(MOUSE_BUTTON_MASK_LEFT))) {
			const float x = ((Ref<InputEventMouse>)event)->get_position().x;
			const float share = CLAMP((x - HANDLE / 2) / (control->get_size().x - HANDLE), 0, 1);
			const float next = Math::snapped(from + share * (to - from), step);
			if (next != *current) {
				*current = next;
				control->queue_redraw();
				changed(next);
			}
		}
	}));
}

void text_field(Node *parent, const Rect2 &rect, const String &value, const String &empty, int most, const std::function<void(const String &)> &changed) {
	box(parent, rect);
	const Ref<StyleBox> nothing = Ref<StyleBoxEmpty>(memnew(StyleBoxEmpty));
	LineEdit *field = memnew(LineEdit);
	for (const char *state : { "normal", "focus", "read_only" }) {
		field->add_theme_stylebox_override(state, nothing);
	}
	field->add_theme_font_override("font", font(BOLD));
	field->add_theme_font_size_override("font_size", 17);
	field->add_theme_color_override("font_color", TEXT);
	field->add_theme_color_override("font_placeholder_color", Color(MUTED, 0.45));
	field->add_theme_color_override("caret_color", TITLE);
	field->set_max_length(most);
	field->set_placeholder(empty);
	field->set_text(value);
	field->set_position(rect.position + Vector2(10, 0));
	parent->add_child(field);
	field->set_size(rect.size - Vector2(20, 0));
	const FunctionCallable::Function function = [changed](const Variant **arguments, int count) {
		if (count > 0) {
			changed(*arguments[0]);
		}
	};
	field->connect("text_changed", Callable(memnew(FunctionCallable(field, function))));
}

} // namespace ui
