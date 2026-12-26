// The animals around the town: where they live, how they run, and how they are hunted.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const Vector3 SQUARE = Vector3(0, 0, -14); // in front of the town centre
const float HAND = 3; // how high an arrow starts
const float RELEASE = 0.62; // the part of the shooting movement after which the arrow flies

double get_wild(const char *name) {
	return Rules::get("wild")[name];
}

int pick(const Array &from_to, const Ref<RandomNumberGenerator> &random) {
	return random->randi_range(from_to[0], from_to[1]);
}

} // namespace

Dictionary Animal::get_rules() const {
	return Rules::get("animals")[source->kind];
}

Animal *Town::add_animal(Herd *herd, int coat, bool antlers) {
	AnimalModel *node = memnew(AnimalModel);
	node->set_kind(herd->kind);
	node->set_coat(coat);
	node->set_antlers(antlers);
	node->set_name("Animal" + itos(animals.size() + 1)); // a saved story finds it by this name
	world->add_child(node);

	sources.push_back(std::make_unique<Source>());
	Source *source = sources.back().get();
	source->node = node;
	source->kind = herd->kind;
	source->amount = Dictionary(Rules::get("nature")[herd->kind])["amount"];

	animals.push_back(std::make_unique<Animal>());
	Animal *animal = animals.back().get();
	animal->node = node;
	animal->source = source;
	animal->herd = herd;
	animal->health = animal->get_stat(0);
	animal->breath = animal->get_rules()["breath"];
	source->animal = animal;
	graze(animal);
	return animal;
}

/// The herds that a start has around it.
void Town::add_herds() {
	find_paths();
	const Dictionary wanted = start.get("herds", Dictionary());
	const Array kinds = wanted.keys();
	for (int i = 0; i < kinds.size(); i++) {
		const Dictionary rules = Rules::get("animals")[kinds[i]];
		const int coats = AnimalModel::count_coats(kinds[i]);
		for (int k = 0; k < (int)wanted[kinds[i]]; k++) {
			const Vector3 home = find_home();
			herds.push_back(std::make_unique<Herd>());
			Herd *herd = herds.back().get();
			herd->kind = kinds[i];
			herd->home = home;
			const int count = pick(rules["group"], random);
			for (int number = 0; number < count; number++) {
				const bool antlers = herd->kind == "deer" && (number == 0 || random->randf() < 0.15);
				Animal *animal = add_animal(herd, random->randi_range(1, coats), antlers);
				const float reach = (double)rules["roam"] * 0.7;
				animal->node->set_position(paths.get_open_place(home + Vector3(reach * Math::sqrt(random->randf()), 0, 0).rotated(UP, random->randf_range(0, Math::TAU))));
				animal->node->set_rotation(Vector3(0, random->randf_range(0, Math::TAU), 0));
			}
		}
	}
}

float Town::get_distance_to_buildings(const Vector3 &place) const {
	float least = 1e9;
	for (const std::unique_ptr<Place> &other : places) {
		least = MIN(least, get_nearest_wall(other.get(), place).distance_to(place));
	}
	return least;
}

/// Open ground near the town, but not in it, away from the other herds, and where people can come.
Vector3 Town::find_home() const {
	const Array near = Rules::get("wild")["from_buildings"];
	const float reach = get_map_size() * get_wild("map_part");
	Vector3 best = Vector3(reach, 0, reach);
	int least = 1 << 30;
	for (int i = 0; i < 300 && least > 0; i++) {
		const Vector3 spot = Vector3(random->randf_range(-reach, reach), 0, random->randf_range(-reach, reach));
		const float away = get_distance_to_buildings(spot);
		if (away < (double)near[0]) {
			continue;
		}
		// The fewer things are wrong with it, the better.
		int wrong = away > (double)near[1] ? 4 : 0;
		wrong += std::any_of(herds.begin(), herds.end(), [&](const std::unique_ptr<Herd> &other) { return other->home.distance_to(spot) < get_wild("between_herds"); }) ? 4 : 0;
		wrong += std::count_if(sources.begin(), sources.end(), [&](const std::unique_ptr<Source> &source) { return !source->animal && source->node->get_position().distance_to(spot) < 7; });
		if (wrong >= least) {
			continue;
		}
		const std::vector<Vector3> way = paths.find(SQUARE, spot);
		if (!way.empty() && way.back().distance_to(spot) < 4) {
			least = wrong;
			best = spot;
		}
	}
	return best;
}

void Town::graze(Animal *animal) {
	const Array rest = Rules::get("wild")["rest"];
	animal->stage = Animal::GRAZING;
	animal->seconds = random->randf_range(rest[0], rest[1]);
	animal->node->set_animation(random->randf() < 0.6 ? "graze" : "idle");
}

void Town::go(Animal *animal, const std::vector<Vector3> &way, bool flees) {
	animal->way = way;
	animal->corner = 0;
	animal->stage = flees ? Animal::FLEEING : Animal::WALKING;
}

