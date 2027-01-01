#include "town/town.h"
#include "models/machine.h"
#include "rules/rules.h"

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <iterator>

using namespace godot;

namespace {

const float WORN_DETAIL = 1.27; // how wide a pixel of the worn earth is
const Vector2 PEN_YARD = Vector2(22.6, 20); // between the corners of its fence
const Vector3 UP = Vector3(0, 1, 0);

Vector2 flat(const Vector3 &point) {
	return Vector2(point.x, point.z);
}

Vector2 get_plot(const String &kind) {
	const Array size = Rules::get_building(kind)["plot"];
	return Vector2(size[0], size[1]);
}

/// Things that need no bare earth around them.
bool leaves_grass(const String &kind) {
	return kind == "wall" || kind == "wall_tower" || Rules::get_building(kind).has("small");
}

/// Pieces of pavement lie at slightly different heights, so that they don't flicker where they meet.
Vector3 get_lift(const String &kind, int number) {
	return Vector3(0, kind == "pavement" ? number % 5 * 0.012 : 0, 0);
}

/// The corners of a building's plot, on the ground.
void get_corners(const Vector2 &plot, const Vector3 &position, float turn, Vector2 corners[4]) {
	const Vector2 half = plot / 2;
	const Vector2 signs[] = { Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1) };
	for (int i = 0; i < 4; i++) {
		corners[i] = flat(position) + (signs[i] * half).rotated(-turn);
	}
}

/// Two rectangles overlap unless a line along one of their sides separates them.
bool overlap(const Vector2 a[4], const Vector2 b[4]) {
	for (const Vector2 *shape : { a, b }) {
		for (int side = 0; side < 2; side++) {
			const Vector2 axis = (shape[side + 1] - shape[side]).normalized();
			float low[2] = { 1e9, 1e9 }, high[2] = { -1e9, -1e9 };
			for (int i = 0; i < 4; i++) {
				low[0] = MIN(low[0], axis.dot(a[i]));
				high[0] = MAX(high[0], axis.dot(a[i]));
				low[1] = MIN(low[1], axis.dot(b[i]));
				high[1] = MAX(high[1], axis.dot(b[i]));
			}
			if (high[0] <= low[1] + 0.3 || high[1] <= low[0] + 0.3) {
				return false;
			}
		}
	}
	return true;
}

/// A square around a tree or rock.
void get_corners(const Node3D *nature, Vector2 corners[4]) {
	for (int corner = 0; corner < 4; corner++) {
		corners[corner] = flat(nature->get_position()) + Vector2(1.5, 0).rotated(corner * Math::PI / 2);
	}
}

void get_wall_ends(const Vector3 &position, float turn, float length, Vector3 ends[2]) {
	const Vector3 half = Vector3(length / 2, 0, 0).rotated(UP, turn);
	ends[0] = position - half;
	ends[1] = position + half;
}

const float TOWN_REACH = 60; // the territory of the first town centre, so that it finds room inside the first wall
const float DEPOSIT_ROOM = 12; // between a deposit and the wall
const float SAME_END = 1.0; // ends of walls this near to each other are joined
const float TOUCHING = 1.2; // how far fences and pavement reach into the plot of a building
const float LEAST_WALL = 5; // shorter ones are not built

float get_distance_to_path(const Vector2 &point, const Vector2 &from, const Vector2 &to) {
	const Vector2 along = to - from;
	const float share = CLAMP((point - from).dot(along) / MAX(along.length_squared(), 0.01f), 0.0f, 1.0f);
	return point.distance_to(from + along * share);
}

} // namespace

void Town::begin(const String &name, const Dictionary &saved, const Dictionary &choice) {
	if (choice.has("seed")) {
		random->set_seed(choice["seed"]);
	}
	set_start(name, saved, choice);
	const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load(start["scene"]);
	ERR_FAIL_COND(scene.is_null());
	world = Object::cast_to<Node3D>(scene->instantiate());
	if (Node *camera = world->get_node_or_null(NodePath("Camera3D"))) {
		world->remove_child(camera); // the game has its own
		memdelete(camera);
	}
	add_child(world);
	settle(world, saved);
	if (saved.is_empty() && (int)land.get("sides", 1) > 1) {
		found_rival(choice);
	}
	strew_scenery();
	if (!saved.is_empty()) {
		restore_creatures(saved); // before the people, who may be after them
		restore(saved);
	} else {
		grow_land();
	}
	for (Town *town : ground->towns) {
		if (saved.is_empty() && town->start.has("item_level")) {
			town->hand_out(town->start["item_level"]);
		}
		town->update_technology();
		town->update_territory();
		if (saved.is_empty() && (int)town->start.get("wall", 0) > 0) {
			town->raise_wall(town->start["wall"]);
			town->update_territory();
		}
		town->show_posts();
	}
	add_monster_towns(); // the largest first
	add_groups(true);
	add_groups(false);
	add_ruins(saved.has("ruins") ? 0 : -1); // also in older stories
	for (Town *town : ground->towns) {
		if (town != this && town->paths_changed) { // orders can come before the first step
			town->find_paths();
		}
		town->update_morale();
		town->update_sight();
		town->show_map();
	}
	show_ground();
}

/// The numbers that a town begins with.
void Town::set_start(const String &name, const Dictionary &saved, const Dictionary &choice) {
	start_name = name;
	start = Dictionary(Rules::get("starts")[name]).duplicate();
	choose_map(choice, saved);
	for (const char *name : RESOURCES) {
		stock[name] = (int)land.get("wealth", start.get(name, 0));
	}
	fields = Dictionary(start["fields"]).duplicate(true);
	day = start["day"];
	religion = start["religion"];
	const Dictionary parts = start["morale_parts"];
	food_part = good_food_days = parts["food"];
	losses = parts["losses"];
	const Array automatic = Rules::get("ration")["automatic"];
	for (int i = 0; i < 3; i++) {
		automatic_rations[i] = Array(automatic[i])[2];
	}

	exploration.begin(get_map_size());
	exploration.restore(saved.get("explored", PackedByteArray()));
}

/// Takes the people, buildings and trees of a scene to where the town begins.
void Town::settle(Node3D *scene, const Dictionary &saved) {
	const Array list = start["people_list"];
	const TypedArray<Node> nodes = scene->get_children();
	for (int i = 0; i < nodes.size(); i++) {
		Node3D *node = Object::cast_to<Node3D>(nodes[i]);
		if (Object::cast_to<WorldModel>(node) || Object::cast_to<Citizen>(node)) {
			if (scene != world) {
				scene->remove_child(node);
				node->set_owner(nullptr);
				world->add_child(node, true);
			}
			node->set_position(node->get_position() + get_beginning());
			if (is_round() && !is_on_map(node->get_position())) { // the town lies near the edge
				world->remove_child(node);
				memdelete(node);
				continue;
			}
		}
		if (NatureObject *nature = Object::cast_to<NatureObject>(node)) {
			add_source(nature);
			continue;
		}
		Building *building = Object::cast_to<Building>(nodes[i]);
		Citizen *citizen = Object::cast_to<Citizen>(nodes[i]);
		if ((building || citizen) && !saved.is_empty()) { // the saved ones come instead
			world->remove_child(Object::cast_to<Node>(nodes[i]));
			memdelete(Object::cast_to<Node>(nodes[i]));
		} else if (building) {
			add_place(building);
		} else if (citizen) {
			Dictionary source;
			if (people.size() < (size_t)list.size()) {
				source = list[people.size()];
			} else if (citizen->get_animation() == "walk") {
				source = Dictionary(Array(Rules::data()["soldiers"])[0]).duplicate();
				source["task"] = "patrol";
			} else { // the scene of the full town only says who works
				static const char *WORK[] = { "farm", "farm", "wood", "wood", "mine", "build" };
				const String task = citizen->get_animation() == "build" ? WORK[random->randi() % 6] : "idle";
				source["task"] = task;
				if (task != "idle") {
					Dictionary skills;
					skills[Rules::get_task(task)["skill"]] = Array::make(random->randi_range(0, 2), random->randi_range(0, 90));
					source["skills"] = skills;
				}
			}
			add_person(citizen, source);
		}
	}
}

Person *Town::add_person(Citizen *node, const Dictionary &source) {
	people.push_back(std::make_unique<Person>());
	Person *person = people.back().get();
	person->node = node;
	person->town = this;
	person->id = ++ground->last_id;
	person->home = node->get_position();
	const String title = source.get("name", "Citizen");
	person->title = Rules::get("old_names").get(title, title);
	person->task = source.get("task", "idle");
	if (source.has("stats")) {
		const Array stats = source["stats"];
		for (int i = 0; i < 4; i++) {
			person->stats[i] = stats[i];
		}
	} else {
		const Dictionary citizen = Array(Rules::data()["recruits"])[0];
		person->spread_points(source.get("points", citizen["points"]), random);
	}
	if (source.has("skills")) {
		person->skills = Dictionary(source["skills"]).duplicate(true);
	} else if (person->title != "Citizen") { // came with a class, so with its skill
		person->skills[person->get_class().get_main_skill()] = Array::make(Rules::get("growing")["own_class_skill"], 0);
	}
	const Array traits = Rules::get("traits").keys();
	person->traits = source.get("traits", traits[random->randi() % traits.size()]);
	std::copy(person->stats, person->stats + 4, person->class_stats);
	person->health = person->get_stat(Fighter::HEALTH);
	person->node->set_animation("idle");
	person->seconds = random->randf_range(0, 2); // not everyone at the same moment
	dress(person);
	return person;
}

