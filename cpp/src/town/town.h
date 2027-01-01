#pragma once

#include "models/citizen.h"
#include "models/world_model.h"
#include "people/person.h"
#include "town/creature.h"
#include "town/exploration.h"
#include "town/ground.h"
#include "town/squad.h"
#include "town/territory.h"
#include "town/wall_walk.h"
#include "world/town_paths.h"

#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/texture2d.hpp>

#include <functional>
#include <memory>
#include <vector>

namespace godot {

/// One that is raised in a pen. Its place is as seen from the pen.
struct PenAnimal {
	String kind;
	double grown = 0; // from 0 to 1
	bool outside = false; // in the pasture, not in the yard
	bool dead = false;
	CreatureModel *node = nullptr;
	Vector3 goal;
	double seconds = 0; // until it walks on, or is taken away
};

/// What the player told a gate to do.
enum class GateOrder { BY_ITSELF, OPEN, CLOSED };

/// A building or machine, or the site of one.
struct Place : Fighter {
	Town *town = nullptr; // that it belongs to
	int id = 0; // the same on every computer that plays this battle
	Building *node = nullptr;
	bool built = true; // false while it is a building site
	double work_left = 0, work = 0; // seconds of one builder, for building or upgrading
	bool on_wall = false; // a gate or tower on a wall that stood already, so it cost less
	bool gone = false; // taken away. Kept, because a screen may still show it.

	// Where new people go, and what they work at there.
	bool has_rally = false;
	Vector3 rally;
	Source *rally_source = nullptr;
	Place *rally_place = nullptr;

	Building *ladder = nullptr; // on a wall, while guards use it
	Building *next = nullptr; // the next level of a wall, growing around it

	Dictionary paid; // for all its levels. Empty when it was there from the beginning.
	Dictionary spending; // on the work that is not finished
	bool moving = false; // a building that stood elsewhere, and is closed until it stands again

	GateOrder order = GateOrder::BY_ITSELF; // of a gate
	bool shut = false; // a gate that nobody gets through now
	double reload = 0; // seconds until its great bow can shoot again

	// Only a machine can go somewhere.
	Fighter *target = nullptr; // that it was told to shoot at

	double harm = 0; // points of health that it lost
	double hit = 1000; // seconds since it was damaged
	std::vector<Node3D *> fires; // on a damaged one
	bool discovered = false; // the player of the other town has seen it

	std::vector<PenAnimal> herd;
	double meat = 0; // that waits to be carried away
	bool keeps_grown = false; // until the player uses them. Otherwise the herders do it by themselves.
	std::vector<Vector3> pasture; // squares of 1 x 1 that fences close in
	std::vector<uint8_t> pasture_squares;
	bool is_pasture(const Vector3 &place) const;
	int count_animals(const String &kind = "", bool only_grown = false) const;

	bool needs_builders() const { return work_left > 0 && !gone; }
	/// Also those that stand, but are damaged.
	bool needs_work() const { return needs_builders() || (built && harm > 0 && !gone); }
	float get_progress() const { return work > 0 ? 1 - work_left / work : 1; }

	Node3D *get_body() const override { return node; }
	double get_stat(int stat) const override;
	double get_health_share() const override;
	bool can_be_hurt() const override { return !gone; }
	float get_girth() const override;
	Place *as_place() override { return this; }
	Town *get_side() const override { return town; }
};

/// A tree, bush, deposit or animal that people take from.
struct Source {
	Node3D *node = nullptr;
	NatureObject *plant = nullptr; // the same node, unless it is an animal
	Creature *creature = nullptr;
	String kind; // what it is when it is full grown
	int variant = 1;
	double amount = 0, full = 0;
	String book; // which one lies here, when it is one
	bool added = false; // planted or found, so not in the scene
	double days_to_grow = 0; // more than 0 when it was used up and comes back

	/// Used up for good, or its ground was built on.
	bool is_gone() const { return amount <= 0 && days_to_grow <= 0; }
	bool is_bush() const { return kind == "berry_bush"; }
	/// How far along a line it is hit, or below 0.
	float find_hit(const Vector3 &from, const Vector3 &way) const { return plant ? plant->find_hit(from, way) : creature->node->find_hit(from, way); }
};

/// A piece of a wall that is being planned.
struct WallPiece {
	Vector3 place;
	float turn = 0;
	float length = Building::WALL_LENGTH;
};

/// An item to forge.
struct Order {
	Item item;
	Item from; // when it is an upgrade, what it was
	Person *owner = nullptr; // who gets it back
	Dictionary cost; // what was paid
	double work_left = 0, work = 0; // seconds of a smith at normal speed
	Person *maker = nullptr;

	float get_progress() const { return 1 - work_left / work; }
};

/// People being recruited together. Each building works on its first ones.
struct Recruit {
	Dictionary kind;
	int count = 1;
	double seconds_left = 0, seconds = 0;
	Place *at = nullptr;

	float get_progress() const { return 1 - seconds_left / seconds; }
};

/// People who belong together, saved with the town. The line says what they become, and never what they do.
struct Unit {
	String line; // a key of "unit_lines" in the rules
	int number = 1; // in its line
	int path = 0; // which of the paths of the line they follow
	int key = -1; // the number that calls them, or -1

	String get_name() const; // such as "Swords 2"
	static Array get_paths(const String &line);
};

/// How hard it is to take a building.
struct Resistance {
	int points = 0;
	float share = 1; // of the points it would have inside the border
	int recovery = 0; // points that come back in a second
	int guards = 0; // people inside it or on guard, who add to that
	bool outside = false;
};

/// Something the player should know, shown for a moment.
/// A loss that still hurts as much as on the first day.
struct Grief {
	double days = 0, points = 0; // left of the mourning, and the morale it costs
};

struct Notice {
	String text;
	double seconds_left;
};

class ComputerPlayer;

/// A town that lives: its people work, eat, learn and build. The player only gives
/// tasks. All numbers are in the files of data/.
///
/// town.cpp has the scene and the orders, town_work.cpp what people do from second
/// to second, town_days.cpp food and learning, town_morale.cpp morale, town_units.cpp units and what they learn by themselves, town_squads.cpp groups that fight together, town_alarm.cpp who comes to help, town_technology.cpp
/// how the fields grow and what they open, town_items.cpp
/// tools, weapons and forging, town_creatures.cpp animals and monsters, town_skills.cpp what they can do, town_bosses.cpp the great ones with their areas, town_monsters.cpp the towns of monsters, town_prey.cpp creatures that fight each other, town_herds.cpp those in pens, town_books.cpp ruins and books, town_market.cpp changing resources, town_fights.cpp the fights, town_damage.cpp the health of buildings, town_defence.cpp gates and towers, town_machines.cpp siege machines, town_border.cpp the border, town_walls.cpp those who guard on top of the walls, town_sight.cpp what is known of the map, town_land.cpp the land around it, town_save.cpp the saved file.
class Town : public Node3D {
	GDCLASS(Town, Node3D)

public:
	Town();
	/// Another town on the same ground.
	explicit Town(const std::shared_ptr<Ground> &shared);

