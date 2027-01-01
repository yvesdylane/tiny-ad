// The town as a file, and back. Trees and rocks are found again by their names in the scene.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

/// Where something is in a list, or -1.
template <typename T>
int find_number(const std::vector<std::unique_ptr<T>> &list, const T *wanted) {
	const auto here = std::find_if(list.begin(), list.end(), [&](const std::unique_ptr<T> &one) { return one.get() == wanted; });
	return here == list.end() ? -1 : here - list.begin();
}

template <typename T>
T *get_numbered(const std::vector<std::unique_ptr<T>> &list, int number) {
	return number >= 0 && number < (int)list.size() ? list[number].get() : nullptr;
}

String get_source_name(const Source *source) {
	return source ? String(source->node->get_name()) : String();
}

} // namespace

Dictionary Town::save() const {
	Dictionary saved;
	saved["day"] = day;
	saved["day_time"] = day_time;
	saved["people_count"] = count_people();
	saved["general_level"] = general_level;
	saved["morale"] = morale;
	saved["stock"] = stock.duplicate();
	saved["fields"] = fields.duplicate(true);
	saved["studied"] = studied.duplicate();
	saved["made"] = made.duplicate();
	saved["ration"] = ration;
	saved["extra_meal_given"] = extra_meal_given;
	saved["automatic_rations"] = Array::make(automatic_rations[0], automatic_rations[1], automatic_rations[2]);
	saved["start"] = start_name;
	saved["land"] = land.duplicate();
	saved["big_stats"] = true;
	saved["items"] = items.duplicate(true);
	saved["orders"] = save_orders();
	saved["religion"] = religion;
	saved["price_shifts"] = price_shifts.duplicate();
	saved["food_part"] = food_part;
	saved["losses"] = losses;
	saved["fame"] = fame;
	saved["defended"] = defended;
	Array mourned;
	for (const Grief &grief : griefs) {
		mourned.push_back(Array::make(grief.days, grief.points));
	}
	saved["griefs"] = mourned;
	saved["eaten"] = eaten;
	saved["good_food_days"] = good_food_days;
	saved["low_days"] = low_days;
	saved["generous_days"] = generous_days;
	saved["hungry_days"] = hungry_days;

	saved["stays_from_school"] = stays_from_school.duplicate();
	saved["called_back"] = called_back.duplicate();

	Array list;
	for (const std::unique_ptr<Unit> &unit : units) {
		list.push_back(Array::make(unit->line, unit->number, unit->path, unit->key));
	}
	saved["units"] = list;
	list = Array();
	for (const std::unique_ptr<Squad> &squad : squads) {
		list.push_back(Array::make(squad->number, squad->formation, squad->behaviour, squad->plan, squad->on_call, squad->called && squad->stood ? squad->earlier_post : squad->post, squad->goal_turn, squad->width));
	}
	saved["squads"] = list;
	list = Array();
	for (const std::unique_ptr<Person> &person : people) {
		Dictionary entry;
		entry["position"] = person->node->get_position();
		entry["home"] = person->home;
		entry["turn"] = person->node->get_rotation().y;
		entry["sex"] = person->node->get_sex();
		entry["build"] = person->node->get_build();
		entry["hairstyle"] = person->node->get_hairstyle();
		entry["hair_color"] = person->node->get_hair_color();
		entry["skin_color"] = person->node->get_skin_color();
		entry["clothes_color"] = person->node->get_clothes_color();
		entry["name"] = person->title;
		entry["task"] = person->task;
		entry["stats"] = Array::make(person->stats[0], person->stats[1], person->stats[2], person->stats[3]);
		entry["class_stats"] = Array::make(person->class_stats[0], person->class_stats[1], person->class_stats[2], person->class_stats[3]);
		entry["health"] = person->health;
		entry["level"] = person->level;
		entry["experience"] = person->experience;
		entry["extra_points"] = person->extra_points;
		entry["past"] = person->past.duplicate();
		entry["learnt"] = person->learnt.duplicate();
		entry["skills"] = person->skills.duplicate(true);
		entry["traits"] = person->traits;
		entry["school_days"] = person->school_days;
		entry["sent"] = person->sent;
		entry["unit"] = find_number(units, person->unit);
		entry["trains"] = person->trains;
		entry["squad"] = find_number(squads, person->squad);
		entry["role"] = person->role;
		entry["formed"] = person->formed && (!person->squad->called || person->squad->stood);
		entry["refusing"] = person->refusing;
		entry["held"] = person->held.save();
		entry["book"] = person->book;
		entry["reads"] = person->reads;
		entry["worn"] = person->worn.save();
		entry["armour"] = person->armour.save();
		entry["keeps_item"] = person->keeps_item;
		entry["keeps_armour"] = person->keeps_armour;
		entry["load"] = person->load;
		entry["load_amount"] = person->load_amount;
		entry["chosen"] = Array::make(get_source_name(person->chosen_source), find_number(places, person->chosen_place));
		entry["earlier"] = Array::make(person->earlier_task, get_source_name(person->earlier_source), find_number(places, person->earlier_place));
		Array steps;
		for (const Person::Step &step : person->steps) {
			steps.push_back(Array::make(step.goal, get_source_name(step.source), find_number(places, step.place), step.patrol));
		}
		entry["steps"] = steps;
		entry["guarded"] = find_number(people, person->guarded);
		PackedVector3Array stops;
		for (const Vector3 &stop : person->patrol_stops) {
			stops.push_back(stop);
		}
		entry["patrol_stops"] = stops;
		entry["patrol_next"] = (int)person->patrol_next;
		entry["on_walls"] = person->on_walls;
		entry["border"] = Array::make(person->border_part.from, person->border_part.span, person->border_next, person->border_part.town);
		list.push_back(entry);
	}
	saved["people"] = list;

	list = Array();
	for (size_t i = 0; i < places.size(); i++) {
		const Place *place = places[i].get();
		Dictionary entry;
		entry["kind"] = place->node->get_kind();
		entry["level"] = place->node->get_level();
		entry["position"] = place->node->get_position();
		entry["turn"] = place->node->get_rotation().y;
		entry["length"] = place->node->get_length();
		entry["built"] = place->built;
		entry["on_wall"] = place->on_wall;
		entry["work"] = place->work;
		entry["work_left"] = place->work_left;
		entry["paid"] = place->paid;
		entry["spending"] = place->spending;
		entry["moving"] = place->moving;
		entry["harm"] = place->harm;
		entry["order"] = (int)place->order;
		if (place->node->get_kind() == "animal_pen") {
			entry["herd"] = save_herd(place);
			entry["meat"] = place->meat;
			entry["keeps_grown"] = place->keeps_grown;
		}
		if (place->has_rally) {
			entry["rally"] = Array::make(place->rally, get_source_name(place->rally_source), find_number(places, place->rally_place));
		}
		list.push_back(entry);
	}
	saved["places"] = list;
	list = Array();
	for (const std::unique_ptr<Recruit> &recruit : recruits) {
		list.push_back(Array::make(recruit->kind, recruit->seconds_left, find_number(places, recruit->at), recruit->count, recruit->seconds));
	}
	saved["recruits"] = list;

	Dictionary nature;
	for (const std::unique_ptr<Source> &source : sources) {
		nature[String(source->node->get_name())] = Array::make(source->amount, source->days_to_grow, source->full);
	}
	saved["nature"] = nature;
	list = Array();
	for (const std::unique_ptr<Source> &source : sources) {
		if (source->added && !source->is_gone()) {
			list.push_back(Array::make(source->node->get_name(), source->kind, source->variant, source->node->get_position(), source->node->get_rotation().y, source->book));
		}
	}
	saved["added"] = list;
	list = Array();
	const TypedArray<Node> nodes = world->get_children();
	for (int i = 0; i < nodes.size(); i++) {
		const NatureObject *ruin = Object::cast_to<NatureObject>(nodes[i]);
		if (ruin && ruin->get_kind() == "ruin") {
			list.push_back(Array::make(ruin->get_variant(), ruin->get_position(), ruin->get_rotation().y));
		}
	}
	saved["ruins"] = list;
	saved["books"] = books.duplicate();
	saved["known"] = known.duplicate();
	saved["secrets"] = placed_secrets.duplicate();
	saved["animals"] = save_creatures();
	saved["explored"] = exploration.save();
	return saved;
}

