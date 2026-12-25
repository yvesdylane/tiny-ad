#pragma once

#include "screens/ui_kit.h"

#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/variant/dictionary.hpp>

/// The pieces of the panels while playing. Sizes and pictures are those of 0 A.D.'s session,
/// where a button is 38 wide and the bottom panel 1024.
namespace ui {

const float BUTTON = 38;

/// What the mouse shows over a button.
struct Hint {
	String title;
	Key key = KEY_NONE; // that does the same
	String about;
	Dictionary cost;
	String missing; // in red: why it is not possible now
	String more; // smaller, below
};

/// Shows a hint while the mouse is over this control. It is asked for again all the time.
void hint(Control *over, const std::function<Hint()> &get);
/// Forgets the hints of controls that are gone.
void clean_hints();
void forget_hints();
/// Draws the hint of what is under the mouse, in a control that covers the window.
/// stock has what there is to pay with.
void draw_hint(Control *canvas, const Vector2 &mouse, const Dictionary &stock);

/// What is written on a key. Keys are meant by their place, so W A S D is Z Q S D on a French keyboard.
String key_name(Key key);
Ref<Texture2D> hud_picture(const String &name);

enum Part { MAP_PART, LEFT_PART, MIDDLE_PART, RIGHT_PART, QUEUE_PART };
/// One of the panels at the bottom, or the queue above the right one. The mouse stops there.
Control *hud_panel(Node *parent, const Rect2 &rect, Part part);
Control *top_ribbon(Node *parent, float width);
/// The thin golden line around panels.
void draw_frame(Control *canvas, const Rect2 &rect);

struct IconButton {
	Ref<Texture2D> picture;
	Ref<Texture2D> over; // drawn on top, such as an arrow for an upgrade
	String count; // in the middle, with a dark edge
	enum State { READY, LOCKED, TOO_EXPENSIVE } state = READY;
	bool chosen = false; // with yellow corners
	float zoom = 1; // shows only the middle of the picture when it is more
	bool bare = false; // without the dark frame, as for commands
	std::function<float()> progress; // from 0 to 1. The part still to do is covered in green.
	Action action, right_action;
	std::function<Hint()> hint;
};
Control *icon_button(Node *parent, const Rect2 &rect, const IconButton &what);
/// The stone button of the menus, golden under the mouse.
void stone_button(Node *parent, const String &text, const Rect2 &rect, const Action &action, bool enabled = true);

/// A coloured bar with a dark edge and a light over it.
Control *bar(Node *parent, const Rect2 &rect, const Color &full, const Color &empty, const std::function<float()> &share, bool upright = false);
/// A darker part of a panel that ends in a line.
void hud_shade(Node *parent, const Rect2 &rect);

} // namespace ui