/// The model of a building or machine.
Building *Town::make_building(const String &kind) {
	Building *node = Machine::is_machine(kind) ? memnew(Machine) : memnew(Building);
	node->set_kind(kind);
	return node;
}

Place *Town::add_place(Building *node) {
	places.push_back(std::make_unique<Place>());
	dress(node);
	places.back()->node = node;
	places.back()->town = this;
	places.back()->id = ++ground->last_id;
	return places.back().get();
}

Source *Town::add_source(NatureObject *node) {
	const Dictionary rules = Rules::get("nature").get(node->get_kind(), Dictionary());
	if (rules.is_empty()) {
		return nullptr;
	}
	sources.push_back(std::make_unique<Source>());
	Source *source = sources.back().get();
	source->node = source->plant = node;
	source->kind = node->get_kind();
	source->variant = node->get_variant();
	node->set_scale(Vector3(1, 1, 1) * (double)rules.get("size", 1));
	source->amount = source->full = rules["amount"];
	return source;
}

/// Something that was planted or found, and was not in the scene.
Source *Town::add_nature(const String &kind, int variant, const Vector3 &position, float turn, const String &name) {
	NatureObject *node = memnew(NatureObject);
	node->set_kind(kind);
	node->set_variant(variant);
	node->set_position(position);
	node->set_rotation(Vector3(0, turn, 0));
	node->set_name(name.is_empty() ? "Added" + itos(sources.size()) : name);
	world->add_child(node, true);
	Source *source = add_source(node);
	source->added = true;
	return source;
}

namespace {

/// An animal pen is open inside: only its fence and its shed are in the way. The gate is in front.
void close_pen(TownPaths &paths, const Transform3D &place) {
	const float x = 11.3, z = 10, gate = 3.2, thin = 0.3;
	for (const AABB &box : { AABB(Vector3(-x, 0, z), Vector3(2 * x, 1, thin)), AABB(Vector3(-x, 0, -z), Vector3(thin, 1, 2 * z)), AABB(Vector3(x, 0, -z), Vector3(thin, 1, 2 * z)),
				 AABB(Vector3(-x, 0, -z), Vector3(x - gate, 1, thin)), AABB(Vector3(gate, 0, -z), Vector3(x - gate, 1, thin)), AABB(Vector3(0.5, 0, 3.5), Vector3(x - 0.5, 1, z - 3.5)) }) {
		paths.close(place, box);
	}
}

} // namespace

/// What stands on the land. Something that was taken away is only freed when the next picture is drawn, and two
/// computers that play one battle don't draw at the same moments.
std::vector<Node *> Town::get_standing() const {
	std::vector<Node *> standing;
	const TypedArray<Node> nodes = world->get_children();
	for (int i = 0; i < nodes.size(); i++) {
		if (Node *node = Object::cast_to<Node>(nodes[i]); node && !node->is_queued_for_deletion()) {
			standing.push_back(node);
		}
	}
	return standing;
}

/// Buildings and thick things are in the way, fields, gates and pavement are not.
void Town::find_paths() {
	paths_changed = false;
	const float reach = get_map_size() * (is_round() ? 0.5 : 0.7);
	paths.begin(reach);
	const std::vector<Place *> all_places = get_all_places();
	walls.begin(reach);
	const std::vector<Node *> nodes = get_standing();
	for (int i = 0; i < nodes.size(); i++) {
		const WorldModel *model = Object::cast_to<WorldModel>(nodes[i]);
		if (!model || !model->is_visible() || Object::cast_to<Machine>(model)) {
			continue;
		}
		const String kind = model->get_kind();
		const Building *building = Object::cast_to<Building>(model);
		if (building && (building->is_wall() || !building->is_line())) {
			walls.close(model->get_transform(), model->get_bounds());
		}
		if (building && kind == "gate" && std::any_of(all_places.begin(), all_places.end(), [&](const Place *place) { return place->node == building && (place->shut || place->town != this); })) { // no gate opens for others
			paths.close(model->get_transform(), model->get_bounds());
		}
		if (kind == "field" || Building::is_gate(kind) || kind == "pavement" || kind == "fruit_bush" || kind == "grass" || kind == "berry_bush" || kind == "tree_stump") {
			continue;
		}
		if (kind == "animal_pen") {
			close_pen(paths, model->get_transform());
			continue;
		}
		const bool thin = kind == "flag" || kind == "decorative_tree" || kind == "planted_tree"; // only their stem is in the way
		if ((Object::cast_to<Building>(model) && !thin) || kind.ends_with("deposit") || kind == "rock" || kind == "ruin") {
			paths.close(model->get_transform(), model->get_bounds());
		} else {
			if (model->get_scale().x < 0.99) {
				continue; // still growing
			}
			paths.close_spot(model->get_position());
		}
	}
	walls.find_outside();
	for (const std::unique_ptr<Dwelling> &dwelling : dwellings) {
		if (dwelling->what != "gate" && dwelling->health > 0) {
			paths.close(dwelling->node->get_transform(), Object::cast_to<MeshInstance3D>(dwelling->node)->get_aabb());
		}
	}
	for (const std::unique_ptr<Place> &place : places) {
		if (place->node->get_kind() == "animal_pen") {
			find_pasture(place.get());
		}
	}
	for (const std::unique_ptr<Person> &person : people) { // their way may be closed now
		if (person->stage == Person::WALKING && !person->way.empty() && person->way.back().y > 0.3) { // to the top of a wall, where nothing closes
			if (!stands_on_wall(person.get())) {
				decide(person.get());
			}
		} else if (person->stage == Person::WALKING && !person->way.empty()) {
			const Vector3 goal = person->way.back(); // a copy, because walk() replaces the way
			walk(person.get(), goal);
		}
	}
}

std::vector<Person *> Town::get_idle() const {
	std::vector<Person *> idle;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->is_idle()) {
			idle.push_back(person.get());
		}
	}
	return idle;
}

int Town::count_working(const String &task) const {
	return std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->task == task && person->school_days <= 0; });
}

int Town::get_by_level(const Place *place, const Array &by_level) const {
	return by_level[CLAMP(place->node->get_level(), 1, (int)by_level.size()) - 1];
}

int Town::get_room() const {
	int room = 0;
	for (const std::unique_ptr<Place> &place : places) {
		const Dictionary information = Rules::get_building(place->node->get_kind());
		if (place->built && information.has("room")) {
			room += get_by_level(place.get(), information["room"]);
		}
	}
	return room;
}

int Town::get_space(const String &resource) const {
	const Dictionary stores = Rules::get("stores");
	int space = land.get("wealth", 0); // what the town began with never fills its stores
	for (const std::unique_ptr<Place> &place : places) {
		const Dictionary store = stores.get(place->node->get_kind(), Dictionary());
		if (place->built && (store.has(resource) || store.has("all"))) {
			space += get_by_level(place.get(), store.has("all") ? store["all"] : store[resource]);
		}
	}
	return space;
}

int Town::get_field_level(const String &field) const {
	return Array(fields.get(field, Array::make(1, 0)))[0];
}

int Town::get_field_percent(const String &field) const {
	return MIN((double)Array(fields.get(field, Array::make(1, 0)))[1], 100.0);
}

bool Town::has_building(const String &kind, int level) const {
	return std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return place->built && place->node->get_kind() == kind && place->node->get_level() >= level; });
}

int Town::count_students() const {
	return std::count_if(people.begin(), people.end(), [](const std::unique_ptr<Person> &person) { return person->school_days > 0 || person->task == "study"; });
}

int Town::count_school_places() const {
	const Array by_level = Rules::get_building("school")["places"];
	int count = 0;
	for (const std::unique_ptr<Place> &place : places) {
		if (place->built && place->node->get_kind() == "school") {
			count += get_by_level(place.get(), by_level);
		}
	}
	return count;
}

String Town::find_missing(const Dictionary &cost) const {
	for (const char *name : RESOURCES) {
		const int missing = (int)cost.get(name, 0) - (int)stock[name];
		if (missing > 0) {
			return vformat("Needs %d more %s", missing, name);
		}
	}
	return "";
}

void Town::pay(const Dictionary &cost, int sign) {
	for (const char *name : RESOURCES) {
		stock[name] = (int)stock[name] - sign * (int)cost.get(name, 0);
	}
}

void Town::set_task(const std::vector<Person *> &group, const String &task, Source *source, Place *place, bool at_once) {
	assign(group, task, source, place);
	start_work(group, at_once);
}

