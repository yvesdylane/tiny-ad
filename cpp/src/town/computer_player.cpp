#include "town/computer_player.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP(0, 1, 0);

double get_now(const Town *town) {
	return town->day + town->day_time;
}

bool is_busy_fighting(const Person *person) {
	return person->enemy && person->enemy->can_be_hurt();
}

} // namespace

ComputerPlayer::ComputerPlayer(Town *town, const String &level) :
		town(town), level(level), rules(Rules::get("computer")) {
	own = Dictionary(rules["levels"]).get(level, Dictionary());
	next_attack = own["first_attack"];
}

void ComputerPlayer::advance(double delta) {
	if ((waits -= delta) <= 0) {
		waits = own["thinks"];
		if (!town->is_beaten()) {
			think();
		}
	}
}

void ComputerPlayer::think() {
	defend();
	march();
	look_after_sites();
	build();
	recruit();
	call_up();
	forge();
	send_to_work();
}

// The town

std::vector<Person *> ComputerPlayer::get_workers() const {
	std::vector<Person *> workers;
	for (const std::unique_ptr<Person> &person : town->people) {
		if (!person->unit && !person->is_soldier()) {
			workers.push_back(person.get());
		}
	}
	return workers;
}

std::vector<Person *> ComputerPlayer::get_army() const {
	std::vector<Person *> army;
	for (const std::unique_ptr<Person> &person : town->people) {
		if (person->unit || person->is_soldier()) {
			army.push_back(person.get());
		}
	}
	return army;
}

int ComputerPlayer::count_places(const String &kind, int least) const {
	return std::count_if(town->places.begin(), town->places.end(), [&](const std::unique_ptr<Place> &place) { return !place->gone && place->node->get_kind() == kind && place->node->get_level() >= least; });
}

/// The first people only work, so that the town can feed soldiers.
double ComputerPlayer::get_wanted_army() const {
	return MAX(town->count_people() - (int)rules["first_workers"], 0) * (double)own["army"];
}

void ComputerPlayer::recruit() {
	int coming = 0;
	for (const std::unique_ptr<Recruit> &one : town->recruits) {
		coming += one->count;
	}
	const int all = town->count_people() + coming;
	if (coming >= (int)own["recruits"] || all >= MIN(town->get_room(), (int)own["people"])) {
		return;
	}
	if (const Array food = Rules::data()["recruits"]; (int)town->stock["food"] < (int)Dictionary(food[0])["food"] + town->count_people() * (int)rules["spare_days"]) {
		return; // nobody should go hungry for it
	}
	const double army = get_army().size();
	for (const std::unique_ptr<Place> &place : town->places) {
		const String kind = place->node->get_kind();
		if (!place->built || place->gone || (kind != "town_centre" && kind != "barracks")) {
			continue;
		}
		if (std::any_of(town->recruits.begin(), town->recruits.end(), [&](const std::unique_ptr<Recruit> &one) { return one->at == place.get(); })) {
			continue;
		}
		if (kind == "barracks" && army >= get_wanted_army()) {
			continue;
		}
		const Dictionary next = Array(Rules::data()[kind == "barracks" ? "soldiers" : "recruits"])[0];
		if (town->find_recruit_lock(next).is_empty() && town->find_missing(Town::get_recruit_cost(next)).is_empty()) {
			town->start_recruit(next, place.get());
			return;
		}
	}
}

