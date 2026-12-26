// Items: ordering and forging them, and who gets which.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

/// The kinds that a task is done with, and how well. Empty for tasks that need none.
Dictionary get_uses(const String &task) {
	return Rules::get_task(task).get("items", Dictionary());
}

bool collects(const String &task) {
	return Rules::get("collecting").has(task);
}

} // namespace

int Town::count_items(const Item &item) const {
	const Array counts = items.get(item.kind, Array());
	return item.level > 0 && item.level <= counts.size() ? (int)counts[item.level - 1] : 0;
}

void Town::add_item(const Item &item, int count) {
	if (item.is_empty()) {
		return;
	}
	if (!items.has(item.kind)) {
		Array counts;
		counts.resize(Item::LEVELS);
		counts.fill(0);
		items[item.kind] = counts;
	}
	Array counts = items[item.kind];
	counts[item.level - 1] = (int)counts[item.level - 1] + count;
}

bool Town::has_item_for(const String &task) const {
	const Dictionary uses = get_uses(task);
	const Array kinds = uses.keys();
	for (int i = 0; i < kinds.size(); i++) {
		for (int level = 1; level <= Item::LEVELS; level++) {
			if (count_items({ kinds[i], level }) > 0) {
				return true;
			}
		}
	}
	return std::any_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return uses.has(person->held.kind); });
}

/// 1 is an item of level 2, and also work that needs none.
double Town::get_pace(const Person *person, const String &task) const {
	const Dictionary uses = get_uses(task);
	const double use = task.begins_with("train_") ? person->held.get_use(uses) : person->get_use(uses); // beginners learn as fast
	return uses.is_empty() ? 1 : MAX(use, (double)Rules::get("item_rules")["bare_hands"]);
}

bool Town::lacks_weapon(const Person *person) const {
	return person->task.begins_with("train_") && person->school_days <= 0 && !get_uses(person->task).is_empty() && person->held.get_use(get_uses(person->task)) == 0;
}

String Town::find_weakness(const Person *person, const String &task) {
	const Dictionary uses = get_uses(task);
	if (!task.begins_with("train_") || uses.is_empty()) {
		return "";
	}
	Item simplest = { uses.keys()[0], 1 };
	while (!simplest.exists() && simplest.level < Item::LEVELS) {
		simplest.level++;
	}
	return person->find_missing_for(simplest);
}

/// The best free item for this, taken out of the store.
Item Town::take_best(const Person *person, const Dictionary &uses) {
	const Array kinds = uses.keys();
	Item best;
	for (int i = 0; i < kinds.size(); i++) {
		for (int level = Item::LEVELS; level > 0; level--) {
			const Item item = { kinds[i], level };
			if (count_items(item) > 0 && item.get_use(uses) > best.get_use(uses) && person->find_missing_for(item).is_empty()) {
				best = item;
				break;
			}
		}
	}
	add_item(best, -1);
	return best;
}

/// Everything goes back to the store, except what the player gave, and then everyone takes the
/// best that they can use. Those who can't do without come first, then the most skilled.
void Town::share_items() {
	struct Choice {
		Person *person;
		Item held, worn; // until now
		double rank;
	};
	std::vector<Choice> choices;
	for (const std::unique_ptr<Person> &person : people) {
		const String skill = Rules::get_task(person->task).get("skill", "");
		const double rank = person->get_skill_level(skill) + person->get_skill_percent(skill) / 100;
		choices.push_back({ person.get(), person->held, person->worn, rank + (person->task.begins_with("train_") ? 100 : 0) });
		if (!person->keeps_item) {
			add_item(person->held);
			person->held = Item();
		}
		add_item(person->worn);
		person->worn = Item();
	}
	std::stable_sort(choices.begin(), choices.end(), [](const Choice &a, const Choice &b) { return a.rank > b.rank; });
	Dictionary bags;
	bags["bag"] = 1;
	const Dictionary spare = Rules::get_task("patrol")["may_carry"];
	for (const bool must : { true, false }) { // patrols and soldiers without a task only take what nobody else wants
		for (const Choice &choice : choices) {
			Person *person = choice.person;
			if (person->school_days > 0) {
				continue;
			}
			if (!person->keeps_item && person->held.is_empty()) {
				person->held = take_best(person, must ? get_uses(person->task) : person->task == "patrol" || (person->task == "idle" && person->is_soldier()) ? spare : Dictionary());
			}
			if (must && collects(person->task)) {
				person->worn = take_best(person, bags);
			}
		}
	}
	for (const Choice &choice : choices) {
		if (choice.person->held != choice.held || choice.person->worn != choice.worn) {
			show_items(choice.person);
			if (choice.person->stage == Person::WORKING && lacks_weapon(choice.person)) {
				choice.person->seconds = 0; // someone better has it now
			}
		}
		if (choice.person->stage == Person::WAITING && choice.person->held != choice.held) {
			choice.person->seconds = 0; // perhaps this helps
		}
	}
	changed = true;
}