/// Changes the task, but not yet what they do.
void Town::assign(const std::vector<Person *> &group, const String &task, Source *source, Place *place) {
	for (Person *person : group) {
		if (person->gone) {
			continue;
		}
		leave_school(person);
		if (person->task != task) {
			person->keeps_item = false;
		}
		if (person->load_amount > 0 && (int)stock[person->load] >= get_space(person->load)) {
			hold(person, person->load, 0); // no store takes it, and it would keep them from the new task
		}
		if (task == "idle" && person->task != "idle") {
			const bool aside = !person->earlier_task.is_empty();
			person->last_task = aside ? person->earlier_task : person->task;
			person->last_source = aside ? person->earlier_source : person->chosen_source;
			person->last_place = aside ? person->earlier_place : person->chosen_place;
			person->last_on_walls = !aside && person->on_walls;
		}
		person->steps.clear();
		person->formed = person->on_own = person->walled = person->recovers = false;
		person->task = task;
		person->chosen_source = source;
		person->chosen_place = place;
		person->guarded = nullptr;
		person->patrol_stops.clear();
		person->on_walls = false;
		person->border_next = -1;
		person->earlier_task = "";
		person->trains = false;
		stop_reading(person);
		person->home = person->node->get_position();
		person->breaks_off = person->enemy || person->runs;
		person->gathering = person->runs = false;
		person->enemy = nullptr;
		person->has_begun = false;
		person->last_used = nullptr;
	}
}

void Town::start_work(const std::vector<Person *> &group, bool at_once) {
	share_items();
	for (Person *person : group) {
		if (!person->gone) {
			person->at_once = at_once;
			person->source = nullptr; // so that nobody counts where the others were before
			person->place = nullptr;
		}
	}
	for (Person *person : group) {
		if (!person->gone) {
			decide(person);
		}
	}
}

String Town::find_task_at(const Source *source, const Place *place) {
	if (source && source->creature && !source->creature->is_alive() && Dictionary(Rules::get("nature")[source->kind])["task"] == Variant("fight")) {
		return ""; // nothing to take from it
	}
	if (source) {
		return Dictionary(Rules::get("nature")[source->kind])["task"];
	}
	if (place && place->needs_work()) {
		return "build";
	}
	return place ? (String)Rules::get_building(place->node->get_kind()).get("task", "") : String();
}

namespace {

/// What someone did before a building or an order, to go back to it.
struct Earlier {
	String task;
	Source *source;
	Place *place;
	bool trains;
};

Earlier remember(const Person *person) {
	if (person->task == "build" || person->task == "forge" || person->task == "fetch" || person->guarded || person->on_walls || !person->patrol_stops.empty()) {
		return { person->earlier_task, person->earlier_source, person->earlier_place, person->trains };
	}
	return { person->task, person->chosen_source, person->chosen_place, person->trains };
}

} // namespace

/// What people do who are sent there. Also the camp and the town centre are forges.
String Town::find_order_at(const Source *source, const Place *place) const {
	const bool forge = !source && place && place->built && !place->needs_work() && !get_forge(place).is_empty();
	return forge ? String("forge") : find_task_at(source, place);
}

/// Changes the task on the player's order. Builders and smiths remember what they did before.
void Town::begin_task(const std::vector<Person *> &group, const String &task, Source *source, Place *place) {
	std::vector<Earlier> earlier;
	for (const Person *person : group) {
		earlier.push_back(remember(person));
	}
	assign(group, task, source, place);
	for (size_t i = 0; i < group.size() && (task == "build" || task == "forge" || task == "fetch"); i++) {
		group[i]->earlier_task = earlier[i].task;
		group[i]->earlier_source = earlier[i].source;
		group[i]->earlier_place = earlier[i].place;
		group[i]->trains = earlier[i].trains;
	}
}

void Town::send(const std::vector<Person *> &all, Source *source, Place *place) {
	const String task = find_order_at(source, place);
	std::vector<Person *> group = all;
	if (source && source->creature && source->creature->is_alive()) { // soldiers only fight it, the others hunt it for its meat
		std::vector<Person *> fighters;
		std::copy_if(all.begin(), all.end(), std::back_inserter(fighters), [&](const Person *person) { return task == "fight" || person->is_soldier() || person->task == "patrol"; });
		group.erase(std::remove_if(group.begin(), group.end(), [&](Person *person) { return std::find(fighters.begin(), fighters.end(), person) != fighters.end(); }), group.end());
		if (!fighters.empty()) {
			attack(fighters, { source->creature });
		}
		if (group.empty()) {
			return;
		}
	}
	if (task == "fetch" && !group.empty()) { // one is enough for a book
		group = { *std::min_element(group.begin(), group.end(), [&](const Person *a, const Person *b) { return a->node->get_position().distance_to(source->node->get_position()) < b->node->get_position().distance_to(source->node->get_position()); }) };
	}
	begin_task(group, task, source, place);
	start_work(group, true);
	const int going = std::count_if(group.begin(), group.end(), [](const Person *person) { return !person->gone && !person->refusing; });
	if (going == 0) {
		tell("They refuse to work. Morale is too low");
	} else {
		tell((going == 1 ? String("One person goes to ") : itos(going) + " people go to ") + (source && source->is_bush() ? String("pick fruit") : String(Rules::get_task(task)["send"])));
	}
}

/// Takes up the task from before an order. Returns false when there was none.
bool Town::go_back(Person *person) {
	if (person->earlier_task.is_empty()) {
		return false;
	}
	const Earlier earlier = { person->earlier_task, person->earlier_source, person->earlier_place, person->trains };
	assign({ person }, earlier.task, earlier.source, earlier.place);
	person->trains = earlier.trains;
	start_work({ person });
	return true;
}

/// As in 0 A.D., those who were sent to build a field farm it, and those who built a
/// woodcutter's hut cut the trees near it. The others go on building or go back to work.
void Town::go_on_after(Person *person, Place *place) {
	if (take_step(person)) {
		return;
	}
	const String kind = place->node->get_kind();
	if (person->chosen_place == place && place->node->get_level() == 1) {
		const int farmers = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other->place == place && other->task == "farm"; });
		if (kind == "farm" || (kind == "field" && farmers < get_most_workers(place))) {
			set_task({ person }, "farm", nullptr, place, false);
			return;
		}
		if (kind == "animal_pen") {
			set_task({ person }, "herd", nullptr, place, false);
			return;
		}
		if (kind == "woodcutter") {
			Source *nearest = nullptr;
			for (const std::unique_ptr<Source> &source : sources) {
				const Vector3 here = place->node->get_position();
				if (source->amount > 0 && find_task_at(source.get(), nullptr) == "wood" && (!nearest || source->node->get_position().distance_to(here) < nearest->node->get_position().distance_to(here))) {
					nearest = source.get();
				}
			}
			set_task({ person }, "wood", nearest, nullptr, false);
			return;
		}
	}
	decide(person);
}

namespace {

/// Where each of a group goes, so that they stand side by side.
Vector3 get_beside(const Vector3 &to, int number) {
	return to + Vector3(1.8 * Math::sqrt((float)number), 0, 0).rotated(UP, number * 2.4);
}

} // namespace

void Town::patrol(const std::vector<Person *> &group, const Vector3 &to, bool later) {
	std::vector<Person *> starting;
	for (size_t i = 0; i < group.size(); i++) {
		const Vector3 stop = get_beside(to, i);
		if (later && add_stop(group[i], stop)) {
			continue;
		}
		if (later && !is_free(group[i])) {
			push_step(group[i], { stop, nullptr, nullptr, true });
			continue;
		}
		begin_patrol(group[i], { stop });
		starting.push_back(group[i]);
	}
	start_work(starting, true);
	if (!starting.empty()) {
		tell(starting.size() == 1 ? String("One person patrols there and back") : itos(starting.size()) + " people patrol there and back");
	}
}

/// They come back to where they are now after the last stop, and go round again.
void Town::begin_patrol(Person *person, const std::vector<Vector3> &stops) {
	assign({ person }, "patrol");
	person->patrol_stops = { person->node->get_position() };
	person->patrol_stops.insert(person->patrol_stops.end(), stops.begin(), stops.end());
	person->patrol_next = 1;
}

/// One more stop for someone who patrols, or who will. Returns false for the others.
bool Town::add_stop(Person *person, const Vector3 &stop) {
	if (!person->steps.empty()) {
		if (person->steps.back().patrol && !person->steps.back().place) {
			person->steps.push_back({ stop, nullptr, nullptr, true });
			return true;
		}
		return false;
	}
	if (person->task != "patrol" || person->patrol_stops.empty()) {
		return false;
	}
	person->patrol_stops.push_back(stop);
	if (person->patrol_next == 0) { // on the way back already: the new stop comes first
		person->patrol_next = person->patrol_stops.size() - 1;
		if (person->stage == Person::WALKING && !person->gathering && !person->delivering && !person->refusing && person->school_days <= 0) {
			person->has_begun = false;
			decide(person);
		}
	}
	return true;
}