/// Whoever has nothing to do goes where the fewest are, for what the town needs.
void ComputerPlayer::send_to_work() {
	const Dictionary work = rules["work"], keeps = rules["keeps"];
	const Array tasks = work.keys();
	std::vector<Person *> free;
	std::vector<double> wanted, there;
	double all = 0;
	for (int i = 0; i < tasks.size(); i++) {
		const String task = tasks[i];
		double part = work[task];
		const Array brings = Dictionary(rules["brings"])[task];
		double need = 0; // from little, with full stores, to twice as much
		for (int k = 0; k < brings.size(); k++) {
			const String what = brings[k];
			const double enough = (double)keeps[what] + (what == "food" ? town->count_people() * (int)rules["spare_days"] : 0);
			need += (lacks.has(what) ? 2.0 : CLAMP(2 - 1.7 * (int)town->stock[what] / enough, 0.3, 2.0)) / brings.size();
		}
		part *= need;
		wanted.push_back(part);
		there.push_back(0);
		all += part;
	}
	int workers = 0;
	for (Person *person : get_workers()) {
		const int number = tasks.find(person->task);
		if (person->task == "forge" && town->orders.empty()) { // nothing to forge
			free.push_back(person);
			workers++;
		} else if (number >= 0 && person->trouble.is_empty()) {
			there[number]++;
			workers++;
		} else if ((person->is_idle() || (number >= 0 && !person->trouble.is_empty())) && !person->gathering) {
			free.push_back(person);
			workers++;
		}
	}
	const auto get_need = [&](int i) { return wanted[i] / all * workers - there[i]; };
	const auto find_most = [&](const String &except) {
		int most = -1;
		for (int i = 0; i < tasks.size(); i++) {
			if (String(tasks[i]) != except && (most < 0 || get_need(i) > get_need(most))) {
				most = i;
			}
		}
		return most;
	};
	if (free.empty()) { // one changes their work when it is far from right
		const int most = find_most("");
		for (Person *person : get_workers()) {
			const int number = tasks.find(person->task);
			if (number >= 0 && person->trouble.is_empty() && person->load_amount == 0 && person->earlier_task.is_empty() && person->title == "Citizen" && get_need(most) > 1.5 && get_need(number) < -1.5) {
				free.push_back(person);
				there[number]--;
				break;
			}
		}
	}
	for (Person *person : free) {
		const int most = find_most(person->trouble.is_empty() ? String() : person->task);
		there[most]++;
		if (person->task != String(tasks[most])) {
			town->set_task({ person }, tasks[most], nullptr, nullptr, false);
		}
	}
	if (town->has_building("school") && town->count_working("study") < (int)own["scholars"] && workers > 8) {
		for (Person *person : get_workers()) {
			if (person->task == "farm" || person->task == "wood") {
				town->set_task({ person }, "study", nullptr, nullptr, false);
				break;
			}
		}
	}
}

std::vector<Person *> ComputerPlayer::choose_builders(int count) const {
	std::vector<Person *> able;
	for (Person *person : get_workers()) {
		if (person->task != "build" && person->task != "forge" && person->school_days <= 0 && !person->runs && !person->enemy) {
			able.push_back(person);
		}
	}
	std::stable_sort(able.begin(), able.end(), [](const Person *a, const Person *b) {
		const auto get_worth = [](const Person *person) { return person->get_skill_level("building") + (person->is_idle() ? 3 : 0); };
		return get_worth(a) > get_worth(b);
	});
	able.resize(MIN(able.size(), (size_t)count));
	return able;
}

/// Sites and damaged buildings that nobody works at.
void ComputerPlayer::look_after_sites() {
	if (town->is_under_attack()) {
		return;
	}
	for (const std::unique_ptr<Place> &place : town->places) {
		if (place->gone || !(place->needs_builders() || (place->needs_work() && town->get_health_share(place.get()) < 0.9))) {
			continue;
		}
		if (std::any_of(town->people.begin(), town->people.end(), [&](const std::unique_ptr<Person> &person) { return person->task == "build" && (person->place == place.get() || person->chosen_place == place.get()); })) {
			continue;
		}
		if (const std::vector<Person *> group = choose_builders(1); !group.empty()) {
			town->send(group, nullptr, place.get());
		}
		return;
	}
}

