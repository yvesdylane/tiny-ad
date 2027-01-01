#include "town/computer_player.h"
#include "town/town_check.h"
#include "rules/rules.h"
#include "town/town.h"

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>

using namespace godot;

namespace {

const double STEP = 0.1; // seconds. The game takes smaller ones.

std::vector<Person *> find(const Town *town, const PackedInt32Array &numbers) {
	std::vector<Person *> group;
	for (const int number : numbers) {
		group.push_back(town->people[number].get());
	}
	return group;
}

CreatureGroup *find_town(const Town *town, int number) {
	for (const std::unique_ptr<CreatureGroup> &group : town->groups) {
		if (group->stage != 0 && number-- == 0) {
			return group.get();
		}
	}
	return nullptr;
}

Dwelling *find_nearest(const Town *town, int number, const String &what, const Vector3 &from) {
	Dwelling *nearest = nullptr;
	for (const std::unique_ptr<Dwelling> &dwelling : town->dwellings) {
		if (dwelling->group == find_town(town, number) && dwelling->what == what && dwelling->health > 0 && (!nearest || dwelling->get_position().distance_to(from) < nearest->get_position().distance_to(from))) {
			nearest = dwelling.get();
		}
	}
	return nearest;
}

} // namespace

void TownCheck::begin(const String &start, const Dictionary &saved, const Dictionary &choice) {
	if (town) {
		town->ground->towns[0]->queue_free();
	}
	town = memnew(Town);
	add_child(town);
	town->begin(start, saved, choice);
	town->find_paths(); // the first frame does this in the game
}

Dictionary TownCheck::save() const {
	return town->save();
}

bool TownCheck::is_known(const Vector3 &place) const {
	return town->is_known(place);
}

void TownCheck::pass_days(double days) {
	for (double left = days * (double)Rules::data()["day_seconds"]; left > 0; left -= STEP) {
		town->advance(STEP);
	}
}

void TownCheck::change_side() {
	town = town->get_rival();
}

void TownCheck::set_computer(const String &level) {
	town->set_computer(level);
}

int64_t TownCheck::measure_state() const {
	return town->measure_state();
}

void TownCheck::attack_rival(const PackedInt32Array &group, int person, int place) {
	const Town *other = town->get_rival();
	town->attack(find(town, group), { person >= 0 ? (Fighter *)other->people[person].get() : other->places[place].get() });
}

void TownCheck::set_field(const String &field, int level, double percent) {
	town->fields[field] = Array::make(level, percent);
	town->studied.erase(field);
	town->update_technology();
}

void TownCheck::raise_field(const String &field, double points) {
	town->raise_field(field, points);
}

void TownCheck::set_person(int number, const Dictionary &values) {
	Person *person = town->people[number].get();
	person->title = values.get("name", person->title);
	person->skills.merge(values.get("skills", Dictionary()), true);
	const Array stats = values.get("stats", Array());
	for (int i = 0; i < stats.size(); i++) {
		person->stats[i] = stats[i];
	}
}

void TownCheck::set_task(const PackedInt32Array &group, const String &task) {
	town->set_task(find(town, group), task);
}

void TownCheck::send(const PackedInt32Array &group, int place) {
	town->send(find(town, group), nullptr, town->places[place].get());
}

void TownCheck::send_to_source(const PackedInt32Array &group, const String &name) {
	for (const std::unique_ptr<Source> &source : town->sources) {
		if (String(source->node->get_name()) == name) {
			town->send(find(town, group), source.get(), nullptr);
			return;
		}
	}
}

void TownCheck::gather(const PackedInt32Array &group, const Vector3 &goal) {
	town->gather(find(town, group), goal);
}

void TownCheck::patrol(const PackedInt32Array &group, const Vector3 &goal) {
	town->patrol(find(town, group), goal);
}

void TownCheck::patrol_wall(const PackedInt32Array &group, int place, bool later) {
	town->patrol_wall(find(town, group), town->places[place].get(), later);
}

Array TownCheck::look_at_wall(int place) const {
	return Array::make(town->count_wall_guards(town->places[place].get()), town->get_wall_room(town->places[place].get()));
}