void Town::guard(const std::vector<Person *> &group, Place *place, const std::vector<Person *> &others) {
	assign(group, "patrol", nullptr, place);
	std::vector<Person *> guarded;
	std::copy_if(others.begin(), others.end(), std::back_inserter(guarded), [&](Person *other) { return !other->gone && std::find(group.begin(), group.end(), other) == group.end(); });
	for (size_t i = 0; i < group.size() && !guarded.empty(); i++) { // each looks after one of them
		group[i]->guarded = guarded[i % guarded.size()];
	}
	start_work(group, true);
	const String who = group.size() == 1 ? String("One person guards ") : itos(group.size()) + " people guard ";
	tell(who + (place ? "the " + String(Rules::get_building(place->node->get_kind())["name"]).to_lower() : guarded.size() == 1 ? Person::with_article(guarded[0]->title) : itos(guarded.size()) + " people"));
}

String Town::describe(const Person *person) const {
	if (person->school_days > 0) {
		return person->reads.is_empty() ? String("At school") : String("Reads a book at school");
	}
	if (person->refusing) {
		return "Refuses to work";
	}
	if (!person->effects.empty() && person->effects.back().from->rules.has("told")) {
		return person->effects.back().from->rules["told"];
	}
	if (person->enemy && person->enemy->as_creature()) {
		return (stalks(person) ? "Hunts a " : "Fights a ") + person->enemy->as_creature()->kind->name.to_lower();
	}
	if (person->enemy && person->enemy->as_dwelling()) {
		const String what = person->enemy->as_dwelling()->what;
		return "Attacks " + Person::with_article(what == "hall" ? String("great hall") : what);
	}
	if (person->enemy && person->enemy->as_person()) {
		return "Fights an enemy " + person->enemy->as_person()->title.to_lower();
	}
	if (person->enemy && person->enemy->as_place()) {
		return "Attacks " + Person::with_article(String(Rules::get_building(person->enemy->as_place()->node->get_kind())["name"]).to_lower());
	}
	if (person->recovers) {
		return "Lets their wounds heal";
	}
	if (person->runs) {
		return "Runs home";
	}
	if (person->formed && person->stage == Person::STANDING) {
		return person->squad->retreats ? "Falls back" : person->squad->way.empty() ? "Stands with their group" : "Walks with their group";
	}
	if (person->stage == Person::WAITING) {
		return under_attack && person->trouble.begins_with("Waits inside") ? person->trouble : String("Has to wait");
	}
	if (person->task == "patrol" && person->guarded) {
		return "Guards " + Person::with_article(person->guarded->title);
	}
	if (person->on_walls) {
		return person->inside ? String("Guards a wall tower") : stands_on_wall(person) ? String("Patrols on the wall") : String("Goes up on the wall");
	}
	if (person->task == "patrol" && person->chosen_place) {
		return "Guards the " + String(Rules::get_building(person->chosen_place->node->get_kind())["name"]).to_lower();
	}
	if (is_on_border(person) && !territory.is_empty()) {
		return person->border_part.is_whole() ? String("Patrols the border") : person->border_part.is_around_town() ? String("Patrols the border of one town") : "Patrols the " + person->border_part.get_side() + " border";
	}
	if (!person->book.is_empty() && person->delivering) {
		return "Brings a book home";
	}
	if (person->task == "herd" && has_nothing_to_do(person)) {
		return "Waits for animals";
	}
	if (waits_at_forge(person)) {
		return "Waits for an order";
	}
	return person->task == "farm" && person->source ? String("Picks fruit") : (String)Rules::get_task(person->task)["list"];
}

std::vector<Person *> Town::get_inside(const Place *place) const {
	std::vector<Person *> list;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->inside && person->place == place) {
			list.push_back(person.get());
		}
	}
	return list;
}

int Town::get_most_workers(const Place *place) const {
	const String kind = place->node->get_kind();
	if (const Dictionary rules = Rules::get_building(kind); rules.has("places")) {
		return get_by_level(place, rules["places"]);
	}
	const Dictionary most = Rules::get("most_workers");
	return (int)most.get(kind, most["other"]) + (kind == "field" ? (int)get_effect("farmers") : 0);
}

void Town::gather(Person *person, const Vector3 &goal) {
	if (!person->gone) {
		leave_order(person);
		show_load(person);
		person->enemy = nullptr;
		person->runs = false;
		person->gathering = true;
		person->home = goal;
		walk(person, goal);
	}
}

void Town::gather(const std::vector<Person *> &group, const Vector3 &goal) {
	std::vector<Vector3> taken = get_taken_places(group);
	for (Person *person : group) {
		if (!person->refusing && !person->gone) {
			leave_school(person);
			stop_reading(person);
			person->steps.clear();
			person->formed = person->on_own = person->walled = person->recovers = false;
			gather(person, find_room(goal, taken));
		}
	}
}

/// Whether someone can begin at once with something for later.
bool Town::is_free(const Person *person) {
	const bool stands = person->stage == Person::RESTING && person->school_days <= 0 && !person->refusing; // where they were sent
	return !person->gathering && (person->is_idle() || stands);
}

void Town::push_step(Person *person, const Person::Step &step) {
	if (person->steps.empty()) { // what they are at now comes first
		Source *used = person->last_used;
		if (used && used->amount > 0 && find_task_at(used, nullptr) == person->task && (!person->chosen_source || person->chosen_source->amount <= 0)) {
			person->chosen_source = used;
		}
		if (person->task == "build" && person->place && person->place->needs_work()) {
			person->chosen_place = person->place;
		}
	}
	person->steps.push_back(step);
	if (person->stage == Person::WORKING && person->school_days <= 0 && find_collecting(person).is_empty() && is_task_done(person)) {
		take_step(person); // nothing else would tell them to stop
	}
}

void Town::add_step(const std::vector<Person *> &group, const Vector3 &goal, Source *source, Place *place) {
	const bool only_ground = find_order_at(source, place).is_empty();
	std::vector<Person *> free; // they begin at once
	for (size_t i = 0; i < group.size(); i++) {
		if (only_ground && add_stop(group[i], get_beside(goal, i))) {
			continue;
		}
		if (is_free(group[i])) {
			free.push_back(group[i]);
		} else {
			push_step(group[i], { goal, source, place });
		}
	}
	if (free.empty()) {
		return;
	}
	if (!only_ground) {
		send(free, source, place);
	} else {
		gather(free, goal);
	}
}

/// Goes on with the next thing the player told them. Returns false when there is none.
bool Town::take_step(Person *person) {
	if (person->steps.empty()) {
		return false;
	}
	const Person::Step next = person->steps[0];
	if (next.patrol && next.place) {
		const std::vector<Person::Step> others(person->steps.begin() + 1, person->steps.end());
		patrol_wall({ person }, next.place);
		person->steps = others;
		return true;
	}
	if (next.patrol) { // all stops in a row make one round
		const auto end = std::find_if(person->steps.begin(), person->steps.end(), [](const Person::Step &step) { return !step.patrol || step.place; });
		const std::vector<Person::Step> others(end, person->steps.end());
		std::vector<Vector3> stops;
		for (auto step = person->steps.begin(); step != end; step++) {
			stops.push_back(step->goal);
		}
		begin_patrol(person, stops);
		person->steps = others;
		start_work({ person });
		return true;
	}
	const std::vector<Person::Step> later(person->steps.begin() + 1, person->steps.end());
	const String task = next.place && next.place->gone ? String() : find_order_at(next.source, next.place);
	if (task.is_empty()) {
		std::vector<Vector3> taken = get_taken_places({ person });
		person->steps = later;
		gather(person, find_room(next.goal, taken));
	} else {
		if (next.source && next.source->creature && next.source->creature->is_alive() && (task == "fight" || person->is_soldier())) {
			begin_fight(person, next.source->creature, true);
			person->steps = later;
			return true;
		}
		begin_task({ person }, task, next.source, next.place);
		person->steps = later; // before they start, as this one may be over already
		start_work({ person });
	}
	return true;
}

/// Whether someone can go on with the next thing the player told them. As in 0 A.D., a tree or
/// deposit is used up first. Work without an end is over once they have been at it.
bool Town::is_task_done(const Person *person) {
	if (person->task == "idle") {
		return true;
	}
	if (person->task == "build") {
		return !person->chosen_place || !person->chosen_place->needs_work();
	}
	if (person->chosen_source && find_task_at(person->chosen_source, nullptr) == person->task) {
		return person->chosen_source->amount <= 0;
	}
	return person->task == "forge" ? person->has_begun && !person->order : person->has_begun;
}

