#pragma once

#include "ui_kit.h"

#include <functional>

namespace godot {

class Game;
struct Person;
struct Place;

/// One screen of the game. It draws itself in build(), which runs again after every change.
class Screen {
public:
	virtual ~Screen() {}

	virtual void build() = 0;
	/// Whether the town goes on behind this screen.
	virtual bool is_town_running() const { return true; }
	/// Draws marks over the town, every frame.
	virtual void draw_marks(Control *canvas) {}
	/// A touch on the town. The default opens the person or building that was touched.
	virtual void tap(const Vector2 &point);
	virtual void drag(const Vector2 &point) {}
	virtual void closing() {}

	Game *game = nullptr;

protected:
	void top_bar();
	/// A panel over the lower part of the town, with a close button. Returns where to put things.
	Control *bottom_panel(float height);
	/// A panel over the whole window, with a title and a close button.
	Control *full_panel(const String &title);
	void idle_marks(Control *canvas) const;
	/// The cost of something. What there is too little of is red.
	void costs(Control *parent, const Dictionary &cost, Vector2 position, float step, float size = 30, int font_size = 17) const;
};

// The town
Screen *make_map_screen();
Screen *make_build_screen();
Screen *make_place_screen(const String &kind);
Screen *make_idle_screen(Person *only = nullptr);
Screen *make_gather_screen(const std::vector<Person *> &people);
Screen *make_food_screen();
Screen *make_morale_screen();
Screen *make_technology_screen();

// People and buildings
Screen *make_person_screen(Person *person);
Screen *make_school_days_screen(Person *person = nullptr);
Screen *make_place_info_screen(Place *place);
Screen *make_recruit_screen(Place *place);

// Menus
Screen *make_home_screen();
Screen *make_adventure_screen();
Screen *make_battle_screen();
Screen *make_friends_screen();
Screen *make_pause_screen();
Screen *make_settings_screen();

} // namespace godot