/// Each herd: its kind, its home and its animals.
Array Town::save_creatures() const {
	Array list;
	for (const std::unique_ptr<CreatureGroup> &group : groups) {
		if (group->base) {
			continue;
		}
		Array members;
		for (const std::unique_ptr<Creature> &creature : creatures) {
			if (creature->group == group.get() || creature->group->base == group.get()) { // who is on a raid is at home again
				const CreatureModel *node = creature->node;
				PackedFloat64Array waits; // some take many minutes
				for (const double wait : creature->waits) {
					waits.push_back(wait);
				}
				members.push_back(Array::make(node->get_coat(), node->has_antlers(), node->get_position(), node->get_rotation().y, creature->health, creature->loot, creature->loot_amount, waits, creature->chief));
			}
		}
		Array built; // the health of each building
		for (const std::unique_ptr<Dwelling> &dwelling : dwellings) {
			if (dwelling->group == group.get()) {
				built.push_back(dwelling->health);
			}
		}
		const Array town = Array::make(group->stage, group->turn, group->grows, group->anger, group->loyalty, group->leaves, group->noticed, built, group->found, group->seen);
		list.push_back(Array::make(group->kind, group->home, members, group->hoard, group->next_raid, group->cut, group->revenge, town));
	}
	return list;
}

/// Their meat is saved with the rest of nature.
void Town::restore_creatures(const Dictionary &saved) {
	const Dictionary kinds = Rules::get("creatures");
	const Array list = saved.get("animals", Array());
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i], members = entry[2];
		if (!kinds.has(entry[0])) {
			continue;
		}
		groups.push_back(std::make_unique<CreatureGroup>());
		CreatureGroup *group = groups.back().get();
		group->kind = entry[0];
		group->home = entry[1];
		if (entry.size() > 3) {
			group->hoard = entry[3];
			group->next_raid = entry[4];
			group->found = group->next_raid > 0;
		}
		if (entry.size() > 6) {
			group->cut = entry[5];
			group->revenge = entry[6];
		}
		if (entry.size() > 7) {
			const Array town = entry[7], built = town[7];
			group->stage = town[0];
			group->turn = town[1];
			group->grows = town[2];
			group->anger = town[3];
			group->loyalty = town[4];
			group->leaves = town[5];
			group->noticed = town[6];
			group->found = town.size() > 8 ? (bool)town[8] : group->next_raid > 0; // in older stories they always knew
			if (town.size() > 9) {
				group->seen = town[9];
			}
			if (group->stage > 0) {
				build_monster_town(group);
				const size_t first = dwellings.size() - MIN((int)dwellings.size(), (int)built.size());
				for (int k = 0; k < built.size() && first + k < dwellings.size(); k++) {
					dwellings[first + k]->health = built[k];
					dwellings[first + k]->node->set_visible(dwellings[first + k]->health > 0);
				}
			}
		}
		for (int k = 0; k < members.size(); k++) {
			const Array member = members[k];
			Creature *creature = add_creature(group, member[0], member[1]);
			creature->node->set_position(member[2]);
			creature->node->set_rotation(Vector3(0, member[3], 0));
			creature->health = member[4];
			if (member.size() > 5) {
				creature->loot = member[5];
				creature->loot_amount = member[6];
				show_loot(creature);
			}
			if (member.size() > 7) {
				const PackedFloat64Array waits = member[7];
				for (size_t number = 0; number < creature->waits.size() && (int)number < waits.size(); number++) {
					creature->waits[number] = waits[number];
				}
			}
			if (member.size() > 8 && (bool)member[8]) {
				creature->chief = true;
				creature->node->set_scale(Vector3(1, 1, 1) * 1.3);
			}
			if (creature->health <= 0) {
				creature->stage = Creature::DEAD;
				creature->node->set_animation("death");
				creature->node->skip_animation();
			}
		}
		show_lair(group);
	}
}