void Town::back_to_work(const std::vector<Person *> &group) {
	const bool stood = std::any_of(group.begin(), group.end(), [](const Person *person) { return person->formed; });
	for (Person *person : group) {
		if (person->gone) {
			continue;
		}
		if (person->formed || person->recovers) { // they leave their place beside the others
			const bool idle = person->task == "idle" && !person->last_task.is_empty();
			person->formed = person->on_own = person->walled = person->recovers = false;
			person->enemy = nullptr;
			person->gathering = person->runs = false;
			if (!idle) {
				decide(person);
				continue;
			}
		}
		if (person->task == "idle" && !person->last_task.is_empty()) {
			const bool there = !person->last_place || !person->last_place->gone;
			if (person->last_on_walls && there) {
				patrol_wall({ person }, person->last_place);
				continue;
			}
			set_task({ person }, person->last_task, person->last_source, there ? person->last_place : nullptr);
		} else if (person->gathering || person->stage == Person::RESTING) {
			person->gathering = false;
			person->steps.clear();
			decide(person);
		}
	}
	if (stood) {
		share_items(); // tools for their work
	}
}

namespace {

/// Adds a part of one price to another.
void add_cost(Dictionary cost, const Dictionary &more, double part = 1) {
	const Array names = more.keys();
	for (int i = 0; i < names.size(); i++) {
		cost[names[i]] = (int)cost.get(names[i], 0) + (int)Math::round((int)more[names[i]] * part);
	}
}

/// What it takes from this level to the next one.
Dictionary get_level_cost(const String &kind, int level) {
	const Array levels = Rules::get_building(kind).get("levels", Array());
	Dictionary cost;
	if (level < levels.size()) {
		const Array next = levels[level];
		cost["wood"] = next[1];
		cost["stone"] = next[2];
	}
	return cost;
}

} // namespace

Dictionary Town::get_upgrade_cost(const Place *place) const {
	Dictionary cost;
	add_cost(cost, get_level_cost(place->node->get_kind(), place->node->get_level()), place->node->is_short() ? 0.5 : 1);
	if (cost.has("wood")) {
		cost["wood"] = (int)Math::round((int)cost["wood"] * (1 - get_effect("less_wood")));
	}
	return cost;
}

String Town::find_upgrade_lock(const Place *place) const {
	const Array levels = Rules::get_building(place->node->get_kind()).get("levels", Array());
	const int next = place->node->get_level() + 1;
	if (next > levels.size()) {
		return "It is at its highest level";
	}
	const String missing = find_missing_level(Rules::get("upgrade_needs").get(itos(next), Dictionary()));
	const int needed = Array(levels[next - 1])[3];
	return missing.is_empty() && needed > count_people() ? "Needs " + itos(needed) + " people in the town" : missing;
}

String Town::find_level_lock(const String &kind, int level) const {
	if (level <= 1) {
		return "";
	}
	const Array levels = Rules::get_building(kind).get("levels", Array()), direct = Rules::data()["direct"];
	if (level > levels.size()) {
		return "There is no such level";
	}
	String missing;
	for (int i = 0; i < direct.size(); i++) {
		const Dictionary rule = direct[i];
		if ((int)rule["level"] != level || (rule.has("kinds") && !Array(rule["kinds"]).has(kind))) {
			continue;
		}
		const String one = find_missing_level(rule["needs"]);
		if (one.is_empty()) {
			const int needed = Array(levels[level - 1])[3];
			return needed > count_people() ? "Needs " + itos(needed) + " people in the town" : String();
		}
		missing = missing.is_empty() ? one : missing; // the first is the easiest
	}
	return missing;
}

Dictionary Town::get_recruit_cost(const Dictionary &kind, int count) {
	Dictionary cost;
	cost["food"] = (int)kind.get("food", 0) * count;
	cost["iron"] = (int)kind.get("iron", 0) * count;
	return cost;
}

namespace {

/// More work for what costs more.
double get_work(const Dictionary &cost) {
	const Dictionary rules = Rules::get("building_work");
	return (double)rules["seconds"] + (double)rules["per_resource"] * ((int)cost.get("wood", 0) + (int)cost.get("stone", 0));
}

} // namespace

void Town::start_upgrade(Place *place) {
	place->spending = get_upgrade_cost(place);
	pay(place->spending);
	place->work = place->work_left = get_work(place->spending);
}

void Town::stop_work(Place *place) {
	if (!place->built) {
		remove(place);
		return;
	}
	place->work = place->work_left = 0;
	show_progress(place);
	pay(place->spending, -1);
	place->spending = Dictionary();
	for (const std::unique_ptr<Person> &person : people) {
		if (person->place == place) {
			decide(person.get());
		}
	}
}

/// What was paid for something that stands, or its price when it was there from the beginning.
Dictionary Town::get_paid(const Place *place) {
	Dictionary paid = place->paid.duplicate();
	if (paid.is_empty() && (place->built || place->moving)) {
		const String kind = place->node->get_kind();
		const double part = place->node->is_short() ? 0.5 : 1;
		add_cost(paid, Rules::get_building(kind).get("cost", Dictionary()), part);
		for (int level = 1; level < place->node->get_level(); level++) {
			add_cost(paid, get_level_cost(kind, level), part);
		}
	}
	return paid;
}

Dictionary Town::get_refund(const Place *place) const {
	Dictionary back = place->spending.duplicate();
	if (place->built || place->moving) {
		const Dictionary paid = get_paid(place);
		const Array names = paid.keys();
		for (int i = 0; i < names.size(); i++) {
			back[names[i]] = (int)back.get(names[i], 0) + (int)((int)paid[names[i]] * get_effect("back"));
		}
	}
	return back;
}

String Town::find_missing_to_move(const Place *place) const {
	if (Array(Rules::get("moving")["never"]).has(place->node->get_kind())) {
		return "This can't be moved";
	}
	if (!place->built || place->needs_builders()) {
		return "The builders have to finish it first";
	}
	return get_effect("move") > 0 ? String() : find_missing_level(Dictionary(Rules::get("moving")["needs"]));
}

Dictionary Town::get_move_cost(const Place *place) const {
	const String kind = place->node->get_kind();
	const double part = Rules::get("moving")["cost"];
	Dictionary cost;
	add_cost(cost, Rules::get_building(kind)["cost"], part);
	for (int level = 1; level < place->node->get_level(); level++) {
		add_cost(cost, get_level_cost(kind, level), part);
	}
	return cost;
}

/// Everyone who was at a place that closed looks for something else.
void Town::leave_place(const Place *place) {
	for (size_t i = recruits.size(); i > 0; i--) {
		if (recruits[i - 1]->at == place) {
			stop_recruit(recruits[i - 1].get());
		}
	}
	for (const std::unique_ptr<Person> &person : people) {
		if (person->place == place || (person->store == place && person->delivering && !person->gathering)) {
			set_inside(person.get(), false);
			decide(person.get());
		}
	}
}

void Town::move(Place *place, const Vector3 &position, float turn, const std::vector<Person *> &group) {
	if (place->gone || !find_missing_to_move(place).is_empty()) {
		return;
	}
	place->spending = get_move_cost(place);
	pay(place->spending);
	place->built = false;
	place->moving = true;
	place->work = place->work_left = get_work(place->spending);
	leave_place(place);
	place->node->set_position(position);
	place->node->set_rotation(Vector3(0, turn, 0));
	show_progress(place);
	clear_ground(place);
	update_territory();
	begin_site(place, group);
	changed = true;
}

void Town::remove(Place *place, bool lost) {
	if (place->gone) {
		return;
	}
	if (!lost) {
		Dictionary animals; // they are sold again
		for (const PenAnimal &animal : place->herd) {
			animals["food"] = (int)animals.get("food", 0) + (animal.dead ? 0 : (int)Dictionary(Dictionary(Rules::get("herding")["animals"])[animal.kind])["food"]);
		}
		pay(animals, -1);
		pay(get_refund(place), -1);
	}
	place->work = place->work_left = 0;
	place->gone = true;
	place->node->set_visible(false);
	world->remove_child(place->node);
	add_child(place->node); // out of the way, until the town goes
	const auto here = std::find_if(places.begin(), places.end(), [&](const std::unique_ptr<Place> &other) { return other.get() == place; });
	cancelled.push_back(std::move(*here));
	places.erase(here);
	leave_wall(place);
	if (!place->built && place->on_wall && Building::is_gate(place->node->get_kind())) { // the wall that was there stays
		Building *wall = memnew(Building);
		wall->set_kind(place->node->get_line());
		wall->set_level(place->node->get_level());
		wall->set_length(place->node->get_length());
		wall->set_position(place->node->get_position());
		wall->set_rotation(place->node->get_rotation());
		world->add_child(wall);
		add_place(wall)->paid = place->paid;
	}
	change_land(false);
	update_territory();
	show_ground();
	show_map();
	show_posts();
	for (const std::unique_ptr<Place> &other : places) {
		if (other->rally_place == place) {
			other->rally_place = nullptr;
		}
	}
	for (const std::unique_ptr<Creature> &creature : creatures) {
		creature->target = creature->target == place ? nullptr : creature->target;
	}
	for (const std::unique_ptr<Person> &person : people) {
		for (Place **chosen : { &person->chosen_place, &person->earlier_place, &person->last_place }) {
			if (*chosen == place) {
				*chosen = nullptr;
			}
		}
	}
	leave_place(place);
}