void ComputerPlayer::build() {
	lacks.clear();
	const int sites = std::count_if(town->places.begin(), town->places.end(), [](const std::unique_ptr<Place> &place) { return place->needs_builders(); });
	if (sites >= (int)own["sites"]) {
		return;
	}
	const int room = town->get_room() - town->count_people(), farmers = town->count_working("farm");
	const bool has_house = std::any_of(town->places.begin(), town->places.end(), [](const std::unique_ptr<Place> &place) { return place->needs_builders() && place->node->get_kind() == "house"; });
	if (town->has_building("town_centre")) {
		if (room <= (int)rules["spare_room"] && !has_house && town->get_room() < (int)own["people"] && build_one("house")) {
			return;
		}
		if (farmers >= count_places("field") * (int)rules["farmers"] && build_one("field")) {
			return;
		}
	}
	const Array plan = rules["plan"];
	for (int i = 0; i < plan.size(); i++) {
		const Array step = plan[i]; // kind, how many, level
		const int level = step.size() > 2 ? (int)step[2] : 1;
		if (town->count_people() < (i + 1) * (double)rules["people_per_step"]) {
			return; // people first, they earn the rest
		}
		if (count_places(step[0], level) >= (int)step[1]) {
			continue;
		}
		if (level > 1 ? upgrade_one(step[0], level) : build_one(step[0])) {
			return;
		}
	}
}

/// Returns true when it is being built, or the town saves for it.
bool ComputerPlayer::build_one(const String &kind) {
	if (!town->find_building_lock(kind).is_empty()) {
		return false;
	}
	const Dictionary cost = town->get_build_cost(kind);
	const Array names = cost.keys();
	for (int i = 0; i < names.size(); i++) {
		if ((int)cost[names[i]] > town->get_space(names[i])) {
			return false; // it can never save so much
		}
	}
	if (!town->find_missing(cost).is_empty()) {
		for (int i = 0; i < names.size(); i++) {
			if ((int)cost[names[i]] > (int)town->stock[names[i]]) {
				lacks[names[i]] = true;
			}
		}
		return true;
	}
	Vector3 spot;
	if (!find_spot(kind, spot)) {
		return false;
	}
	const std::vector<Person *> group = choose_builders(own["builders"]);
	if (group.empty()) {
		return true;
	}
	town->build(kind, spot, 0, group);
	return true;
}

bool ComputerPlayer::upgrade_one(const String &kind, int least) {
	for (const std::unique_ptr<Place> &place : town->places) {
		if (place->gone || !place->built || place->needs_work() || place->node->get_kind() != kind || place->node->get_level() >= least || !town->find_upgrade_lock(place.get()).is_empty()) {
			continue;
		}
		const Dictionary cost = town->get_upgrade_cost(place.get());
		const Array names = cost.keys();
		bool waits = false;
		for (int i = 0; i < names.size(); i++) {
			if ((int)cost[names[i]] > town->get_space(names[i])) {
				return false;
			}
			if ((int)cost[names[i]] > (int)town->stock[names[i]]) {
				lacks[names[i]] = waits = true;
			}
		}
		if (!waits) {
			town->start_upgrade(place.get());
			if (const std::vector<Person *> group = choose_builders(own["builders"]); !group.empty()) {
				town->send(group, nullptr, place.get());
			}
		}
		return true;
	}
	return false;
}

/// What a building should be near to.
Vector3 ComputerPlayer::find_anchor(const String &kind) const {
	const Vector3 home = town->get_beginning();
	const String near = Dictionary(rules["near"]).get(kind, "");
	if (near == "enemy") {
		return home + home.direction_to(town->get_rival()->get_beginning()) * 30;
	}
	if (near == "farm") {
		for (const std::unique_ptr<Place> &place : town->places) {
			if (!place->gone && place->node->get_kind() == near) {
				return place->node->get_position();
			}
		}
	}
	if (!near.is_empty()) { // a kind of work: where the nearest of it is
		const Source *best = nullptr;
		for (const std::unique_ptr<Source> &source : town->sources) {
			const Vector3 here = source->node->get_position();
			if (!source->creature && source->amount > 0 && Town::find_task_at(source.get(), nullptr) == near && town->is_known(here) && (!best || here.distance_to(home) < best->node->get_position().distance_to(home))) {
				best = source.get();
			}
		}
		if (best) {
			return home + (best->node->get_position() - home).limit_length(60);
		}
	}
	return home;
}

