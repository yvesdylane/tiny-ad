// What people do from second to second: walk, take, carry, build.
#include "town.h"

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>

#include <algorithm>

using namespace godot;

namespace {

const double SLICE = 0.5; // seconds between two looks at slow things, such as learning
const Vector3 SQUARE = Vector3(0, 0, -14); // in front of the town centre
const Vector3 UP = Vector3(0, 1, 0);

Dictionary get_rules(const char *name) {
	return Town::data()[name];
}

Dictionary get_task(const String &task) {
	return get_rules("tasks")[task];
}

Vector2 get_plot(const Place *place) {
	const Array size = Dictionary(get_rules("buildings")[place->node->get_kind()])["plot"];
	return Vector2(size[0], size[1]);
}

/// A bundle on someone's back, so that everyone can see what they bring.
Node3D *make_load(const String &resource) {
	Ref<Mesh> mesh;
	Ref<StandardMaterial3D> material;
	material.instantiate();
	Vector3 turn;
	if (resource == "wood") {
		Ref<CylinderMesh> log;
		log.instantiate();
		log->set_top_radius(0.2);
		log->set_bottom_radius(0.24);
		log->set_height(2.6);
		log->set_radial_segments(8);
		log->set_rings(1);
		mesh = log;
		turn = Vector3(0, 0, Math::PI / 2);
		material->set_albedo(Color(0.42, 0.28, 0.16));
	} else if (resource == "food") {
		Ref<SphereMesh> sack;
		sack.instantiate();
		sack->set_radius(0.55);
		sack->set_height(1.3);
		sack->set_radial_segments(10);
		sack->set_rings(5);
		mesh = sack;
		material->set_albedo(Color(0.80, 0.68, 0.42));
	} else {
		Ref<BoxMesh> block;
		block.instantiate();
		block->set_size(Vector3(1.0, 0.75, 0.7));
		mesh = block;
		material->set_albedo(resource == "iron" ? Color(0.42, 0.27, 0.22) : Color(0.62, 0.61, 0.58));
	}
	MeshInstance3D *load = memnew(MeshInstance3D);
	load->set_mesh(mesh);
	load->set_material_override(material);
	load->set_position(Vector3(0, 0.1, 0.35));
	load->set_rotation(turn);
	Node3D *holder = memnew(Node3D);
	holder->add_child(load);
	return holder;
}

} // namespace

bool Town::advance(double delta) {
	if (paths_changed) {
		find_paths();
	}
	for (size_t i = notices.size(); i > 0; i--) {
		if ((notices[i - 1].seconds_left -= delta) <= 0) {
			notices.erase(notices.begin() + i - 1);
		}
	}
	for (size_t i = 0; i < people.size(); i++) {
		Person *person = people[i].get();
		if (person->stage == Person::WALKING) {
			move(person, delta);
		} else if ((person->seconds -= person->stage == Person::WORKING ? delta * person->rate : delta) <= 0) {
			finish(person);
		}
	}
	if (recruit && (recruit->seconds_left -= delta) <= 0) {
		Citizen *citizen = memnew(Citizen);
		citizen->randomize_look(random);
		const Place *door = recruit->at;
		const Vector3 front = Vector3(0, 0, -1).rotated(UP, door->node->get_rotation().y);
		citizen->set_position(get_door(door));
		world->add_child(citizen);
		Person *person = add_person(citizen, recruit->kind);
		person->home = get_door(door) + front * 5 + Vector3(random->randf_range(-6, 6), 0, 0);
		walk(person, person->home);
		tell("A new " + person->title.to_lower() + " has come");
		recruit.reset();
		changed = true;
	}
	if ((slice += delta) >= SLICE) {
		pass_time(slice);
		slice = 0;
	}
	if (map_changed) {
		map_changed = false;
		show_map();
	}
	const bool result = changed;
	changed = false;
	return result;
}

void Town::move(Person *person, double delta) {
	const Dictionary rules = get_rules("walking");
	double step = ((double)rules["speed"] + (double)rules["per_speed_point"] * person->stats[2]) * delta;
	Vector3 place = person->node->get_position();
	while (person->corner < person->way.size()) {
		const Vector3 way = person->way[person->corner] - place;
		const float length = way.length();
		if (length > step) {
			place += way / length * step;
			const float wanted = Math::atan2(-way.x, -way.z), now = person->node->get_rotation().y;
			person->node->set_rotation(Vector3(0, Math::lerp_angle(now, wanted, (float)MIN(delta * 10, 1.0)), 0));
			person->node->set_position(place);
			return;
		}
		step -= length;
		place = person->way[person->corner++];
	}
	person->node->set_position(place);
	arrive(person);
}

