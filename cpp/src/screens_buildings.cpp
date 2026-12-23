#include "game.h"

using namespace godot;

namespace {

// Any building but the barracks: its levels, and what the next one costs.
class PlaceInfoScreen : public Screen {
public:
	explicit PlaceInfoScreen(Place *place) :
			place(place), seen(MIN(place->node->get_level() + 1, 3)) {}

	void build() override {
		top_bar();
		Control *panel = bottom_panel(178);
		Town *town = game->town;
		const String kind = place->node->get_kind();
		const Dictionary information = Dictionary(Town::data()["buildings"])[kind];
		const Array levels = information["levels"];
		const int now = place->node->get_level();
		const bool busy = place->upgrade_left > 0;
		ui::text(panel, information["name"], Rect2(52, 219, 168, 21), 19, ui::TITLE, ui::HEAD);
		ui::text(panel, busy ? "Upgrading to level " + itos(now + 1) : "Level " + itos(now), Rect2(52, 247, 168, 17), 17);
		ui::paragraph(panel, information.get("about", information.get("info", "")), Rect2(52, 272, 160, 50));
		if (kind == "town_centre") {
			ui::button(panel, town->recruit ? "On the way" : "Recruit", Rect2(52, 324, 156, 46), ui::BROWN, [this] { game->open(make_recruit_screen(place)); });
		} else if (kind == "school") {
			ui::button(panel, "Learning", Rect2(52, 324, 156, 46), ui::BROWN, [this] { game->open(make_technology_screen()); });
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
		if (busy && seen == now + 1) {
			ui::button(panel, "Stop the upgrade", rect, ui::BROWN, [this] {
				game->town->stop_upgrade(place);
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
			ui::amount(panel, "people", itos(town->people_count) + "/" + itos(people), Vector2(714, 266), 30, people > town->people_count ? ui::BAD : ui::TEXT);
			if (missing.is_empty() && people > town->people_count) {
				missing = "Needs " + itos(people - town->people_count) + " more people";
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
		const Array kinds = Town::data()["recruits"];
		const int space = MAX(town->room - town->people_count, 0);
		ui::text(panel, "Recruit", Rect2(52, 164, 200, 21), 19, ui::TITLE, ui::HEAD);
		ui::text(panel, space > 0 ? "Room for " + itos(space) + " more" : String("No room, build a house"), Rect2(290, 167, 206, 16), 16, ui::MUTED, ui::BODY, ui::RIGHT);
		for (int i = 0; i < kinds.size(); i++) {
			const Dictionary kind = kinds[i];
			const bool locked = town->general_level < (int)kind["general"];
			const float x = 52 + i % 4 * 112.6, y = 209 + i / 4 * 84;
			ui::framed(panel, ui::icon(kind["icon"]), Rect2(x + 26, y, 54, 54), chosen == i, locked ? 0.5 : 1);
			if (locked) {
				ui::image(panel, ui::icon("lock"), Rect2(x + 61, y + 35, 24, 24));
			}
			ui::text(panel, kind["name"], Rect2(x, y + 59, 106, 15), 15, locked ? ui::MUTED : ui::TEXT, ui::BOLD, ui::CENTER);
			ui::touch(panel, Rect2(x, y, 106, 78), [this, i] {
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
		Town *town = game->town;
		const Array kinds = Town::data()["soldiers"];
		ui::text(panel, "Barracks", Rect2(52, 198, 200, 21), 19, ui::TITLE, ui::HEAD);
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
		ui::paragraph(panel, "Battles raise the military level. Patrol is 4 times slower than other work.", Rect2(296, 334, 262, 40), 15);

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
			missing = town->people_count >= town->room ? String("Needs another house") : town->find_missing(cost);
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

Screen *make_place_info_screen(Place *place) {
	if (place->node->get_kind() == "barracks") {
		return new BarracksScreen(place);
	}
	return new PlaceInfoScreen(place);
}
Screen *make_recruit_screen(Place *place) {
	return new RecruitScreen(place);
}

} // namespace godot