/// Puts what someone has into their hands and on their back. Whoever carries a load has
/// no hands left for a tool. Food goes on the back, in the bag if they have one.
void Town::show_items(Person *person) {
	for (const char *slot : { "right_hand", "left_hand", "back" }) {
		person->node->equip(slot, nullptr);
	}
	const auto make = [](const String &kind, int level) {
		ItemModel *model = memnew(ItemModel);
		model->set_kind(kind);
		model->set_level(level);
		return model;
	};
	if (!person->worn.is_empty()) {
		person->node->equip("back", make(person->worn.kind, person->worn.level));
	}
	if (person->load_amount > 0) {
		if (person->load != "food") {
			person->node->equip("right_hand", make_load(person->load));
		} else if (person->worn.is_empty()) {
			person->node->equip("back", make_load(person->load));
		}
		person->node->set_manner(person->load == "iron" ? String("stone") : person->load);
		return;
	}
	if (person->cuts) {
		person->node->equip("right_hand", make("knife", 1));
		person->node->set_manner("");
		return;
	}
	if (const Item &held = person->held; !held.is_empty()) {
		const Dictionary rules = held.get_kind_rules();
		person->node->equip(rules["hand"], make(held.kind, held.level));
		if (rules.has("with") && held.level <= (int)rules["with_until"]) {
			person->node->equip("right_hand", make(rules["with"], held.level));
		}
	}
	person->node->set_manner(person->held.kind);
}

/// People who start with their items, or come from a story older than the items.
void Town::hand_out(int most_level) {
	for (const std::unique_ptr<Person> &person : people) {
		Dictionary uses = get_uses(person->task);
		if (uses.is_empty()) { // a patrol gets one weapon of any kind
			const Dictionary may_carry = Rules::get_task(person->task).get("may_carry", Dictionary());
			if (may_carry.is_empty()) {
				continue;
			}
			uses[may_carry.keys()[random->randi() % may_carry.size()]] = 1;
		}
		Item best;
		const Array kinds = uses.keys();
		for (int i = 0; i < kinds.size(); i++) {
			for (int level = 1; level <= most_level; level++) {
				const Item item = { kinds[i], level };
				if (item.exists() && item.get_use(uses) > best.get_use(uses) && person->find_missing_for(item).is_empty()) {
					best = item;
				}
			}
		}
		add_item(best.is_empty() ? Item{ "lance", 1 } : best); // tools have a level that everyone can use
	}
	share_items();
}

void Town::give_item(Person *person, const Item &item) {
	if (person->gone || count_items(item) == 0 || !person->find_missing_for(item).is_empty()) {
		return;
	}
	add_item(item, -1);
	add_item(person->held);
	person->held = item;
	person->keeps_item = true;
	show_items(person);
	share_items();
}

void Town::let_choose(Person *person) {
	person->keeps_item = false;
	share_items();
}

/// The rules of a building where people can forge, for its level. Empty when they can't.
Dictionary Town::get_forge(const Place *place) const {
	const String kind = place->node->get_kind();
	const Array levels = Dictionary(Rules::get("forging")["places"]).get(kind, Array());
	if (levels.is_empty() || !place->built || place->gone || (kind == "camp" && has_building("town_centre"))) {
		return Dictionary();
	}
	return levels[CLAMP(place->node->get_level(), 1, (int)levels.size()) - 1];
}

Place *Town::find_forge() const {
	Place *best = nullptr;
	for (const std::unique_ptr<Place> &place : places) {
		const Dictionary forge = get_forge(place.get());
		if (!forge.is_empty() && (!best || (int)forge["level"] > (int)get_forge(best)["level"])) {
			best = place.get();
		}
	}
	return best;
}