void Town::walk(Person *person, const Vector3 &goal) {
	person->way = paths.find(person->node->get_position(), goal);
	person->corner = 0;
	if (person->way.empty() || person->way.back().distance_to(paths.get_open_place(goal)) > 4) {
		wait(person, "Someone can't get through. Is there a gate?");
		return;
	}
	if (person->stage != Person::WALKING || person->node->get_animation() != "walk") {
		person->node->set_animation("walk");
	}
	person->stage = Person::WALKING;
}

void Town::wait(Person *person, const String &trouble) {
	person->stage = Person::WAITING;
	person->seconds = 4;
	person->trouble = trouble;
	person->node->set_animation("idle");
	tell(trouble, trouble);
}

void Town::rest(Person *person, double seconds) {
	person->stage = Person::RESTING;
	person->seconds = seconds;
	person->node->set_animation("idle");
}

/// Chooses what to do next. Whatever someone did before is over.
void Town::decide(Person *person) {
	person->source = nullptr;
	person->place = nullptr;
	person->delivering = false;
	person->trouble = "";
	if (person->school_days > 0) {
		person->place = find_workplace(person, "study");
		if (person->place) {
			walk(person, get_door(person->place) + Vector3(random->randf_range(-3, 3), 0, random->randf_range(-1, 1)));
			return;
		}
		person->school_days = 0;
	}
	if (person->refusing) {
		walk(person, SQUARE + Vector3(3, 0, 0).rotated(UP, random->randf_range(0, Math::TAU)));
	} else if (person->load_amount > 0) {
		Place *store = find_store(person->node->get_position(), person->load);
		if ((int)stock[person->load] >= get_space(person->load) || !store) {
			wait(person, "The stores are full of " + person->load);
			return;
		}
		person->delivering = true;
		walk(person, get_door(store));
	} else if (person->task == "idle") {
		const Array seconds = get_rules("walking")["rest"];
		rest(person, random->randf_range(seconds[0], seconds[1]));
	} else {
		decide_work(person);
	}
}

void Town::decide_work(Person *person) {
	const Vector3 here = person->node->get_position();
	const String task = person->task;
	const Dictionary collecting = find_collecting(task);
	if (!collecting.is_empty()) {
		const String resource = collecting["resource"];
		if ((int)stock[resource] >= get_space(resource)) {
			wait(person, "The stores are full of " + resource);
			return;
		}
	}
	if (collecting.has("from")) { // something in nature
		person->source = find_source(person, collecting["from"], true);
		if (!person->source && collecting.has("or_near")) {
			person->source = find_source(person, collecting["or_near"], false);
		}
		if (!person->source) {
			wait(person, collecting["trouble"]);
			return;
		}
		const Vector3 place = person->source->node->get_position();
		const AABB box = person->source->node->get_bounds();
		const bool thick = person->source->kind.ends_with("deposit") || person->source->kind == "berry_bush";
		const float distance = thick ? MAX(box.size.x, box.size.z) / 2 + 1.2 : 2.6;
		Vector3 side = here - place;
		side = side.length() < 0.1 ? Vector3(1, 0, 0) : side.normalized();
		person->facing = place;
		walk(person, place + side.rotated(UP, random->randf_range(-0.8, 0.8)) * distance);
		return;
	}
	if (task == "patrol") {
		std::vector<Place *> stops;
		for (const std::unique_ptr<Place> &place : places) {
			if (place->node->get_kind() != "wall") {
				stops.push_back(place.get());
			}
		}
		if (stops.empty()) {
			wait(person, "There is nothing to guard");
			return;
		}
		const Place *stop = stops[random->randi() % stops.size()];
		const Vector2 half = get_plot(stop) / 2 + Vector2(3, 3);
		const Vector3 corner = Vector3(random->randi() % 2 ? half.x : -half.x, 0, random->randi() % 2 ? half.y : -half.y);
		person->facing = stop->node->get_position() + corner * 3; // looks away from the town
		walk(person, stop->node->get_position() + corner.rotated(UP, stop->node->get_rotation().y));
		return;
	}
	Place *place = find_workplace(person, task);
	if (!place) {
		if (task == "build") {
			wait(person, "The builders have nothing to build");
		} else if (task == "farm") {
			wait(person, collecting["trouble"]);
		} else if (task == "study") {
			wait(person, has_building("school") ? "The school is full" : "There is no school");
		} else {
			wait(person, get_task(task).get("locked", "There is no work"));
		}
		return;
	}
	if (task == "forge") {
		const Dictionary cost = get_rules("tools")["cost"];
		const String missing = find_missing(cost);
		if (tools >= count_people()) {
			wait(person, "Everyone has a tool");
			return;
		}
		if (!missing.is_empty()) {
			wait(person, "The blacksmith " + missing.to_lower());
			return;
		}
	}
	person->place = place;
	const Vector3 center = place->node->get_position();
	const float turn = place->node->get_rotation().y;
	const Vector2 half = get_plot(place) / 2;
	person->facing = center;
	if (task == "farm") {
		const Vector3 spot = Vector3(random->randf_range(-half.x, half.x), 0, random->randf_range(-half.y, half.y)) * 0.75;
		person->facing = center + spot.rotated(UP, turn) + Vector3(random->randf_range(-1, 1), 0, random->randf_range(-1, 1));
		walk(person, center + spot.rotated(UP, turn));
	} else if (task == "build") { // somewhere along the walls
		const float along = random->randf_range(-1, 1);
		const Vector3 sides[] = { Vector3(half.x, 0, half.y * along), Vector3(-half.x, 0, half.y * along), Vector3(half.x * along, 0, half.y), Vector3(half.x * along, 0, -half.y) };
		Vector3 spot = sides[random->randi() % 4];
		for (const Vector3 &side : sides) { // of two sides, the nearer
			if (random->randf() < 0.5 && (center + side.rotated(UP, turn)).distance_to(here) < (center + spot.rotated(UP, turn)).distance_to(here)) {
				spot = side;
			}
		}
		walk(person, center + spot.rotated(UP, turn));
	} else {
		walk(person, get_door(place) + Vector3(random->randf_range(-3, 3), 0, random->randf_range(-1, 1)));
	}
}

