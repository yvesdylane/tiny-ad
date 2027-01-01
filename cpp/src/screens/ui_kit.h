#pragma once

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/texture2d.hpp>

#include <functional>

/// The pieces every screen is made of: panels, texts, buttons, pictures.
/// Positions and sizes are in the units of the design, 844 wide and 390 high.
namespace ui {

using namespace godot;

const Color TEXT = Color::hex(0xF6F1E1FF);
const Color TITLE = Color::hex(0xEDE3A7FF);
const Color MUTED = Color::hex(0xCFC4A2FF);
const Color GOOD = Color::hex(0xB4D67AFF);
const Color BAD = Color::hex(0xFF8A70FF);
const Color DARK = Color::hex(0x1E1509FF); // on gold
const Color GOLD = Color::hex(0xA88A45FF);
const Color SELECTED = Color::hex(0xFFD75EFF);
const Color METER = Color::hex(0xD9AE45FF);
const Color METER_GREEN = Color::hex(0x6E9A3AFF);
const Color CHOSEN = Color::hex(0x4A6428FF);

enum FontKind { BODY, BOLD, HEAD, HEAVY };
enum Align { LEFT, CENTER, RIGHT };
enum Look { BROWN, GOLDEN };

using Action = std::function<void()>;

/// Makes a signal handler from a function. It dies with its owner.
Callable handler(Object *owner, const Action &action);
/// The same, for signals that bring an input event.
Callable input_handler(Object *owner, const std::function<void(const Ref<InputEvent> &)> &action);

Ref<Font> font(FontKind kind);
float width_of(const String &text, int size, FontKind kind = BOLD);
Ref<Texture2D> icon(const String &name);
/// An icon by its name, or else the picture of a building of that kind.
Ref<Texture2D> picture(const String &name, int level = 1);
/// An item in the material of its level: stone, iron or steel.
Ref<Texture2D> item_picture(const String &kind, int level);
Ref<Texture2D> load_texture(const String &path);

/// An invisible holder. Touches pass through it.
Control *group(Node *parent, const Rect2 &rect);
/// A control that shows what the function draws. Touches pass through it.
Control *drawing(Node *parent, const Rect2 &rect, const std::function<void(Control *)> &draw);
void shade(Node *parent, const Rect2 &rect, const Color &color);
/// The dark stone background. Touches stop here.
Control *panel(Node *parent, const Rect2 &rect);
/// A darker part of a panel, with a bright ring when selected.
void box(Node *parent, const Rect2 &rect, bool selected = false);
void divider(Node *parent, float x, float y, float height);

/// One line of text, centred on the height of the rectangle.
Label *text(Node *parent, const String &text, const Rect2 &rect, int size, const Color &color = TEXT, FontKind kind = BOLD, Align align = LEFT);
/// Text over several lines, from the top of the rectangle.
Label *paragraph(Node *parent, const String &text, const Rect2 &rect, int size = 16, const Color &color = MUTED, FontKind kind = BODY, Align align = LEFT);

void image(Node *parent, const Ref<Texture2D> &texture, const Rect2 &rect, const Color &tint = Color(1, 1, 1));
/// A picture in a golden frame, filling it without being stretched.
void framed(Node *parent, const Ref<Texture2D> &texture, const Rect2 &rect, bool selected = false, float brightness = 1.0);
void meter(Node *parent, const Rect2 &rect, float percent, const Color &color = METER, float second_percent = 0);
/// A meter that asks how full it is whenever it is drawn.
Control *live_meter(Node *parent, const Rect2 &rect, const std::function<float()> &percent);
/// An icon and a number, such as a cost.
Label *amount(Node *parent, const String &icon_name, const String &value, Vector2 position, float size = 30, const Color &color = TEXT, int font_size = 17);

Button *button(Node *parent, const String &text, const Rect2 &rect, Look look, const Action &action, int size = 18, const String &icon_name = "");
void close_button(Node *parent, Vector2 position, const Action &action);
/// An invisible button over other things.
void touch(Node *parent, const Rect2 &rect, const Action &action);
/// One of several choices, of which one is chosen.
void choice(Node *parent, const String &text, const Rect2 &rect, bool chosen, const Action &action, int size = 17);
/// A row of choices that share the width.
void choices(Node *parent, const PackedStringArray &names, const Rect2 &rect, int chosen, const std::function<void(int)> &action);
/// A grey message where a button would be.
void message(Node *parent, const String &text, const Rect2 &rect, int size = 17);
void slider(Node *parent, const Rect2 &rect, float from, float to, float step, float value, const std::function<void(float)> &changed);

/// One line that the player can write in.
void text_field(Node *parent, const Rect2 &rect, const String &value, const String &empty, int most, const std::function<void(const String &)> &changed);

/// Releases the shared pictures. Called once, when the extension is unloaded.
void free_library();

} // namespace ui