	/// Loads the scene of a start, village or town, or goes on from a saved town. A new one can have a
	/// choice: { "map": one of the maps, "wealth": how much there is of each resource }.
	void begin(const String &name, const Dictionary &saved = Dictionary(), const Dictionary &choice = Dictionary());
	Dictionary save() const;

	/// Whether the player sees the map as this town does. The same battle can be seen from either side.
	bool is_viewed() const { return viewed; }
	void set_viewed(bool value);
	/// Everyone of it is dead.
	bool is_beaten() const { return people.empty(); }
	int64_t measure_state() const;
	/// What stands for a side on the map.
	Color get_color() const;
	/// The other town of a battle between two sides, or nullptr.
	Town *get_rival() const;
	/// The people and buildings of the other town that this one sees now, or found before.
	std::vector<Fighter *> get_seen_rivals() const;
	/// Who plays this town, when it is not a person.
	const ComputerPlayer *get_computer() const { return computer.get(); }
	void set_computer(const String &level);
	~Town();

	String start_name;
	Dictionary start; // the values this town started with
	Dictionary land; // the choice of the player, with the size and the seed of the map. Empty in older stories.
	Dictionary stock; // by the names in RESOURCES
	Dictionary fields; // name: [level, percent]. More than 100 while the next level waits for someone to study.
	Dictionary studied; // field: the days that someone studied for a level that needs it
	Dictionary made; // what was built, forged or hunted, and how many times
	int morale = 0, day = 1, general_level = 1;
	double day_time = 0; // from 0 to 1
	int ration = 100;
	bool extra_meal_given = false;
	int automatic_rations[3] = {};
	double religion = 0;
	Dictionary items; // free ones in the store, by kind: how many of each level
	std::vector<std::unique_ptr<Order>> orders;
	double good_food_days = 0, low_days = 0, generous_days = 0, hungry_days = 0;
	std::vector<std::unique_ptr<Person>> people, dead;
	std::vector<std::unique_ptr<Place>> places, cancelled;
	std::shared_ptr<Ground> ground; // that it may share with another town
	std::vector<std::unique_ptr<Source>> &sources;
	std::vector<std::unique_ptr<CreatureGroup>> &groups;
	std::vector<std::unique_ptr<Creature>> &creatures;
	std::vector<std::unique_ptr<Dwelling>> &dwellings, &rubble;
	/// What someone near a town of monsters can get there: { "gives", "item", "level", "count" }.
	static Array get_trades(const CreatureGroup *group);
	void trade(const CreatureGroup *group, int number);
	int count_alive(const CreatureGroup *group) const;
	Creature *find_chief(const CreatureGroup *group) const;
	/// How far from its middle a town of monsters goes.
	float get_town_size(int stage) const;
	/// Such as "Orc village".
	static String get_town_name(const CreatureGroup *group);
	std::vector<std::unique_ptr<Recruit>> recruits;
	std::vector<std::unique_ptr<Unit>> units, disbanded;
	std::vector<std::unique_ptr<Squad>> squads, disbanded_squads;
	Dictionary stays_from_school; // the fields for which nobody goes by themselves. See set_auto_school().
	Array books; // that wait to be read
	Array placed_secrets; // the secret books that the map got
	Dictionary known; // the secret books that were read
	bool all_known = false; // in single battles there is no time to look for books. Set before begin().
	std::vector<Notice> notices;
	/// Where the player's orders go in a battle with a friend, in place of being carried out at once. See orders.h.
	std::function<void(const Array &)> on_order;
	/// Shows a notice. One with a key comes again only after 8 days.
	void tell(const String &text, const String &key = "");

	std::vector<Person *> get_idle() const;
	int count_people() const { return people.size(); }
	int count_working(const String &task) const;
	int get_room() const;
	int get_field_level(const String &field) const;
	int get_field_percent(const String &field) const; // at most 100
	/// What the next level of a field takes. 0 at the highest one.
	int get_field_points(const String &field) const;
	/// Points for a field, such as "military" after a fight.
	void raise_field(const String &field, double points);
	/// The same for something that the town made or hunted: the first of its kind brings the most.
	void raise_field_by_making(const String &field, const String &what, int level = 1);
	/// How much something that technology opened does, such as 0.25 for "wood". 0 while it is not open.
	double get_effect(const String &effect) const;
	/// What is missing of levels such as { "general": 2, "building": 2 }, or nothing.
	String find_missing_level(const Dictionary &needs) const;
	/// How many more levels of fields the next general level takes.
	int get_points_to_next_general() const;
	/// The skill that someone needs to open the next level of a field by studying. 0 when a full bar is enough.
	int get_wall_skill(const String &field) const;
	double get_study_left(const String &field) const; // days, at a school of level 1
	bool can_open_level(const Person *person, const String &field) const;
	bool has_building(const String &kind, int level = 1) const;
	int count_students() const;
	int count_school_places() const;
	/// How much of a resource the stores can hold.
	int get_space(const String &resource) const;