/// The rules of a task that brings something in. Miners look at what there is less of.
Dictionary Town::find_collecting(const String &task) const {
	const Dictionary all = get_rules("collecting");
	if (task != "mine") {
		return all.get(task, Dictionary());
	}
	const Dictionary stone = all["mine"], iron = all["mine_iron"];
	const bool wants_iron = (int)stock["iron"] < (double)data()["iron_share"] * (int)stock["stone"];
	const Dictionary first = wants_iron ? iron : stone, second = wants_iron ? stone : iron;
	const auto can = [&](const Dictionary &rules) {
		const Array kinds = rules["from"];
		return (int)stock[rules["resource"]] < get_space(rules["resource"]) &&
				std::any_of(sources.begin(), sources.end(), [&](const std::unique_ptr<Source> &source) { return source->amount > 0 && kinds.has(source->kind); });
	};
	return can(first) || !can(second) ? first : second;
}

/// The best place to take from: near, and near to where it must be brought.
Source *Town::find_source(const Person *person, const Array &kinds, bool with_amount) const {
	const Vector3 here = person->node->get_position();
	const float reach = get_map_size() * 0.62;
	Source *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Source> &source : sources) {
		if (source->days_to_grow > 0 || (with_amount && source->amount <= 0) || !kinds.has(source->kind)) {
			continue;
		}
		const Vector3 place = source->node->get_position();
		if (MAX(Math::abs(place.x), Math::abs(place.z)) > reach) {
			continue;
		}
		const float away = (place.distance_to(here) + 1.5 * place.length()) * random->randf_range(1, 1.12);
		if (away >= least) {
			continue;
		}
		const int others = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other.get() != person && other->source == source.get(); });
		if (others < (source->kind.ends_with("deposit") ? 8 : 2)) {
			least = away;
			best = source.get();
		}
	}
	return best;
}

Place *Town::find_store(const Vector3 &from, const String &resource) const {
	const Dictionary stores = data()["stores"];
	Place *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Place> &place : places) {
		const Dictionary store = stores.get(place->node->get_kind(), Dictionary());
		const float away = place->node->get_position().distance_to(from);
		if (place->built && (store.has("all") || store.has(resource)) && away < least) {
			least = away;
			best = place.get();
		}
	}
	return best;
}

