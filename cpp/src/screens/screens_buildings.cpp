#include "game/game.h"
#include "rules/rules.h"

using namespace godot;

namespace {

// Any building but the barracks: its levels, and what the next one costs.
class PlaceInfoScreen : public Screen {
public:
	explicit PlaceInfoScreen(Place *place) :
			place(place), seen(MIN(place->node->get_level() + 1, (int)Array(Rules::get_building(place->node->get_kind())["levels"]).size())) {}

	void build() override {
		if (place->gone) {
			game->back();
			return;
		}
		top_bar();
		Control *panel = bottom_panel(178);
		select_inside(place, 206);
		Town *town = game->town;
		const String kind = place->node->get_kind();
		const Dictionary information = Rules::get_building(kind);
		const Array levels = information["levels"];
		const int now = place->node->get_level();
		const bool busy = place->built && place->needs_builders();
		ui::text(panel, information["name"], Rect2(52, 219, 168, 21), 19, ui::TITLE, ui::HEAD);
		if (place->needs_builders()) {
			const auto get_progress = [this] { return String(place->built ? "Upgrading, " : "Building, ") + itos(place->get_progress() * 100) + "%"; };
			keep(ui::text(panel, get_progress(), Rect2(52, 247, 168, 17), 17), get_progress);
		} else {
			ui::text(panel, "Level " + itos(now), Rect2(52, 247, 168, 17), 17);
		}
		const auto get_about = [=, this]() -> String {
			const int builders = town->count_working("build");
			if (place->needs_builders()) {
				return builders == 0 ? String("Nobody builds. Send someone.") : itos(builders) + (builders == 1 ? " builder" : " builders") + " in the town.";
			}
			if (const Dictionary forge = town->get_forge(place); kind == "blacksmith" && !forge.is_empty()) {
				return vformat("%d of %d smiths at work. Makes items up to level %d.", town->count_smiths(place), forge["people"], forge["level"]);
			}
			if (kind == "temple") {
				return "Religion is at " + itos(town->religion) + "%. Priests raise it.";
			}
			if (kind == "storehouse") {
				return "The town can keep " + itos(town->get_space("stone")) + " of each, and more food and wood.";
			}
			return information.get("about", information.get("info", ""));
		};
		keep(ui::paragraph(panel, get_about(), Rect2(52, 270, 164, 54), 15), get_about);
		if (place->needs_builders()) {
			ui::button(panel, "Send builders", Rect2(52, 324, 156, 46), town->count_working("build") == 0 ? ui::GOLDEN : ui::BROWN, [this] { game->open(make_task_screen({}, "build")); });
		} else if (kind == "town_centre") {
			ui::button(panel, "Recruit", Rect2(52, 324, 80, 46), ui::BROWN, [this] { game->open(make_recruit_screen(place)); }, 16);
			ui::button(panel, "Forge", Rect2(138, 324, 72, 46), ui::BROWN, [this] { game->open(make_forge_screen(place)); }, 16);
		} else if (!town->get_forge(place).is_empty()) {
			ui::button(panel, "Forge", Rect2(52, 324, 156, 46), ui::GOLDEN, [this] { game->open(make_forge_screen(place)); }, 18, "anvil");
		} else if (kind == "school") {
			ui::button(panel, "Learning", Rect2(52, 324, 156, 46), ui::BROWN, [this] { game->open(make_technology_screen()); });
		}

		if (levels.size() < 2) {
			return; // it can't be upgraded
		}
		ui::divider(panel, 222, 220, 150);
		for (int level = 1; level <= 3; level++) {
			const float x = 238 + (level - 1) * 113;
			ui::framed(panel, ui::picture(kind, level), Rect2(x, 237, 92, 92), seen == level);
			ui::text(panel, level == now ? String("Now") : "Level " + itos(level), Rect2(x, 336, 92, 16), 16, seen == level ? ui::TEXT : ui::MUTED, ui::BOLD, ui::CENTER);
			ui::touch(panel, Rect2(x, 232, 92, 124), [this, level] {
				seen = level;
				game->refresh();
			});
			if (level > 1) {
				ui::drawing(panel, Rect2(x - 16, 274, 12, 18), [](Control *c) {
					c->draw_polyline({ Vector2(2, 1), Vector2(9, 9), Vector2(2, 17) }, ui::TITLE, 2.6, true);
				});
			}
		}

		ui::divider(panel, 570, 220, 150);
		const Array level = levels[seen - 1];
		ui::text(panel, level[0], Rect2(586, 221, 212, 17), 17);
		const Rect2 rect = Rect2(586, 320, 206, 50);
		if (!place->built || (busy && seen == now + 1)) {
			ui::button(panel, place->built ? "Stop the upgrade" : "Take it away", rect, ui::BROWN, [this] {
				game->town->stop_work(place);
				game->refresh();
			});
			return;
		}
		String missing = seen == now ? "This is it now" : seen < now ? "Already done" : seen > now + 1 ? "Needs level " + itos(seen - 1) + " first" : "";
		if (seen > now) {
			const int wood = level[1], stone = level[2], people = level[3];
			Dictionary cost;
			cost["wood"] = wood;
			cost["stone"] = stone;
			ui::amount(panel, "wood", itos(wood), Vector2(586, 266), 30, wood > (int)town->stock["wood"] ? ui::BAD : ui::TEXT);
			ui::amount(panel, "stone", itos(stone), Vector2(650, 266), 30, stone > (int)town->stock["stone"] ? ui::BAD : ui::TEXT);
			ui::amount(panel, "people", itos(town->count_people()) + "/" + itos(people), Vector2(714, 266), 30, people > town->count_people() ? ui::BAD : ui::TEXT);
			if (missing.is_empty() && people > town->count_people()) {
				missing = "Needs " + itos(people - town->count_people()) + " more people";
			}
			if (missing.is_empty()) {
				missing = town->find_missing(cost);
			}
		}
		if (missing.is_empty()) {
			ui::button(panel, "Upgrade", rect, ui::GOLDEN, [this] {
				game->town->start_upgrade(place);
				game->refresh();
			}, 20, "advance");
		} else {
			ui::message(panel, missing, Rect2(586, 324, 206, 46));
		}
	}

private:
	Place *place;
	int seen; // the level the player looks at
};

// Calling new people to the town.
class RecruitScreen : public Screen {
public:
	explicit RecruitScreen(Place *place) :
			place(place) {}

