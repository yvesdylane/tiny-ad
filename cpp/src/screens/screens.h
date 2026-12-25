#pragma once

#include "screens/ui_kit.h"

#include <functional>
#include <vector>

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
	/// Whether one finger does something here. Otherwise it moves the map.
	virtual bool uses_drag() const { return false; }
	virtual void drag(const Vector2 &point) {}
	virtual void drop(const Vector2 &point) {}
	virtual void cancel_drag() {}
	virtual void closing() {}
	/// Runs every frame while the screen is open.
	virtual void process() {}

	Game *game = nullptr;

	/// Keeps texts and meters right while time passes, without building the screen again.
	void update_live() const;
	void forget_live() { live.clear(); }

protected:
	void top_bar();
	/// A panel over the lower part of the town, with a close button. Returns where to put things.
	Control *bottom_panel(float height);
	/// A panel over the whole window, with a title and a close button.
	Control *full_panel(const String &title);
	/// Marks over people: idle ones, those who can advance, and those who wait for something.
	void people_marks(Control *canvas) const;
	/// How far the builders are, over every site, and how many people are inside a building.
	void building_marks(Control *canvas) const;
	/// A button above a panel that selects those who are in a building.
	void select_inside(const Place *place, float y);
	/// A text that is asked for again and again.
	void keep(Label *label, const std::function<String()> &text);
	/// A drawing that is made again and again.
	void keep(Control *drawing);
	/// The cost of something. What there is too little of is red.
	void costs(Control *parent, const Dictionary &cost, Vector2 position, float step, float size = 30, int font_size = 17) const;

private:
	std::vector<std::function<void()>> live;
};

// The town
Screen *make_map_screen();
Screen *make_build_screen();
Screen *make_place_screen(const String &kind);
/// Gives a task to these people, or to those who are idle when there are none.
Screen *make_task_screen(const std::vector<Person *> &people = {}, const String &task = "wood");
Screen *make_gather_screen(const std::vector<Person *> &people);
Screen *make_food_screen();
Screen *make_morale_screen();
Screen *make_technology_screen();

// People and buildings
Screen *make_person_screen(Person *person);
Screen *make_class_screen(Person *person);
Screen *make_school_days_screen(Person *person = nullptr);
/// Barracks have a screen of their own, unless the levels are asked for.
Screen *make_place_info_screen(Place *place, bool levels = false);
Screen *make_recruit_screen(Place *place);

// Items
Screen *make_forge_screen(Place *place);
Screen *make_items_screen(Person *person);

// Menus
Screen *make_home_screen();
Screen *make_adventure_screen();
Screen *make_battle_screen();
Screen *make_friends_screen();
Screen *make_pause_screen();
Screen *make_settings_screen();
Screen *make_lost_screen(bool story);

} // namespace godot