void TownCheck::send_to_school(int number, int days) {
	town->send_to_school(town->people[number].get(), days);
}

void TownCheck::call_back(int number) {
	town->call_back(town->people[number].get());
}

int TownCheck::form_unit(const String &line, const PackedInt32Array &group) {
	town->form_unit(line, find(town, group));
	return town->units.size() - 1;
}

void TownCheck::join(const PackedInt32Array &group, int unit) {
	town->join(find(town, group), town->units[unit].get());
}

void TownCheck::leave_units(const PackedInt32Array &group) {
	town->leave_units(find(town, group));
}

void TownCheck::set_path(int unit, int path) {
	town->set_path(town->units[unit].get(), path);
}

void TownCheck::train(const PackedInt32Array &group) {
	town->train(find(town, group));
}

void TownCheck::set_auto_school(const String &field, bool goes) {
	town->set_auto_school(field, goes);
}

String TownCheck::build(const String &kind, const Vector3 &position, int level, bool finish) {
	String missing = town->is_known(kind) ? town->find_missing_level(Rules::get_building(kind).get("needs", Dictionary())) : String("Unknown");
	missing = missing.is_empty() ? town->find_level_lock(kind, level) : missing;
	missing = missing.is_empty() ? town->find_missing(town->get_build_cost(kind, Building::WALL_LENGTH, false, level)) : missing;
	missing = missing.is_empty() && !town->is_free(kind, position, 0) ? String("In the way") : missing;
	if (missing.is_empty()) {
		Place *place = town->build(kind, position, 0, {}, Building::WALL_LENGTH, level);
		if (finish) {
			town->finish_building(place);
		}
	}
	return missing;
}

String TownCheck::draw(const String &kind, const Vector3 &from, const Vector3 &to, bool finish) {
	const std::vector<WallPiece> pieces = town->plan_wall(from, to);
	for (const WallPiece &piece : pieces) {
		if (!town->is_free(kind, piece.place, piece.turn, piece.length)) {
			return "In the way";
		}
	}
	String missing = town->find_missing_level(Rules::get_building(kind).get("needs", Dictionary()));
	missing = missing.is_empty() ? town->find_missing(town->get_wall_cost(kind, pieces)) : missing;
	if (missing.is_empty()) {
		const size_t before = town->places.size();
		town->build_wall(kind, pieces, {});
		for (size_t i = before; finish && i < town->places.size(); i++) {
			town->finish_building(town->places[i].get());
		}
	}
	return missing;
}

String TownCheck::exchange(const String &give, const String &take) {
	const String missing = town->find_missing_to_exchange(give, take);
	town->exchange(give, take);
	return missing;
}

String TownCheck::raise(int number, const String &kind) {
	Place *pen = town->places[number].get();
	if (town->paths_changed) {
		town->find_paths(); // and the pastures
	}
	const String missing = town->find_missing_to_raise(pen, kind);
	if (missing.is_empty()) {
		town->raise_animal(pen, kind);
	}
	return missing;
}

void TownCheck::add_book(const String &book, const Vector3 &position) {
	town->add_book(book, position);
}

void TownCheck::fetch(const PackedInt32Array &group, const Vector3 &position) {
	for (const std::unique_ptr<Source> &source : town->sources) {
		if (!source->book.is_empty() && source->amount > 0 && source->node->get_position().distance_to(position) < 0.5) {
			town->send(find(town, group), source.get(), nullptr);
			return;
		}
	}
}

String TownCheck::read(const String &book) {
	const String missing = town->find_missing_to_read(book);
	town->read(book);
	return missing;
}

void TownCheck::set_gate_order(int place, int order) {
	town->set_gate_order(town->places[place].get(), GateOrder(order));
}

void TownCheck::bring_enemy(const String &kind, const Vector3 &position, int victim) {
	town->groups.push_back(std::make_unique<CreatureGroup>());
	CreatureGroup *group = town->groups.back().get();
	group->kind = kind;
	group->home = town->people[victim]->get_position(); // so that it never goes too far
	Creature *creature = town->add_creature(group, 1, false);
	creature->node->set_position(position);
	town->enrage(creature, town->people[victim].get());
}

