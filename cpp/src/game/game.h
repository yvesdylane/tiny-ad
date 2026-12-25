#pragma once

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
	Vector2 get_window_size() const { return get_viewport_rect().size; }

	void open(Screen *screen);
	void back();
	/// Closes everything above the first screen.
	void back_to_start();
	/// Draws the open screen again, after something changed.
	void refresh();

	Town *town = nullptr;
	TownCamera *camera = nullptr;
	Town *story = nullptr; // the adventure, which waits while a battle is played
	std::vector<Person *> selected; // those the player gives orders to
	Settings settings;

	/// Goes on with the story, or begins a new one from a start such as "village".
	void play_story(const String &new_start = "");
	void play_battle(const String &start_name);
	void leave_town();
	/// The saved story, or that of this moment. Empty when there is none.
	Dictionary get_story() const;
	void change_settings(const Settings &value);

	void _unhandled_input(const Ref<InputEvent> &event) override;

protected:
	static void _bind_methods() {}
	void _notification(int what);

private:
	void show_town(Town *value);
	void close(size_t count);
	void apply_settings();
	void save_story();
	void erase_story();
	void draw_notices(Control *canvas) const;

	Control *overlay = nullptr; // marks drawn over the town
	Control *content = nullptr;
	std::vector<std::unique_ptr<Screen>> screens, closed;
	bool needs_refresh = false; // because of the player
	bool needs_update = false; // because time went on. Waits while a finger is down.
	double unsaved = 0, texts_age = 0; // seconds
	Dictionary saved_story;
};

} // namespace godot
