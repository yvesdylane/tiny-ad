#include "game/game.h"
#include "rules/rules.h"

using namespace godot;

namespace {

// How much food everyone gets.
class FoodScreen : public Screen {
public:
	bool is_town_running() const override { return false; }

	void build() override {
		Town *town = game->town;
		Control *panel = full_panel("Food ration");
		const Dictionary rules = Rules::get("ration");
		ui::framed(panel, ui::icon("feast"), Rect2(54, 72, 68, 68));
		percent = ui::text(panel, "", Rect2(134, 71, 110, 45), 40, ui::TITLE, ui::HEAD);
		beside = ui::text(panel, "of the normal ration", Rect2(242, 95, 170, 16), 16, ui::MUTED, ui::BODY);
		lasts = ui::text(panel, "", Rect2(134, 119, 284, 17), 17);
		ui::slider(panel, Rect2(54, 182, 357, 48), 50, 200, 5, town->ration, [this](float value) {
			game->town->ration = value;
			show_ration();
		});
		zones = ui::drawing(panel, Rect2(54, 230, 357, 30), [this](Control *c) {
			static const uint32_t COLORS[] = { 0x8E2A1EFF, 0x4A6428FF, 0x80580FFF };
			const float edges[] = { 0, 72, 191, 359 };
			for (int i = 0; i < 3; i++) {
				const Rect2 area = Rect2(edges[i], 0, edges[i + 1] - edges[i] - 2, 30);
				c->draw_rect(area, i == get_zone() ? Color::hex(COLORS[i]) : Color(0, 0, 0, 0.38));
				c->draw_rect(area.grow(-0.5), Color::hex(0x5C4B28FF), false, 1);
			}
		});
		ui::text(panel, "Low", Rect2(54, 230, 70, 30), 15, ui::TEXT, ui::BOLD, ui::CENTER);
		ui::text(panel, "Good", Rect2(126, 230, 117, 30), 15, ui::TEXT, ui::BOLD, ui::CENTER);
		ui::text(panel, "Too generous", Rect2(245, 230, 166, 30), 15, ui::TEXT, ui::BOLD, ui::CENTER);
		ui::box(panel, Rect2(54, 302, 357, 66));
		const char *LABELS[] = { "For a short time: ", "For too long: " };
		for (int i = 0; i < 2; i++) {
			const float y = 314 + i * 23;
			ui::text(panel, LABELS[i], Rect2(67, y, 150, 17), 17, ui::TITLE);
			effects[i] = ui::text(panel, "", Rect2(67 + ui::width_of(LABELS[i], 17), y, 250, 17), 17, ui::TEXT, ui::BODY);
		}
		show_ration();

		ui::box(panel, Rect2(433, 72, 357, 62));
		ui::framed(panel, ui::icon("basket"), Rect2(440, 79, 48, 48));
		ui::text(panel, "Extra meal", Rect2(498, 84, 140, 19), 18);
		const int meal = town->get_extra_meal();
		ui::text(panel, town->extra_meal_given ? String("Handed out today") : "Uses " + itos(meal) + " food", Rect2(498, 106, 140, 15), 15, ui::MUTED, ui::BODY);
		if (!town->extra_meal_given && (int)town->stock["food"] >= meal) {
			ui::button(panel, "Hand out", Rect2(648, 80, 135, 46), ui::GOLDEN, [this] {
				game->town->give_extra_meal();
				game->refresh();
			});
		} else {
			ui::message(panel, town->extra_meal_given ? "Done" : "No food", Rect2(648, 80, 135, 46));
		}
		ui::text(panel, "Automatic rations", Rect2(433, 150, 300, 19), 17, ui::TITLE, ui::HEAD);
		const Array automatic = rules["automatic"];
		for (int i = 0; i < 3; i++) {
			const Array rule = automatic[i];
			const float y = 186 + i * 66;
			ui::box(panel, Rect2(433, y, 357, 50));
			ui::framed(panel, ui::icon(rule[0]), Rect2(439, y + 6, 38, 38));
			const bool one_line = ui::width_of(rule[1], 17) < 138;
			ui::paragraph(panel, rule[1], Rect2(485, y + (one_line ? 16 : 6), 142, 40), 17, ui::TEXT, ui::BOLD);
			for (const int side : { -1, 1 }) {
				ui::button(panel, side < 0 ? String::utf8("−") : String("+"), Rect2(side < 0 ? 632 : 742, y + 3, 44, 44), ui::BROWN, [this, i, side] {
					int &value = game->town->automatic_rations[i];
					value = CLAMP(value + side * 10, 50, 200);
					game->refresh();
				}, 24);
			}
			ui::text(panel, itos(town->automatic_rations[i]) + "%", Rect2(676, y + 15, 66, 19), 19, ui::TEXT, ui::HEAVY, ui::CENTER);
		}
	}

private:
	int get_zone() const {
		const Dictionary rules = Rules::get("ration");
		return game->town->ration < (int)rules["low_under"] ? 0 : game->town->ration <= (int)rules["too_much_over"] ? 1 : 2;
	}