void TownCheck::fight_together(const PackedInt32Array &numbers, const Dictionary &what) {
	const std::vector<Person *> group = find(town, numbers);
	if (what.has("behaviour")) {
		town->set_behaviour(group, what["behaviour"]);
	}
	if (what.has("plan")) {
		town->set_plan(group, what["plan"]);
	}
	if (what.has("on_call")) {
		town->set_on_call(group, what["on_call"]);
	}
	if (what.has("role")) {
		town->set_role(group, what["role"]);
	}
	if (what.has("formation")) {
		town->set_formation(group, what["formation"]);
	}
}

void TownCheck::march(const PackedInt32Array &group, const Vector3 &goal, bool drawn, float turn, float width) {
	town->march(find(town, group), goal, drawn, turn, width);
}

void TownCheck::fall_back(const PackedInt32Array &group) {
	town->fall_back(find(town, group));
}

void TownCheck::back_to_work(const PackedInt32Array &group) {
	town->back_to_work(find(town, group));
}

static Creature *find_kind(const Town *town, const String &kind, const Vector3 &from) {
	Creature *nearest = nullptr;
	for (const std::unique_ptr<Creature> &one : town->creatures) {
		if (one->is_alive() && one->kind->id == kind && (!nearest || one->get_position().distance_to(from) < nearest->get_position().distance_to(from))) {
			nearest = one.get();
		}
	}
	return nearest;
}

void TownCheck::attack_kind(const PackedInt32Array &numbers, const String &kind) {
	const std::vector<Person *> group = find(town, numbers);
	town->attack(group, { find_kind(town, kind, group[0]->get_position()) });
}

double TownCheck::compare(const PackedInt32Array &numbers, const String &kind) const {
	const std::vector<Person *> group = find(town, numbers);
	return town->compare(group, find_kind(town, kind, group[0]->get_position()));
}

void TownCheck::set_alarm(int level) {
	town->set_alarm(level);
}

void TownCheck::strike_person(int number, const Vector3 &from, const String &weapon, double points) {
	bring_enemy("orc", from, number);
	Hit hit;
	hit.weapon = weapon;
	hit.points = points;
	town->hurt(town->people[number].get(), hit, town->creatures.back().get());
	town->creatures.back()->health = 0;
	town->creatures.back()->stage = Creature::DEAD;
}

void TownCheck::turn_person(int number, float turn) {
	town->people[number]->node->set_rotation(Vector3(0, turn, 0));
}

String TownCheck::make_machine(int workshop, const String &kind, bool finish) {
	Place *at = town->places[workshop].get();
	const String missing = town->find_missing_to_make(at, kind);
	Place *machine = missing.is_empty() ? town->make_machine(at, kind) : nullptr;
	if (machine && finish) {
		town->finish_building(machine);
	}
	return missing.is_empty() && !machine ? String("No room") : missing;
}

void TownCheck::drive(int place, const Vector3 &goal, int creature) {
	Creature *target = nullptr;
	for (const std::unique_ptr<Creature> &one : town->creatures) {
		if (one->is_alive() && creature-- == 0) {
			target = one.get();
		}
	}
	town->drive({ town->places[place].get() }, goal, target);
}

bool TownCheck::is_mine(const Vector3 &position) const {
	return town->territory.has(position);
}

bool TownCheck::is_enclosed() {
	town->find_paths();
	return town->has_ring();
}

bool TownCheck::can_walk(const Vector3 &from, const Vector3 &to) {
	town->find_paths();
	const std::vector<Vector3> way = town->paths.find(from, to);
	return !way.empty() && way.back().distance_to(to) < 4;
}

void TownCheck::add_herd(const String &kind, int count, const Vector3 &position) {
	town->groups.push_back(std::make_unique<CreatureGroup>());
	CreatureGroup *group = town->groups.back().get();
	group->kind = kind;
	group->home = position;
	for (int i = 0; i < count; i++) {
		town->add_creature(group, 1, false)->node->set_position(position + Vector3(i * 2, 0, 0));
	}
}

