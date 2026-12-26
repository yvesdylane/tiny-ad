// Animals in a pen: they are bought young, grow while someone looks after them, and give their meat at the end.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);
const int REACH = 60; // squares around a pen where a pasture can be
const int SIDE = 2 * REACH + 1;
const Vector2 YARD = Vector2(11.3, 10); // from the middle of a pen to its fence

Dictionary get_rules() {
	return Rules::get("herding");
}

Dictionary get_kind_rules(const String &kind) {
	return Dictionary(get_rules()["animals"]).get(kind, Dictionary());
}

int get_number(int x, int y) {
	return (y + REACH) * SIDE + x + REACH;
}

} // namespace

bool Place::is_pasture(const Vector3 &place) const {
	const Vector3 from = place - node->get_position();
	const int x = Math::round(from.x), y = Math::round(from.z);
	return !pasture.empty() && Math::abs(x) <= REACH && Math::abs(y) <= REACH && pasture_squares[get_number(x, y)];
}

int Place::count_animals(const String &kind, bool only_grown) const {
	return std::count_if(herd.begin(), herd.end(), [&](const PenAnimal &animal) { return !animal.dead && (kind.is_empty() || animal.kind == kind) && (!only_grown || animal.grown >= 1); });
}

/// The ground around a pen that fences, walls and buildings close in. Whatever is open to the outside is none.
void Town::find_pasture(Place *pen) {
	enum : uint8_t { OPEN, CLOSED, SEEN };
	std::vector<uint8_t> squares(SIDE * SIDE, OPEN);
	const Vector3 middle = pen->node->get_position();
	const auto close = [&](const Building *building, const Vector2 &half) {
		const Transform3D transform = Transform3D(Basis(UP, building->get_rotation().y), building->get_position() - middle);
		for (float x = -half.x; x <= half.x + 0.01; x += MAX(MIN(half.x * 2, 0.5f), 0.05f)) {
			for (float z = -half.y; z <= half.y + 0.01; z += MAX(MIN(half.y * 2, 0.5f), 0.05f)) {
				const Vector3 spot = transform.xform(Vector3(x, 0, z));
				const int column = Math::round(spot.x), row = Math::round(spot.z);
				if (Math::abs(column) <= REACH && Math::abs(row) <= REACH) {
					squares[get_number(column, row)] = CLOSED;
				}
			}
		}
	};
	for (const std::unique_ptr<Place> &place : places) {
		const Building *node = place->node;
		if (place.get() == pen) {
			close(node, YARD);
		} else if (node->is_line() ? place->built && node->get_kind() != "pavement" : place->built && !Rules::get_building(node->get_kind()).has("small") && node->get_kind() != "field") {
			close(node, node->is_line() ? Vector2(node->get_length() / 2 + 0.6, 0.1) : get_plot(node) / 2 - Vector2(1, 1));
		}
	}
	pen->pasture.clear();
	pen->pasture_squares.assign(SIDE * SIDE, 0);
	for (int start = 0; start < SIDE * SIDE; start++) {
		const int column = start % SIDE - REACH, row = start / SIDE - REACH;
		const bool beside = Math::abs(column) < REACH && Math::abs(row) < REACH && Vector2(column, row).length() < YARD.length() + 2;
		if (!beside || squares[start] != OPEN) {
			continue;
		}
		std::vector<int> found = { start };
		squares[start] = SEEN;
		bool open = false;
		for (size_t i = 0; i < found.size(); i++) {
			const int x = found[i] % SIDE, y = found[i] / SIDE;
			if (x == 0 || y == 0 || x == SIDE - 1 || y == SIDE - 1) {
				open = true;
				continue;
			}
			for (const int next : { found[i] - 1, found[i] + 1, found[i] - SIDE, found[i] + SIDE }) {
				if (squares[next] == OPEN) {
					squares[next] = SEEN;
					found.push_back(next);
				}
			}
		}
		for (size_t i = 0; !open && i < found.size(); i++) {
			pen->pasture_squares[found[i]] = 1;
			pen->pasture.push_back(middle + Vector3(found[i] % SIDE - REACH, 0, found[i] / SIDE - REACH));
		}
	}
	for (PenAnimal &animal : pen->herd) { // back into the yard when the fence is open
		if (animal.outside && !pen->is_pasture(animal.node->get_global_position())) {
			animal.outside = false;
			animal.goal = find_pen_spot(pen, false);
			animal.node->set_position(animal.goal);
		}
	}
	changed = true;
}