void Town::restore(const Dictionary &saved) {
	day = saved.get("day", day);
	day_time = saved.get("day_time", 0);
	stock.merge(saved.get("stock", Dictionary()), true);
	fields.merge(Dictionary(saved.get("fields", Dictionary())).duplicate(true), true);
	const Array names = fields.keys();
	for (int i = 0; i < names.size(); i++) { // before there was a highest level
		Array state = fields[names[i]];
		state[0] = MIN((int)state[0], (int)Array(Rules::data()["level_points"]).size() + 1);
	}
	studied = Dictionary(saved.get("studied", Dictionary())).duplicate();
	made = Dictionary(saved.get("made", Dictionary())).duplicate();
	update_technology();
	ration = saved.get("ration", 100);
	extra_meal_given = saved.get("extra_meal_given", false);
	const Array automatic = saved.get("automatic_rations", Array());
	for (int i = 0; i < automatic.size() && i < 3; i++) {
		automatic_rations[i] = automatic[i];
	}
	religion = saved.get("religion", 0);
	price_shifts = Dictionary(saved.get("price_shifts", Dictionary())).duplicate();
	food_part = saved.get("food_part", 0);
	losses = saved.get("losses", 0);
	fame = saved.get("fame", 0);
	defended = saved.get("defended", 0);
	const Array mourned = saved.get("griefs", Array());
	for (int i = 0; i < mourned.size(); i++) {
		griefs.push_back({ Array(mourned[i])[0], Array(mourned[i])[1] });
	}
	eaten = saved.get("eaten", 0);
	good_food_days = saved.get("good_food_days", 0);
	low_days = saved.get("low_days", 0);
	generous_days = saved.get("generous_days", 0);
	hungry_days = saved.get("hungry_days", 0);

	const Dictionary kinds = Rules::data()["buildings"], tasks = Rules::get("tasks");
	Array list = saved.get("added", Array());
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i];
		add_nature(entry[1], entry[2], entry[3], entry[4], entry[0])->book = entry.size() > 5 ? (String)entry[5] : String();
	}
	list = saved.get("ruins", Array());
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i];
		add_ruin(entry[0], entry[1], entry[2]);
	}
	books = Array(saved.get("books", Array())).duplicate();
	known = Dictionary(saved.get("known", Dictionary())).duplicate();
	placed_secrets = Array(saved.get("secrets", saved.has("ruins") ? Array::make("herbs", "books") : Array())).duplicate();
	list = saved.get("places", Array());
	for (int i = 0; i < list.size(); i++) {
		const Dictionary entry = list[i];
		if (!kinds.has(entry["kind"])) {
			continue; // from an older version of the game
		}
		Building *building = make_building(entry["kind"]);
		building->set_level(entry["level"]);
		building->set_length(entry.get("length", Building::WALL_LENGTH));
		building->set_position(entry["position"]);
		building->set_rotation(Vector3(0, entry["turn"], 0));
		world->add_child(building);
		Place *place = add_place(building);
		place->built = entry["built"];
		place->on_wall = entry.get("on_wall", false);
		place->work = entry["work"];
		place->work_left = entry["work_left"];
		place->paid = entry.get("paid", Dictionary());
		place->moving = entry.get("moving", false);
		place->harm = entry.get("harm", 0);
		place->order = GateOrder((int)entry.get("order", 0));
		place->shut = place->order == GateOrder::CLOSED;
		place->spending = entry.has("spending") ? (Dictionary)entry["spending"] : !place->built ? get_build_cost(building->get_kind(), building->get_length(), place->on_wall) : place->work_left > 0 ? get_upgrade_cost(place) : Dictionary();
		restore_herd(place, entry.get("herd", Array()));
		place->meat = entry.get("meat", 0);
		place->keeps_grown = entry.get("keeps_grown", false);
		show_progress(place);
		show_damage(place);
	}

	const auto find_source = [this](const String &name) -> Source * {
		const auto here = std::find_if(sources.begin(), sources.end(), [&](const std::unique_ptr<Source> &source) { return String(source->node->get_name()) == name; });
		return here == sources.end() ? nullptr : here->get();
	};
	stays_from_school = Dictionary(saved.get("stays_from_school", Dictionary())).duplicate();
	called_back = Dictionary(saved.get("called_back", Dictionary())).duplicate();
	list = saved.get("units", Array());
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i];
		units.push_back(std::make_unique<Unit>());
		*units.back() = { entry[0], entry[1], entry[2], entry[3] };
	}
	list = saved.get("squads", Array());
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i];
		squads.push_back(std::make_unique<Squad>());
		Squad *squad = squads.back().get();
		squad->number = entry[0];
		squad->formation = CLAMP((int)entry[1], 0, (int)Squad::MARCH);
		squad->behaviour = CLAMP((int)entry[2], 0, (int)Squad::PASSIVE);
		squad->plan = CLAMP((int)entry[3], 0, (int)Squad::GO_ROUND);
		squad->on_call = entry[4];
		squad->place = squad->post = entry[5];
		squad->turn = squad->goal_turn = entry[6];
		squad->width = entry[7];
	}
	list = saved.get("people", Array());
	for (int i = 0; i < list.size(); i++) {
		const Dictionary entry = list[i];
		Citizen *citizen = memnew(Citizen);
		citizen->set_sex(entry["sex"]);
		citizen->set_build(entry["build"]);
		citizen->set_hairstyle(entry["hairstyle"]);
		citizen->set_hair_color(entry["hair_color"]);
		citizen->set_skin_color(entry["skin_color"]);
		citizen->set_clothes_color(entry["clothes_color"]);
		citizen->set_position(entry["position"]);
		citizen->set_rotation(Vector3(0, entry["turn"], 0));
		world->add_child(citizen);
		Person *person = add_person(citizen, entry);
		if (!tasks.has(person->task)) {
			person->task = "idle";
		}
		person->home = entry["home"];
		person->school_days = entry["school_days"];
		person->sent = entry.get("sent", false);
		person->unit = get_numbered(units, entry.get("unit", -1));
		person->trains = entry.get("trains", false);
		person->squad = get_numbered(squads, entry.get("squad", -1));
		person->role = CLAMP((int)entry.get("role", -1), -1, (int)Squad::FLANK);
		person->formed = person->squad && (bool)entry.get("formed", false);
		person->spot = person->get_position();
		person->refusing = entry["refusing"];
		if (entry.has("level")) {
			person->level = entry["level"];
			person->experience = entry["experience"];
			person->extra_points = entry["extra_points"];
			person->past = Dictionary(entry["past"]).duplicate();
			person->learnt = Dictionary(entry["learnt"]).duplicate();
			const Array class_stats = entry["class_stats"];
			for (int k = 0; k < 4; k++) {
				person->class_stats[k] = class_stats[k];
			}
		} else { // from before the class system
			person->guess_level();
		}
		if (!saved.has("big_stats")) { // from before people had 150 points and more
			person->enlarge_old_stats();
		}
		person->health = MIN((double)entry.get("health", 1e9), person->get_stat(Fighter::HEALTH));
		person->held = Item::load(entry.get("held", Array()));
		person->book = entry.get("book", "");
		person->reads = entry.get("reads", "");
		person->worn = Item::load(entry.get("worn", Array()));
		person->armour = Item::load(entry.get("armour", Array()));
		person->keeps_item = entry.get("keeps_item", false);
		person->keeps_armour = entry.get("keeps_armour", false);
		hold(person, entry["load"], entry["load_amount"]);
		const Array chosen = entry.get("chosen", Array::make("", -1)), earlier = entry.get("earlier", Array::make("", "", -1));
		person->chosen_source = find_source(chosen[0]);
		person->chosen_place = get_numbered(places, chosen[1]);
		if (person->task == "hunt" && person->chosen_source && person->chosen_source->is_bush()) { // from when fruit was for hunters
			person->task = "farm";
		}
		person->earlier_task = tasks.has(earlier[0]) ? (String)earlier[0] : String();
		person->earlier_source = find_source(earlier[1]);
		person->earlier_place = get_numbered(places, earlier[2]);
		const Array steps = entry.get("steps", Array());
		for (int k = 0; k < steps.size(); k++) {
			const Array step = steps[k];
			person->steps.push_back({ step[0], find_source(step[1]), get_numbered(places, step[2]), step.size() > 3 && (bool)step[3] });
		}
		const Array stops = entry.get("patrol_stops", entry.get("patrol_ends", Array())); // before there were rounds, two ends
		for (int k = 0; k < stops.size(); k++) {
			person->patrol_stops.push_back(stops[k]);
		}
		const Array border = entry.get("border", Array());
		if (border.size() >= 3) {
			person->border_part = { border.size() > 3 ? (Vector3)border[3] : get_beginning(), border[0], border[1] }; // once there was only one town
			person->border_next = border[2];
		}
		person->on_walls = person->chosen_place && (bool)entry.get("on_walls", false);
		person->patrol_next = CLAMP((int)entry.get("patrol_next", 0), 0, MAX((int)stops.size() - 1, 0));
	}

	for (int i = 0; i < list.size(); i++) { // now that everyone is there
		people[i]->guarded = get_numbered(people, Dictionary(list[i]).get("guarded", -1));
	}
	for (const std::unique_ptr<Person> &person : people) {
		update_ready(person.get());
	}
	restore_items(saved);

	list = saved.get("places", Array());
	for (int i = 0; i < list.size() && list.size() == (int)places.size(); i++) {
		const Array rally = Dictionary(list[i]).get("rally", Array());
		if (rally.size() == 3) {
			Place *place = places[i].get();
			set_rally(place, rally[0], find_source(rally[1]), get_numbered(places, rally[2]));
		}
	}
	list = saved.get("recruits", Array());
	if (saved.has("recruit")) { // from before there was a queue
		list.push_back(saved["recruit"]);
	}
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i];
		Place *at = entry.size() < 3 ? nullptr : get_numbered(places, entry[2]);
		if (!at) {
			continue;
		}
		recruits.push_back(std::make_unique<Recruit>());
		Recruit *recruit = recruits.back().get();
		recruit->kind = entry[0];
		recruit->seconds_left = entry[1];
		recruit->at = at;
		recruit->count = entry.size() > 3 ? (int)entry[3] : 1;
		recruit->seconds = entry.size() > 4 ? (double)entry[4] : MAX(recruit->seconds_left, 1.0);
	}

	const Dictionary nature = saved.get("nature", Dictionary());
	for (const std::unique_ptr<Source> &source : sources) {
		const Array entry = nature.get(String(source->node->get_name()), Array());
		if (entry.size() >= 2) {
			source->full = entry.size() > 2 ? (double)entry[2] : source->full;
			source->amount = entry[0];
			source->days_to_grow = entry[1];
			show_source(source.get());
		}
	}
	for (const std::unique_ptr<Place> &place : places) {
		clear_ground(place.get());
	}
}