void Town::start_recruit(const Dictionary &kind, Place *at, int count) {
	pay(get_recruit_cost(kind, count));
	recruits.push_back(std::make_unique<Recruit>());
	Recruit *recruit = recruits.back().get();
	recruit->kind = kind;
	recruit->count = count;
	const double alone = (double)Rules::data()["recruit_seconds"] / (double)Array(Rules::data()["level_speed"])[at->node->get_level() - 1];
	recruit->seconds = recruit->seconds_left = alone * Math::pow((double)count, (double)Rules::data()["recruit_together"]);
	recruit->at = at;
}

void Town::stop_recruit(const Recruit *recruit) {
	const auto here = std::find_if(recruits.begin(), recruits.end(), [&](const std::unique_ptr<Recruit> &other) { return other.get() == recruit; });
	if (here != recruits.end()) {
		pay(get_recruit_cost(recruit->kind, recruit->count), -1);
		recruits.erase(here);
	}
}

void Town::set_rally(Place *place, const Vector3 &goal, Source *source, Place *work) {
	place->has_rally = work != place; // on the building itself there is none
	place->rally = goal;
	place->rally_source = source;
	place->rally_place = work == place ? nullptr : work;
}

String Town::find_building_lock(const String &kind, int level) const {
	const Dictionary building = Rules::get_building(kind);
	if (!is_known(kind)) {
		return "Nobody knows how to build it. A book may tell";
	}
	if (!building.has("early") && !has_building("town_centre")) {
		return "Needs a town centre";
	}
	const String missing = find_missing_level(building.get("needs", Dictionary()));
	return missing.is_empty() ? find_level_lock(kind, level) : missing;
}

String Town::find_recruit_lock(const Dictionary &kind) const {
	return find_missing_level(kind.get("needs", Dictionary()));
}

Dictionary Town::get_build_cost(const String &kind, float length, bool on_wall, int level) const {
	const Dictionary rules = Rules::get_building(kind);
	const bool another = rules.has("next_cost") && std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return place->node->get_kind() == kind; }); // also a site
	Dictionary cost = Dictionary(rules[another ? "next_cost" : "cost"]).duplicate();
	for (int i = 1; i < level; i++) { // the same as building and upgrading it
		add_cost(cost, get_level_cost(kind, i));
	}
	double part = 1;
	if (Building::get_line(kind) == kind) {
		part = length < Building::WALL_LENGTH * 0.75 ? 0.5 : 1;
	} else if (on_wall && (Building::is_gate(kind) || kind == "wall_tower")) {
		part = Rules::data()["on_wall_cost"];
	}
	const Array names = cost.keys();
	for (int i = 0; i < names.size(); i++) {
		cost[names[i]] = (int)Math::round((int)cost[names[i]] * part * (names[i] == String("wood") ? 1 - get_effect("less_wood") : 1.0));
	}
	return cost;
}

Place *Town::find_wall_under(const String &kind, const Vector3 &position) const {
	if (Building::is_gate(kind)) {
		Place *wall = find_wall_for_gate(kind, position, 0.5);
		return wall && wall->built ? wall : nullptr;
	}
	for (const std::unique_ptr<Place> &place : places) {
		if (kind == "wall_tower" && place->built && place->node->is_wall()) {
			Vector3 ends[2];
			get_wall_ends(place->node->get_position(), place->node->get_rotation().y, place->node->get_length(), ends);
			if (ends[0].distance_to(position) < SAME_END || ends[1].distance_to(position) < SAME_END) {
				return place.get();
			}
		}
	}
	return nullptr;
}

Vector2 Town::get_plot(const Building *building) {
	Vector2 plot = ::get_plot(building->get_kind());
	if (building->is_line()) {
		plot.x = building->get_length();
	}
	return plot;
}

bool Town::is_free(const String &kind, const Vector3 &position, float turn, float length, const Place *except) const {
	const String line = Building::get_line(kind);
	const bool wall = line == "wall", drawn = !line.is_empty(), paves = kind == "pavement";
	const float apart = Rules::get_building(kind).get("apart", 0); // from other towers
	if (find_too_near(kind, position, except)) {
		return false;
	}
	Vector2 mine[4], within[4], theirs[4], plot = ::get_plot(kind);
	Vector3 ends[2], other_ends[2];
	if (drawn) {
		plot.x = length;
		get_wall_ends(position, turn, length, ends);
	}
	get_corners(plot, position, turn, mine);
	get_corners(Vector2(MAX(plot.x - 2 * TOUCHING, 1.0f), plot.y), position, turn, within); // fences and pavement go up to other things
	if (is_of_rival(position)) {
		return false; // nobody builds on the ground of the others
	}
	for (const Place *place : get_all_places()) {
		if (place == except || is_machine(place)) { // machines make way
			continue;
		}
		const Building *other = place->node;
		const Vector3 center = other->get_position();
		if (apart > 0 && Rules::get_building(other->get_kind()).has("apart") && center.distance_to(position) < apart) {
			return false;
		}
		if (Building::is_gate(kind) && other->get_kind() == line && !other->is_short() && center.distance_to(position) < 0.5) {
			continue; // the gate takes its place
		}
		const bool paved = other->get_kind() == "pavement";
		if (paves && paved) { // it may cross, but not lie on another piece
			const float along = Math::abs(Vector3(1, 0, 0).rotated(UP, turn).dot(Vector3(1, 0, 0).rotated(UP, other->get_rotation().y)));
			get_corners(get_plot(other) * Vector2(0.8, 0.5), center, other->get_rotation().y, theirs);
			if (along > 0.9 && overlap(within, theirs)) {
				return false;
			}
			continue;
		}
		if (paved || (paves && Building::is_gate(other->get_kind()))) {
			continue; // anything can stand on it, and it goes through gates
		}
		bool joined = false, too_narrow = false;
		if (drawn && !wall && other->is_line() && other->get_line() != line) {
			get_corners(get_plot(other), center, other->get_rotation().y, theirs);
			if (overlap(within, theirs)) {
				return false;
			}
			continue;
		}
		if (other->is_line()) {
			get_wall_ends(center, other->get_rotation().y, other->get_length(), other_ends);
			for (const Vector3 &end : other_ends) {
				joined = joined || (kind == "wall_tower" && end.distance_to(position) < SAME_END);
				for (int i = 0; other->get_line() == line && i < 2; i++) {
					if (end.distance_to(ends[i]) < SAME_END) {
						joined = true;
						too_narrow = too_narrow || (center - end).normalized().dot((position - ends[i]).normalized()) > 0.87; // 30 degrees
					}
				}
			}
		} else if (wall && other->get_kind() == "wall_tower") {
			joined = ends[0].distance_to(center) < SAME_END || ends[1].distance_to(center) < SAME_END;
		}
		get_corners(get_plot(other), center, other->get_rotation().y, theirs);
		if (too_narrow || (!joined && overlap(drawn && !wall && !other->is_line() ? within : mine, theirs))) {
			return false;
		}
	}
	for (const std::unique_ptr<Source> &source : sources) {
		if (source->creature) {
			continue; // they make way
		}
		get_corners(source->node, theirs);
		if (source->amount > 0 && overlap(mine, theirs)) {
			return false;
		}
	}
	const std::vector<Node *> nodes = get_standing();
	for (int i = 0; i < nodes.size(); i++) {
		const NatureObject *rock = Object::cast_to<NatureObject>(nodes[i]);
		if (rock && (rock->get_kind() == "rock" || rock->get_kind() == "ruin")) { // grass and old stumps make way
			if (rock->get_kind() == "ruin") {
				const AABB box = rock->get_bounds();
				get_corners(Vector2(box.size.x, box.size.z), rock->get_position(), rock->get_rotation().y, theirs);
			} else {
				get_corners(rock, theirs);
			}
			if (overlap(mine, theirs)) {
				return false;
			}
		}
	}
	return true;
}

/// Pays for a building and puts it there, with its ground cleared.
Place *Town::mark_site(const String &kind, const Vector3 &position, float turn, float length, int level) {
	const bool on_wall = find_wall_under(kind, position) != nullptr;
	const Dictionary cost = get_build_cost(kind, length, on_wall, level);
	pay(cost);
	Dictionary paid;
	Place *old = Building::is_gate(kind) ? find_wall_for_gate(kind, position, 0.5) : nullptr;
	if (old) { // a gate in a wall is as strong as the wall
		level = MAX(level, old->built ? old->node->get_level() : 1);
		if (old->built) { // it stays paid for, as a part of the gate
			paid = get_paid(old);
			pay(old->spending, -1);
		}
		remove(old, old->built);
	}
	Building *building = make_building(kind);
	building->set_level(level);
	building->set_length(length);
	building->set_position(position + get_lift(kind, places.size()));
	building->set_rotation(Vector3(0, turn, 0));
	world->add_child(building);
	Place *place = add_place(building);
	place->built = false;
	place->on_wall = on_wall;
	place->paid = paid;
	place->spending = cost;
	place->work = place->work_left = get_work(cost);
	show_progress(place);
	clear_ground(place);
	return place;
}