int Town::count_smiths(const Place *place) const {
	return std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->order && person->place == place; });
}

bool Town::can_forge(const Person *person, const Item &item) const {
	const Dictionary rules = Rules::get("forging");
	return person->get_skill_level("smithing") >= (int)Array(rules["skill"])[item.level - 1] &&
			(item.level < (int)rules["blacksmith_from_level"] || person->title == "Blacksmith");
}

Dictionary Town::get_item_cost(const Item &item) const {
	Dictionary cost = item.get_cost().duplicate();
	if (cost.has("iron")) {
		cost["iron"] = (int)Math::ceil((int)cost["iron"] * (1 - get_help("saves_iron", "forge")));
	}
	return cost;
}

/// What is missing to make this there, such as "Needs smithing level 2". Empty when it can be ordered.
String Town::find_missing_to_make(const Item &item, const Place *at) const {
	const Dictionary rules = Rules::get("forging"), forge = get_forge(at);
	if (!item.exists()) {
		return "There is none of this level";
	}
	if (item.level > (int)forge.get("level", 0)) {
		const Dictionary all = rules["places"];
		for (const char *kind : { "town_centre", "blacksmith" }) {
			const Array levels = all[kind];
			for (int i = 0; i < levels.size(); i++) {
				if (item.level <= (int)Dictionary(levels[i])["level"]) {
					return "Needs " + Person::with_article(Rules::get_building(kind)["name"]) + (i > 0 ? vformat(", level %d", i + 1) : String());
				}
			}
		}
	}
	const Dictionary cost = get_item_cost(item);
	if (cost.has("leather")) {
		return "Leather comes later, with animals";
	}
	if (const int field = Array(rules["smithing"])[item.level - 1]; get_field_level("smithing") < field) {
		return vformat("Needs smithing level %d", field);
	}
	if (std::none_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return can_forge(person.get(), item); })) {
		const int skill = Array(rules["skill"])[item.level - 1];
		return vformat(item.level < (int)rules["blacksmith_from_level"] ? "Needs someone with smithing %d" : "Needs a blacksmith of skill %d", skill);
	}
	if (orders.size() >= (size_t)(int)rules["most_orders"]) {
		return "Too many orders already";
	}
	return find_missing(cost);
}

void Town::order(const Item &item) {
	orders.push_back(std::make_unique<Order>());
	Order *order = orders.back().get();
	order->item = item;
	order->cost = get_item_cost(item);
	order->work = order->work_left = Array(Rules::get("forging")["seconds"])[item.level - 1];
	pay(order->cost);
	for (const std::unique_ptr<Person> &person : people) { // smiths without work come at once
		if (person->task == "forge" && person->stage == Person::WAITING) {
			person->seconds = 0;
		}
	}
}

void Town::order(const Item &item, const std::vector<Person *> &group) {
	order(item);
	// Not more smiths than there are orders, or places at the forges.
	int needed = 0, room = 0;
	for (const std::unique_ptr<Order> &order : orders) {
		needed += order->maker == nullptr;
	}
	for (const std::unique_ptr<Place> &place : places) {
		room += (int)get_forge(place.get()).get("people", 0);
	}
	const int smiths = count_working("forge");
	const int coming = std::count_if(people.begin(), people.end(), [](const std::unique_ptr<Person> &person) { return person->task == "forge" && !person->order; });
	needed = MIN(needed - coming, room - smiths);
	std::vector<Person *> able;
	for (Person *person : group) {
		if (!person->gone && person->task != "forge" && can_forge(person, item)) {
			able.push_back(person);
		}
	}
	std::stable_sort(able.begin(), able.end(), [](const Person *a, const Person *b) { return a->get_skill_level("smithing") > b->get_skill_level("smithing"); });
	if (needed > 0 && !able.empty()) {
		able.resize(MIN(able.size(), (size_t)needed));
		send(able, nullptr, find_forge());
	} else if (smiths == 0) {
		tell("None of them can forge this. Choose someone with more smithing");
	}
}

void Town::stop_order(const Order *order) {
	const auto here = std::find_if(orders.begin(), orders.end(), [&](const std::unique_ptr<Order> &other) { return other.get() == order; });
	if (here == orders.end()) {
		return; // finished in the meantime
	}
	pay(order->cost, -1);
	Person *maker = order->maker;
	if (maker) {
		maker->order = nullptr;
	}
	orders.erase(here);
	if (maker) {
		decide(maker);
	}
}

