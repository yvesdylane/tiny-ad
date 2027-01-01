#include "game/game.h"
#include "rules/rules.h"
#include "screens/advice.h"
#include "town/orders.h"

#include <algorithm>

using namespace godot;

namespace {

/// A small number in the corner of a picture.
void badge(Control *panel, const Rect2 &picture, const String &value) {
	const float width = MAX(18.0f, ui::width_of(value, 15) + 8);
	const Rect2 rect = Rect2(picture.get_end() - Vector2(width + 1, 18), Vector2(width, 17));
	ui::shade(panel, rect, Color(0, 0, 0, 0.78));
	ui::text(panel, value, rect, 15, ui::TITLE, ui::HEAVY, ui::CENTER);
}

// What someone has in their hands, and what else they could take.
class ItemsScreen : public Dialog {
public:
	explicit ItemsScreen(Person *person) :
			person(person) {}

	void build() override {
		if (person->gone) {
			game->back();
			return;
		}
		Control *panel = low_panel(234);
		Town *town = game->town;
		const Dictionary work = Rules::get_task(person->task), uses = work.get("items", Dictionary());
		ui::framed(panel, game->town->get_portrait(person), Rect2(52, 164, 60, 60));
		ui::text(panel, person->title, Rect2(121, 163, 146, 18), ui::width_of(person->title, 16, ui::HEAD) > 144 ? 12 : 16, ui::TITLE, ui::HEAD);
		ui::text(panel, work["list"], Rect2(121, 186, 146, 15), 15);
		if (!uses.is_empty()) {
			const auto get_pace = [this, town] { return town->lacks_weapon(person) ? String("Has to wait for a weapon") : vformat("Pace %d%%", Math::round(town->get_pace(person, person->task) * 100)); };
			keep(ui::text(panel, get_pace(), Rect2(121, 206, 146, 15), 15, ui::MUTED, ui::BODY), get_pace);
		}
		show_owned(panel, person->held, "Bare hands", 229);
		show_owned(panel, person->armour, "No armour", 263);
		show_owned(panel, person->worn, "No bag", 297);
		if (person->keeps_item || person->keeps_armour) {
			ui::button(panel, "Let them choose", Rect2(52, 334, 212, 38), ui::BROWN, [this] {
				orders::give(game->town, "let_choose", person);
				game->refresh();
			}, 17);
		} else {
			ui::text(panel, "They take the best they can use", Rect2(52, 345, 218, 15), 15, ui::MUTED, ui::BODY);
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
		ui::paragraph(panel, advice::describe_item(town, chosen, person), Rect2(640, 206, 154, 36), 15, ui::TEXT);
		ui::paragraph(panel, advice::describe_needs(chosen), Rect2(640, 244, 154, 36), 15);
		if (!uses.is_empty() && !uses.has(chosen.kind) && chosen.is_held()) {
			ui::paragraph(panel, "It does not help with their task.", Rect2(640, 284, 154, 36), 15, ui::BAD);
		}
		const String missing = person->find_missing_for(chosen);
		if (missing.is_empty()) {
			ui::button(panel, "Give it", Rect2(640, 324, 152, 46), ui::GOLDEN, [this] {
				orders::give(game->town, "give_item", person, chosen);
				game->refresh();
			}, 19);
		} else {
			ui::message(panel, "Not strong enough", Rect2(640, 324, 152, 46), 15);
		}
	}

private:
	static void show_owned(Control *panel, const Item &item, const String &nothing, float y) {
		if (item.is_empty()) {
			ui::box(panel, Rect2(52, y, 32, 32));
			ui::text(panel, nothing, Rect2(95, y + 8, 160, 16), 16, ui::MUTED);
			return;
		}
		ui::framed(panel, ui::item_picture(item.kind, item.level), Rect2(52, y, 32, 32));
		const String name = item.get_name();
		ui::text(panel, name, Rect2(95, y + 1, 172, 16), ui::width_of(name, 16) > 164 ? 14 : 16);
		ui::text(panel, "Level " + itos(item.level), Rect2(95, y + 17, 160, 14), 14, ui::MUTED, ui::BODY);
	}

	/// What helps with their task comes first, then what they can use, then the best.
	std::vector<Item> find_free(const Dictionary &uses) const {
		std::vector<Item> list;
		const Array order = Rules::data()["item_order"];
		for (int i = 0; i < order.size(); i++) {
			for (int level = Item::LEVELS; level > 0; level--) {
				const Item item = { order[i], level };
				if (item.exists() && !item.is_at("back") && game->town->count_items(item) > 0) {
					list.push_back(item);
				}
			}
		}
		const auto get_rank = [&](const Item &item) { return (uses.has(item.kind) ? 100 : item.is_at("body") ? 60 : 0) + (person->find_missing_for(item).is_empty() ? 50 : 0) + item.level; };
		std::stable_sort(list.begin(), list.end(), [&](const Item &a, const Item &b) { return get_rank(a) > get_rank(b); });
		return list;
	}

	Person *person;
	Item chosen;
};

} // namespace

namespace godot {

Screen *make_items_screen(Person *person) {
	return new ItemsScreen(person);
}

} // namespace godot