	// Items
	int count_items(const Item &item) const;
	/// Whether the town has something to do this task with, free or in use.
	bool has_item_for(const String &task) const;
	/// How fast someone does a task with what they hold.
	double get_pace(const Person *person, const String &task) const;
	/// How much better than new every item works, with the level of the forge.
	double get_item_bonus() const;
	/// Whether they train with a weapon that they don't have.
	bool lacks_weapon(const Person *person) const;
	/// What someone lacks for even the simplest weapon of a training, such as "Needs 25 strength".
	static String find_weakness(const Person *person, const String &task);
	void give_item(Person *person, const Item &item);
	/// Takes back what the player gave. They choose for themselves again.
	void let_choose(Person *person);
	Dictionary get_forge(const Place *place) const;
	int count_smiths(const Place *place) const;
	Dictionary get_item_cost(const Item &item) const;
	String find_missing_to_make(const Item &item, const Place *at) const;
	void order(const Item &item);
	void stop_order(const Order *order);
	/// Why what someone holds can't be made a level better. Empty when it can.
	String find_missing_to_upgrade(const Person *person) const;
	/// Only the difference of the two prices.
	Dictionary get_item_upgrade_cost(const Item &item) const;
	void upgrade_item(Person *person);
	String find_missing_to_melt(const Item &item) const;
	int get_iron_back(const Item &item) const;
	void melt(const Item &item);

	// The market
	/// Of the best market that stands, or 0.
	int get_market_level() const;
	/// How far the price of a resource is from its usual one now, in percent. It falls when the player gives it, rises when they take it, and goes back with time.
	double get_price_shift(const String &resource) const { return price_shifts.get(resource, 0); }
	/// What comes back for as many deals, one after the other. Each one makes the next one worse.
	int get_exchange(const String &give, const String &take, int deals = 1) const;
	/// Why one deal is not possible now. Empty when it is.
	String find_missing_to_exchange(const String &give, const String &take) const;
	/// Gives one deal of a resource for another.
	void exchange(const String &give, const String &take);

	// Books
	static Dictionary describe_book(const String &book);
	/// Whether people know how to build this. Some things are only in books.
	bool is_known(const String &building) const;
	/// Lays a book on the ground, such as "mining 2" in a town of monsters.
	Source *add_book(const String &book, const Vector3 &place);
	String find_missing_to_read(const String &book) const;
	/// Sends the best reader to school with it.
	void read(const String &book);

	// Animals in a pen
	/// How many a pen has room for, with its pasture.
	int get_pen_room(const Place *pen) const;
	/// Why no young animal of this kind can be bought. Empty when it can.
	String find_missing_to_raise(const Place *pen, const String &kind) const;
	void raise_animal(Place *pen, const String &kind);
	/// Kills a grown one for its meat. Any kind when it is empty.
	void use_animal(Place *pen, const String &kind = "");
	/// The part of the animals that is looked after.
	double get_care(const Place *pen) const;

	// Food and morale
	int get_ration() const; // after the automatic rations
	double get_food_per_day() const;
	int get_extra_meal() const;
	void give_extra_meal();
	/// The parts that morale is made of: food, battles, defences, army, economy, losses, administrator, religion, decorations.
	int get_morale_part(const String &part) const;
	/// How strong the soldiers, their items and buildings are, or the workers, theirs and what the town knows.
	double measure_power(bool army) const;
	bool is_in_revolt() const;
	/// The part of the territory with pavement. With enough of it, people walk faster there.
	double get_paved_share() const { return paved_share; }

	// Learning
	/// What is missing for that class, such as "a barracks". Empty when they can take it.
	String find_missing_for(const Person *person, const PersonClass &next) const;
	void advance_class(Person *person, const PersonClass &next);
	/// How many points someone adds to a field in a day at school.
	double get_school_points(const Person *person, const String &field) const;
	double get_school_speed(const Person *person) const;
	void send_to_school(Person *person, double days);
	void call_back(Person *person);

	// Units
	std::vector<Person *> get_members(const Unit *unit) const;
	/// Makes a unit of these people. Those who are idle begin to train for it.
	Unit *form_unit(const String &line, const std::vector<Person *> &group);
	void join(const std::vector<Person *> &group, Unit *unit);
	void leave_units(const std::vector<Person *> &group);
	void set_path(Unit *unit, int path);
	/// The units that this number calls from now on, instead of others.
	void set_key(const std::vector<Unit *> &chosen, int key);
	/// Those who are in units practise what they lack for their next class, until they get another task.
	void train(const std::vector<Person *> &group);
	/// Whether someone goes to school by themselves when a field waits for it.
	void set_auto_school(const String &field, bool goes);
	/// The class that someone takes next by themselves. Empty when they stay what they are.
	String find_next_class(const Person *person) const;
	/// Why nobody can do a task now, such as "Needs a barracks". Empty when they can.
	String find_task_lock(const String &task) const;

	// Groups that fight together, see squad.h. All of these make one of the people when they are not one yet.
	std::vector<Person *> get_members(const Squad *squad) const;
	/// The group that these people are, all of them and nobody else. Or nullptr.
	Squad *find_squad(const std::vector<Person *> &group) const;
	void set_formation(const std::vector<Person *> &group, int formation);
	void set_behaviour(const std::vector<Person *> &group, int behaviour);
	void set_plan(const std::vector<Person *> &group, int plan);
	void set_on_call(const std::vector<Person *> &group, bool comes);
	/// What someone does in a battle. Squad::BY_WEAPON lets their weapon say it.
	static int get_role(const Person *person);
	void set_role(const std::vector<Person *> &group, int role);
	void leave_squads(const std::vector<Person *> &group);
	/// Whole groups go there in formation. The player can draw where their front stands and looks.
	void march(const std::vector<Person *> &group, const Vector3 &goal, bool drawn = false, float turn = 0, float width = 0);
	/// Where everyone of a whole group would stand there. Empty when they have no formation.
	std::vector<Vector3> plan_spots(const std::vector<Person *> &group, const Vector3 &goal, float turn, float width) const;
	/// They run to the town centre. Without the rest of their group they stay there until they are better.
	void fall_back(const std::vector<Person *> &group);
	/// How strong an enemy and those around it are beside a group: 1 is the same, 2 twice as strong.
	double compare(const std::vector<Person *> &group, Fighter *enemy) const;

	// The alarm
	/// How much of the town comes: 0 nobody, 1 only a message, 2 the groups on call that are needed, 3 all, and workers hide.
	int get_alarm() const { return alert; }
	void set_alarm(int level);