Place *Town::find_workplace(const Person *person, const String &task) const {
	static const struct {
		const char *task, *kind;
	} KINDS[] = { { "farm", "field" }, { "study", "school" }, { "forge", "blacksmith" }, { "pray", "temple" } };
	String kind;
	for (const auto &entry : KINDS) {
		if (task == entry.task) {
			kind = entry.kind;
		}
	}
	const Dictionary school = get_rules("buildings")["school"];
	Place *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Place> &place : places) {
		if (task == "build" ? !place->needs_builders() : !place->built || place->node->get_kind() != kind) {
			continue;
		}
		const int others = std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &other) { return other.get() != person && other->place == place.get(); });
		const int most = task == "build" ? (int)get_rules("building_work")["most_builders"]
				: task == "farm" ? get_by_level(place.get(), data()["field_workers"])
				: task == "study" ? get_by_level(place.get(), school["places"])
								  : 8;
		const float away = place->node->get_position().distance_to(person->node->get_position());
		if (others < most && away < least) {
			least = away;
			best = place.get();
		}
	}
	return best;
}

Vector3 Town::get_door(const Place *place) const {
	return place->node->get_position() + Vector3(0, 0, -get_plot(place).y / 2 - 1.5).rotated(UP, place->node->get_rotation().y);
}

void Town::arrive(Person *person) {
	if (person->gathering) {
		person->gathering = false;
		const Array seconds = get_rules("walking")["rest"];
		rest(person, seconds[1]);
		return;
	}
	if (person->delivering) {
		const int brought = CLAMP(get_space(person->load) - (int)stock[person->load], 0, person->load_amount);
		stock[person->load] = (int)stock[person->load] + brought;
		hold(person, person->load, person->load_amount - brought);
		decide(person);
		return;
	}
	if (person->refusing) { // they quarrel until the day ends
		person->stage = Person::RESTING;
		person->seconds = 12;
		person->facing = SQUARE;
		person->node->set_animation(random->randi() % 2 ? "work" : "idle");
	} else if (person->school_days > 0) {
		person->stage = Person::WORKING;
		person->seconds = 1e9; // learn() says when it is over
		person->node->set_animation("idle");
	} else if (person->task == "idle") {
		const Array seconds = get_rules("walking")["rest"];
		rest(person, random->randf_range(seconds[0], seconds[1]));
		return;
	} else {
		const String task = person->task;
		const Dictionary collecting = find_collecting(task);
		if (task == "build" && (!person->place || !person->place->needs_builders())) {
			decide(person);
			return;
		}
		if (task == "forge") {
			const Dictionary rules = get_rules("tools");
			if (!find_missing(rules["cost"]).is_empty()) {
				decide(person);
				return;
			}
			pay(rules["cost"]);
			person->seconds = rules["seconds"];
		} else if (!collecting.is_empty()) {
			const Dictionary rules = get_rules("carrying");
			person->seconds = (double)collecting["seconds"] * ((double)rules["amount"] + (double)rules["per_strength_point"] * person->stats[1]);
		} else if (task == "patrol") {
			person->seconds = random->randf_range(2, 5);
		} else {
			person->seconds = 1e9; // goes on until something changes
		}
		person->stage = Person::WORKING;
		person->rate = get_rate(person, task);
		person->node->set_animation(get_task(task).get("animation", "idle"));
	}
	const Vector3 look = person->facing - person->node->get_position();
	if (look.length_squared() > 0.1) {
		person->node->set_rotation(Vector3(0, Math::atan2(-look.x, -look.z), 0));
	}
}

/// The time of this stage is over.
void Town::finish(Person *person) {
	if (person->stage != Person::WORKING) {
		if (person->stage == Person::RESTING && person->is_idle() && !person->refusing && person->load_amount == 0) {
			const float reach = get_rules("walking")["wander"];
			walk(person, person->home + Vector3(random->randf_range(-reach, reach), 0, random->randf_range(-reach, reach)));
		} else {
			decide(person);
		}
		return;
	}
	if (person->task == "forge") {
		tools++;
		changed = true;
	} else if (person->source || person->task == "farm") {
		const Dictionary rules = get_rules("carrying");
		int amount = Math::round((double)rules["amount"] + (double)rules["per_strength_point"] * person->stats[1]);
		String resource = "food";
		if (Source *source = person->source) {
			resource = source->kind == "stone_deposit" ? "stone" : source->kind == "iron_deposit" ? "iron" : person->task == "wood" ? "wood" : "food";
			const bool hunted = resource == "food" && source->kind != "berry_bush"; // a wood never runs out of game
			if (!hunted) {
				amount = MIN(amount, (int)source->amount);
				source->amount -= amount;
				if (source->amount < 1) {
					use_up(source);
				}
			}
		}
		hold(person, resource, amount);
	}
	decide(person);
}

void Town::hold(Person *person, const String &resource, int amount) {
	const bool before = person->load_amount > 0, now = amount > 0;
	person->load = resource;
	person->load_amount = amount;
	if (before != now) {
		person->node->equip("back", now ? make_load(resource) : nullptr);
	}
}

