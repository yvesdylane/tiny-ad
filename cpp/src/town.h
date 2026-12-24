#pragma once

#include "citizen.h"
#include "town_paths.h"
#include "world_model.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/texture2d.hpp>

#include <memory>
#include <vector>

namespace godot {

struct Place {
	Building *node = nullptr;
	bool built = true; // false while it is a building site
	double work_left = 0, work = 0; // seconds of one builder, for building or upgrading
	bool gone = false; // the site was cancelled. Kept, because a screen may still show it.

	bool needs_builders() const { return work_left > 0 && !gone; }
	float get_progress() const { return work > 0 ? 1 - work_left / work : 1; }
};

/// A tree, bush or deposit that people take from.
struct Source {
	NatureObject *node = nullptr;
	String kind; // what it is when it is full grown
	int variant = 1;
	double amount = 0;
	double days_to_grow = 0; // more than 0 when it was used up and comes back
};

/// Someone who lives in the town.
struct Person {
	enum Stage { RESTING, WALKING, WORKING, WAITING };

	Citizen *node = nullptr;
	String title = "Citizen"; // the class: Citizen, Woodcutter, Footman...
	String task = "idle"; // a key of "tasks" in the data file
	int stats[4] = {}; // health, strength, speed, defence
	double stat_progress[4] = {}; // from 0 to 1, on the way to the next point
	Dictionary skills; // name: [level, percent of the way to the next one]
	String traits;
	double school_days = 0; // more than 0 while at school
	bool gone = false; // dead. Kept, because a screen may still show them.

	// What they are doing at this moment. Not saved: people decide again.
	Stage stage = RESTING;
	double seconds = 0; // left of this stage
	double rate = 1; // how fast they work
	std::vector<Vector3> way; // the corners still ahead
	size_t corner = 0;
	Vector3 home, facing; // where they idle, and what they look at while working
	bool delivering = false, gathering = false, refusing = false;
	String load; // the resource they carry
	int load_amount = 0;
	Source *source = nullptr;
	Place *place = nullptr;
	String trouble; // why they wait

	SubViewport *portrait = nullptr;
	Citizen *model = nullptr; // in the portrait
	Camera3D *painter = nullptr;

	bool is_idle() const { return task == "idle" && school_days <= 0 && !gone; }
};

/// Someone being recruited.
struct Recruit {
	Dictionary kind;
	double seconds_left = 0;
	Place *at = nullptr;
};

/// Something the player should know, shown for a moment.
struct Notice {
	String text;
	double seconds_left;
};

/// A town that lives: its people work, eat, learn and build. The player only gives
/// tasks. All numbers are in data/sample_game.json.
///
/// town.cpp has the scene and the orders, town_work.cpp what people do from second
/// to second, town_days.cpp food, morale and learning, town_save.cpp the saved file.
class Town : public Node3D {
	GDCLASS(Town, Node3D)

public:
	static const Dictionary &data();
	static void free_library();

	/// Loads the scene of a start, village or town, or goes on from a saved town.
	void begin(const String &start_name, const Dictionary &saved = Dictionary());
	Dictionary save() const;

	Dictionary start; // the values this town started with
	Dictionary stock; // food, wood, stone, iron
	Dictionary fields; // name: [level, percent]
	int morale = 0, day = 1, general_level = 1;
	double day_time = 0; // from 0 to 1
	int ration = 100;
	bool extra_meal_given = false;
	int automatic_rations[3] = {};
	double tools = 0, religion = 0;
	double good_food_days = 0, low_days = 0, generous_days = 0, hungry_days = 0;
	std::vector<std::unique_ptr<Person>> people, dead;
	std::vector<std::unique_ptr<Place>> places, cancelled;
	std::unique_ptr<Recruit> recruit;
	std::vector<Notice> notices;

	std::vector<Person *> get_idle() const;
	int count_people() const { return people.size(); }
	int count_working(const String &task) const;
	int get_room() const;
	int get_field_level(const String &field) const;
	int get_field_percent(const String &field) const;
	bool has_building(const String &kind) const;
	int count_students() const;
	int count_school_places() const;
	/// How much of a resource the stores can hold.
	int get_space(const String &resource) const;