	/// What is missing to pay for this, such as "Needs 10 more wood". Empty when there is enough.
	String find_missing(const Dictionary &cost) const;
	void pay(const Dictionary &cost, int sign = 1); // -1 gives it back

	/// Gives a task, to do at a certain place or wherever it is best.
	/// On the player's word they leave everything for it, else they bring in their load first.
	void set_task(const std::vector<Person *> &group, const String &task, Source *source = nullptr, Place *place = nullptr, bool at_once = true);
	/// The task of those who are sent to this source or building. Empty when there is nothing to do.
	static String find_task_at(const Source *source, const Place *place);
	/// Sends people to work at a source or building.
	void send(const std::vector<Person *> &group, Source *source, Place *place);
	/// Orders an item and gives it to those of the group who can forge, as many as there is room for.
	void order(const Item &item, const std::vector<Person *> &group);
	/// The place that makes the best items, or nothing.
	Place *find_forge() const;
	/// They go to and fro between where they stand and this place. With later it is one more stop
	/// of their round, or a patrol after what they do now.
	void patrol(const std::vector<Person *> &group, const Vector3 &to, bool later = false);
	/// They walk along the border, or to and fro along a part of it, spread out.
	void patrol_border(const std::vector<Person *> &group, const BorderPart &part = BorderPart());
	/// They walk on top of a wall, and of all walls and gates that are linked to it, as many as there is
	/// room for. In an attack they go into its towers. With later they do it after what they do now.
	void patrol_wall(const std::vector<Person *> &group, Place *place, bool later = false);
	/// How many are on this wall or on their way to it, and how many have room.
	int count_wall_guards(const Place *place) const;
	int get_wall_room(const Place *place) const;
	/// The top of the wall that someone guards, as lines.
	std::vector<Vector3> get_wall_lines(const Person *person) const;
	/// Whether someone patrols the border, and not something the player chose.
	static bool is_on_border(const Person *person);
	const Territory &get_territory() const { return territory; }
	Resistance get_resistance(const Place *place) const;
	/// How much of its resistance a building outside the border has. It rises as the town grows.
	float get_outside_share() const;
	/// They walk around a building, or stay with people wherever those go.
	void guard(const std::vector<Person *> &group, Place *place, const std::vector<Person *> &others = {});
	/// They fight a creature until it is dead or gone, then go on with what they did.
	/// Everyone goes for the nearest of them, but not all for the same one.
	void attack(const std::vector<Person *> &group, const std::vector<Fighter *> &enemies);

	// The rules of a fight, the same for people and creatures
	/// Wounds someone. Their defence takes its part. by may be nullptr.
	void hurt(Fighter *who, const Hit &hit, Fighter *by);
	/// An arrow, which hurts the target when it lands. archer may be nullptr.
	void shoot(const Vector3 &from, Fighter *target, const Hit &hit, Fighter *archer);
	/// Creatures near a place that fight, or would attack people. The nearest first.
	std::vector<Fighter *> find_enemies(const Vector3 &near, float reach) const;
	/// Opens or closes a gate, or lets it close by itself in an attack.
	void set_gate_order(Place *gate, GateOrder order);
	bool is_under_attack() const { return under_attack; }
	/// How far a tower shoots, and how many inside have a bow.
	double get_tower_reach(const Place *place) const;
	double get_tower_reach(const Place *place, const Person *archer) const;
	double get_reach(const Person *person, const Dictionary &weapon) const;
	double get_damage(const Person *person, const Dictionary &weapon) const;
	double get_armour(const Person *person) const;
	int count_archers(const Place *place) const;
	/// The tower whose arrows already protect this place, so that no other one of its kind can stand there. Or nullptr.
	double get_lonely_reach(const Place *place) const;
	const Place *find_too_near(const String &kind, const Vector3 &position, const Place *except = nullptr) const;
	// Siege machines. They are places too, but can go somewhere when their crew is there.
	static bool is_machine(const Place *place);
	/// Why a workshop can't make this one. Empty when it can.
	String find_missing_to_make(const Place *workshop, const String &machine) const;
	/// Pays for a machine and marks its site in front of the workshop. Builders do the rest.
	Place *make_machine(Place *workshop, const String &machine);
	/// They go there, or go near enough to a creature and shoot at it.
	void drive(const std::vector<Place *> &group, const Vector3 &goal, Fighter *target = nullptr);
	int count_crew(const Place *machine) const;
	static int get_least_crew(const Place *machine);

	Vector3 alarm; // where someone was hurt last
	double alarm_left = 0; // seconds that this is shown

	/// What someone does, such as "Guards a farmer".
	String describe(const Person *person) const;
	std::vector<Person *> get_inside(const Place *place) const;
	int get_most_workers(const Place *place) const;
	/// How much someone can carry.
	int get_load(const Person *person) const;
	/// Someone goes there and stays a while, then goes on with their task.
	void gather(Person *person, const Vector3 &goal);
	/// They go there and stand close together. Workers go back to their task after a while.
	void gather(const std::vector<Person *> &group, const Vector3 &goal);
	/// Something to do after what they do now: when their tree or deposit is used up, or the
	/// building stands. Work without an end, such as farming, stops for it.
	void add_step(const std::vector<Person *> &group, const Vector3 &goal, Source *source, Place *place);
	/// Those who were called away or stopped take up their work again.
	void back_to_work(const std::vector<Person *> &group);
	void start_upgrade(Place *place);
	/// Stops an upgrade, or takes away a building site. The cost comes back.
	void stop_work(Place *place);
	/// Takes a building away. What was paid for unfinished work comes back, and a share of the rest
	/// that depends on technology, but nothing when enemies destroyed it.
	void remove(Place *place, bool lost = false);
	/// What would come back.
	Dictionary get_refund(const Place *place) const;
	/// How much a building can take. 0 when nothing can damage it.
	double get_health(const Place *place) const;
	double get_health_share(const Place *place) const;
	/// It loses health, and falls when nothing is left. Builders can repair it.
	void damage(Place *place, double points);
	/// Why a building can't be moved. Empty when it can.
	String find_missing_to_move(const Place *place) const;
	Dictionary get_move_cost(const Place *place) const;
	/// Puts it somewhere else, where builders have to set it up again.
	void move(Place *place, const Vector3 &position, float turn, const std::vector<Person *> &group = {});
	void start_recruit(const Dictionary &kind, Place *at, int count = 1);
	void stop_recruit(const Recruit *recruit);
	void set_rally(Place *place, const Vector3 &goal, Source *source, Place *work);
	Dictionary get_upgrade_cost(const Place *place) const;
	/// Why it can't be upgraded yet, apart from the cost.
	String find_upgrade_lock(const Place *place) const;
	/// Why a new building can't begin at this level, apart from the cost.
	String find_level_lock(const String &kind, int level) const;
	/// Why nobody can build this yet, apart from the cost. Empty when they can.
	String find_building_lock(const String &kind, int level = 1) const;
	/// The same for a kind of people.
	String find_recruit_lock(const Dictionary &kind) const;
	static Dictionary get_recruit_cost(const Dictionary &kind, int count = 1);

