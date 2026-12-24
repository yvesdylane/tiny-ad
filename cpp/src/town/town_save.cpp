// The town as a file, and back. Trees and rocks are found again by their names in the scene.
#include "town/town.h"
#include "rules/rules.h"

using namespace godot;

Dictionary Town::save() const {
	Dictionary saved;
	saved["day"] = day;
	saved["day_time"] = day_time;
	saved["people_count"] = count_people();
	saved["general_level"] = general_level;
	saved["morale"] = morale;
	saved["stock"] = stock.duplicate();
	saved["fields"] = fields.duplicate(true);
	saved["ration"] = ration;
	saved["extra_meal_given"] = extra_meal_given;
	saved["automatic_rations"] = Array::make(automatic_rations[0], automatic_rations[1], automatic_rations[2]);
	saved["start"] = start_name;
	saved["items"] = items.duplicate(true);
	saved["orders"] = save_orders();
	saved["religion"] = religion;
	saved["food_part"] = food_part;
	saved["losses"] = losses;
	saved["eaten"] = eaten;
	saved["good_food_days"] = good_food_days;
	saved["low_days"] = low_days;
	saved["generous_days"] = generous_days;
	saved["hungry_days"] = hungry_days;

	Array list;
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
		entry["level"] = person->level;
		entry["experience"] = person->experience;
		entry["extra_points"] = person->extra_points;
		entry["past"] = person->past.duplicate();
		entry["learnt"] = person->learnt.duplicate();
		entry["skills"] = person->skills.duplicate(true);
		entry["traits"] = person->traits;
		entry["school_days"] = person->school_days;
		entry["refusing"] = person->refusing;
		entry["held"] = person->held.save();
		entry["worn"] = person->worn.save();
		entry["keeps_item"] = person->keeps_item;
		entry["load"] = person->load;
		entry["load_amount"] = person->load_amount;
		if (person->chosen_source) {
			entry["chosen_source"] = String(person->chosen_source->node->get_name());
		}
		for (size_t i = 0; i < places.size(); i++) {
			if (person->chosen_place == places[i].get()) {
				entry["chosen_place"] = i;
			}
		}
		list.push_back(entry);
	}
	saved["people"] = list;

	list = Array();
	int recruiting_at = 0;
	for (size_t i = 0; i < places.size(); i++) {
		const Place *place = places[i].get();
		if (recruit && recruit->at == place) {
			recruiting_at = i;
		}
		Dictionary entry;
		entry["kind"] = place->node->get_kind();
		entry["level"] = place->node->get_level();
		entry["position"] = place->node->get_position();
		entry["turn"] = place->node->get_rotation().y;
		entry["built"] = place->built;
		entry["work"] = place->work;
		entry["work_left"] = place->work_left;
		list.push_back(entry);
	}
	saved["places"] = list;
	if (recruit) {
		saved["recruit"] = Array::make(recruit->kind, recruit->seconds_left, recruiting_at);
	}

	Dictionary nature;
	for (const std::unique_ptr<Source> &source : sources) {
		nature[String(source->node->get_name())] = Array::make(source->amount, source->days_to_grow);
	}
	saved["nature"] = nature;
	return saved;
}

void Town::restore(const Dictionary &saved) {
	day = saved.get("day", day);
	day_time = saved.get("day_time", 0);
	general_level = saved.get("general_level", 1);
	stock.merge(saved.get("stock", Dictionary()), true);
	fields.merge(Dictionary(saved.get("fields", Dictionary())).duplicate(true), true);
	ration = saved.get("ration", 100);
	extra_meal_given = saved.get("extra_meal_given", false);
	const Array automatic = saved.get("automatic_rations", Array());
	for (int i = 0; i < automatic.size() && i < 3; i++) {
		automatic_rations[i] = automatic[i];
	}
	religion = saved.get("religion", 0);
	food_part = saved.get("food_part", 0);
	losses = saved.get("losses", 0);
	eaten = saved.get("eaten", 0);
	good_food_days = saved.get("good_food_days", 0);
	low_days = saved.get("low_days", 0);
	generous_days = saved.get("generous_days", 0);
	hungry_days = saved.get("hungry_days", 0);

	const Dictionary kinds = Rules::data()["buildings"], tasks = Rules::get("tasks");
	Array list = saved.get("places", Array());
	for (int i = 0; i < list.size(); i++) {
		const Dictionary entry = list[i];
		if (!kinds.has(entry["kind"])) {
			continue; // from an older version of the game
		}
		Building *building = memnew(Building);
		building->set_kind(entry["kind"]);
		building->set_level(entry["level"]);
		building->set_position(entry["position"]);
		building->set_rotation(Vector3(0, entry["turn"], 0));
		world->add_child(building);
		Place *place = add_place(building);
		place->built = entry["built"];
		place->work = entry["work"];
		place->work_left = entry["work_left"];
		show_progress(place);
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
		person->held = Item::load(entry.get("held", Array()));
		person->worn = Item::load(entry.get("worn", Array()));
		person->keeps_item = entry.get("keeps_item", false);
		hold(person, entry["load"], entry["load_amount"]);
		for (const std::unique_ptr<Source> &source : sources) {
			if (String(source->node->get_name()) == String(entry.get("chosen_source", ""))) {
				person->chosen_source = source.get();
			}
		}
		const int chosen_place = entry.get("chosen_place", -1);
		if (chosen_place >= 0 && chosen_place < (int)places.size()) {
			person->chosen_place = places[chosen_place].get();
		}
	}

	for (const std::unique_ptr<Person> &person : people) {
		update_ready(person.get());
	}
	restore_items(saved);

	const Array recruiting = saved.get("recruit", Array());
	if (recruiting.size() == 3 && (int)recruiting[2] < (int)places.size()) {
		recruit = std::make_unique<Recruit>();
		recruit->kind = recruiting[0];
		recruit->seconds_left = recruiting[1];
		recruit->at = places[(int)recruiting[2]].get();
	}

	const Dictionary nature = saved.get("nature", Dictionary());
	for (const std::unique_ptr<Source> &source : sources) {
		const Array entry = nature.get(String(source->node->get_name()), Array());
		if (entry.size() == 2) {
			source->amount = entry[0];
			source->days_to_grow = entry[1];
			show_source(source.get());
		}
	}
}
