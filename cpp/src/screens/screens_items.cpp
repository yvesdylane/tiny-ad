#include "game/game.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

/// What an item does for its owner, in a line.
String describe(const Item &item, const Person *person = nullptr) {
	const Dictionary rules = Rules::get("item_rules"), kind = item.get_kind_rules();
	if (item.get_extra_load() > 0) {
		return vformat("Carries %d%% more", Math::round(item.get_extra_load() * 100));
	}
	const int pace = Math::round((double)Array(rules["pace"])[item.level - 1] * (person ? person->get_weapon_factor(item) : 1.0) * 100), bare = Math::round((double)rules["bare_hands"] * 100);
	return vformat(kind.has("tool") || item.kind == "lance" || item.kind == "bow" ? "Speed %d%%, bare hands %d%%" : "Hits with %d%%, bare hands %d%%", pace, bare);
}

/// "Needs 6 strength and 3 defence"
String describe_needs(const Item &item) {
	const Dictionary needs = item.get_needs();
	const Array names = needs.keys();
	PackedStringArray list;
	for (int i = 0; i < names.size(); i++) {
		list.push_back(String(needs[names[i]]) + " " + String(names[i]));
	}
	return list.is_empty() ? String("Anyone can use it") : "Needs " + String(" and ").join(list);
}

/// A small number in the corner of a picture.
void badge(Control *panel, const Rect2 &picture, const String &value) {
	const float width = MAX(18.0f, ui::width_of(value, 15) + 8);
	const Rect2 rect = Rect2(picture.get_end() - Vector2(width + 1, 18), Vector2(width, 17));
	ui::shade(panel, rect, Color(0, 0, 0, 0.78));
	ui::text(panel, value, rect, 15, ui::TITLE, ui::HEAVY, ui::CENTER);
}

// Ordering items at the camp, the town centre or the blacksmith.
class ForgeScreen : public Screen {
public:
	explicit ForgeScreen(Place *place) :
			place(place) {}

	void build() override {
		Town *town = game->town;
		const Dictionary forge = town->get_forge(place);
		if (forge.is_empty()) { // the town centre has taken over
			game->back();
			return;
		}
		top_bar();
		Control *panel = bottom_panel(234);
		if (item.is_empty()) {
			item = { Array(Rules::data()["item_order"])[1], 1 };
		}
		show_item(panel);

		ui::divider(panel, 274, 164, 206);
		const int most = forge["level"];
		for (int level = 1; level <= Item::LEVELS; level++) {
			const Rect2 rect = Rect2(287 + (level - 1) * 54.5, 163, 51, 34);
			ui::shade(panel, rect, Color(0, 0, 0, item.level == level ? 0.5 : 0.2));
			ui::shade(panel, Rect2(rect.position + Vector2(0, 32), Vector2(51, 3)), item.level == level ? ui::SELECTED : Color::hex(0x5C4B28FF));
			ui::text(panel, level == item.level ? "Level " + itos(level) : itos(level), rect, level == item.level ? 15 : 17, level > most ? Color(ui::MUTED, 0.45) : item.level == level ? ui::TITLE : ui::TEXT, ui::BOLD, ui::CENTER);
			ui::touch(panel, rect.grow_individual(1, 4, 2, 4), [this, level] {
				item.level = level;
				game->refresh();
			});
		}
		const Array order = Rules::data()["item_order"];
		for (int i = 0; i < order.size(); i++) {
			const Item other = { order[i], item.level };
			const float x = 284.5 + i % 5 * 65.6, y = 207 + i / 5 * 83;
			const Rect2 picture = Rect2(x + 5.5, y, 54, 54);
			const bool possible = other.exists() && !other.get_cost().has("leather") && item.level <= most;
			ui::framed(panel, ui::item_picture(other.kind, item.level), picture, other == item, possible ? 1 : 0.35);
			if (!possible) {
				ui::image(panel, ui::icon("lock"), Rect2(x + 16, y + 11, 32, 32));
			}
			if (const int count = town->count_items(other); count > 0) {
				badge(panel, picture, itos(count));
			}
			ui::text(panel, other.get_kind_rules()["name"], Rect2(x, y + 58, 65, 15), 15, possible ? ui::TEXT : ui::MUTED, ui::BOLD, ui::CENTER);
			ui::touch(panel, Rect2(x, y, 65, 76), [this, other] {
				item = other;
				game->refresh();
			});
		}

		ui::divider(panel, 624, 164, 206);
		show_orders(panel, forge);
	}

private:
	void show_item(Control *panel) {
		Town *town = game->town;
		ui::framed(panel, ui::item_picture(item.kind, item.level), Rect2(52, 164, 60, 60));
		const String name = item.get_name();
		ui::paragraph(panel, name, Rect2(121, 161, 146, 40), ui::width_of(name, 17, ui::HEAD) > 270 ? 14 : 16, ui::TITLE, ui::HEAD);
		const int free = town->count_items(item);
		ui::text(panel, free > 0 ? itos(free) + " free in the store" : String("None in the store"), Rect2(121, 208, 146, 15), 15, ui::MUTED, ui::BODY);
		ui::paragraph(panel, item.get_kind_rules()["info"], Rect2(52, 230, 214, 36), 15);
		const Rect2 rect = Rect2(52, 328, 212, 42);
		if (!item.exists()) {
			ui::message(panel, "Begins at level 2", rect);
			return;
		}
		ui::text(panel, describe(item), Rect2(52, 267, 214, 15), 15);
		ui::text(panel, describe_needs(item), Rect2(52, 284, 214, 15), 15);
		const bool can_melt = town->find_missing_to_melt(item).is_empty();
		if (can_melt) {
			ui::button(panel, "Melt: " + itos(town->get_iron_back(item)) + " iron", Rect2(154, 328, 110, 42), ui::BROWN, [this] {
				game->town->melt(item);
				game->refresh();
			}, 15);
		}
		const Rect2 make = can_melt ? Rect2(52, 328, 98, 42) : rect;
		costs(panel, town->get_item_cost(item), Vector2(52, 300), 62, 26, 16);
		const String missing = town->find_missing_to_make(item, place);
		if (missing.is_empty()) {
			ui::button(panel, can_melt ? "Make" : "Make one", make, ui::GOLDEN, [this] {
				game->town->order(item);
				game->refresh();
			}, 19);
		} else {
			ui::message(panel, missing, make, can_melt ? 12 : ui::width_of(missing, 16) > 200 ? 14 : 16);
		}
	}