	/// Gates and towers cost less on a wall that stands already.
	Dictionary get_build_cost(const String &kind, float length = Building::WALL_LENGTH, bool on_wall = false, int level = 1) const;
	/// The least that one can cost, for a short wall or on top of one.
	Dictionary get_least_cost(const String &kind, int level = 1) const { return get_build_cost(kind, Building::get_line(kind) == kind ? 0 : Building::WALL_LENGTH, true, level); }
	/// The finished wall that a gate or tower would stand on here, or nullptr.
	Place *find_wall_under(const String &kind, const Vector3 &position) const;
	/// How much ground a building takes.
	static Vector2 get_plot(const Building *building);

	/// Whether a building of this kind can stand here. Trees that were cut down are not in the way.
	bool is_free(const String &kind, const Vector3 &position, float turn, float length = Building::WALL_LENGTH, const Place *except = nullptr) const;
	/// Pays for a building and marks out its site. Builders do the rest.
	Place *build(const String &kind, const Vector3 &position, float turn, const std::vector<Person *> &group = {}, float length = Building::WALL_LENGTH, int level = 1);
	/// As in 0 A.D., a wall goes from one point to another. Its pieces are made to fit, and look away from the town.
	/// Fences and pavement are drawn the same way.
	std::vector<WallPiece> plan_wall(const Vector3 &from, const Vector3 &to) const;
	Dictionary get_wall_cost(const String &kind, const std::vector<WallPiece> &pieces, int level = 1) const;
	/// A finished wall with four gates all around the territory, for a new town on a very hard map.
	void raise_wall(int level);
	void build_wall(const String &kind, const std::vector<WallPiece> &pieces, const std::vector<Person *> &group, int level = 1);
	/// The nearest end of a wall, fence or pavement, where a new one can go on. Also wall towers and the
	/// corners of a pen, for fences. Returns false when there is none.
	bool find_wall_end(const String &line, const Vector3 &near, float reach, Vector3 &end) const;
	/// A piece of wall long enough for a gate to take its place.
	Place *find_wall_for_gate(const String &gate, const Vector3 &near, float reach) const;

	/// Lets time pass. Returns true when something the screens show has changed.
	bool advance(double delta);

	Ref<Texture2D> get_portrait(Person *person);
	/// Finishes new portraits. Called every frame, also when time stands still.
	void draw_portraits();
	Ref<Texture2D> get_map() const;
	float get_map_size() const { return start["map_size"]; }
	/// The maps that can be chosen are round. The small one of older stories is square.
	bool is_round() const { return land.has("map"); }
	/// Where the town began. The map lies around 0, and the town may be anywhere on it.
	Vector3 get_beginning() const { return land.get("begin", Vector3()); }
	/// The open place in front of the first town centre.
	Vector3 get_square() const { return get_beginning() + Vector3(0, 0, -14); }
	bool is_on_map(const Vector3 &place, float share = 0.47) const;
	Vector3 keep_on_map(const Vector3 &place, float share) const;

	/// Whether the player knows a place. What nobody has seen yet is dark.
	bool is_known(const Vector3 &place) const { return exploration.is_known(place); }
	/// The darkness, for the camera of the player.
	MeshInstance3D *make_darkness();
	static uint32_t get_seen_layers();
	Ref<ShaderMaterial> make_map_darkness();

protected:
	static void _bind_methods() {}

private:
	friend class TownCheck;
	friend class ComputerPlayer;

	// town_rivals.cpp
	/// All buildings on the map, also those of the other town.
	std::vector<Place *> get_own_places() const;
	std::vector<Place *> get_all_places() const;
	std::vector<Person *> get_all_people() const;
	/// The ground, or the picture of the map, is not as it was. Every town has to look again.
	void change_land(bool map_too);
	void change_map();

	/// Founds the second town of a battle, on the other side of the map.
	void found_rival(const Dictionary &choice);
	bool is_first() const { return ground->towns[0] == this; }
	/// Whether a place belongs to another town, and not to this one.
	bool is_of_rival(const Vector3 &place) const;
	/// Whether any town controls a place.
	bool is_claimed(const Vector3 &place) const;
	/// How far it is to where the nearest town began.
	float get_distance_to_towns(const Vector3 &place) const;
	Town *find_nearest_town(const Vector3 &place) const;
	void share_creatures();
	/// The people and siege machines of the other town near a place that can be hit.
	std::vector<Fighter *> find_rivals(const Vector3 &near, float reach) const;
	/// The nearest building of the other town, by its walls.
	Place *find_rival_place(const Vector3 &near, float reach) const;
	void hurt(Place *place, const Hit &hit, Fighter *by);
	void beat_rival(Fighter *who);
	void comfort(double points);
	void show_rivals();
	bool is_in_view(const Vector3 &place) const;
	void dress(Person *person) const;
	void dress(Building *building) const;
	void live(double delta);