void TownCheck::kill_scouts() {
	Hit hit;
	hit.points = 1e6;
	for (const std::unique_ptr<Creature> &one : town->creatures) {
		if (one->stage == Creature::SCOUTING) {
			town->hurt(one.get(), hit, nullptr);
		}
	}
}

void TownCheck::set_on(const String &kind, const String &other) {
	Creature *first = nullptr, *second = nullptr;
	for (const std::unique_ptr<Creature> &one : town->creatures) {
		first = !first && one->is_alive() && one->kind->id == kind ? one.get() : first;
		second = !second && one->is_alive() && one->kind->id == other ? one.get() : second;
	}
	town->enrage(first, second);
}

void TownCheck::throw_rock(int victim) {
	bring_enemy("stone_giant", town->people[victim]->get_position() + Vector3(0, 0, 20), victim);
	Creature *giant = town->creatures.back().get();
	for (const Ability *ability : giant->kind->abilities) {
		if (ability->id == "ore_throw") {
			town->throw_rock(giant, ability);
		}
	}
	giant->health = 0; // so that only the rock hurts
	giant->stage = Creature::DEAD;
}

void TownCheck::clear_enemies() {
	for (const std::unique_ptr<Creature> &creature : town->creatures) {
		creature->health = 0;
		creature->source->amount = 0;
	}
}

void TownCheck::add_monster_town(const String &kind, int stage, const Vector3 &position) {
	town->groups.push_back(std::make_unique<CreatureGroup>());
	CreatureGroup *group = town->groups.back().get();
	group->kind = kind;
	group->home = position;
	group->stage = stage;
	group->grows = 1000;
	town->build_monster_town(group);
	town->find_paths();
	while (town->count_alive(group) < (stage == 1 ? 8 : stage == 2 ? 20 : 50)) {
		town->bear(group);
	}
	town->crown(group);
}

void TownCheck::thin_out(int number, int left) {
	CreatureGroup *group = find_town(town, number);
	if (Creature *chief = town->find_chief(group)) {
		town->vanish(chief);
	}
	for (const std::unique_ptr<Creature> &creature : town->creatures) {
		if (creature->group == group && creature->is_alive() && town->count_alive(group) > left) {
			town->vanish(creature.get());
		}
	}
}

void TownCheck::strike(int number, const String &what, const String &weapon, double points) {
	Hit hit;
	hit.weapon = weapon;
	hit.points = points;
	std::vector<Dwelling *> struck;
	for (const std::unique_ptr<Dwelling> &dwelling : town->dwellings) {
		if (dwelling->group == find_town(town, number) && dwelling->what == what && dwelling->health > 0) {
			struck.push_back(dwelling.get());
		}
	}
	for (Dwelling *dwelling : struck) {
		town->hurt(dwelling, hit, nullptr);
	}
}

void TownCheck::hit(const String &weapon, double points) {
	Hit hit;
	hit.weapon = weapon;
	hit.points = points;
	for (const std::unique_ptr<Creature> &creature : town->creatures) {
		if (creature->is_alive()) {
			town->hurt(creature.get(), hit, nullptr);
			return;
		}
	}
}

void TownCheck::attack(const PackedInt32Array &group, int number, const String &what) {
	town->attack(find(town, group), { find_nearest(town, number, what, town->people[group[0]]->get_position()) });
}

void TownCheck::besiege(int machine, int number, const String &what) {
	Place *place = town->places[machine].get();
	Dwelling *goal = find_nearest(town, number, what, place->node->get_position());
	town->drive({ place }, goal->get_position(), goal);
}

void TownCheck::raid(int number) {
	town->send_raid(find_town(town, number));
}

void TownCheck::hit_raiders(double points) {
	Hit hit;
	hit.points = points;
	for (const std::unique_ptr<Creature> &one : town->creatures) {
		if (one->is_alive() && town->find_invasion(one.get())) {
			town->hurt(one.get(), hit, nullptr);
		}
	}
}

