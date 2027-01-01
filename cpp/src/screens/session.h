#pragma once

#include "screens/hud.h"
#include "screens/placement.h"
#include "screens/screens.h"
#include "town/town.h"

#include <memory>
#include <vector>

namespace godot {

/// The town while playing. Its controls and panels follow 0 A.D.: click or draw a box to
/// select, right click to give orders, and the panel at the bottom has all the rest.
///
/// session.cpp has the mouse, the keys and what is drawn over the town, session_panels.cpp
/// the panels, session_units.cpp the tree of units, session_battle.cpp groups in a battle and the alarm.
class Session : public Screen {
public:
	void build() override;
	void draw_marks(Control *canvas) override;
	void process(double delta) override;
	String get_pointer() const override;
	void closing() override { placement.reset(); }

	void tap(const Vector2 &point) override;
	void drag(const Vector2 &point) override;
	void drop(const Vector2 &point) override;
	void cancel_drag() override { dragging = false; }
	void order(const Vector2 &point) override;
	bool press(const Ref<InputEventKey> &key) override;
	void cancel() override;

private:
	/// Either people, or buildings, or one tree, bush or deposit, or a building of monsters, or one of the other town.
	struct Selection {
		std::vector<Person *> people;
		std::vector<Place *> places;
		Source *source = nullptr;
		Dwelling *dwelling = nullptr;
		Fighter *rival = nullptr; // of the other town

		bool is_empty() const { return people.empty() && places.empty() && !source && !dwelling && !rival; }
		size_t count() const { return people.size() + places.size(); }
		void forget_gone();
		void add(const Selection &other);
	};

	/// What is at a point of the town.
	struct Goal {
		Vector3 ground;
		Person *person = nullptr;
		Source *source = nullptr;
		Place *place = nullptr;
		Dwelling *dwelling = nullptr;
		Fighter *rival = nullptr;
	};

	enum Aim { NOTHING, PATROL, GUARD, REPAIR, FLARE, ATTACK }; // what the next click on the town is for

	// session.cpp
	void select(const Selection &value);
	void choose(const Selection &touched);
	void select_alike(const Selection &like);
	void select_idle(bool all, bool soldiers = false);
	Selection get_group(int number) const;
	void use_group(int number, bool save, bool add);
	void show_selection();
	Rect2 get_box() const;
	bool is_seen(const Person *person, const Rect2 &area) const;
	Goal look(const Vector2 &point) const;
	Aim get_aim() const;
	String find_task(const Goal &goal) const;
	String find_training(const Person *person, const Place *place) const;
	void give_order(const Goal &goal, Aim what, bool later);
	void attack(const std::vector<Fighter *> &enemies);
	void train(Place *place);
	void set_aim(Aim value);
	void place_building(bool again);
	void begin_placing(const String &kind);
	void begin_moving(Place *place);
	void show_goal(const Goal &goal);
	void draw_goal(Control *canvas) const;
	void draw_selection(Control *canvas) const;
	void draw_people_marks(Control *canvas) const;
	Color get_player_color() const;
	void draw_health(Control *canvas) const;
	void draw_building_marks(Control *canvas) const;
	void draw_patrol(Control *canvas) const;
	void draw_border(Control *canvas, const BorderPart &part) const;
	void draw_rally(Control *canvas, const Place *place) const;
	void send_flare(const Vector3 &where);
	int64_t get_state() const;

	// What the buttons and keys do
	void stop();
	void back_to_work();
	void unload();
	void demolish();
	void recruit(int number, bool many);
	void leave();