/// Takes the first order that this person can make somewhere, and says where.
Place *Town::find_forge_work(Person *person) {
	for (const std::unique_ptr<Order> &order : orders) {
		if (order->maker || !can_forge(person, order->item)) {
			continue;
		}
		Place *best = nullptr;
		float least = 1e9;
		for (const std::unique_ptr<Place> &place : places) {
			const Dictionary forge = get_forge(place.get());
			// A faster place is worth a longer way.
			const float away = place->node->get_position().distance_to(person->node->get_position()) / MAX((double)forge.get("speed", 0), 0.1);
			if (order->item.level <= (int)forge.get("level", 0) && count_smiths(place.get()) < (int)forge["people"] && away < least) {
				least = away;
				best = place.get();
			}
		}
		if (best) {
			order->maker = person;
			person->order = order.get();
			return best;
		}
	}
	return nullptr;
}

void Town::leave_order(Person *person) {
	if (person->order) {
		person->order->maker = nullptr; // someone else can go on with it
		person->order = nullptr;
	}
}

void Town::finish_order(Person *person) {
	const Order *order = person->order;
	const Item item = order->item;
	person->order = nullptr;
	orders.erase(std::find_if(orders.begin(), orders.end(), [&](const std::unique_ptr<Order> &other) { return other.get() == order; }));
	add_item(item);
	tell(item.get_name() + String(" is ready"));
	share_items();
	decide(person);
}

/// Melting an old item, which gives back a part of its iron.
String Town::find_missing_to_melt(const Item &item) const {
	const Dictionary rules = Rules::get("item_rules")["melting"];
	const int skill = rules["skill"];
	if (item.level < (int)rules["from_level"] || !item.get_cost().has("iron")) {
		return "Has no iron to melt";
	}
	if (!has_building("blacksmith", rules["forge_level"])) {
		return vformat("Melting needs a blacksmith, level %d", rules["forge_level"]);
	}
	if (get_field_level("smithing") < (int)rules["smithing"]) {
		return vformat("Melting needs smithing level %d", rules["smithing"]);
	}
	if (std::none_of(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->title == "Blacksmith" && person->get_skill_level("smithing") >= skill; })) {
		return vformat("Melting needs a blacksmith of skill %d", skill);
	}
	return count_items(item) == 0 ? "None in the store" : "";
}

int Town::get_iron_back(const Item &item) const {
	return (int)item.get_cost().get("iron", 0) * (double)Dictionary(Rules::get("item_rules")["melting"])["iron_back"];
}

void Town::melt(const Item &item) {
	if (find_missing_to_melt(item).is_empty()) {
		add_item(item, -1);
		stock["iron"] = (int)stock["iron"] + get_iron_back(item);
	}
}

Array Town::save_orders() const {
	Array list;
	for (const std::unique_ptr<Order> &order : orders) {
		list.push_back(Array::make(order->item.save(), order->work_left, order->cost));
	}
	return list;
}

void Town::restore_items(const Dictionary &saved) {
	const Dictionary store = saved.get("items", Dictionary());
	const Array kinds = store.keys();
	for (int i = 0; i < kinds.size(); i++) {
		const Array counts = store[kinds[i]];
		for (int level = 1; level <= counts.size() && level <= Item::LEVELS; level++) {
			if (const Item item = { kinds[i], level }; item.exists()) {
				add_item(item, counts[level - 1]);
			}
		}
	}
	const Array list = saved.get("orders", Array());
	for (int i = 0; i < list.size(); i++) {
		const Array entry = list[i];
		const Item item = Item::load(entry[0]);
		if (!item.is_empty()) {
			orders.push_back(std::make_unique<Order>());
			orders.back()->item = item;
			orders.back()->work = Array(Rules::get("forging")["seconds"])[item.level - 1];
			orders.back()->work_left = entry[1];
			orders.back()->cost = Dictionary(entry[2]).duplicate();
		}
	}
	if (saved.has("items")) {
		for (const std::unique_ptr<Person> &person : people) {
			show_items(person.get());
		}
		share_items();
	} else { // older than the items. Everyone gets what keeps their speed as it was.
		hand_out(Rules::get("item_rules")["old_story_level"]);
	}
}