void TownCheck::trade(int number, int offer) {
	town->trade(find_town(town, number), offer);
}

void TownCheck::place_person(int number, const Vector3 &position) {
	Person *person = town->people[number].get();
	person->node->set_position(position);
}

void TownCheck::kill(int number) {
	town->die(town->people[number].get(), "someone died");
}

String TownCheck::upgrade(int number, bool finish) {
	Place *place = town->places[number].get();
	String missing = town->find_upgrade_lock(place);
	missing = missing.is_empty() ? town->find_missing(town->get_upgrade_cost(place)) : missing;
	if (missing.is_empty()) {
		town->start_upgrade(place);
		if (finish) {
			town->finish_building(place);
		}
	}
	return missing;
}

String TownCheck::move(int number, const Vector3 &position, bool finish) {
	Place *place = town->places[number].get();
	const String missing = town->find_missing_to_move(place);
	if (missing.is_empty()) {
		town->move(place, position, 0);
		if (finish) {
			town->finish_building(place);
		}
	}
	return missing;
}

void TownCheck::remove(int place, bool lost) {
	town->remove(town->places[place].get(), lost);
}

String TownCheck::order(const String &kind, int level) {
	const Place *forge = town->find_forge();
	const Item item = { kind, level };
	const String missing = forge ? town->find_missing_to_make(item, forge) : String("Needs a forge");
	if (missing.is_empty()) {
		town->order(item);
	}
	return missing;
}

String TownCheck::upgrade_item(int number) {
	Person *person = town->people[number].get();
	const String missing = town->find_missing_to_upgrade(person);
	town->upgrade_item(person);
	return missing;
}

void TownCheck::damage(int number, double points) {
	town->damage(town->places[number].get(), points);
}