	/// Shows what the slider says, without drawing the screen again, so that the finger can go on.
	void show_ration() {
		static const char *SHORT[] = { "no problem.", "people work normally.", "no problem." };
		static const char *LONG[] = { "people slow down, then revolt.", "people work normally.", "people get lazy and slow down." };
		const Town *town = game->town;
		const float per_day = MAX(town->get_food_per_day(), 0.1);
		const String value = itos(town->ration) + "%";
		percent->set_text(value);
		beside->set_position(Vector2(142 + ui::width_of(value, 40, ui::HEAD), beside->get_position().y));
		lasts->set_text(String(town->stock["food"]) + " food, lasts " + itos((int)town->stock["food"] / per_day) + " days" + (town->get_ration() < town->ration ? ", now " + itos(town->get_ration()) + "%" : String()));
		effects[0]->set_text(SHORT[get_zone()]);
		effects[1]->set_text(LONG[get_zone()]);
		zones->queue_redraw();
	}

	Label *percent = nullptr, *beside = nullptr, *lasts = nullptr, *effects[2] = {};
	Control *zones = nullptr;
};

// How people feel, and why.
class MoraleScreen : public Screen {
public:
	bool is_town_running() const override { return false; }

	void build() override {
		Town *town = game->town;
		Control *panel = full_panel("Town morale");
		const Dictionary rules = Rules::get("morale");
		const int revolt = rules["revolt_under"];
		ui::image(panel, ui::icon("morale"), Rect2(109, 101, 150, 150));
		ui::text(panel, itos(town->morale), Rect2(109, 146, 150, 56), 50, ui::TITLE, ui::HEAD, ui::CENTER);
		ui::text(panel, town->morale < revolt ? "People revolt" : town->morale < 50 ? "Unhappy and slow" : "Happy and working well", Rect2(54, 264, 260, 19), 19, ui::TEXT, ui::BOLD, ui::CENTER);
		const int morale = town->morale;
		ui::drawing(panel, Rect2(66, 298, 236, 18), [morale, revolt](Control *c) {
			c->draw_rect(Rect2(0, 0, 236, 18), ui::GOLD);
			c->draw_rect(Rect2(2, 2, 232, 14), Color::hex(0x0E0B07FF));
			c->draw_rect(Rect2(2, 2, 2.32 * morale, 14), morale < revolt ? ui::BAD : ui::METER_GREEN);
			c->draw_rect(Rect2(2 + 2.32 * revolt, 2, 3, 14), ui::BAD);
		});
		ui::text(panel, "Under " + itos(revolt) + ", people revolt", Rect2(54, 322, 260, 15), 15, ui::MUTED, ui::BODY, ui::CENTER);

		const int food = town->get_morale_part("food"), battles = town->get_morale_part("battles"), losses = town->get_morale_part("losses");
		const int leader = town->get_morale_part("administrator"), faith = town->get_morale_part("religion"), good_days = town->good_food_days;
		const bool temple = town->has_building("temple");
		row(panel, 0, "town_centre", "Starting point", "Every town you found starts here", rules["start"], false);
		row(panel, 1, "grain", "Food", town->hungry_days > 0 ? String("There is no food") : good_days == 0 ? String("The ration is too small") : "Well fed for " + itos(good_days) + (good_days == 1 ? " day" : " days"), food, true, [this] { game->open(make_food_screen()); });
		row(panel, 2, "spear", "Battles", battles > 0 ? "Won battles make people proud" : "None yet", battles, true);
		row(panel, 3, "skull", "Losses", losses < 0 ? "People miss the dead" : "Nobody has died", losses, true);
		row(panel, 4, "scales", "Administrator", leader > 0 ? "Keeps the town in order" : "None yet", leader, true);
		row(panel, 5, "temple", "Religion", temple ? faith > 0 ? "Priests in the temple raise it" : "Nobody prays in the temple" : "No temple yet. Build one to raise morale", faith, true,
				temple ? ui::Action() : [this] { game->open(make_build_screen()); });
	}

private:
	static void row(Control *panel, int number, const String &picture, const String &name, const String &reason, int value, bool sign, const ui::Action &action = ui::Action()) {
		const float y = 72 + number * 50;
		ui::box(panel, Rect2(338, y, 452, 46));
		ui::framed(panel, ui::picture(picture), Rect2(344, y + 4, 38, 38));
		ui::text(panel, name, Rect2(394, y + 5, 250, 17), 17);
		ui::text(panel, reason, Rect2(394, y + 25, 310, 15), 15, ui::MUTED, ui::BODY);
		ui::text(panel, (sign && value > 0 ? "+" : "") + itos(value), Rect2(690, y + 12, 65, 21), 21, !sign || value == 0 ? ui::TEXT : value > 0 ? ui::GOOD : ui::BAD, ui::HEAVY, ui::RIGHT);
		if (action) {
			ui::drawing(panel, Rect2(767, y + 15, 12, 16), [](Control *c) {
				c->draw_polyline({ Vector2(2, 1), Vector2(9, 8), Vector2(2, 15) }, ui::TITLE, 2.6, true);
			});
			ui::touch(panel, Rect2(338, y, 452, 46), action);
		}
	}
};

// What the town knows, field by field.
class TechnologyScreen : public Screen {
public:
	bool is_town_running() const override { return false; }