Place *Town::build(const String &kind, const Vector3 &position, float turn, const std::vector<Person *> &group, float length, int level) {
	Place *place = mark_site(kind, position, turn, length, level);
	begin_site(place, group);
	return place;
}

Dictionary Town::get_wall_cost(const String &kind, const std::vector<WallPiece> &pieces, int level) const {
	Dictionary cost;
	for (const WallPiece &piece : pieces) {
		const Dictionary part = get_build_cost(kind, piece.length, false, level);
		const Array names = part.keys();
		for (int i = 0; i < names.size(); i++) {
			cost[names[i]] = (int)cost.get(names[i], 0) + (int)part[names[i]];
		}
	}
	return cost;
}

void Town::build_wall(const String &kind, const std::vector<WallPiece> &pieces, const std::vector<Person *> &group, int level) {
	Place *first = nullptr;
	for (const WallPiece &piece : pieces) {
		Place *place = mark_site(kind, piece.place, piece.turn, piece.length, level);
		first = first ? first : place;
	}
	if (first) {
		begin_site(first, group);
	}
}

void Town::raise_wall(int level) {
	const Vector3 middle = territory.get_middle();
	float reach = TOWN_REACH;
	for (const PackedVector3Array &line : territory.get_lines()) {
		for (const Vector3 &point : line) {
			reach = MAX(reach, point.distance_to(middle));
		}
	}
	reach -= 1; // the border goes on from walls that stand inside it
	const int sides = 4 * MAX((int)Math::round(Math::TAU * reach / Building::WALL_LENGTH / 4), 1);
	const float length = 2 * reach * Math::tan(Math::PI / sides);
	for (int i = 0; i < sides; i++) {
		const float turn = Math::TAU * i / sides;
		Building *building = make_building(i % (sides / 4) == 0 ? "gate" : "wall");
		building->set_level(level);
		building->set_length(length);
		building->set_position(middle + Vector3(0, 0, -reach).rotated(UP, turn));
		building->set_rotation(Vector3(0, turn, 0));
		world->add_child(building);
		Place *place = add_place(building);
		Vector2 mine[4], theirs[4];
		get_corners(get_plot(building), building->get_position(), turn, mine);
		for (size_t k = 0; k < sources.size(); k++) { // trees make way, deposits come inside
			Source *source = sources[k].get();
			get_corners(source->node, theirs);
			if (source->amount <= 0 || !overlap(mine, theirs)) {
				continue;
			}
			if (source->kind.ends_with("_deposit")) {
				const Vector3 here = source->node->get_position();
				add_nature(source->kind, source->variant, here + (middle - here).normalized() * DEPOSIT_ROOM, source->node->get_rotation().y);
			}
			source->amount = source->days_to_grow = 0;
			show_source(source);
		}
		clear_ground(place);
	}
	change_land(false);
}

/// Sends people to a new site. Those who find no room there go to the other ones.
void Town::begin_site(Place *place, const std::vector<Person *> &group) {
	change_land(false);
	if (!leaves_grass(place->node->get_kind())) {
		show_ground();
	}
	show_map();
	show_posts();
	if (!group.empty()) {
		send(group, nullptr, place);
	} else if (count_working("build") == 0) {
		tell("Nobody builds yet. Select people and right click the site");
	}
	for (const std::unique_ptr<Person> &person : people) { // builders without work come at once
		if (person->task == "build" && person->stage == Person::WAITING) {
			person->seconds = 0;
		}
	}
}

/// Takes away the grass, stones, stumps and young trees where a building stands. They don't grow there again.
void Town::clear_ground(const Place *place) {
	Vector2 mine[4], theirs[4];
	get_corners(get_plot(place->node), place->node->get_position(), place->node->get_rotation().y, mine);
	for (const std::unique_ptr<Source> &source : sources) {
		if (source->creature) {
			continue;
		}
		get_corners(source->node, theirs);
		if (source->days_to_grow > 0 && overlap(mine, theirs)) {
			source->days_to_grow = 0;
			show_source(source.get());
		}
	}
	const std::vector<Node *> nodes = get_standing();
	for (int i = 0; i < nodes.size(); i++) {
		NatureObject *plant = Object::cast_to<NatureObject>(nodes[i]);
		if (plant && (plant->get_kind() == "grass" || plant->get_kind() == "tree_stump" || plant->get_kind() == "rock")) {
			get_corners(plant, theirs);
			if (overlap(mine, theirs)) {
				plant->set_visible(false);
			}
		}
	}
}

std::vector<WallPiece> Town::plan_wall(const Vector3 &from, const Vector3 &to) const {
	std::vector<WallPiece> pieces;
	const Vector3 way = to - from;
	const float length = way.length(), half = Building::WALL_LENGTH / 2;
	if (length < LEAST_WALL) {
		return pieces;
	}
	const int halves = MAX((int)Math::round(length / half), 1);
	const float stretch = length / (halves * half);
	const Vector3 middle = territory.get_middle((from + to) / 2);
	float turn = Math::atan2(-way.z, way.x); // the front looks away from the town
	if (Vector3(0, 0, -1).rotated(UP, turn).dot((from + to) / 2 - middle) < 0) {
		turn += Math::PI;
	}
	float done = 0;
	for (int left = halves; left > 0; left -= 2) {
		WallPiece piece;
		piece.length = (left > 1 ? 2 : 1) * half * stretch;
		piece.place = from + way * ((done + piece.length / 2) / length);
		piece.turn = turn;
		pieces.push_back(piece);
		done += piece.length;
	}
	return pieces;
}

bool Town::find_wall_end(const String &line, const Vector3 &near, float reach, Vector3 &end) const {
	float least = reach;
	const auto look_at = [&](const Vector3 &place) {
		if (place.distance_to(near) < least) {
			least = place.distance_to(near);
			end = place;
		}
	};
	for (const std::unique_ptr<Place> &place : places) {
		const Building *node = place->node;
		if (node->get_line() == line) {
			Vector3 ends[2];
			get_wall_ends(node->get_position(), node->get_rotation().y, node->get_length(), ends);
			look_at(ends[0]);
			look_at(ends[1]);
		} else if (line == "wall" && node->get_kind() == "wall_tower") {
			look_at(node->get_position());
		} else if (line == "fence" && node->get_kind() == "animal_pen") {
			Vector2 corners[4];
			get_corners(PEN_YARD, node->get_position(), node->get_rotation().y, corners);
			for (const Vector2 &corner : corners) {
				look_at(Vector3(corner.x, 0, corner.y));
			}
		}
	}
	return least < reach;
}

Place *Town::find_wall_for_gate(const String &gate, const Vector3 &near, float reach) const {
	Place *best = nullptr;
	for (const std::unique_ptr<Place> &place : places) {
		const float away = place->node->get_position().distance_to(near);
		if (place->node->get_kind() == Building::get_line(gate) && !place->node->is_short() && away < reach) {
			reach = away;
			best = place.get();
		}
	}
	return best;
}

/// Puts a post where a wall ends, turns or changes. Straight walls join without one.
void Town::show_posts() {
	struct Joint {
		Vector3 place;
		std::vector<const Place *> walls;
	};
	std::vector<Joint> joints;
	for (const std::unique_ptr<Place> &place : places) {
		const Building *node = place->node;
		if (!node->is_wall()) {
			continue;
		}
		Vector3 ends[2];
		get_wall_ends(node->get_position(), node->get_rotation().y, node->get_length(), ends);
		for (const Vector3 &end : ends) {
			auto here = std::find_if(joints.begin(), joints.end(), [&](const Joint &joint) { return joint.place.distance_to(end) < SAME_END; });
			if (here == joints.end()) {
				joints.push_back({ end, {} });
				here = joints.end() - 1;
			}
			here->walls.push_back(place.get());
		}
	}
	if (!posts) {
		posts = memnew(Node3D);
		add_child(posts);
	}
	int count = 0;
	for (const Joint &joint : joints) {
		const Building *first = joint.walls[0]->node, *second = joint.walls.size() == 2 ? joint.walls[1]->node : nullptr;
		if (second && first->get_level() == second->get_level() && Vector3(0, 0, 1).rotated(UP, first->get_rotation().y).dot(Vector3(0, 0, 1).rotated(UP, second->get_rotation().y)) > 0.995) {
			continue;
		}
		if ((!second && joint.walls.size() == 1 && first->get_kind() == "gate") || std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return place->node->get_kind() == "wall_tower" && place->node->get_position().distance_to(joint.place) < 1.5; })) {
			continue;
		}
		int level = 1;
		float rise = 0;
		for (const Place *wall : joint.walls) {
			level = MAX(level, wall->node->get_level());
			rise = MAX(rise, wall->built ? 1.0f : 0.12f + 0.88f * wall->get_progress());
		}
		Building *post = count < posts->get_child_count() ? Object::cast_to<Building>(posts->get_child(count)) : nullptr;
		if (!post) {
			post = memnew(Building);
			dress(post);
			post->set_kind("wall_post");
			posts->add_child(post);
		}
		if (post->get_level() != level) {
			post->set_level(level);
		}
		post->set_position(joint.place);
		post->set_rise(rise);
		post->set_visible(true);
		count++;
	}
	for (int i = count; i < posts->get_child_count(); i++) {
		Object::cast_to<Building>(posts->get_child(i))->set_visible(false);
	}
}