	// session_panels.cpp
	void top_bar(Control *parent);
	void menu(Control *parent);
	void group_buttons(Control *parent);
	void small_map(Control *parent, const Rect2 &rect);
	void draw_map_marks(Control *canvas) const;
	Vector3 get_map_place(const Vector2 &point) const;
	void left_panel(Control *panel);
	void middle_panel(Control *panel);
	void right_panel(Control *panel);
	void queue_panel(Control *parent, const Rect2 &rect);
	void person_details(Control *panel, Person *person);
	void place_details(Control *panel, Place *place);
	void creature_details(Control *panel, Creature *creature);
	void source_details(Control *panel, Source *source);
	void rival_details(Control *panel, Fighter *rival);
	void dwelling_details(Control *panel, Dwelling *dwelling);
	/// The town of monsters that is selected, or nullptr.
	const CreatureGroup *get_monster_town() const;
	void many_details(Control *panel);
	void commands(Control *panel);
	void herd_buttons(Control *panel, Place *pen);
	void machine_buttons(Control *panel, Place *workshop);
	void market_buttons(Control *panel);
	bool is_market_open() const;
	int count_deals() const;
	void building_buttons(Control *panel);
	void class_buttons(Control *panel, int row);
	void item_buttons(Control *panel, int row, Place *forge);
	void melt_buttons(Control *panel, int row, Place *forge);
	void recruit_buttons(Control *panel);
	void upgrade_button(Control *panel, int row);
	void item_upgrade_button(Control *panel, int row);
	void value_row(Control *panel, float y, const std::function<String()> &name, const std::function<String()> &value, const Color &color, const std::function<float()> &share);
	void names(Control *panel, const String &first, const std::function<String()> &second, const String &band);
	Place *get_forge() const;

	// session_units.cpp
	void unit_tree(Control *parent);
	void unit_details(Control *panel, const Rect2 &area);
	ui::Hint describe_unit(const Unit *unit) const;
	std::vector<Person *> get_present(const Unit *unit) const;
	std::vector<Unit *> get_chosen_units() const;
	bool are_only_units() const;
	void toggle_units(const std::vector<Unit *> &units);
	void click_unit(Unit *unit);
	void join_unit(Unit *unit);

	// session_battle.cpp
	enum Page { BY_ITSELF, BATTLE, BUILD }; // of the right panel, for people
	bool is_battle_page() const;
	void page_tabs(Control *parent, const Vector2 &corner);
	void battle_panel(Control *panel);
	void select_squad(const Squad *squad);
	void alarm_bell(Control *parent);
	bool find_flag(const Squad *squad, Rect2 &flag) const;
	const Squad *find_flag_at(const Vector2 &point) const;
	void draw_flags(Control *canvas) const;
	bool can_draw_front() const;
	bool get_front(Vector3 &middle, float &turn, float &width) const;
	void draw_front(Control *canvas) const;
	void draw_comparison(Control *canvas) const;
	Page page = BY_ITSELF;
	bool alarm_open = false;
	bool drawing_front = false; // with the right button
	Vector2 front_start, front_end;
	void order_at(const Vector2 &point);

	std::vector<Dictionary> get_recruits() const;
	String find_recruit_lock(const Dictionary &kind) const;

	Selection selected, before; // before: the people selected when a first click took them away
	Selection groups[10]; // beside the units, which know their own number
	Aim aim = NOTHING;
	bool aim_kept = false; // for more stops of a patrol, until Shift is let go
	std::unique_ptr<Placement> placement;
	bool turning = false; // the building in the hand, with the mouse
	bool dragging = false;
	Vector2 finger;
	Vector2 last_tap;
	uint64_t last_tap_time = 0, last_group_time = 0; // milliseconds
	int last_group = -1;
	Goal hover;
	double hover_age = 0, state_age = 0; // seconds
	int64_t shown_state = 0;
	Person *followed = nullptr;
	Vector3 camera_places[4];
	bool has_camera_place[4] = {};
	size_t next_idle = 0;
	bool tree_open = false;
	const Unit *last_unit = nullptr; // that was clicked
	uint64_t last_unit_time = 0;
	bool menu_open = false, hidden = false;
	int item_level = 1, build_level = 1;
	String given = "food"; // at the market
	int build_page = 0; // of the buttons for buildings
	Control *map_marks = nullptr;

	Vector3 goal;
	float goal_radius = 0;
	uint64_t goal_time = 0;
	Vector3 flare;
	uint64_t flare_time = 0;
};

} // namespace godot