	// town.cpp
	void set_start(const String &name, const Dictionary &saved, const Dictionary &choice);
	void settle(Node3D *scene, const Dictionary &saved);
	Person *add_person(Citizen *node, const Dictionary &source);
	std::vector<Node *> get_standing() const;
	Place *add_place(Building *node);
	static Building *make_building(const String &kind);
	Source *add_source(NatureObject *node);
	Source *add_nature(const String &kind, int variant, const Vector3 &position, float turn, const String &name = "");
	void choose_map(const Dictionary &choice, const Dictionary &saved);
	void grow_land();
	void strew_scenery();
	void show_ground();
	void show_map();
	void find_paths();
	int get_by_level(const Place *place, const Array &by_level) const;
	Place *mark_site(const String &kind, const Vector3 &position, float turn, float length, int level);
	void leave_place(const Place *place);
	static Dictionary get_paid(const Place *place);
	void begin_site(Place *place, const std::vector<Person *> &group);
	void clear_ground(const Place *place);
	void show_posts();
	void open_gates();

	// town_work.cpp
	void assign(const std::vector<Person *> &group, const String &task, Source *source = nullptr, Place *place = nullptr);
	void start_work(const std::vector<Person *> &group, bool at_once = false);
	void begin_task(const std::vector<Person *> &group, const String &task, Source *source, Place *place);
	String find_order_at(const Source *source, const Place *place) const;
	static bool is_free(const Person *person);
	void push_step(Person *person, const Person::Step &step);
	bool add_stop(Person *person, const Vector3 &stop);
	void begin_patrol(Person *person, const std::vector<Vector3> &stops);
	static bool is_task_done(const Person *person);
	bool go_back(Person *person);
	bool take_step(Person *person);
	void come_in(const Recruit *recruit);
	std::vector<Vector3> get_taken_places(const std::vector<Person *> &except = {}) const;
	bool is_room_at(const Vector3 &spot, const std::vector<Vector3> &taken) const;
	Vector3 find_room(const Vector3 &near, std::vector<Vector3> &taken) const;
	Vector3 find_room_before(const Place *place, std::vector<Vector3> &taken) const;
	void advance_recruits(double delta);
	void go_on_after(Person *person, Place *place);
	void set_inside(Person *person, bool inside);
	bool works_indoors(const Person *person) const;
	void decide_patrol(Person *person);

	// town_walls.cpp
	void walk_wall(Person *person, Place *was_in);
	bool climb_wall(Person *person, const WallWalk &walk, int run);
	Place *find_seat(const Person *person, const WallWalk &walk, int piece, std::vector<Vector3> &way) const;
	Fighter *find_wall_target(const Person *person) const;
	std::vector<Vector3> get_way_down(const Vector3 &here);
	std::vector<Vector3> find_way_from(const Fighter *fighter, const Vector3 &goal);
	void show_ladder(Place *place);
	void leave_wall(Place *place);
	void advance_walls(const std::vector<Fighter *> &attackers);
	static bool stands_on_wall(const Person *person);
	static bool can_reach(const Creature *creature, const Person *person);
	void decide(Person *person);
	void decide_work(Person *person, const Place *was_in);
	bool find_way(Person *person, const Vector3 &goal);
	void begin_walk(Person *person);
	void walk(Person *person, const Vector3 &goal);
	void wait(Person *person, const String &trouble);
	void rest(Person *person, double seconds);
	void arrive(Person *person);
	void finish(Person *person);
	void work_steadily(Person *person, double seconds);
	void hold(Person *person, const String &resource, int amount);
	void show_load(Person *person);
	void add_leather(double amount);
	double spare_leather = 0; // less than a whole one
	static Node3D *make_load(const String &resource);
	String find_work_animation(const Person *person) const;
	void move(Person *person, double delta);
	double get_rate(const Person *person, const String &task) const;
	Dictionary find_collecting(const Person *person) const;
	Source *find_source(const Person *person, const Array &kinds) const;
	Place *find_store(const Vector3 &from, const String &resource) const;
	Place *find_workplace(const Person *person, const String &task) const;
	Vector3 get_door(const Place *place) const;
	static Vector3 get_nearest_wall(const Place *place, const Vector3 &from);
	static bool is_touching(const Person *person, const Place *place);
	void finish_building(Place *place);
	void plant(Place *place, const String &kind);
	void show_progress(Place *place);
	void use_up(Source *source);
	void show_source(Source *source);

	// town_market.cpp
	int make_deal(Dictionary &shifts, const String &give, const String &take) const;
	void recover_prices(double days);
	Dictionary price_shifts; // resource: percent, only those that are not 0

	// town_fights.cpp
	enum Moment { NOTHING, BEGINS, LANDS }; // of a blow
	static void face(Fighter *fighter, const Vector3 &place, double delta);
	static bool follow_way(Fighter *fighter, double step, float turning);
	Vector3 find_side(const Fighter *fighter, float reach) const;
	bool close_in(Fighter *fighter, float reach, double speed, double delta);
	void make_room(Fighter *fighter, double delta);
	static Moment swing(Fighter *fighter, double delta, double seconds, double lands);
	void advance_arrows(double delta);
	static double measure_strength(const Person *person);
	static double measure_strength(const Creature *creature);
	static bool is_behind(const Fighter *who, const Vector3 &place);
	void begin_fight(Person *person, Fighter *enemy, bool told);
	void end_fight(Person *person);
	void fight(Person *person, double delta);
	void react(Person *person, Fighter *by);
	void run_home(Person *person, const Vector3 &from);
	void call_help(const Vector3 &place, Fighter *enemy);
	static bool can_help(const Person *person);
	void look_for_enemies();
	void heal(double seconds);
	double get_speed(const Person *person) const; // walking
	double get_speed(const Creature *creature) const; // running

	// town_squads.cpp
	Squad *take_squad(const std::vector<Person *> &group);
	void forget_empty_squads();
	void form_up(Squad *squad);
	void break_up(Squad *squad);
	void arrange(Squad *squad, std::vector<Person *> members, bool fights) const;
	Vector3 get_spot(const Squad *squad, const Person *person) const;
	bool lead(Squad *squad, const Vector3 &goal);
	void stand_down(Person *person);
	bool is_open_between(const Vector3 &from, const Vector3 &to) const;
	void stand(Person *person, double delta);
	void advance_squads(double delta);
	void set_enemy(Person *person, Fighter *enemy, bool told);
	void command(Squad *squad, const std::vector<Person *> &members, double seconds);
	static bool stays_put(const Person *person);