/// A site grows out of the ground. The next level of a wall grows around the old one.
void Town::show_progress(Place *place) {
	Building *node = place->node;
	node->set_rise(place->built ? 1 : 0.12 + 0.88 * place->get_progress());
	node->set_lit(place->built);
	if (place->built && place->needs_builders() && (node->get_kind() == "wall" || node->get_kind() == "wall_tower")) {
		if (!place->next) {
			place->next = memnew(Building);
			dress(place->next);
			place->next->set_kind(node->get_kind());
			place->next->set_level(node->get_level() + 1);
			place->next->set_length(node->get_length());
			node->add_child(place->next);
		}
		place->next->set_scale(Vector3(1, 0.02 + 0.98 * place->get_progress(), 1)); // the old one is stretched already
	} else if (place->next) {
		place->next->queue_free();
		place->next = nullptr;
	}
	if (node->is_wall() && !place->built) {
		show_posts();
	}
}

/// Fence gates open for people who are near.
void Town::open_gates() {
	for (const std::unique_ptr<Place> &place : places) {
		if (place->built && place->node->get_kind() == "fence_gate") {
			const Vector3 here = place->node->get_position();
			place->node->set_open(std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return !person->inside && person->node->get_position().distance_to(here) < 5; }));
		}
	}
}

void Town::draw_portraits() {
	if (portraits_to_draw > 0 && --portraits_to_draw == 0) { // now that the pose is there
		for (const std::unique_ptr<Person> &person : people) {
			if (person->portrait) {
				person->painter->set_position(Vector3(0, person->model->get_head_height() + 0.32, -4.2));
				person->portrait->set_update_mode(SubViewport::UPDATE_ONCE);
			}
		}
	}
}

Ref<Texture2D> Town::get_portrait(Person *person) {
	if (!person->portrait) {
		SubViewport *viewport = memnew(SubViewport);
		viewport->set_size(Vector2i(192, 192));
		viewport->set_use_own_world_3d(true);
		viewport->set_msaa_3d(Viewport::MSAA_4X);
		viewport->set_update_mode(SubViewport::UPDATE_DISABLED); // until the pose is there
		add_child(viewport);

		Citizen *copy = memnew(Citizen);
		copy->set_sex(person->node->get_sex());
		copy->set_build(person->node->get_build());
		copy->set_hairstyle(person->node->get_hairstyle());
		copy->set_hair_color(person->node->get_hair_color());
		copy->set_skin_color(person->node->get_skin_color());
		copy->set_clothes_color(person->node->get_clothes_color());
		copy->set_far_distance(1000);
		copy->set_rotation(Vector3(0, -0.6, 0));
		viewport->add_child(copy);

		Ref<Environment> environment;
		environment.instantiate();
		environment->set_background(Environment::BG_COLOR);
		environment->set_bg_color(Color(0.56, 0.49, 0.38));
		environment->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
		environment->set_ambient_light_color(Color(1, 0.97, 0.92));
		environment->set_ambient_light_energy(0.75);
		WorldEnvironment *surroundings = memnew(WorldEnvironment);
		surroundings->set_environment(environment);
		viewport->add_child(surroundings);
		DirectionalLight3D *light = memnew(DirectionalLight3D);
		light->set_rotation_degrees(Vector3(-35, 150, 0));
		light->set_param(Light3D::PARAM_ENERGY, 0.7);
		viewport->add_child(light);
		Camera3D *camera = memnew(Camera3D);
		camera->set_rotation(Vector3(0, Math::PI, 0));
		camera->set_fov(11.5);
		viewport->add_child(camera);
		person->portrait = viewport;
		person->model = copy;
		copy->set_armour(person->node->get_armour());
		person->painter = camera;
		portraits_to_draw = 3;
	}
	return person->portrait->get_texture();
}

/// Lays grass everywhere, with worn earth around the buildings and between them.
void Town::show_ground() {
	MeshInstance3D *floor = Object::cast_to<MeshInstance3D>(world->get_node_or_null(NodePath("Ground")));
	ERR_FAIL_NULL(floor);
	const float reach = get_map_size() * 1.2;
	const int side = Math::ceil(reach / WORN_DETAIL);
	PackedByteArray mask;
	mask.resize(side * side);
	mask.fill(0);
	uint8_t *pixels = mask.ptrw();
	const auto wear = [&](const Rect2 &area, const auto &get_earth) { // only the pixels that it can reach
		const Vector2 low = (area.position / reach + Vector2(0.5, 0.5)) * side, high = (area.get_end() / reach + Vector2(0.5, 0.5)) * side;
		for (int y = MAX((int)low.y, 0); y < MIN((int)high.y + 1, side); y++) {
			for (int x = MAX((int)low.x, 0); x < MIN((int)high.x + 1, side); x++) {
				const float earth = get_earth((Vector2(x + 0.5, y + 0.5) / side - Vector2(0.5, 0.5)) * reach);
				uint8_t &pixel = pixels[y * side + x];
				pixel = MAX(pixel, (uint8_t)(CLAMP(earth, 0.0f, 1.0f) * 255));
			}
		}
	};
	const auto wear_path = [&](const Vector2 &from, const Vector2 &to, float most, float inner, float outer, const Rect2 &within) {
		wear(Rect2(from, Vector2()).expand(to).grow(outer).intersection(within), [&](const Vector2 &point) { return most * (1.0f - Math::smoothstep(inner, outer, get_distance_to_path(point, from, to))); });
	};
	const auto wear_spot = [&](const Vector2 &center, float most, float inner, float outer) {
		wear(Rect2(center, Vector2()).grow(outer), [&](const Vector2 &point) { return most * (1.0f - Math::smoothstep(inner, outer, point.distance_to(center))); });
	};
	for (const Town *town : ground->towns) {
		const Vector2 square = flat(town->get_square());
		wear_path(square, Vector2(square.x, -reach / 2), 1, 1.5, 5, Rect2(-reach / 2, -reach / 2, reach, reach));
		wear_spot(square, 1, 5, 13);
	}
	for (const Place *place : get_all_places()) {
		const Vector2 square = flat(place->town->get_square());
		const String kind = place->node->get_kind();
		if (leaves_grass(kind)) {
			continue;
		}
		const Vector2 center = flat(place->node->get_position());
		const float size = ::get_plot(kind).length() / 2;
		const Vector2 door = center + Vector2(0, -size * 0.8).rotated(-place->node->get_rotation().y);
		if (kind != "field") {
			wear_spot(center, 0.9, size * 0.55, size * 1.15);
		}
		wear_path(square, door, 0.8, 0.5, 4, Rect2(center, Vector2()).grow(80)); // not all the way from a building that is far away
	}
	const Ref<Image> image = Image::create_from_data(side, side, false, Image::FORMAT_L8, mask);
	Ref<ShaderMaterial> material = floor->get_material_override();
	if (material.is_null()) {
		ResourceLoader *loader = ResourceLoader::get_singleton();
		material.instantiate();
		material->set_shader(loader->load("res://shaders/ground.gdshader"));
		for (const char *name : { "grass", "grass_green", "dirt" }) {
			material->set_shader_parameter(name, loader->load(String("res://assets/ground/") + name + ".jpg"));
		}
		material->set_shader_parameter("reach", reach);
		if (is_round()) { // it is dark beyond the edge, as in 0 A.D.
			material->set_shader_parameter("edge", get_map_size() / 2);
			floor->set_scale(Vector3(1, 1, 1) * MAX(get_map_size() / 240, 1.0f));
		}
		floor->set_material_override(material);
	}
	material->set_shader_parameter("mask", ImageTexture::create_from_image(image));
}

/// Draws the small map: the town from straight above, once.
void Town::show_map() {
	if (!map) {
		map = memnew(SubViewport);
		map->set_size(Vector2i(320, 320));
		add_child(map);
		Camera3D *camera = memnew(Camera3D);
		camera->set_orthogonal(get_map_size(), 1, 300);
		camera->set_position(Vector3(0, 200, 0));
		camera->set_rotation(Vector3(-Math::PI / 2, Math::PI, 0)); // the same way up as the game's camera
		camera->set_cull_mask(1 | 4); // also what is unknown yet, but without the border, which is drawn over it
		map->add_child(camera);
	}
	map->set_update_mode(SubViewport::UPDATE_ONCE);
}

Ref<Texture2D> Town::get_map() const {
	return map->get_texture();
}
