#pragma once

#include "game/link.h"
#include "game/town_camera.h"
#include "screens/screens.h"
#include "town/town.h"

#include <godot_cpp/classes/control.hpp>

#include <memory>
#include <vector>

namespace godot {

/// What the player chose on the settings screen. Kept between runs.
struct Settings {
	int music = 70, sounds = 100;
	int quality = 1; // low, medium, high
	int size = 125; // of the panels in a town, in percent
	bool edges = true; // the mouse at an edge of the window moves the camera
	bool full_screen = true;
};

/// The whole game: the town below, and one screen on top of it. Screens lie on
/// a pile, so closing one brings back the one it was opened from.
class Game : public Control {
	GDCLASS(Game, Control)

public:
	/// Corners and edges of the window that a part of a screen can keep to. Positions
	/// inside are those of the design, 844 wide and 390 high.
	enum Side { TOP_LEFT, TOP, TOP_RIGHT, BOTTOM_LEFT, BOTTOM, BOTTOM_RIGHT, MIDDLE };
	Control *at(Side side) const;
	/// The whole window.
	Control *get_layer() const { return content; }
	Vector2 get_window_size() const { return get_viewport_rect().size; }
	Vector2 get_mouse() const { return get_viewport()->get_mouse_position(); }
	bool is_mouse_on_panel() const;
	/// Shows one of the pictures in assets/ui/cursors as the mouse pointer, or the computer's own when there is no name.
	void set_pointer(const String &name);

	void open(Screen *screen);
	void back();
	/// Closes everything above the first screen.
	void back_to_start();
	/// Draws the open screen again, after something changed.
	void refresh();
	/// The same, but not while the player holds a button down.
	void refresh_later() { needs_update = true; }

	Town *town = nullptr;
	TownCamera *camera = nullptr;
	Town *story = nullptr; // the adventure, which waits while a battle is played
	Settings settings;
	std::unique_ptr<Link> link; // to a friend, while there is one or the player looks for one

	/// Goes on with the story, or begins a new one from a start such as "village", with the choice for Town::begin().
	void play_story(const String &new_start = "", const Dictionary &choice = Dictionary());
	void play_battle(const String &start_name, const Dictionary &choice);
	/// The battle that the link has agreed on.
	void play_with_friend();
	void leave_town();
	/// Saves and closes the game.
	void quit();
	/// The saved story, or that of this moment. Empty when there is none.
	Dictionary get_story() const;
	void save_story();
	void change_settings(const Settings &value);

	bool is_paused() const { return paused; }
	void set_paused(bool value);
	float get_speed() const { return speed; }
	void set_speed(float value);

	void _unhandled_input(const Ref<InputEvent> &event) override;

protected:
	static void _bind_methods() {}
	void _notification(int what);

private:
	void show_town(Town *value);
	void close(size_t count);
	void apply_settings();
	void apply_size();
	void handle_key(const Ref<InputEventKey> &key);
	void pass_time(double delta);
	void look_for_end();
	void move_camera(double delta);
	void build_screens();
	void erase_story();
	void draw_notices(Control *canvas) const;

	Control *overlay = nullptr; // marks drawn over the town
	String pointer; // the picture it has now
	Control *hints = nullptr; // over everything
	Control *content = nullptr;
	std::vector<std::unique_ptr<Screen>> screens, closed;
	bool paused = false, runs = true; // runs: whether the people of the town move
	bool mouse_inside = false;
	float speed = 1;
	bool is_over = false; // the battle is won, and the player stays to look around
	bool needs_refresh = false; // because of the player
	bool needs_update = false; // because time went on. Waits while a finger is down.
	double unsaved = 0, texts_age = 0; // seconds
	Dictionary saved_story;
};

} // namespace godot