/// Runs from a place, together with its herd. One that is out of breath has to stay.
void Town::flee(Animal *animal, const Vector3 &from) {
	if (!animal->is_alive() || animal->breath < 1 || (animal->stage == Animal::FLEEING && !animal->way.empty() && animal->way.back().distance_to(animal->node->get_position()) > 6)) {
		return;
	}
	const Vector3 here = animal->node->get_position();
	const float reach = get_map_size() * get_wild("map_part"), flight = animal->get_rules()["flight"];
	const Vector3 way = (here - from).normalized() + (animal->herd->home - from).normalized() * 0.6;
	const Vector3 ahead = way.length() < 0.1 ? Vector3(1, 0, 0).rotated(UP, random->randf_range(0, Math::TAU)) : way.normalized();
	for (const bool careful : { true, false }) { // away from the buildings, if there is a way
		for (int i = 0; i < 12; i++) { // straight away, then more and more to the sides
			const float turn = (i + 1) / 2 * 0.5 * (i % 2 ? 1 : -1) + random->randf_range(-0.15, 0.15);
			const Vector3 goal = here + ahead.rotated(UP, turn) * flight * random->randf_range(0.85, 1.1);
			if (MAX(Math::abs(goal.x), Math::abs(goal.z)) > reach || (careful && get_distance_to_buildings(goal) < get_wild("keep_off"))) {
				continue;
			}
			const std::vector<Vector3> found = paths.find(here, goal);
			if (!found.empty() && found.back().distance_to(here) > flight * 0.5) {
				go(animal, found, true);
				animal->herd->home = animal->herd->home.lerp(found.back(), 0.4);
				return;
			}
		}
	}
}

void Town::scare(Herd *herd, const Vector3 &from) {
	for (const std::unique_ptr<Animal> &animal : animals) {
		if (animal->herd == herd) {
			flee(animal.get(), from);
		}
	}
}

/// Those that see a hunter come too near run before they are hit.
void Town::look_out() {
	for (const std::unique_ptr<Animal> &animal : animals) {
		const double sight = animal->is_alive() ? (double)animal->get_rules()["sight"] : 0.0;
		if (sight <= 0) {
			continue;
		}
		for (const std::unique_ptr<Person> &person : people) {
			if (stalks(person.get()) && person->node->get_position().distance_to(animal->node->get_position()) < sight) {
				scare(animal->herd, person->node->get_position());
				break;
			}
		}
	}
}

void Town::advance_animals(double delta) {
	if ((looked += delta) >= get_wild("look_every")) {
		looked = 0;
		look_out();
	}
	const Dictionary walking = Rules::get("walking");
	for (const std::unique_ptr<Animal> &one : animals) {
		Animal *animal = one.get();
		if (!animal->is_alive()) {
			continue;
		}
		const Dictionary rules = animal->get_rules();
		if (animal->stage == Animal::FLEEING) {
			animal->breath = MAX(animal->breath - delta, 0.0);
		} else {
			animal->breath = MIN(animal->breath + delta * get_wild("recover"), (double)rules["breath"]);
		}
		if (animal->stage == Animal::GRAZING) {
			if ((animal->seconds -= delta) <= 0) {
				const float roam = rules["roam"];
				const Vector3 goal = animal->herd->home + Vector3(roam * Math::sqrt(random->randf()), 0, 0).rotated(UP, random->randf_range(0, Math::TAU));
				go(animal, paths.find(animal->node->get_position(), goal), false);
			}
			continue;
		}
		const bool flees = animal->stage == Animal::FLEEING;
		double speed = get_wild("walk");
		if (flees) {
			speed = ((double)walking["speed"] + (double)walking["per_speed_point"] * animal->get_stat(2)) * get_wild("run") * (animal->breath > 0 ? 1.0 : get_wild("tired"));
		}
		animal->node->set_animation(flees ? "run" : "walk", animal->node->get_pace_for(flees ? "run" : "walk", speed, Array(rules["steps"])[flees ? 1 : 0]));
		double step = speed * delta;
		Vector3 place = animal->node->get_position();
		while (animal->corner < animal->way.size()) {
			const Vector3 way = animal->way[animal->corner] - place;
			const float length = way.length();
			if (length > step) {
				place += way / length * step;
				const float now = animal->node->get_rotation().y;
				animal->node->set_rotation(Vector3(0, Math::lerp_angle(now, Math::atan2(-way.x, -way.z), (float)MIN(delta * (flees ? 9 : 4), 1.0)), 0));
				break;
			}
			step -= length;
			place = animal->way[animal->corner++];
		}
		animal->node->set_position(place);
		if (animal->corner >= animal->way.size()) {
			graze(animal);
		}
	}
	for (size_t i = 0; i < arrows.size(); i++) {
		Arrow &arrow = arrows[i];
		const Vector3 goal = arrow.target->node->get_position() + Vector3(0, 0.9, 0);
		arrow.age += delta;
		if (arrow.age >= arrow.seconds) {
			arrow.node->queue_free();
			const Arrow landed = arrow;
			arrows.erase(arrows.begin() + i--);
			hit(landed.target, landed.damage, landed.from);
			continue;
		}
		const auto get_place = [&](float share) { return arrow.from.lerp(goal, share) + Vector3(0, arrow.from.distance_to(goal) * 0.3 * share * (1 - share), 0); };
		const float share = arrow.age / arrow.seconds;
		arrow.node->look_at_from_position(get_place(share), get_place(share + 0.05));
	}
}