Dictionary TownCheck::look() const {
	Dictionary seen;
	seen["effects"] = town->effects;
	seen["general"] = town->general_level;
	seen["known"] = town->exploration.get_known_share();
	int visible = 0;
	for (const std::unique_ptr<Creature> &creature : town->creatures) {
		visible += creature->is_alive() && creature->node->is_visible();
	}
	seen["in_view"] = Array::make(visible, (int)town->creatures.size()); // creatures, and how many there are
	seen["paved"] = town->paved_share;
	Dictionary mood;
	for (const char *part : { "food", "battles", "defences", "army", "economy", "losses", "administrator", "religion", "decorations" }) {
		mood[part] = town->get_morale_part(part);
	}
	seen["mood"] = mood;
	seen["power"] = Array::make(town->measure_power(true), town->measure_power(false));
	seen["speed"] = town->people.empty() ? 0.0 : town->get_speed(town->people[0].get());
	const Place *forge = town->find_forge();
	seen["forge"] = forge ? forge->node->get_kind() : String();
	seen["item_bonus"] = town->get_item_bonus();
	Array people;
	for (const std::unique_ptr<Person> &person : town->people) {
		Dictionary entry;
		entry["stage"] = person->stage;
		entry["inside"] = person->inside;
		entry["position"] = person->get_position();
		entry["on_wall"] = Town::stands_on_wall(person.get());
		entry["source"] = person->source ? String(person->source->node->get_name()) : String();
		entry["delivers"] = person->delivering && !person->gathering;
		entry["load"] = person->load_amount;
		entry["at"] = person->place ? person->place->node->get_kind() : String();
		entry["does"] = town->describe(person.get());
		entry["trouble"] = person->trouble;
		entry["held"] = person->held.save();
		entry["armour"] = person->armour.save();
		entry["stops"] = town->get_armour(person.get());
		entry["damage"] = town->get_damage(person.get(), person->get_weapon());
		entry["reach"] = town->get_reach(person.get(), person->get_weapon());
		entry["speed"] = town->get_speed(person.get());
		entry["formed"] = person->formed;
		entry["spot"] = person->spot;
		entry["walled"] = person->walled;
		entry["health"] = person->health;
		entry["turn"] = person->node->get_rotation().y;
		entry["role"] = Town::get_role(person.get());
		people.push_back(entry);
	}
	seen["people"] = people;
	seen["room"] = town->get_room();
	Array pens;
	for (const std::unique_ptr<Place> &place : town->places) {
		if (place->node->get_kind() == "animal_pen") {
			pens.push_back(Array::make(place->count_animals(), town->get_pen_room(place.get()), town->get_care(place.get()), (int)place->pasture.size()));
		}
	}
	seen["pens"] = pens; // animals, room, care, pasture
	Array lying;
	for (const std::unique_ptr<Source> &source : town->sources) {
		if (!source->book.is_empty() && source->amount > 0) {
			lying.push_back(Array::make(source->book, source->node->get_position(), town->territory.has(source->node->get_position())));
		}
	}
	seen["lying_books"] = lying; // which, where, and whether the place is yours
	Array gates, towers;
	for (const std::unique_ptr<Place> &place : town->places) {
		if (place->node->get_kind() == "gate") {
			gates.push_back(place->shut);
		} else if (Rules::get_building(place->node->get_kind()).has("shoots")) {
			towers.push_back(Array::make(place->node->get_kind(), (int)town->get_inside(place.get()).size(), town->count_archers(place.get()), town->get_tower_reach(place.get()), town->get_health(place.get())));
		}
	}
	seen["gates"] = gates; // whether they are shut
	seen["towers"] = towers; // kind, people, archers, reach, health
	seen["under_attack"] = town->under_attack;
	seen["alarm"] = town->get_alarm();
	seen["ring"] = town->has_ring();
	seen["arrows"] = (int)town->arrows.size();
	Array enemies;
	for (const std::unique_ptr<Creature> &creature : town->creatures) {
		if (creature->is_alive()) {
			enemies.push_back(Array::make(creature->kind->id, creature->get_position(), creature->health, creature->stage, creature->get_stat(Fighter::STRENGTH), creature->get_stat(Fighter::DEFENCE)));
		}
	}
	seen["creatures"] = enemies;
	int bodies = 0;
	for (const std::unique_ptr<Person> &person : town->dead) {
		bodies += person->node->is_visible();
	}
	seen["bodies"] = bodies; // of people
	seen["carcasses"] = (int)std::count_if(town->creatures.begin(), town->creatures.end(), [](const std::unique_ptr<Creature> &one) { return !one->is_alive() && one->source->amount > 0; });
	Array towns;
	for (const std::unique_ptr<CreatureGroup> &group : town->groups) {
		if (group->stage != 0) {
			Dictionary entry, standing;
			entry["kind"] = group->kind;
			entry["stage"] = group->stage;
			entry["home"] = group->home;
			entry["loyalty"] = group->loyalty;
			entry["hoard"] = group->hoard;
			entry["found"] = group->found; // whether they know the town
			entry["seen"] = (int)group->seen.size();
			entry["alive"] = town->count_alive(group.get());
			entry["chief"] = town->find_chief(group.get()) != nullptr;
			entry["away"] = (int)std::count_if(town->creatures.begin(), town->creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->group->base == group.get() && creature->is_alive(); });
			double health = 0;
			for (const std::unique_ptr<Dwelling> &dwelling : town->dwellings) {
				if (dwelling->group == group.get() && dwelling->health > 0) {
					standing[dwelling->what] = (int)standing.get(dwelling->what, 0) + 1;
					health += dwelling->health;
				}
			}
			entry["standing"] = standing;
			entry["health"] = health;
			towns.push_back(entry);
		}
	}
	seen["begins"] = town->get_beginning();
	if (town->computer) {
		seen["attacks"] = town->computer->count_attacks();
	}
	seen["stock"] = town->stock;
	seen["room_left"] = town->get_room() - town->count_people();
	seen["beaten"] = town->is_beaten();
	Array sources;
	for (const std::unique_ptr<Source> &source : town->sources) {
		if (!source->creature && source->book.is_empty()) {
			sources.push_back(source->node->get_position());
		}
	}
	seen["sources"] = sources; // what stands or lies on the land
	Array places;
	for (const std::unique_ptr<Place> &place : town->places) {
		if (!place->gone) {
			places.push_back(Array::make(place->node->get_kind(), place->node->get_position(), town->get_health_share(place.get()), place->built));
		}
	}
	seen["places"] = places; // kind, position, health, built
	seen["monster_towns"] = towns;
	Array news;
	for (const Notice &notice : town->notices) {
		news.push_back(notice.text);
	}
	seen["news"] = news;
	return seen;
}