	void show_orders(Control *panel, const Dictionary &forge) {
		Town *town = game->town;
		ui::text(panel, "Orders", Rect2(640, 163, 80, 19), 17, ui::TITLE, ui::HEAD);
		const auto get_smiths = [this, town, most = (int)forge["people"]] { return vformat("%d of %d at work", town->count_smiths(place), most); };
		keep(ui::text(panel, get_smiths(), Rect2(690, 165, 102, 15), 14, ui::MUTED, ui::BODY, ui::RIGHT), get_smiths);
		const size_t shown = town->orders.size() > 4 ? 3 : town->orders.size();
		for (size_t i = 0; i < shown; i++) {
			const Order *order = town->orders[i].get();
			const float y = 189 + i * 34;
			ui::framed(panel, ui::item_picture(order->item.kind, order->item.level), Rect2(640, y, 30, 30));
			ui::text(panel, vformat("%s %d", order->item.get_kind_rules()["name"], order->item.level), Rect2(677, y + 1, 84, 14), 14);
			keep(ui::live_meter(panel, Rect2(677, y + 19, 80, 8), [town, order]() -> float { // it may be ready before the screen knows
				for (const std::unique_ptr<Order> &other : town->orders) {
					if (other.get() == order) {
						return order->get_progress() * 100;
					}
				}
				return 100;
			}));
			ui::button(panel, String::utf8("×"), Rect2(763, y, 30, 30), ui::BROWN, [this, order] {
				game->town->stop_order(order);
				game->refresh();
			}, 18);
		}
		if (town->orders.empty()) {
			ui::paragraph(panel, "Nothing yet. Choose an item and make it.", Rect2(640, 191, 152, 50), 15);
		} else if (shown < town->orders.size()) {
			ui::text(panel, itos(town->orders.size() - shown) + " more after these", Rect2(640, 293, 152, 15), 15, ui::MUTED, ui::BODY);
		}
		const int smiths = town->count_working("forge");
		ui::button(panel, smiths == 0 ? "Send a smith" : "Change smiths", Rect2(640, 328, 152, 42), smiths == 0 && !town->orders.empty() ? ui::GOLDEN : ui::BROWN,
				[this] { game->open(make_task_screen({}, "forge")); }, 17);
	}

	Place *place;
	Item item;
};

// What someone has in their hands, and what else they could take.
class ItemsScreen : public Screen {
public:
	explicit ItemsScreen(Person *person) :
			person(person) {}

