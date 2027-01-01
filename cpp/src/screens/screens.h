#pragma once

#include "screens/ui_kit.h"

#include <godot_cpp/classes/input_event_key.hpp>

#include <functional>
#include <vector>

namespace godot {

class Game;
struct Person;

/// One screen of the game. It draws itself in build(), which runs again after every change.
class Screen {
public:
	virtual ~Screen() {}

	virtual void build() = 0;
	/// Whether the town goes on while this screen is open.
	virtual bool is_town_running() const { return true; }
	/// Whether the screen below is still seen around it.
	virtual bool is_dialog() const { return false; }
	/// Draws marks over the town, every frame.
	virtual void draw_marks(Control *canvas) {}
	/// Runs every frame while the screen is open, with the seconds since the last one.
	virtual void process(double delta) {}
	virtual void closing() {}
	/// The picture of the mouse pointer now, or nothing for the usual arrow.
	virtual String get_pointer() const { return ""; }

	// The mouse on the town: a click of the left button, or a move while it is held down.
	virtual void tap(const Vector2 &point) {}
	virtual void drag(const Vector2 &point) {}
	virtual void drop(const Vector2 &point) {}
	virtual void cancel_drag() {}
	/// A click of the right button on the town.
	virtual void order(const Vector2 &point) {}
	/// A key was pressed. Returns whether it meant something.
	virtual bool press(const Ref<InputEventKey> &key) { return false; }
	/// Escape, or Android's back gesture.
	virtual void cancel();

	Game *game = nullptr;

	/// Keeps texts and meters right while time passes, without building the screen again.
	void update_live() const;
	void forget_live() { live.clear(); }

protected:
	/// A panel in the middle of the window, with a close button. Positions are those of the
	/// design, 844 by 390, where the panel ends at 384. Returns where to put things.
	Control *low_panel(float height, bool closable = true);
	/// A bigger one, with a title.
	Control *full_panel(const String &title);
	/// A text that is asked for again and again.
	void keep(Label *label, const std::function<String()> &text);
	/// A drawing that is made again and again.
	void keep(Control *drawing);

private:
	/// Clicks beside a dialog close nothing and reach nothing.
	void block();

	std::vector<std::function<void()>> live;
};

/// A screen in front of the town.
class Dialog : public Screen {
public:
	bool is_dialog() const override { return true; }
};

/// The town, with everything the player can do there.
Screen *make_session_screen();

// Dialogs about the town
Screen *make_food_screen();
Screen *make_morale_screen();
Screen *make_technology_screen(const String &field = "military");
Screen *make_class_screen(Person *person);
Screen *make_school_days_screen(Person *person = nullptr);
Screen *make_items_screen(Person *person);
/// The mouse and the keys.
Screen *make_controls_screen();
Screen *make_question_screen(const String &title, const String &text, const String &yes, const ui::Action &action);

// Menus
Screen *make_home_screen();
Screen *make_adventure_screen();
Screen *make_battle_screen();
/// To meet a friend for a battle with this start and the choice for Town::begin().
Screen *make_friends_screen(const String &start, const Dictionary &choice);
Screen *make_settings_screen();
/// When a town has fallen, or when a battle can't go on for some reason.
Screen *make_end_screen(bool story, bool won, const String &reason = "");

} // namespace godot