int Town::get_pen_room(const Place *pen) const {
	const int inside = get_by_level(pen, Rules::get_building(pen->node->get_kind())["animals"]);
	return MIN(inside + (int)(pen->pasture.size() / (double)get_rules()["squares_per_animal"]), (int)(inside * (double)get_rules()["most_with_pasture"]));
}

/// Somewhere in the yard or the pasture, as seen from the pen.
Vector3 Town::find_pen_spot(const Place *pen, bool outside) const {
	if (outside && !pen->pasture.empty()) {
		return pen->node->get_transform().orthonormalized().affine_inverse().xform(pen->pasture[random->randi() % pen->pasture.size()]);
	}
	const float x = random->randf_range(-YARD.x + 2, YARD.x - 2);
	return Vector3(x, 0, random->randf_range(-YARD.y + 2, x > -1.5 ? 1.5 : YARD.y - 4)); // the shed and the trough are at the back
}

String Town::find_missing_to_raise(const Place *pen, const String &kind) const {
	const Dictionary rules = get_kind_rules(kind);
	if (!pen->built) {
		return "The pen is not ready";
	}
	if (pen->node->get_level() < (int)rules["pen"]) {
		return "Needs an animal pen of level " + itos(rules["pen"]);
	}
	if (pen->count_animals() >= get_pen_room(pen)) {
		return "The pen is full. A closed fence that begins and ends at the pen makes room for more";
	}
	Dictionary cost;
	cost["food"] = rules["food"];
	return find_missing(cost);
}

PenAnimal &Town::add_pen_animal(Place *pen, const String &kind, int coat, bool outside) {
	PenAnimal animal;
	animal.kind = kind;
	animal.outside = outside;
	animal.node = memnew(CreatureModel);
	animal.node->set_kind(kind);
	animal.node->set_coat(coat);
	pen->node->add_child(animal.node);
	animal.goal = find_pen_spot(pen, outside);
	animal.node->set_position(animal.goal);
	animal.node->set_rotation(Vector3(0, random->randf_range(0, Math::TAU), 0));
	animal.node->set_animation("graze");
	animal.seconds = random->randf_range(1, 12);
	pen->herd.push_back(animal);
	return pen->herd.back();
}

void Town::raise_animal(Place *pen, const String &kind) {
	const Dictionary rules = get_kind_rules(kind);
	Dictionary cost;
	cost["food"] = rules["food"];
	pay(cost);
	// Those that find no room in the yard go to the pasture, and some of the others.
	const int in_yard = std::count_if(pen->herd.begin(), pen->herd.end(), [](const PenAnimal &animal) { return !animal.dead && !animal.outside; });
	const bool full = in_yard >= get_by_level(pen, Rules::get_building(pen->node->get_kind())["animals"]);
	add_pen_animal(pen, kind, 1 + random->randi() % CreatureModel::count_coats(kind), !pen->pasture.empty() && (full || random->randf() < 0.6));
	changed = true;
}

/// Its meat waits in the pen until those who work there have carried it to a store.
void Town::use_animal(Place *pen, const String &kind) {
	for (PenAnimal &animal : pen->herd) {
		if (!animal.dead && animal.grown >= 1 && (kind.is_empty() || animal.kind == kind)) {
			animal.dead = true;
			animal.seconds = 10; // it lies there
			animal.node->set_animation("death");
			pen->meat += (double)get_kind_rules(animal.kind)["meat"];
			changed = true;
			return;
		}
	}
}

/// How well a pen is looked after, from 0 to 1.
double Town::get_care(const Place *pen) const {
	const int count = pen->count_animals();
	double care = 0;
	for (const std::unique_ptr<Person> &person : people) {
		const bool there = person->stage == Person::WORKING || (person->stage == Person::WALKING && !person->delivering && !person->gathering && person->node->get_position().distance_to(pen->node->get_position()) < 16);
		if (person->task == "herd" && person->place == pen && person->school_days <= 0 && there) {
			care += (double)get_rules()["per_herder"] * get_rate(person.get(), "herd");
		}
	}
	return count > 0 ? MIN(care / count, 1.0) : 0;
}