	void build() override {
		top_bar();
		Control *panel = bottom_panel(234);
		Town *town = game->town;
		const Array kinds = Rules::data()["recruits"];
		const int space = MAX(town->get_room() - town->count_people(), 0);
		ui::text(panel, "Recruit", Rect2(52, 164, 200, 21), 19, ui::TITLE, ui::HEAD);
		ui::text(panel, space > 0 ? "Room for " + itos(space) + " more" : String("No room, build a house"), Rect2(290, 167, 206, 16), 16, ui::MUTED, ui::BODY, ui::RIGHT);
		for (int i = 0; i < kinds.size(); i++) {
			const Dictionary kind = kinds[i];
			const bool locked = town->general_level < (int)kind["general"];
			const float x = 52 + i % 5 * 90, y = 209 + i / 5 * 84;
			ui::framed(panel, ui::icon(kind["icon"]), Rect2(x + 17, y, 54, 54), chosen == i, locked ? 0.5 : 1);
			if (locked) {
				ui::image(panel, ui::icon("lock"), Rect2(x + 52, y + 35, 24, 24));
			}
			ui::text(panel, kind["name"], Rect2(x, y + 59, 88, 15), 15, locked ? ui::MUTED : ui::TEXT, ui::BOLD, ui::CENTER);
			ui::touch(panel, Rect2(x, y, 88, 78), [this, i] {
				chosen = i;
				game->refresh();
			});
		}

		ui::divider(panel, 512, 165, 204);
		const Dictionary kind = kinds[chosen];
		const int needed = kind["general"];
		const bool locked = town->general_level < needed;
		ui::text(panel, kind["name"], Rect2(530, 164, 250, 21), 19, ui::TITLE, ui::HEAD);
		ui::text(panel, "Starts with " + String(kind["points_text"]) + " points", Rect2(530, 192, 260, 17), 17);
		ui::text(panel, "Spread randomly over the 4 stats", Rect2(530, 215, 260, 15), 15, ui::MUTED, ui::BODY);
		ui::framed(panel, ui::icon("scroll"), Rect2(530, 240, 34, 34));
		ui::text(panel, "General level", Rect2(574, 248, 120, 17), 17);
		ui::text(panel, needed == 0 ? String("Not needed") : itos(town->general_level) + ", needs " + itos(needed), Rect2(672, 248, 120, 17), 17,
				locked ? ui::BAD : ui::GOOD, ui::BOLD, ui::RIGHT);
		const Dictionary cost = Town::get_recruit_cost(kind);
		costs(panel, cost, Vector2(530, 281), 65);
		const Rect2 rect = Rect2(530, 319, 262, 50);
		if (town->recruit) {
			ui::button(panel, "On the way, stop", rect, ui::BROWN, [this] {
				game->town->stop_recruit();
				game->refresh();
			});
			return;
		}
		const String missing = locked ? "Needs general level " + itos(needed) : space == 0 ? String("Needs another house") : town->find_missing(cost);
		if (missing.is_empty()) {
			ui::button(panel, "Recruit", rect, ui::GOLDEN, [this, kind] {
				game->town->start_recruit(kind, place);
				game->refresh();
			}, 20);
		} else {
			ui::message(panel, missing, rect);
		}
	}

private:
	Place *place;
	int chosen = 0;
};

// Making soldiers.
class BarracksScreen : public Screen {
public:
	explicit BarracksScreen(Place *place) :
			place(place) {}