/// Work without an end of its own. Called every slice of time.
void Town::work_steadily(Person *person, double seconds) {
	person->rate = get_rate(person, person->task);
	if (person->school_days > 0) {
		return;
	}
	Place *place = person->place;
	if (person->task == "build" && place && place->needs_builders()) {
		place->work_left -= seconds * person->rate;
		if (place->work_left <= 0) {
			finish_building(place);
		} else {
			show_progress(place);
		}
	} else if (person->task == "pray" && place) {
		const double days = seconds / (double)data()["day_seconds"];
		religion = MIN(religion + (double)get_rules("religion")["per_priest_day"] * days * person->rate, 100.0);
	}
}

/// How fast someone works at a task. 1 is a healthy citizen without experience.
double Town::get_rate(const Person *person, const String &task) const {
	const Dictionary rules = get_rules("working"), work = get_task(task);
	double rate = 1;
	const String skill = work.get("skill", "");
	rate += (double)rules["per_skill_level"] * get_skill_level(person, skill);
	if (String(Dictionary(data()["class_skill"]).get(person->title, "")) == skill) {
		rate += (double)rules["own_class"];
	}
	const String field = work.get("field", "");
	if (!field.is_empty()) {
		rate *= 1 + (double)rules["per_field_level"] * (get_field_level(field) - 1);
	}
	if (person->place && task != "build") { // a better building helps
		rate *= (double)Array(data()["level_speed"])[CLAMP(person->place->node->get_level(), 1, 3) - 1];
	}
	const Dictionary tool = get_rules("tools");
	const double covered = MIN(tools / MAX(count_people(), 1), 1.0);
	rate *= 1 + covered * ((double)tool["boost"] + (double)tool["per_field_level"] * (get_field_level("smithing") - 1));

	const Dictionary food = get_rules("ration");
	const double too_long = food["too_long_days"];
	if (hungry_days > 0) {
		rate *= (double)rules["no_food"];
	} else if (low_days > too_long) {
		rate *= (double)rules["low_ration"];
	} else if (generous_days > too_long) {
		rate *= (double)rules["lazy"];
	}
	if (extra_meal_given) {
		rate *= (double)rules["extra_meal"];
	}
	const Dictionary mood = get_rules("morale");
	const int start = mood["start"], revolt = mood["revolt_under"];
	if (morale < start) {
		rate *= Math::lerp((double)rules["unhappy"], 1.0, CLAMP((morale - revolt) / (double)(start - revolt), 0.0, 1.0));
	} else {
		rate *= Math::lerp(1.0, (double)rules["very_happy"], (morale - start) / (double)(100 - start));
	}
	return rate;
}

void Town::finish_building(Place *place) {
	const String name = String(Dictionary(get_rules("buildings")[place->node->get_kind()])["name"]);
	place->work = place->work_left = 0;
	if (place->built) {
		place->node->set_level(place->node->get_level() + 1);
		tell(name + String(" is now level ") + itos(place->node->get_level()));
	} else {
		place->built = true;
		tell(name + String(" is ready"));
	}
	show_progress(place);
	for (const std::unique_ptr<Person> &person : people) {
		if (person->place == place && person->task == "build") {
			decide(person.get());
		} else if (person->stage == Person::WAITING) {
			person->seconds = 0; // perhaps this helps
		}
	}
	paths_changed = changed = map_changed = true;
}

/// A felled tree leaves a stump and grows again, a bush carries berries again, a deposit is gone.
void Town::use_up(Source *source) {
	const Dictionary rules = get_rules("nature")[source->kind];
	source->amount = 0;
	source->days_to_grow = rules.get("days", 0);
	show_source(source);
	map_changed = true;
	if (source->days_to_grow <= 0) {
		paths_changed = true;
	}
}

void Town::show_source(Source *source) {
	const double days = Dictionary(get_rules("nature")[source->kind]).get("days", 0);
	NatureObject *node = source->node;
	if (source->amount > 0) {
		if (node->get_kind() != source->kind) {
			node->set_kind(source->kind);
			node->set_variant(source->variant);
		}
		node->set_scale(Vector3(1, 1, 1));
	} else if (days <= 0) {
		node->set_visible(false);
	} else if (source->kind == "berry_bush") {
		node->set_scale(Vector3(0.6, 0.6, 0.6));
	} else {
		const String kind = source->days_to_grow > days / 2 ? "tree_stump" : "young_tree";
		if (node->get_kind() != kind) {
			node->set_kind(kind);
			node->set_variant(1);
		}
	}
}