	void build() override {
		if (person->gone) {
			game->back();
			return;
		}
		top_bar();
		Control *panel = bottom_panel(234);
		Town *town = game->town;
		const Dictionary work = Rules::get_task(person->task), uses = work.get("items", Dictionary());
		ui::framed(panel, game->town->get_portrait(person), Rect2(52, 164, 60, 60));
		ui::text(panel, person->title, Rect2(121, 163, 146, 18), ui::width_of(person->title, 16, ui::HEAD) > 144 ? 12 : 16, ui::TITLE, ui::HEAD);
		ui::text(panel, work["list"], Rect2(121, 186, 146, 15), 15);
		if (!uses.is_empty()) {
			const auto get_pace = [this, town] { return town->lacks_weapon(person) ? String("Has to wait for a weapon") : vformat("Pace %d%%", Math::round(town->get_pace(person, person->task) * 100)); };
			keep(ui::text(panel, get_pace(), Rect2(121, 206, 146, 15), 15, ui::MUTED, ui::BODY), get_pace);
		}
		show_owned(panel, person->held, "Bare hands", 236);
		show_owned(panel, person->worn, "No bag", 282);
		if (person->keeps_item) {
			ui::button(panel, "Let them choose", Rect2(52, 328, 212, 42), ui::BROWN, [this] {
				game->town->let_choose(person);
				game->refresh();
			}, 17);
		} else {
			ui::text(panel, "They take the best they can use", Rect2(52, 340, 218, 15), 15, ui::MUTED, ui::BODY);
		}

		ui::divider(panel, 274, 164, 206);
		std::vector<Item> free = find_free(uses);
		ui::text(panel, "Free in the store", Rect2(290, 163, 200, 19), 17, ui::TITLE, ui::HEAD);
		if (free.empty()) {
			ui::paragraph(panel, "There is nothing else to take. Order items at the forge.", Rect2(290, 196, 300, 50), 16);
			return;
		}
		if (std::find(free.begin(), free.end(), chosen) == free.end()) {
			chosen = free[0];
		}
		for (size_t i = 0; i < free.size() && i < 10; i++) {
			const Item item = free[i];
			const float x = 284.5 + i % 5 * 65.6, y = 192 + i / 5 * 90;
			const Rect2 picture = Rect2(x + 5.5, y, 54, 54);
			ui::framed(panel, ui::item_picture(item.kind, item.level), picture, item == chosen, person->find_missing_for(item).is_empty() ? 1 : 0.45);
			badge(panel, picture, itos(town->count_items(item)));
			ui::text(panel, item.get_kind_rules()["name"], Rect2(x, y + 58, 65, 14), 14, ui::TEXT, ui::BOLD, ui::CENTER);
			ui::text(panel, "Level " + itos(item.level), Rect2(x, y + 72, 65, 13), 13, ui::MUTED, ui::BODY, ui::CENTER);
			ui::touch(panel, Rect2(x, y, 65, 84), [this, item] {
				chosen = item;
				game->refresh();
			});
		}

		ui::divider(panel, 624, 164, 206);
		ui::paragraph(panel, chosen.get_name(), Rect2(640, 162, 154, 40), 16, ui::TITLE, ui::HEAD);
		ui::paragraph(panel, describe(chosen, person), Rect2(640, 206, 154, 36), 15, ui::TEXT);
		ui::paragraph(panel, describe_needs(chosen), Rect2(640, 244, 154, 36), 15);
		if (!uses.is_empty() && !uses.has(chosen.kind)) {
			ui::paragraph(panel, "It does not help with their task.", Rect2(640, 284, 154, 36), 15, ui::BAD);
		}
		const String missing = person->find_missing_for(chosen);
		if (missing.is_empty()) {
			ui::button(panel, "Give it", Rect2(640, 324, 152, 46), ui::GOLDEN, [this] {
				game->town->give_item(person, chosen);
				game->refresh();
			}, 19);
		} else {
			ui::message(panel, "Not strong enough", Rect2(640, 324, 152, 46), 15);
		}
	}

private:
	static void show_owned(Control *panel, const Item &item, const String &nothing, float y) {
		if (item.is_empty()) {
			ui::box(panel, Rect2(52, y, 40, 40));
			ui::text(panel, nothing, Rect2(101, y + 12, 160, 16), 16, ui::MUTED);
			return;
		}
		ui::framed(panel, ui::item_picture(item.kind, item.level), Rect2(52, y, 40, 40));
		const String name = item.get_name();
		ui::text(panel, name, Rect2(101, y + 4, 166, 16), ui::width_of(name, 16) > 164 ? 14 : 16);
		ui::text(panel, "Level " + itos(item.level), Rect2(101, y + 22, 160, 14), 14, ui::MUTED, ui::BODY);
	}

	/// What helps with their task comes first, then what they can use, then the best.
	std::vector<Item> find_free(const Dictionary &uses) const {
		std::vector<Item> list;
		const Array order = Rules::data()["item_order"];
		for (int i = 0; i < order.size(); i++) {
			for (int level = Item::LEVELS; level > 0; level--) {
				const Item item = { order[i], level };
				if (item.exists() && item.is_held() && game->town->count_items(item) > 0) {
					list.push_back(item);
				}
			}
		}
		const auto get_rank = [&](const Item &item) { return (uses.has(item.kind) ? 100 : 0) + (person->find_missing_for(item).is_empty() ? 50 : 0) + item.level; };
		std::stable_sort(list.begin(), list.end(), [&](const Item &a, const Item &b) { return get_rank(a) > get_rank(b); });
		return list;
	}

	Person *person;
	Item chosen;
};

} // namespace

namespace godot {

Screen *make_forge_screen(Place *place) {
	return new ForgeScreen(place);
}
Screen *make_items_screen(Person *person) {
	return new ItemsScreen(person);
}

} // namespace godot
