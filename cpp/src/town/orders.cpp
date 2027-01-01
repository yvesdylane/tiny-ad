#include "town/orders.h"
#include "rules/rules.h"

#include <algorithm>
#include <functional>
#include <map>

namespace orders {

namespace {

using People = std::vector<Person *>;
using Places = std::vector<Place *>;
using Enemies = std::vector<Fighter *>;

const int MOST = 2000; // in one order
const float FARTHEST = 2000; // from the middle of the map

/// Reads the values of an order, and never trusts them.
class Reader {
public:
	Reader(Town *town, const Array &order) :
			town(town), order(order) {}

	bool is_right() const { return right && next == order.size(); }

	void take(String &value) {
		const Variant one = get(Variant::STRING);
		value = one;
		right = right && value.length() < 100;
	}
	void take(int &value) {
		const int64_t whole = get(Variant::INT);
		right = right && Math::abs(whole) < 1000000000;
		value = whole;
	}
	void take(bool &value) { value = get(Variant::BOOL); }
	void take(float &value) {
		const bool whole = next < order.size() && order[next].get_type() == Variant::INT;
		const double number = get(whole ? Variant::INT : Variant::FLOAT);
		right = right && Math::is_finite(number) && Math::abs(number) < 1e6;
		value = number;
	}
	void take(Vector3 &value) {
		value = get(Variant::VECTOR3);
		right = right && value.is_finite() && value.length() < FARTHEST;
	}
	void take(Item &value) {
		const Array parts = get(Variant::ARRAY);
		if (parts.size() != 2 || parts[0].get_type() != Variant::STRING || parts[1].get_type() != Variant::INT || !Rules::get("items").has(parts[0]) || (int)parts[1] < 1 || (int)parts[1] > Item::LEVELS) {
			right = false;
			return;
		}
		value = { parts[0], parts[1] };
		right = right && value.exists();
	}
	void take(BorderPart &value) {
		const Array parts = get(Variant::ARRAY);
		if (parts.size() != 3 || parts[0].get_type() != Variant::VECTOR3 || parts[1].get_type() != Variant::FLOAT || parts[2].get_type() != Variant::FLOAT) {
			right = false;
			return;
		}
		value.town = parts[0];
		value.from = parts[1];
		value.span = parts[2];
		right = right && value.town.is_finite() && Math::is_finite(value.from) && Math::abs(value.from) < 100 && value.span >= 0 && value.span < 10;
	}
	void take(Person *&value) { value = find_person(get(Variant::INT)); }
	void take(Place *&value) { value = find_place(town, get(Variant::INT)); }
	void take(Source *&value) { value = find(town->sources, get(Variant::INT)); }
	void take(CreatureGroup *&value) { value = find(town->groups, get(Variant::INT)); }
	void take(Unit *&value) { value = find(town->units, get(Variant::INT)); }
	void take(Order *&value) { value = find(town->orders, get(Variant::INT)); }
	void take(Recruit *&value) { value = find(town->recruits, get(Variant::INT)); }
	void take(People &value) {
		for (const int64_t id : take_numbers()) {
			if (Person *person = find_person(id); person && std::find(value.begin(), value.end(), person) == value.end()) {
				value.push_back(person);
			}
		}
	}
	void take(Places &value) {
		for (const int64_t id : take_numbers()) {
			if (Place *place = find_place(town, id)) {
				value.push_back(place);
			}
		}
	}
	/// Two numbers for each: what it is, and which.
	void take(Enemies &value) {
		const PackedInt64Array numbers = take_numbers();
		right = right && numbers.size() % 2 == 0;
		const Town *rival = town->get_rival();
		for (int i = 0; right && i + 1 < numbers.size(); i += 2) {
			Fighter *enemy = nullptr;
			if (numbers[i] == 0 && rival) {
				for (const std::unique_ptr<Person> &person : rival->people) {
					enemy = person->id == numbers[i + 1] ? person.get() : enemy;
				}
			} else if (numbers[i] == 1 && rival) {
				enemy = find_place(rival, numbers[i + 1]);
			} else if (numbers[i] == 2) {
				enemy = find(town->creatures, numbers[i + 1]);
			} else if (numbers[i] == 3) {
				enemy = find(town->dwellings, numbers[i + 1]);
			}
			if (enemy && enemy->can_be_hurt()) {
				value.push_back(enemy);
			}
		}
	}

private:
	Variant get(Variant::Type type) {
		if (next >= order.size() || order[next].get_type() != type) {
			right = false;
			next++;
			Variant none;
			return type == Variant::ARRAY ? Variant(Array()) : type == Variant::STRING ? Variant(String()) : type == Variant::VECTOR3 ? Variant(Vector3()) : type == Variant::INT ? Variant(-1) : none;
		}
		return order[next++];
	}
	PackedInt64Array take_numbers() {
		if (next < order.size() && order[next].get_type() == Variant::PACKED_INT64_ARRAY) {
			const PackedInt64Array numbers = order[next++];
			right = right && numbers.size() <= MOST;
			return right ? numbers : PackedInt64Array();
		}
		right = false;
		next++;
		return PackedInt64Array();
	}
	template <class T>
	static T *find(const std::vector<std::unique_ptr<T>> &list, int64_t number) {
		return number >= 0 && number < (int64_t)list.size() ? list[number].get() : nullptr;
	}
	Person *find_person(int64_t id) const {
		const auto here = std::find_if(town->people.begin(), town->people.end(), [id](const std::unique_ptr<Person> &person) { return person->id == id && !person->gone; });
		return here == town->people.end() ? nullptr : here->get();
	}
	static Place *find_place(const Town *of, int64_t id) {
		const auto here = std::find_if(of->places.begin(), of->places.end(), [id](const std::unique_ptr<Place> &place) { return place->id == id && !place->gone; });
		return here == of->places.end() ? nullptr : here->get();
	}