	// town_alarm.cpp
	void call_town(const Vector3 &place, Fighter *enemy, double danger, double help, int count);
	void summon(Squad *squad, const Vector3 &place, Fighter *enemy);
	void hide(Person *person);
	void send_back(Squad *squad);
	static bool is_able(const Person *person);
	void set_alarm_hiding();
	void end_alarm();
	void advance_alarm(double delta);
	bool hides(const Person *person) const;
	const Place *find_shelter(const Vector3 &near) const;
	int alert = 0, alert_wanted = -1; // the level now, and what the player made of it or -1
	double alert_quiet = 0; // seconds without an enemy
	Vector3 alert_place;

	// town_creatures.cpp
	Creature *add_creature(CreatureGroup *group, int coat, bool antlers);
	void add_groups(bool bosses);
	float get_distance_to_buildings(const Vector3 &place) const;
	Vector3 find_home(const CreatureKind &kind, bool anywhere = false) const;
	void graze(Creature *creature);
	void go(Creature *creature, const std::vector<Vector3> &way, bool flees);
	void flee(Creature *creature, const Vector3 &from);
	void scare(CreatureGroup *group, const Vector3 &from);
	void look_out();
	bool is_in_area(const Person *person, const Creature *creature) const;
	int count_people_at(const Vector3 &place, float reach) const;
	void enrage(Creature *creature, Fighter *enemy);
	void go_home(Creature *creature);
	Fighter *find_victim(const Creature *creature) const;
	void fight(Creature *creature, double delta);
	void react(Creature *creature, Fighter *by);
	void advance_creatures(double delta);
	void clear_bodies(double seconds);
	void come_back(Creature *creature);
	bool stalks(const Person *person) const;
	void strike(Creature *creature, double delta);
	void set_lift(Creature *creature, double delta);

	// town_skills.cpp
	void give_effect(Fighter *who, const Ability *ability);
	void clear_effects(Fighter *who);
	void advance_effects(Fighter *who, double delta);
	void update_traits(Creature *creature);
	int count_near(const Creature *creature, float reach) const;
	void use_skills(Creature *creature);
	static void act(Creature *creature, const char *animation, double seconds);
	void follow_hit(Creature *creature, Fighter *enemy);
	void steal(Creature *creature, Person *person);
	void show_loot(Creature *creature);
	void take_back(Creature *creature);
	void begin_raids();
	bool is_raider(const CreatureGroup *group) const;
	bool can_see_town(const Vector3 &place, float sight) const;
	void learn_of_town(CreatureGroup *group);
	void send_scout(Creature *creature);
	void plan_scouts();
	std::vector<Vector3> find_unseen(const Creature *creature) const;
	void look_at_scouts();
	void turn_back(Creature *creature);
	void scout(Creature *creature, double delta);
	void raid(Creature *creature, double delta);
	void end_raids();
	void show_lair(CreatureGroup *group);

	// town_bosses.cpp
	Vector3 find_area(float area, float part = 1) const;
	void fill_area(CreatureGroup *group);
	/// The living boss that rules this ground, or nullptr.
	Creature *find_ruler(const Vector3 &place, float beyond = 0) const;
	double get_blessing(const Vector3 &place) const;
	void look_around(Creature *creature);
	void beat(Creature *creature);
	void plan_revenge(Creature *creature);
	void begin_revenge();
	void burn_town(Creature *creature, double delta);
	Place *find_target(const Creature *creature, float reach) const;
	void break_down(Creature *creature, double delta);
	void cast(Creature *creature, const Ability *ability);
	void finish_cast(Creature *creature);
	std::vector<Person *> find_people(const Vector3 &place, float reach) const;
	void show_breath(Creature *creature, const Vector3 &goal);
	void burn_buildings(const Vector3 &around, float reach, double points);
	void grow_trees(Creature *creature, const Ability *ability);
	void throw_rock(Creature *creature, const Ability *ability);
	void land_rock(const Arrow &rock);
	void regenerate(Creature *creature, double delta);
	void advance_blazes(double delta);
	void advance_thrown(double delta);

	// town_prey.cpp
	bool hunts(const Creature *creature, const Creature *other) const;
	Creature *find_prey(const Creature *creature, float sight) const;
	std::vector<Fighter *> find_foes(const Vector3 &place, float reach, const Creature *by) const;
	static bool is_attacker(const Creature *creature);
	bool tire_of(Creature *creature, double delta);
	void slay(Creature *creature, Creature *by);
	float get_realm(const Creature *creature) const;
	bool is_barred(const Creature *creature, const Vector3 &place) const;
	std::vector<Vector3> find_stop(const Creature *creature) const;
	void roam(Creature *creature);
	void warn_of_roamer(const Creature *creature);

	// town_monsters.cpp
	void build_monster_town(CreatureGroup *group);
	float get_chase(const Creature *creature) const;
	bool is_at_home(const Creature *creature) const;
	void grow_monster_towns();
	void bear(CreatureGroup *group);
	bool has_room_to_grow(const CreatureGroup *group) const;
	void crown(CreatureGroup *group);
	void send_raid(CreatureGroup *group);
	void plunder(Creature *creature, double delta);
	void look_at_monster_towns();
	void end_town_raid(CreatureGroup *party);
	void send_friends();
	void fall(CreatureGroup *group);
	void vanish(Creature *creature);
	void advance_monster_towers(double delta);
	void hurt(Dwelling *dwelling, const Hit &hit, Fighter *by);
	void lose_health(Dwelling *dwelling, double points);
	bool has_fire_arrows() const;
	void set_fire(Dwelling *dwelling);
	void burn_dwellings(double delta);
	/// The nearest building of monsters in reach, of one town or of all that are enemies.
	Dwelling *find_dwelling(const Vector3 &near, float reach, const CreatureGroup *group) const;
	void take_down(Dwelling *dwelling);
	void add_monster_towns();
	void found_monster_town(const String &people, int stage, bool across = false, bool between = false);
	/// The town of monsters that needs this ground, now or when it has grown.
	CreatureGroup *find_monster_town(const Vector3 &place, float beyond) const;