void Town::hit(Animal *animal, double damage, const Vector3 &from) {
	if (!animal->is_alive()) {
		return;
	}
	animal->health -= damage;
	scare(animal->herd, Vector3(from.x, 0, from.z));
	if (animal->health <= 0) {
		animal->health = 0;
		animal->stage = Animal::DEAD;
		if (!made.has("hunting " + animal->source->kind + " 1")) { // later ones bring no more than the work itself
			raise_field_by_making("hunting", animal->source->kind);
		}
		animal->node->set_animation("death");
	}
	changed = true;
}

/// Another one comes from the edge of the map and joins the herd.
void Town::come_back(Animal *animal) {
	for (const std::unique_ptr<Person> &person : people) { // nobody runs after it to the edge
		for (Source **source : { &person->chosen_source, &person->last_used }) {
			*source = *source == animal->source ? nullptr : *source;
		}
	}
	Herd *herd = animal->herd;
	if (std::none_of(animals.begin(), animals.end(), [&](const std::unique_ptr<Animal> &other) { return other->herd == herd && other->is_alive(); })) {
		herd->home = find_home();
	}
	const float edge = get_map_size() * get_wild("map_part") * 1.1;
	const Vector3 way = herd->home / MAX(MAX(Math::abs(herd->home.x), Math::abs(herd->home.z)), 1.0f);
	const Vector3 place = paths.get_open_place(way * edge);
	animal->health = animal->get_stat(0);
	animal->breath = animal->get_rules()["breath"];
	animal->node->set_position(place);
	animal->node->set_visible(true);
	go(animal, paths.find(place, herd->home), false);
}

// The hunters

/// Whether someone is after an animal that is still alive.
bool Town::stalks(const Person *person) const {
	const bool at_it = person->task == "hunt" && person->school_days <= 0 && !person->delivering && !person->gathering && !person->refusing;
	return at_it && person->source && person->source->animal && person->source->animal->is_alive();
}

double Town::get_reach(const Person *person) const {
	const Dictionary rules = Rules::get("hunting");
	return (double)Dictionary(rules["reach"]).get(person->held.kind, rules["reach_by_hand"]) * (person->held.kind == "bow" ? 1 + get_effect("arrows") : 1.0);
}

/// Goes after the animal, or shoots or strikes when it is near enough.
void Town::stalk(Person *person) {
	const Vector3 here = person->node->get_position(), goal = person->source->animal->node->get_position();
	const float reach = get_reach(person), away = here.distance_to(goal);
	person->facing = goal;
	if (away > reach) {
		walk(person, goal + (here - goal) / away * MIN(reach * 0.75f, away));
		person->seconds = person->stage == Person::WALKING ? 0.6 : person->seconds; // then they look again where it is
		return;
	}
	const Dictionary rules = Rules::get("hunting");
	person->way.clear();
	person->corner = 0;
	person->has_begun = true;
	person->stage = Person::WORKING;
	person->strikes = true;
	person->seconds = Dictionary(rules["seconds"]).get(person->held.kind, rules["seconds_by_hand"]);
	person->node->set_animation(find_work_animation(person));
	person->node->set_animation_time(person->held.kind == "bow" ? person->seconds * RELEASE : 0); // so that it ends when the arrow flies
	person->node->set_rotation(Vector3(0, Math::atan2(here.x - goal.x, here.z - goal.z), 0));
}

void Town::strike(Person *person) {
	Animal *animal = person->source->animal;
	const Dictionary rules = Rules::get("hunting");
	const Vector3 here = person->node->get_position(), goal = animal->node->get_position();
	const double damage = (double)rules["hit"] * person->stats[1] / 10.0 * get_rate(person, "hunt") * 100 / (100 + animal->get_stat(3));
	if (person->held.kind == "bow") {
		Arrow arrow;
		arrow.node = memnew(ItemModel);
		arrow.node->set_kind("arrow");
		arrow.target = animal;
		arrow.from = here + Vector3(0, HAND, 0);
		arrow.damage = damage;
		arrow.seconds = MAX(here.distance_to(goal) / (double)rules["arrow_speed"], 0.1);
		world->add_child(arrow.node);
		arrow.node->set_position(arrow.from);
		arrows.push_back(arrow);
	} else if (here.distance_to(goal) < get_reach(person) + 1.5) {
		hit(animal, damage, here);
	}
}
