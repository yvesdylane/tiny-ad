#pragma once

#include "citizen.h"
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

/// Someone who lives in the town.
struct Person {
	Citizen *node = nullptr;
	String title = "Citizen"; // the class: Citizen, Woodcutter, Footman...
	String task = "idle"; // a key of "tasks" in the data file
	int stats[4] = {}; // health, strength, speed, defence
	Dictionary skills; // name: [level, percent of the way to the next one]
	String traits;
	int school_days = 0; // more than 0 while at school
	bool walking = false;
	Vector3 goal;
	SubViewport *portrait = nullptr;
	Citizen *model = nullptr; // in the portrait
	Camera3D *painter = nullptr;
};

struct Place {
	Building *node = nullptr;
	double upgrade_left = 0; // seconds, more than 0 while upgrading
};

/// Someone being recruited.
struct Recruit {
	Dictionary kind;
	double seconds_left = 0;
	Place *at = nullptr;
};

/// A town: its scene, its stock, its people and buildings. Most of the rules are
/// still examples, read from data/sample_game.json.
class Town : public Node3D {
	GDCLASS(Town, Node3D)

public:
	static const Dictionary &data();
	static void free_library();

	/// Loads the scene of a start: village or town.
	void begin(const String &start_name);

	Dictionary start; // the values this town started with
	Dictionary stock; // food, wood, stone, iron
	int people_count = 0, room = 0, morale = 0, day = 1, general_level = 1;
	int ration = 100;
	bool extra_meal_given = false;
	int automatic_rations[3] = {};
	std::vector<std::unique_ptr<Person>> people;
	std::vector<std::unique_ptr<Place>> places;
	std::unique_ptr<Recruit> recruit;

	std::vector<Person *> get_idle() const;
	int get_field_level(const String &field) const;
	int get_field_percent(const String &field) const;
	bool has_building(const String &kind) const;
	int count_students() const;
	int count_school_places() const;

	/// What is missing to pay for this, such as "Needs 10 more wood". Empty when there is enough.
	String find_missing(const Dictionary &cost) const;
	void pay(const Dictionary &cost, int sign = 1); // -1 gives it back

	void set_task(Person *person, const String &task);
	void walk_to(Person *person, const Vector3 &goal);
	void start_upgrade(Place *place);
	void stop_upgrade(Place *place);
	void start_recruit(const Dictionary &kind, Place *at);
	void stop_recruit();
	static Dictionary get_upgrade_cost(const Place *place);
	static Dictionary get_recruit_cost(const Dictionary &kind);

	/// Whether a building of this kind can stand here.
	bool is_free(const String &kind, const Vector3 &position, float turn) const;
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
	void add_person(Citizen *node, const Dictionary &source);
	void show_ground();
	void show_map();
	Vector3 find_goal(const String &task);

	Ref<RandomNumberGenerator> random;
	Node3D *world = nullptr;
	SubViewport *map = nullptr;
	int portraits_to_draw = 0;
};

} // namespace godot