	// Food and morale
	int get_ration() const; // after the automatic rations
	double get_food_per_day() const;
	int get_extra_meal() const;
	void give_extra_meal();
	/// The parts that morale is made of: food, battles, losses, administrator, religion.
	int get_morale_part(const String &part) const;
	bool is_in_revolt() const;

	// Learning
	static int get_skill_level(const Person *person, const String &skill);
	/// The skill that this person's task trains. Soldiers train a weapon on patrol.
	static String get_trained_skill(const Person *person);
	/// The class someone can become: name, icon, skill, level and building. Empty when there is none yet.
	static Dictionary get_next_class(const Person *person);
	/// What is missing for that class. Empty when they are ready.
	String find_class_lock(const Dictionary &next) const;
	bool is_ready_to_advance(const Person *person) const;
	void advance_class(Person *person);
	/// How many percent of a level someone adds to their field in a day at school.
	double get_school_percent(const Person *person, const String &field) const;
	void send_to_school(Person *person, int days);
	void call_back(Person *person);

	/// What is missing to pay for this, such as "Needs 10 more wood". Empty when there is enough.
	String find_missing(const Dictionary &cost) const;
	void pay(const Dictionary &cost, int sign = 1); // -1 gives it back

	void set_task(Person *person, const String &task);
	/// Someone goes there and stays a while, then goes on with their task.
	void gather(Person *person, const Vector3 &goal);
	void start_upgrade(Place *place);
	/// Stops an upgrade, or takes away a building site. The cost comes back.
	void stop_work(Place *place);
	void start_recruit(const Dictionary &kind, Place *at);
	void stop_recruit();
	static Dictionary get_upgrade_cost(const Place *place);
	static Dictionary get_recruit_cost(const Dictionary &kind);

	/// Whether a building of this kind can stand here.
	bool is_free(const String &kind, const Vector3 &position, float turn) const;
	/// Pays for a building and marks out its site. Builders do the rest.
	Place *build(const String &kind, const Vector3 &position, float turn);

	/// Lets time pass. Returns true when something the screens show has changed.
	bool advance(double delta);

	Ref<Texture2D> get_portrait(Person *person);
	/// Finishes new portraits. Called every frame, also when time stands still.
	void draw_portraits();
	Ref<Texture2D> get_map() const;
	float get_map_size() const { return start["map_size"]; }

protected:
	static void _bind_methods() {}

private:
	// town.cpp
	Person *add_person(Citizen *node, const Dictionary &source);
	Place *add_place(Building *node);
	void add_source(NatureObject *node);
	void show_ground();
	void show_map();
	void find_paths();
	int get_by_level(const Place *place, const Array &by_level) const;

	// town_work.cpp
	void decide(Person *person);
	void decide_work(Person *person);
	void walk(Person *person, const Vector3 &goal);
	void wait(Person *person, const String &trouble);
	void rest(Person *person, double seconds);
	void arrive(Person *person);
	void finish(Person *person);
	void work_steadily(Person *person, double seconds);
	void hold(Person *person, const String &resource, int amount);
	void move(Person *person, double delta);
	double get_rate(const Person *person, const String &task) const;
	Dictionary find_collecting(const String &task) const;
	Source *find_source(const Person *person, const Array &kinds, bool with_amount) const;
	Place *find_store(const Vector3 &from, const String &resource) const;
	Place *find_workplace(const Person *person, const String &task) const;
	Vector3 get_door(const Place *place) const;
	void finish_building(Place *place);
	void show_progress(Place *place);
	void use_up(Source *source);
	void show_source(Source *source);

	// town_days.cpp
	void pass_time(double seconds);
	void eat(double days);
	void learn(Person *person, double days);
	void raise_field(const String &field, double percent);
	void begin_day();
	void update_morale();
	void die(Person *person, const String &how);
	void tell(const String &text, const String &key = "");

	// town_save.cpp
	void restore(const Dictionary &saved);

	Ref<RandomNumberGenerator> random;
	Node3D *world = nullptr;
	SubViewport *map = nullptr;
	int portraits_to_draw = 0;
	std::vector<std::unique_ptr<Source>> sources;
	TownPaths paths;
	bool paths_changed = true, changed = false, map_changed = false;
	double slice = 0; // seconds since pass_time()
	double eaten = 0; // part of a food not yet taken from the stock
	double food_part = 0, losses = 0; // of morale
	Dictionary told; // the day something was last told
};

} // namespace godot