	void build() override {
		top_bar();
		Control *panel = bottom_panel(200);
		select_inside(place, 184);
		Town *town = game->town;
		const Array kinds = Rules::data()["soldiers"];
		ui::text(panel, "Barracks", Rect2(52, 198, 200, 21), 19, ui::TITLE, ui::HEAD);
		const int now = place->node->get_level();
		if (now < 3) { // the same screen as for other buildings has the upgrade
			ui::button(panel, "Upgrade", Rect2(176, 192, 90, 30), ui::BROWN, [this] { game->open(make_place_info_screen(place, true)); }, 15);
		}
		ui::text(panel, "Create a soldier directly", Rect2(52, 224, 214, 16), 16, ui::MUTED, ui::BODY);
		for (int i = 0; i < kinds.size() && i < 2; i++) {
			const Dictionary kind = kinds[i];
			const float y = 255 + i * 60;
			ui::box(panel, Rect2(52, y, 214, 54), chosen == i);
			ui::framed(panel, ui::picture(kind.has("building") ? kind["building"] : kind["icon"]), Rect2(60, y + 4, 46, 46));
			ui::text(panel, kind["name"], Rect2(117, y + 10, 140, 17), 17);
			ui::text(panel, kind["info"], Rect2(117, y + 30, 146, 15), 15, ui::MUTED, ui::BODY);
			ui::touch(panel, Rect2(52, y, 214, 54), [this, i] {
				chosen = i;
				game->refresh();
			});
		}

		ui::divider(panel, 280, 199, 170);
		const Dictionary kind = kinds[chosen];
		const int general = kind["general"], military = kind["military"];
		const int have = town->get_field_level("military");
		ui::text(panel, "Technology needed", Rect2(296, 199, 250, 19), 17, ui::TITLE, ui::HEAD);
		ui::framed(panel, ui::icon("scroll"), Rect2(296, 233, 36, 36));
		ui::text(panel, "General level", Rect2(342, 242, 110, 17), 17);
		ui::text(panel, itos(town->general_level) + ", needs " + itos(general), Rect2(436, 242, 120, 17), 17, town->general_level < general ? ui::BAD : ui::GOOD, ui::BOLD, ui::RIGHT);
		ui::framed(panel, ui::icon("spear"), Rect2(296, 283, 36, 36));
		ui::text(panel, "Military level", Rect2(342, 292, 110, 17), 17);
		ui::text(panel, itos(have) + ", needs " + itos(military), Rect2(436, 292, 120, 17), 17, have < military ? ui::BAD : ui::GOOD, ui::BOLD, ui::RIGHT);
		ui::paragraph(panel, "Battles raise the military level. Patrols and training do too, 4 times slower than work.", Rect2(296, 334, 262, 40), 15);

		ui::divider(panel, 570, 199, 170);
		ui::text(panel, "Starts with " + String(kind["points"]) + " points", Rect2(586, 200, 210, 17), 17);
		ui::text(panel, "Spread randomly over the 4 stats", Rect2(586, 223, 212, 15), 15, ui::MUTED, ui::BODY);
		const Dictionary cost = Town::get_recruit_cost(kind);
		costs(panel, cost, Vector2(586, 265), 65);
		const Rect2 rect = Rect2(586, 319, 206, 50);
		if (town->recruit) {
			ui::button(panel, "Stop training", rect, ui::BROWN, [this] {
				game->town->stop_recruit();
				game->refresh();
			});
			return;
		}
		String missing = town->general_level < general ? "Needs general level " + itos(general) : have < military ? "Needs military level " + itos(military) : "";
		if (missing.is_empty()) {
			missing = town->count_people() >= town->get_room() ? String("Needs another house") : town->find_missing(cost);
		}
		if (missing.is_empty()) {
			ui::button(panel, "Create", rect, ui::GOLDEN, [this, kind] {
				game->town->start_recruit(kind, place);
				game->refresh();
			}, 20);
		} else {
			ui::message(panel, missing, rect);
		}
	}

private:
	Place *place;
	int chosen = 0;
};

} // namespace

namespace godot {

Screen *make_place_info_screen(Place *place, bool levels) {
	if (!levels && place->node->get_kind() == "barracks" && place->built) {
		return new BarracksScreen(place);
	}
	return new PlaceInfoScreen(place);
}
Screen *make_recruit_screen(Place *place) {
	return new RecruitScreen(place);
}

} // namespace godot