	Town *town;
	const Array &order;
	int next = 1;
	bool right = true;
};

using Action = std::function<bool(Town *, const Array &)>;

/// Reads what an action wants, by the types that it takes after the town.
template <class... A>
Action make_action(void (*action)(Town *, A...)) {
	return [action](Town *town, const Array &order) {
		Reader reader(town, order);
		std::tuple<std::decay_t<A>...> about = {};
		std::apply([&reader](auto &...one) { (reader.take(one), ...); }, about);
		if (!reader.is_right()) {
			return false;
		}
		std::apply([&](auto &...one) { action(town, one...); }, about);
		return true;
	};
}

/// Says what is missing, if anything. Returns whether it is possible.
bool can(Town *town, const String &missing) {
	if (!missing.is_empty()) {
		town->tell(missing);
	}
	return missing.is_empty();
}

bool is_task(const String &task) {
	return Rules::get("tasks").has(task) && task != "fight" && task != "fetch";
}

int count_choices(const char *what) {
	return Array(Rules::get("squads")[what]).size();
}

std::map<String, Action> make_actions() {
	std::map<String, Action> all;
	const auto add = [&all](const char *name, auto action) { all[name] = make_action(+action); };

	// Work
	add("set_task", [](Town *town, People group, String task, Place *place) {
		if (!group.empty() && is_task(task) && can(town, town->find_task_lock(task))) {
			town->set_task(group, task, nullptr, place);
		}
	});
	add("send", [](Town *town, People group, Source *source, Place *place) {
		if (!group.empty() && (source || place)) {
			const bool forge = place && !town->get_forge(place).is_empty() && !town->orders.empty();
			if (!Town::find_task_at(source, place).is_empty() || forge) {
				town->send(group, source, place);
			}
		}
	});
	add("add_step", [](Town *town, People group, Vector3 goal, Source *source, Place *place) {
		if (!group.empty()) {
			town->add_step(group, goal, source, place);
		}
	});
	add("back_to_work", [](Town *town, People group) { town->back_to_work(group); });
	add("gather", [](Town *town, People group, Vector3 goal) {
		if (!group.empty()) {
			town->gather(group, goal);
		}
	});
	add("march", [](Town *town, People group, Vector3 goal, bool drawn, float turn, float width) {
		if (!group.empty()) {
			town->march(group, goal, drawn, turn, CLAMP(width, 0.0f, 200.0f));
		}
	});

	// Guards and fights
	add("patrol", [](Town *town, People group, Vector3 goal, bool later) {
		if (!group.empty()) {
			town->patrol(group, goal, later);
		}
	});
	add("patrol_border", [](Town *town, People group, BorderPart part) {
		if (!group.empty()) {
			town->patrol_border(group, part);
		}
	});
	add("patrol_wall", [](Town *town, People group, Place *place, bool later) {
		if (!group.empty() && place && (place->node->is_wall() || place->node->get_kind() == "wall_tower")) {
			town->patrol_wall(group, place, later);
		}
	});
	add("guard", [](Town *town, People group, Place *place, People others) {
		if (!group.empty() && (place || !others.empty())) {
			town->guard(group, place, others);
		}
	});
	add("attack", [](Town *town, People group, Enemies enemies) {
		if (!group.empty() && !enemies.empty()) {
			town->attack(group, enemies);
		}
	});
	add("fall_back", [](Town *town, People group) { town->fall_back(group); });
	add("set_formation", [](Town *town, People group, int value) {
		if (!group.empty() && value >= 0 && value < count_choices("formations")) {
			town->set_formation(group, value);
		}
	});
	add("set_behaviour", [](Town *town, People group, int value) {
		if (!group.empty() && value >= 0 && value < count_choices("behaviours")) {
			town->set_behaviour(group, value);
		}
	});
	add("set_plan", [](Town *town, People group, int value) {
		if (!group.empty() && value >= 0 && value < count_choices("plans")) {
			town->set_plan(group, value);
		}
	});
	add("set_role", [](Town *town, People group, int value) {
		if (!group.empty() && value >= Squad::BY_WEAPON && value < count_choices("roles")) {
			town->set_role(group, value);
		}
	});
	add("set_on_call", [](Town *town, People group, bool comes) {
		if (!group.empty()) {
			town->set_on_call(group, comes);
		}
	});
	add("set_alarm", [](Town *town, int level) { town->set_alarm(CLAMP(level, 0, 3)); });
	add("set_gate_order", [](Town *town, Place *gate, int order) {
		if (gate && gate->node->get_kind() == "gate" && order >= 0 && order <= (int)GateOrder::CLOSED) {
			town->set_gate_order(gate, GateOrder(order));
		}
	});
	add("drive", [](Town *town, Places group, Vector3 goal, Enemies enemies) {
		group.erase(std::remove_if(group.begin(), group.end(), [](const Place *place) { return !place->built || !Town::is_machine(place); }), group.end());
		if (!group.empty()) {
			town->drive(group, goal, enemies.empty() ? nullptr : enemies[0]);
		}
	});

	// Buildings
	add("build", [](Town *town, String kind, Vector3 spot, float turn, People group, float length, int level) {
		if (!Rules::get("buildings").has(kind) || !Rules::get_building(kind).has("tab") || level < 1 || level > 3 || !can(town, town->find_building_lock(kind, level))) {
			return;
		}
		length = Building::get_line(kind).is_empty() ? Building::WALL_LENGTH : CLAMP(length, Building::WALL_LENGTH / 2, Building::WALL_LENGTH);
		if (!town->is_known(spot) || !town->is_free(kind, spot, turn, length)) {
			town->tell("Something is in the way there");
		} else if (can(town, town->find_missing(town->get_build_cost(kind, length, town->find_wall_under(kind, spot) != nullptr, level)))) {
			town->build(kind, spot, turn, group, length, level);
		}
	});
	add("build_wall", [](Town *town, String kind, Vector3 from, Vector3 to, People group, int level) {
		if (!Rules::get("buildings").has(kind) || Building::get_line(kind) != kind || level < 1 || level > 3 || !can(town, town->find_building_lock(kind, level))) {
			return;
		}
		const std::vector<WallPiece> pieces = town->plan_wall(from, to);
		if (pieces.empty()) {
			return;
		}
		if (std::any_of(pieces.begin(), pieces.end(), [&](const WallPiece &piece) { return !town->is_known(piece.place) || !town->is_free(kind, piece.place, piece.turn, piece.length); })) {
			town->tell("Something is in the way of the " + kind);
		} else if (can(town, town->find_missing(town->get_wall_cost(kind, pieces, level)))) {
			town->build_wall(kind, pieces, group, level);
		}
	});
	add("move", [](Town *town, Place *place, Vector3 spot, float turn, People group) {
		if (!place || !can(town, town->find_missing_to_move(place))) {
			return;
		}
		if (!town->is_known(spot) || !town->is_free(place->node->get_kind(), spot, turn, place->node->get_length(), place)) {
			town->tell("Something is in the way there");
		} else if (can(town, town->find_missing(town->get_move_cost(place)))) {
			town->move(place, spot, turn, group);
		}
	});
	add("remove", [](Town *town, Place *place) {
		if (place) {
			town->remove(place);
		}
	});
	add("start_upgrade", [](Town *town, Place *place) {
		if (place && place->built && !place->needs_builders() && can(town, town->find_upgrade_lock(place)) && can(town, town->find_missing(town->get_upgrade_cost(place)))) {
			town->start_upgrade(place);
		}
	});
	add("stop_work", [](Town *town, Place *place) {
		if (place && place->needs_builders()) {
			town->stop_work(place);
		}
	});
	add("set_rally", [](Town *town, Place *place, Vector3 goal, Source *source, Place *work) {
		if (place) {
			town->set_rally(place, goal, source, work);
		}
	});
	add("make_machine", [](Town *town, Place *workshop, String kind) {
		if (workshop && Rules::get("buildings").has(kind) && Rules::get_building(kind).has("workshop") && can(town, town->find_missing_to_make(workshop, kind))) {
			town->make_machine(workshop, kind);
		}
	});

	// New people, and what they learn
	add("recruit", [](Town *town, String name, Place *at, int count) {
		const String where = at ? at->node->get_kind() : String();
		if (!at || !at->built || count < 1 || count > 5 || (where != "town_centre" && where != "barracks")) {
			return;
		}
		const Array kinds = Rules::data()[where == "barracks" ? "soldiers" : "recruits"];
		for (int i = 0; i < kinds.size(); i++) {
			const Dictionary kind = kinds[i];
			if (String(kind["name"]) == name && can(town, town->find_recruit_lock(kind)) && can(town, town->find_missing(Town::get_recruit_cost(kind, count)))) {
				town->start_recruit(kind, at, count);
				return;
			}
		}
	});
	add("stop_recruit", [](Town *town, Recruit *recruit) {
		if (recruit) {
			town->stop_recruit(recruit);
		}
	});
	add("advance_class", [](Town *town, Person *person, String name) {
		if (!person) {
			return;
		}
		for (const PersonClass &next : PersonClass::get_after(person->title)) {
			if (next.name == name) {
				town->advance_class(person, next);
				return;
			}
		}
	});
	add("send_to_school", [](Town *town, Person *person, float days) {
		if (person && days > 0 && days <= 100 && person->school_days <= 0 && town->count_students() < town->count_school_places()) {
			town->send_to_school(person, days);
		}
	});
	add("call_back", [](Town *town, Person *person) {
		if (person) {
			town->call_back(person);
		}
	});
	add("read", [](Town *town, String book) {
		if (town->books.has(book)) {
			town->read(book);
		}
	});
	add("set_auto_school", [](Town *town, String field, bool goes) {
		if (town->fields.has(field)) {
			town->set_auto_school(field, goes);
		}
	});
	add("form_unit", [](Town *town, String line, People group) {
		if (!group.empty() && Rules::get("unit_lines").has(line)) {
			town->form_unit(line, group);
		}
	});
	add("join", [](Town *town, People group, Unit *unit) {
		if (!group.empty() && unit) {
			town->join(group, unit);
		}
	});
	add("leave_units", [](Town *town, People group) { town->leave_units(group); });
	add("set_path", [](Town *town, Unit *unit, int path) {
		if (unit && path >= 0 && path < Unit::get_paths(unit->line).size()) {
			town->set_path(unit, path);
		}
	});
	add("train", [](Town *town, People group) { town->train(group); });

	// Items
	add("order", [](Town *town, Item item, People group) {
		const Place *forge = town->find_forge();
		if (forge && can(town, town->find_missing_to_make(item, forge))) {
			town->order(item, group);
		}
	});
	add("stop_order", [](Town *town, Order *order) {
		if (order) {
			town->stop_order(order);
		}
	});
	add("upgrade_item", [](Town *town, Person *person) {
		if (person && !person->held.is_empty() && can(town, town->find_missing_to_upgrade(person))) {
			town->upgrade_item(person);
		}
	});
	add("melt", [](Town *town, Item item) {
		if (can(town, town->find_missing_to_melt(item))) {
			town->melt(item);
		}
	});
	add("give_item", [](Town *town, Person *person, Item item) {
		if (person) {
			town->give_item(person, item);
		}
	});
	add("let_choose", [](Town *town, Person *person) {
		if (person) {
			town->let_choose(person);
		}
	});

	// Food, animals and goods
	add("set_ration", [](Town *town, int percent) { town->ration = CLAMP(percent, 50, 200); });
	add("set_automatic_ration", [](Town *town, int number, int percent) {
		if (number >= 0 && number < 3) {
			town->automatic_rations[number] = CLAMP(percent, 50, 200);
		}
	});
	add("give_extra_meal", [](Town *town) {
		if (!town->extra_meal_given && (int)town->stock["food"] >= town->get_extra_meal()) {
			town->give_extra_meal();
		}
	});
	add("raise_animal", [](Town *town, Place *pen, String kind) {
		if (pen && pen->node->get_kind() == "animal_pen" && Dictionary(Rules::get("herding")["animals"]).has(kind) && can(town, town->find_missing_to_raise(pen, kind))) {
			town->raise_animal(pen, kind);
		}
	});
	add("use_animal", [](Town *town, Place *pen, String kind) {
		if (pen && Dictionary(Rules::get("herding")["animals"]).has(kind)) {
			town->use_animal(pen, kind);
		}
	});
	add("keep_grown", [](Town *, Place *pen, bool keeps) {
		if (pen) {
			pen->keeps_grown = keeps;
		}
	});
	add("exchange", [](Town *town, String give, String take) {
		const auto is_resource = [](const String &name) { return std::any_of(std::begin(RESOURCES), std::end(RESOURCES), [&](const char *one) { return name == one; }); };
		if (is_resource(give) && is_resource(take) && give != take && can(town, town->find_missing_to_exchange(give, take))) {
			town->exchange(give, take);
		}
	});
	add("trade", [](Town *town, CreatureGroup *group, int number) {
		if (group && group->stage > 0 && number >= 0 && number < Town::get_trades(group).size()) {
			town->trade(group, number);
		}
	});
	return all;
}

} // namespace

Variant pack(const std::vector<Person *> &group) {
	PackedInt64Array numbers;
	for (const Person *person : group) {
		numbers.push_back(person->id);
	}
	return numbers;
}

Variant pack(const std::vector<Place *> &group) {
	PackedInt64Array numbers;
	for (const Place *place : group) {
		numbers.push_back(place->id);
	}
	return numbers;
}

Variant pack_enemies(const Town *town, const std::vector<Fighter *> &enemies) {
	PackedInt64Array numbers;
	for (Fighter *enemy : enemies) {
		if (!enemy) {
			continue;
		}
		const Person *person = enemy->as_person();
		const Place *place = enemy->as_place();
		const Creature *creature = enemy->as_creature();
		numbers.push_back(person ? 0 : place ? 1 : creature ? 2 : 3);
		numbers.push_back(person ? person->id : place ? place->id : creature ? find_number(town->creatures, creature) : find_number(town->dwellings, (const Dwelling *)enemy->as_dwelling()));
	}
	return numbers;
}

bool carry_out(Town *town, const Array &order) {
	static const std::map<String, Action> ACTIONS = make_actions();
	if (order.is_empty() || order[0].get_type() != Variant::STRING) {
		return false;
	}
	const auto action = ACTIONS.find(order[0]);
	return action != ACTIONS.end() && action->second(town, order);
}

void send(Town *town, const Array &order) {
	if (town->on_order) {
		town->on_order(order);
	} else if (!carry_out(town, order)) {
		ERR_PRINT("Not an order: " + String(order.is_empty() ? Variant() : order[0]));
	}
}

} // namespace orders