void Town::grow_animals(double days) {
	for (const std::unique_ptr<Place> &pen : places) {
		if (!pen->built || pen->herd.empty()) {
			continue;
		}
		const double care = get_care(pen.get()) * (1 + get_effect("pen"));
		for (PenAnimal &animal : pen->herd) {
			if (animal.dead || animal.grown >= 1) {
				continue;
			}
			animal.grown = MIN(animal.grown + days * care / (double)get_kind_rules(animal.kind)["days"], 1.0);
			if (animal.grown >= 1) {
				changed = true;
				if (pen->keeps_grown) {
					tell("A " + String(get_kind_rules(animal.kind)["name"]).to_lower() + " in the pen is grown", "grown " + animal.kind);
				}
			}
		}
	}
}

/// What a herder does after a while of work: takes meat to a store, from an animal that is grown.
void Town::tend(Person *person) {
	Place *pen = person->place;
	if (!pen || pen->gone) {
		return;
	}
	const bool room = (int)stock["food"] < get_space("food");
	if (pen->meat < 1 && !pen->keeps_grown && room) {
		use_animal(pen);
	}
	if (pen->meat >= 1 && room) {
		const int amount = MIN(get_load(person), (int)pen->meat);
		pen->meat -= amount;
		person->skin = amount * (double)Rules::data()["leather_per_food"];
		hold(person, "food", Math::round(amount * (1 + person->get_bonus("yield"))));
	}
}

/// They walk about slowly, and graze.
void Town::advance_herds(double delta) {
	for (const std::unique_ptr<Place> &place : places) {
		Place *pen = place.get();
		for (size_t i = 0; i < pen->herd.size(); i++) {
			PenAnimal &animal = pen->herd[i];
			const float size = Math::lerp((float)get_rules()["young_size"], 1.0f, (float)animal.grown);
			animal.node->set_visible(pen->built);
			animal.node->set_scale(Vector3(size, size, size));
			const Vector3 here = animal.node->get_position(), way = animal.goal - here;
			if (animal.dead) {
				if ((animal.seconds -= delta) <= 0) {
					animal.node->queue_free();
					pen->herd.erase(pen->herd.begin() + i--);
				}
			} else if (way.length() > 0.1) {
				const float turn = Math::atan2(-way.x, -way.z), now = animal.node->get_rotation().y;
				const float left = Math::wrapf(turn - now, (float)-Math::PI, (float)Math::PI);
				animal.node->set_rotation(Vector3(0, now + CLAMP(left, (float)(-2.5 * delta), (float)(2.5 * delta)), 0));
				if (Math::abs(left) < 0.8) {
					animal.node->set_position(here.move_toward(animal.goal, (double)get_rules()["walk"] * delta));
				}
				if ((animal.goal - animal.node->get_position()).length() <= 0.1) {
					animal.seconds = random->randf_range(5, 18);
					animal.node->set_animation(random->randf() < 0.75 ? "graze" : "idle");
				}
			} else if ((animal.seconds -= delta) <= 0) {
				const Vector3 goal = find_pen_spot(pen, animal.outside);
				animal.seconds = 1;
				const Transform3D transform = pen->node->get_transform().orthonormalized();
				bool free = true; // straight ahead, without leaving the pasture
				for (int step = 1; animal.outside && step <= 20; step++) {
					free = free && pen->is_pasture(transform.xform(here.lerp(goal, step / 20.0)));
				}
				if (free && goal.distance_to(here) < 30) {
					animal.goal = goal;
					animal.node->set_animation("walk", animal.node->get_pace_for("walk", get_rules()["walk"], (double)get_kind_rules(animal.kind)["step"] * size));
				}
			}
		}
	}
}

Array Town::save_herd(const Place *pen) {
	Array list;
	for (const PenAnimal &animal : pen->herd) {
		if (!animal.dead) {
			list.push_back(Array::make(animal.kind, animal.grown, animal.node->get_coat(), animal.outside, animal.node->get_position()));
		}
	}
	return list;
}

void Town::restore_herd(Place *pen, const Array &list) {
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i];
		if (get_kind_rules(entry[0]).is_empty()) {
			continue;
		}
		PenAnimal &animal = add_pen_animal(pen, entry[0], entry[2], entry[3]);
		animal.grown = entry[1];
		animal.goal = entry[4];
		animal.node->set_position(animal.goal);
	}
}