	void build() override {
		Town *town = game->town;
		Control *panel = full_panel("Technology");
		const Dictionary fields = Rules::get("fields");
		const Array order = Rules::data()["field_order"];
		ui::box(panel, Rect2(54, 72, 410, 44));
		ui::framed(panel, ui::icon("scroll"), Rect2(62, 76, 36, 36));
		ui::text(panel, "General level " + itos(town->general_level), Rect2(108, 85, 160, 16), 16);
		ui::text(panel, "Scholars raise every field", Rect2(260, 85, 191, 16), 16, ui::MUTED, ui::BODY, ui::RIGHT);
		for (int i = 0; i < order.size(); i++) {
			const String name = order[i];
			const Dictionary field = fields[name];
			const float x = 54 + i % 2 * 208, y = 122 + i / 2 * 63;
			ui::box(panel, Rect2(x, y, 202, 57), name == chosen);
			ui::framed(panel, ui::icon(field["icon"]), Rect2(x + 9, y + 6, 46, 46));
			ui::text(panel, field["name"], Rect2(x + 65, y + 13, 110, 17), 17);
			ui::text(panel, itos(town->get_field_level(name)), Rect2(x + 161, y + 13, 30, 17), 17, ui::TITLE, ui::BOLD, ui::RIGHT);
			ui::meter(panel, Rect2(x + 65, y + 36, 126, 10), town->get_field_percent(name));
			ui::touch(panel, Rect2(x, y, 202, 57), [this, name] {
				chosen = name;
				game->refresh();
			});
		}

		const Dictionary field = fields[chosen];
		const int level = town->get_field_level(chosen);
		ui::text(panel, field["name"], Rect2(488, 72, 250, 22), 20, ui::TITLE, ui::HEAD);
		ui::text(panel, vformat("Level %d, %d%% of the way to level %d", level, town->get_field_percent(chosen), level + 1), Rect2(488, 100, 310, 17), 17);
		ui::text(panel, field.get("note", Rules::data()["field_note"]), Rect2(488, 123, 310, 16), 16, ui::MUTED, ui::BODY);
		ui::text(panel, "Level 2 opens", Rect2(488, 151, 250, 19), 17, ui::TITLE, ui::HEAD);
		const Array opens = field["opens"];
		for (int i = 0; i < opens.size() && i < 3; i++) {
			const Array thing = opens[i];
			const float y = 180 + i * 45;
			ui::framed(panel, ui::picture(thing[0]), Rect2(488, y, 38, 38));
			ui::text(panel, thing[1], Rect2(537, y + 10, 150, 17), 17);
			ui::text(panel, thing[2], Rect2(650, y + 11, 140, 15), 15, ui::MUTED, ui::BODY, ui::RIGHT);
		}
		ui::button(panel, "Send someone to school", Rect2(488, 318, 302, 50), ui::GOLDEN, [this] { game->open(make_school_days_screen()); }, 19);
	}

private:
	String chosen = "military";
};

} // namespace

namespace godot {

Screen *make_food_screen() {
	return new FoodScreen;
}
Screen *make_morale_screen() {
	return new MoraleScreen;
}
Screen *make_technology_screen() {
	return new TechnologyScreen;
}

} // namespace godot