	// town_herds.cpp
	void find_pasture(Place *pen);
	Vector3 find_pen_spot(const Place *pen, bool outside) const;
	PenAnimal &add_pen_animal(Place *pen, const String &kind, int coat, bool outside);
	void grow_animals(double days);
	void tend(Person *person);
	void advance_herds(double delta);
	static Array save_herd(const Place *pen);
	void restore_herd(Place *pen, const Array &list);
	static bool has_nothing_to_do(const Person *person);

	// town_defence.cpp
	std::vector<Fighter *> find_attackers() const;
	bool is_outside_walls(const Vector3 &place) const;
	bool has_ring() const;
	bool is_shut_out(const Person *person) const;
	void begin_attack();
	static bool is_guarding(const Person *person);
	void update_gates(const std::vector<Fighter *> &attackers);
	bool is_too_dangerous(const Person *person, const Vector3 &goal) const;
	Fighter *find_target(const Place *place, double least, double most, bool strongest) const;
	Fighter *find_stone_target(const Place *place, double least, double most) const;
	void advance_towers(double delta);
	bool shoot_together(Place *place, const std::vector<Person *> &inside, const Vector3 &top, double foot);
	void practise_shot(Person *person, double seconds);
	void advance_defence(double delta);

	// town_machines.cpp
	Fighter *choose_target(const Place *machine) const;
	void aim_machine(Place *machine, double delta);
	void go_through(const Arrow &arrow, const Vector3 &goal);
	void throw_stone(const Vector3 &from, Fighter *target, const Hit &hit, Fighter *archer);
	void splash(const Arrow &stone, const Vector3 &goal);
	void carry_crew(Place *machine, bool moving);
	void advance_machines(double delta);

	// town_damage.cpp
	void repair(Place *place, double seconds);
	void show_damage(Place *place);

	// town_books.cpp
	void add_ruins(int simple);
	NatureObject *add_ruin(int variant, const Vector3 &position, float turn);
	void take_book(Person *person);
	Place *find_book_place(const Vector3 &from) const;
	void bring_book(Person *person);
	void drop_book(Person *person);
	Person *find_reader() const;
	void stop_reading(Person *person);
	void finish_book(Person *person);

	// town_border.cpp
	void update_territory();
	void show_border();
	int choose_border_stop(const Person *person, const std::vector<Vector3> &route) const;
	bool walk_border(Person *person);
	bool is_close_behind(const Person *person) const;

	// town_sight.cpp
	void find_own_ground();
	void update_sight();
	void show_seen();
	void advance_sight(double delta);

	// town_items.cpp
	void add_item(const Item &item, int count = 1);
	Item take_best(const Person *person, const Dictionary &uses);
	Item take_armour(const Person *person);
	void share_items();
	void show_items(Person *person);
	void hand_out(int most_level);
	bool can_forge(const Person *person, const Item &item) const;
	bool waits_at_forge(const Person *person) const;
	Order *add_order(const Item &item, const Dictionary &cost);
	void call_smiths();
	void give_back(const Item &item, Person *owner);
	Place *find_forge_work(Person *person);
	Place *find_smithy(const Person *person) const;
	void leave_order(Person *person);
	void finish_order(Person *person);
	Array save_orders() const;
	void restore_items(const Dictionary &saved);

	// town_days.cpp
	void pass_time(double seconds);
	void eat(double days);
	void learn(Person *person, double days);
	/// The best that anyone at this task can do for the whole town.
	double get_help(const char *effect, const String &task) const;
	void update_ready(Person *person);
	void begin_day();
	void find_deposits();
	void die(Person *person, const String &how);

	// town_morale.cpp
	void update_morale();
	void grieve(double points);
	void mourn(double days);
	void begin_invasion(const CreatureGroup *group);
	Invasion *find_invasion(const Creature *creature);
	void lose_invader(const Creature *creature);
	void judge_invasions();

	// town_units.cpp
	void forget_empty_units();
	String find_practice(const Person *person) const;
	void practise(const std::vector<Person *> &group, bool told_by_player);
	void take_classes();
	int count_field_workers(const String &field) const;
	bool is_studied(const String &field) const;
	Person *find_student(const String &field) const;
	void send_students();
	void leave_school(Person *person);
	void look_after_units();

	// town_technology.cpp
	void update_technology();
	void pass_levels(const String &field);
	void tell_of_wall(const String &field);
	void study(Person *person, double days);
	void raise_fields_by_work(double days);

	// town_save.cpp
	void restore(const Dictionary &saved);
	Array save_creatures() const;
	void restore_creatures(const Dictionary &saved);

	Ref<RandomNumberGenerator> &random;
	Node3D *&world;
	Node3D *posts = nullptr; // where walls end or turn
	SubViewport *map = nullptr;
	int portraits_to_draw = 0;
	TownPaths paths;
	TownPaths walls; // where only buildings are in the way, and gates are closed
	bool under_attack = false;
	double quiet = 0, defence_looked = 0; // seconds without attackers, and since find_attackers()
	Territory territory;
	MeshInstance3D *border = nullptr;
	Exploration exploration;
	std::vector<int> own_ground; // the squares of that inside the border
	double sight_age = 0; // seconds since update_sight()
	bool paths_changed = true, changed = false, map_changed = false;
	bool viewed = true;
	std::unique_ptr<ComputerPlayer> computer;
	double slice = 0; // seconds since pass_time()
	double paved_share = 0;
	double alarm_quiet = 0; // seconds until an attack is told again
	std::vector<Arrow> arrows; // that fly
	std::vector<Blaze> blazes;
	std::vector<Flash> flashes;
	double eaten = 0; // part of a food not yet taken from the stock
	double food_part = 0, losses = 0; // of morale
	double fame = 0; // morale for the great monsters and the towns of monsters that the town beat
	double defended = 0; // morale for the attacks that the town beat off
	std::vector<Grief> griefs; // the newest losses, which are not in losses yet
	std::vector<Invasion> invasions; // that go on
	Dictionary called_back; // field: the day someone was called back from school, who went by themselves
	Dictionary told; // the day something was last told
	Dictionary effects; // of what technology opened
};

} // namespace godot