bool ComputerPlayer::find_spot(const String &kind, Vector3 &spot) const {
	const Vector3 home = town->get_beginning(), anchor = find_anchor(kind);
	const bool first = town->territory.is_empty() || kind == "town_centre";
	float least = 1e9;
	for (float away = 15; away <= 75; away += 5) {
		const int around = 8 + int(away / 5) * 2;
		for (int i = 0; i < around; i++) {
			const Vector3 here = home + Vector3(away, 0, 0).rotated(UP, i * Math::TAU / around);
			const float cost = here.distance_to(anchor) + away * 0.3;
			if (cost < least && here.distance_to(town->get_square()) > 14 && (first || town->territory.has(here)) && town->is_on_map(here) && town->is_known(here) && town->is_free(kind, here, 0)) {
				least = cost;
				spot = here;
			}
		}
	}
	return least < 1e9;
}

void ComputerPlayer::forge() {
	if (!town->find_forge() || town->is_under_attack()) {
		return;
	}
	const int waiting = town->orders.size();
	if (waiting >= 2) {
		return;
	}
	const Dictionary weapons = rules["weapons"], tools = rules["tools"];
	const Array lines = weapons.keys(), tasks = tools.keys();
	for (int i = 0; i < lines.size(); i++) {
		std::vector<Person *> users;
		for (const std::unique_ptr<Person> &person : town->people) {
			if (person->unit && person->unit->line == String(lines[i])) {
				users.push_back(person.get());
			}
		}
		if (forge_for(weapons[lines[i]], users)) {
			return;
		}
	}
	for (int i = 0; i < tasks.size(); i++) {
		std::vector<Person *> users;
		for (Person *person : get_workers()) {
			if (person->task == String(tasks[i])) {
				users.push_back(person);
			}
		}
		if (forge_for(tools[tasks[i]], users)) {
			return;
		}
	}
	if (forge_for("armour", get_army())) {
		return;
	}
}

/// Orders the best item that someone without one can use. Returns false when everyone has one.
bool ComputerPlayer::forge_for(const String &kind, const std::vector<Person *> &users) {
	int free = 0;
	for (int level = 1; level <= Item::LEVELS; level++) {
		free += town->count_items({ kind, level });
	}
	for (const std::unique_ptr<Order> &order : town->orders) {
		free += order->item.kind == kind;
	}
	const Person *without = nullptr;
	for (const Person *person : users) {
		const Item &has = kind == "armour" ? person->armour : person->held;
		if (has.kind != kind && free-- <= 0) {
			without = person;
			break;
		}
	}
	if (!without) {
		return false;
	}
	for (int level = (int)own["items"]; level > 0; level--) {
		const Item item = { kind, level };
		if (!item.exists() || !without->find_missing_for(item).is_empty() || !town->find_missing_to_make(item, town->find_forge()).is_empty() || !town->find_missing(town->get_item_cost(item)).is_empty()) {
			continue;
		}
		town->order(item, get_workers());
		return true;
	}
	return false;
}

// The army