void TownCheck::_bind_methods() {
	ClassDB::bind_method(D_METHOD("change_side"), &TownCheck::change_side);
	ClassDB::bind_method(D_METHOD("set_computer", "level"), &TownCheck::set_computer);
	ClassDB::bind_method(D_METHOD("measure_state"), &TownCheck::measure_state);
	ClassDB::bind_method(D_METHOD("attack_rival", "group", "person", "place"), &TownCheck::attack_rival);
	ClassDB::bind_method(D_METHOD("begin", "start", "saved", "choice"), &TownCheck::begin, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("save"), &TownCheck::save);
	ClassDB::bind_method(D_METHOD("is_known", "place"), &TownCheck::is_known);
	ClassDB::bind_method(D_METHOD("pass_days", "days"), &TownCheck::pass_days);
	ClassDB::bind_method(D_METHOD("set_field", "field", "level", "percent"), &TownCheck::set_field);
	ClassDB::bind_method(D_METHOD("raise_field", "field", "points"), &TownCheck::raise_field);
	ClassDB::bind_method(D_METHOD("set_person", "number", "values"), &TownCheck::set_person);
	ClassDB::bind_method(D_METHOD("set_task", "group", "task"), &TownCheck::set_task);
	ClassDB::bind_method(D_METHOD("send", "group", "place"), &TownCheck::send);
	ClassDB::bind_method(D_METHOD("send_to_source", "group", "name"), &TownCheck::send_to_source);
	ClassDB::bind_method(D_METHOD("gather", "group", "goal"), &TownCheck::gather);
	ClassDB::bind_method(D_METHOD("patrol", "group", "goal"), &TownCheck::patrol);
	ClassDB::bind_method(D_METHOD("patrol_wall", "group", "place", "later"), &TownCheck::patrol_wall);
	ClassDB::bind_method(D_METHOD("look_at_wall", "place"), &TownCheck::look_at_wall);
	ClassDB::bind_method(D_METHOD("send_to_school", "number", "days"), &TownCheck::send_to_school);
	ClassDB::bind_method(D_METHOD("call_back", "number"), &TownCheck::call_back);
	ClassDB::bind_method(D_METHOD("form_unit", "line", "group"), &TownCheck::form_unit);
	ClassDB::bind_method(D_METHOD("join", "group", "unit"), &TownCheck::join);
	ClassDB::bind_method(D_METHOD("leave_units", "group"), &TownCheck::leave_units);
	ClassDB::bind_method(D_METHOD("set_path", "unit", "path"), &TownCheck::set_path);
	ClassDB::bind_method(D_METHOD("train", "group"), &TownCheck::train);
	ClassDB::bind_method(D_METHOD("set_auto_school", "field", "goes"), &TownCheck::set_auto_school);
	ClassDB::bind_method(D_METHOD("build", "kind", "position", "level", "finish"), &TownCheck::build);
	ClassDB::bind_method(D_METHOD("draw", "kind", "from", "to", "finish"), &TownCheck::draw);
	ClassDB::bind_method(D_METHOD("exchange", "give", "take"), &TownCheck::exchange);
	ClassDB::bind_method(D_METHOD("raise", "place", "kind"), &TownCheck::raise);
	ClassDB::bind_method(D_METHOD("add_book", "book", "position"), &TownCheck::add_book);
	ClassDB::bind_method(D_METHOD("fetch", "group", "position"), &TownCheck::fetch);
	ClassDB::bind_method(D_METHOD("read", "book"), &TownCheck::read);
	ClassDB::bind_method(D_METHOD("set_gate_order", "place", "order"), &TownCheck::set_gate_order);
	ClassDB::bind_method(D_METHOD("bring_enemy", "kind", "position", "victim"), &TownCheck::bring_enemy);
	ClassDB::bind_method(D_METHOD("make_machine", "workshop", "kind", "finish"), &TownCheck::make_machine);
	ClassDB::bind_method(D_METHOD("drive", "place", "goal", "creature"), &TownCheck::drive);
	ClassDB::bind_method(D_METHOD("clear_enemies"), &TownCheck::clear_enemies);
	ClassDB::bind_method(D_METHOD("fight_together", "group", "what"), &TownCheck::fight_together);
	ClassDB::bind_method(D_METHOD("march", "group", "goal", "drawn", "turn", "width"), &TownCheck::march, DEFVAL(false), DEFVAL(0), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("fall_back", "group"), &TownCheck::fall_back);
	ClassDB::bind_method(D_METHOD("back_to_work", "group"), &TownCheck::back_to_work);
	ClassDB::bind_method(D_METHOD("attack_kind", "group", "kind"), &TownCheck::attack_kind);
	ClassDB::bind_method(D_METHOD("compare", "group", "kind"), &TownCheck::compare);
	ClassDB::bind_method(D_METHOD("set_alarm", "level"), &TownCheck::set_alarm);
	ClassDB::bind_method(D_METHOD("strike_person", "number", "from", "weapon", "points"), &TownCheck::strike_person);
	ClassDB::bind_method(D_METHOD("turn_person", "number", "turn"), &TownCheck::turn_person);
	ClassDB::bind_method(D_METHOD("is_mine", "position"), &TownCheck::is_mine);
	ClassDB::bind_method(D_METHOD("add_herd", "kind", "count", "position"), &TownCheck::add_herd);
	ClassDB::bind_method(D_METHOD("kill_scouts"), &TownCheck::kill_scouts);
	ClassDB::bind_method(D_METHOD("set_on", "kind", "other"), &TownCheck::set_on);
	ClassDB::bind_method(D_METHOD("throw_rock", "victim"), &TownCheck::throw_rock);
	ClassDB::bind_method(D_METHOD("add_monster_town", "kind", "stage", "position"), &TownCheck::add_monster_town);
	ClassDB::bind_method(D_METHOD("is_enclosed"), &TownCheck::is_enclosed);
	ClassDB::bind_method(D_METHOD("can_walk", "from", "to"), &TownCheck::can_walk);
	ClassDB::bind_method(D_METHOD("thin_out", "town", "left"), &TownCheck::thin_out);
	ClassDB::bind_method(D_METHOD("strike", "town", "what", "weapon", "points"), &TownCheck::strike);
	ClassDB::bind_method(D_METHOD("hit", "weapon", "points"), &TownCheck::hit);
	ClassDB::bind_method(D_METHOD("attack", "group", "town", "what"), &TownCheck::attack);
	ClassDB::bind_method(D_METHOD("besiege", "machine", "town", "what"), &TownCheck::besiege);
	ClassDB::bind_method(D_METHOD("raid", "town"), &TownCheck::raid);
	ClassDB::bind_method(D_METHOD("hit_raiders", "points"), &TownCheck::hit_raiders);
	ClassDB::bind_method(D_METHOD("trade", "town", "offer"), &TownCheck::trade);
	ClassDB::bind_method(D_METHOD("place_person", "number", "position"), &TownCheck::place_person);
	ClassDB::bind_method(D_METHOD("kill", "number"), &TownCheck::kill);
	ClassDB::bind_method(D_METHOD("upgrade", "place", "finish"), &TownCheck::upgrade);
	ClassDB::bind_method(D_METHOD("move", "place", "position", "finish"), &TownCheck::move);
	ClassDB::bind_method(D_METHOD("remove", "place", "lost"), &TownCheck::remove);
	ClassDB::bind_method(D_METHOD("order", "kind", "level"), &TownCheck::order);
	ClassDB::bind_method(D_METHOD("upgrade_item", "number"), &TownCheck::upgrade_item);
	ClassDB::bind_method(D_METHOD("damage", "place", "points"), &TownCheck::damage);
	ClassDB::bind_method(D_METHOD("look"), &TownCheck::look);
}