/// Takes the strongest workers into the army, a few at a time.
void ComputerPlayer::call_up() {
	if (!town->has_building("barracks")) {
		return;
	}
	const Dictionary weapons = rules["weapons"];
	const Array lines = weapons.keys();
	const std::vector<Person *> army = get_army();
	Person *next = nullptr;
	for (Person *person : army) { // came as a soldier
		if (!person->unit) {
			next = person;
		}
	}
	if (!next && army.size() + 1 <= get_wanted_army()) {
		const auto get_strength = [](const Person *person) { return person->stats[0] + person->stats[1] + person->stats[3] - 40 * person->level; };
		for (Person *person : get_workers()) {
			if (person->school_days <= 0 && person->task != "forge" && person->task != "study" && person->title == "Citizen" && (!next || get_strength(person) > get_strength(next))) {
				next = person;
			}
		}
	}
	if (next) {
		String line;
		size_t least = 1000;
		for (int i = 0; i < lines.size(); i++) {
			const size_t count = std::count_if(army.begin(), army.end(), [&](const Person *person) { return person->unit && person->unit->line == String(lines[i]); });
			const bool can = String(weapons[lines[i]]) != "bow" || town->has_building("archery_range");
			if (can && count < least) {
				least = count;
				line = lines[i];
			}
		}
		const auto unit = std::find_if(town->units.begin(), town->units.end(), [&](const std::unique_ptr<Unit> &one) { return one->line == line; });
		if (unit != town->units.end()) {
			town->join({ next }, unit->get());
		} else {
			Unit *made = town->form_unit(line, { next });
			town->set_path(made, Unit::get_paths(line).size() - 1);
		}
		town->train({ next });
	}
	if (!attacking) { // those who came back go on with their training
		std::vector<Person *> idle;
		for (Person *person : army) {
			if (person->unit && !person->trains && !person->enemy && !person->gathering) {
				idle.push_back(person);
			}
		}
		if (!idle.empty()) {
			town->train(idle);
			idle.erase(std::remove_if(idle.begin(), idle.end(), [](const Person *person) { return person->task != "idle"; }), idle.end());
			if (!idle.empty()) { // they have learnt everything
				town->patrol_border(idle);
			}
		}
	}
}

/// Everyone who can fight goes for the enemies inside the border.
void ComputerPlayer::defend() {
	std::vector<Fighter *> enemies;
	for (Fighter *enemy : town->find_rivals(town->get_beginning(), rules["defends"])) {
		if (town->territory.has(enemy->get_position())) {
			enemies.push_back(enemy);
		}
	}
	if (enemies.empty()) {
		return;
	}
	std::vector<Person *> group;
	for (Person *person : get_army()) {
		const bool near = person->get_position().distance_to(enemies[0]->get_position()) < (double)rules["defends"];
		if (near && !(is_busy_fighting(person) && !person->enemy->as_place())) {
			group.push_back(person);
		}
	}
	if (!group.empty()) {
		town->attack(group, enemies);
	}
}

void ComputerPlayer::march() {
	Town *rival = town->get_rival();
	if (!rival || rival->is_beaten()) {
		attacking = false;
		return;
	}
	const Array waves = own["waves"];
	std::vector<Person *> army;
	for (Person *person : get_army()) {
		if (person->can_be_hurt() || person->inside) {
			army.push_back(person);
		}
	}
	if (!attacking) {
		const int wanted = waves[MIN(attacks, waves.size() - 1)];
		const int armed = std::count_if(army.begin(), army.end(), [](const Person *person) { return !person->held.is_empty(); });
		if (get_now(town) < next_attack || armed < wanted || town->is_under_attack() || town->is_in_revolt()) {
			return;
		}
		attacking = true;
		attacks++;
		sent = army.size();
	} else if (army.size() < sent * (double)rules["gives_up"]) {
		attacking = false;
		next_attack = get_now(town) + (double)own["rests"];
		if (!army.empty()) {
			town->gather(army, town->get_square());
		}
		return;
	}
	std::vector<Person *> group;
	for (Person *person : army) {
		// A building can wait when people are near: they are what a town lives from.
		const bool at_building = is_busy_fighting(person) && person->enemy->as_place() && !town->find_rivals(person->get_position(), rules["sees"]).empty();
		if (at_building || !is_busy_fighting(person)) {
			group.push_back(person);
		}
	}
	if (group.empty()) {
		return;
	}
	Vector3 middle;
	for (const Person *person : group) {
		middle += person->get_position() / group.size();
	}
	std::vector<Fighter *> goals = town->find_rivals(middle, rules["sees"]); // people first
	if (Fighter *place = goals.empty() ? town->find_rival_place(middle, 1e6) : nullptr) {
		goals.push_back(place);
	}
	if (goals.empty()) { // only people are left, somewhere
		goals = town->find_rivals(middle, 1e6);
	}
	if (!goals.empty()) {
		town->attack(group, goals);
	}
}
