#include "game/game.h"
#include "rules/rules.h"

using namespace godot;

namespace {

// Menus stand over a picture of a town, or over the town that waits.
class MenuScreen : public Screen {
public:
	bool is_town_running() const override { return false; }
	void tap(const Vector2 &point) override {}

protected:
	void backdrop(const String &picture, float darkness) {
		Control *place = game->at(Game::TOP_LEFT);
		place->set_position(Vector2());
		const Vector2 size = game->get_window_size();
		const Ref<Texture2D> texture = ui::load_texture(picture);
		const Vector2 full = texture->get_size();
		const float scale = MAX(size.x / full.x, size.y / full.y);
		ui::image(place, texture, Rect2((size - full * scale) / 2, full * scale));
		ui::shade(place, Rect2(Vector2(), size), Color(0, 0, 0, darkness));
	}
	static Ref<Texture2D> get_view(const String &start) {
		return ui::load_texture(Dictionary(Rules::get("starts")[start])["picture"]);
	}
};

const char *TOWN_VIEW = "res://assets/ui/view_town.jpg", *VILLAGE_VIEW = "res://assets/ui/view_village.jpg";

class HomeScreen : public MenuScreen {
public:
	void build() override {
		backdrop(TOWN_VIEW, 0.35);
		Control *place = game->at(Game::MIDDLE);
		ui::panel(place, Rect2(40, 16, 224, 358));
		ui::image(place, ui::icon("emblem"), Rect2(94, 36, 116, 116));
		ui::text(place, "Tiny-ad", Rect2(40, 163, 224, 36), 32, ui::TITLE, ui::HEAD, ui::CENTER);
		ui::text(place, "Choose how to play", Rect2(40, 206, 224, 16), 16, ui::MUTED, ui::BODY, ui::CENTER);
		ui::button(place, "Settings", Rect2(60, 308, 184, 50), ui::BROWN, [this] { game->open(make_settings_screen()); });
		mode(place, 280, "Adventure", "One long story. Grow your town, meet monsters and take other towns.", "village", [this] { game->open(make_adventure_screen()); });
		mode(place, 550, "Single battle", "One battle, against the computer or with friends.", "town", [this] { game->open(make_battle_screen()); });
	}

private:
	static void mode(Control *place, float x, const String &name, const String &about, const String &start, const ui::Action &action) {
		ui::panel(place, Rect2(x, 16, 254, 358));
		ui::framed(place, get_view(start), Rect2(x + 16, 30, 222, 138));
		ui::text(place, name, Rect2(x + 16, 179, 222, 24), 21, ui::TITLE, ui::HEAD);
		ui::paragraph(place, about, Rect2(x + 16, 210, 226, 80));
		ui::button(place, "Play", Rect2(x + 16, 308, 222, 50), ui::GOLDEN, action, 20);
	}
};

class AdventureScreen : public MenuScreen {
public:
	void build() override {
		backdrop(VILLAGE_VIEW, 0);
		Control *panel = full_panel("Adventure");
		const Dictionary story = game->get_story();
		const Array order = Rules::data()["start_order"];
		const bool choosing = story.is_empty() || starting_again;
		const String shown = choosing ? order[start] : story.get("start", "village");
		ui::framed(panel, get_view(shown), Rect2(54, 72, 400, 214));
		ui::paragraph(panel, "The game stops when you close it and goes on from the same moment. The story is lost if all your people die.", Rect2(54, 298, 400, 60));
		if (choosing) {
			ui::text(panel, "A new story, begin with", Rect2(476, 72, 300, 19), 17, ui::TITLE, ui::HEAD);
			for (int i = 0; i < order.size(); i++) {
				const Dictionary rules = Rules::get("starts")[order[i]];
				ui::choice(panel, rules["name"], Rect2(476, 100 + i * 46, 314, 42), start == i, [this, i] {
					start = i;
					game->refresh();
				});
			}
			ui::paragraph(panel, Dictionary(Rules::get("starts")[shown])["about"], Rect2(476, 242, 314, 66), 15, ui::TEXT);
			ui::button(panel, "Begin", Rect2(476, 318, 314, 50), ui::GOLDEN, [this, shown] { game->play_story(shown); }, 21);
			return;
		}
		const int day = story["day"], people = story["people_count"];
		if (asking) {
			ui::text(panel, "Start a new story?", Rect2(476, 72, 300, 19), 17, ui::TITLE, ui::HEAD);
			ui::paragraph(panel, vformat("There is only one story at a time. Your town of day %d and its %d people will be erased for good.", day, people),
					Rect2(476, 102, 314, 90), 17, ui::TEXT);
			ui::button(panel, "Keep my story", Rect2(476, 256, 314, 54), ui::GOLDEN, [this] {
				asking = false;
				game->refresh();
			}, 21);
			ui::button(panel, "Start again", Rect2(476, 320, 314, 48), ui::BROWN, [this] {
				starting_again = true; // the old one is erased only when the new one begins
				game->refresh();
			});
			return;
		}
		ui::text(panel, "Your story, day " + itos(day), Rect2(476, 72, 300, 19), 17, ui::TITLE, ui::HEAD);
		const struct {
			const char *icon, *name;
			int value;
		} ROWS[] = { { "people", "People", people }, { "scroll", "General level", (int)story["general_level"] },
			{ "morale", "Morale", (int)story["morale"] } };
		for (int i = 0; i < 3; i++) {
			const float y = 101 + i * 50;
			ui::box(panel, Rect2(476, y, 314, 44));
			ui::framed(panel, ui::icon(ROWS[i].icon), Rect2(484, y + 5, 34, 34));
			ui::text(panel, ROWS[i].name, Rect2(528, y + 13, 150, 17), 17, ui::MUTED, ui::BODY);
			ui::text(panel, itos(ROWS[i].value), Rect2(700, y + 13, 77, 17), 17, ui::TEXT, ui::BOLD, ui::RIGHT);
		}
		ui::button(panel, "Continue", Rect2(476, 256, 314, 54), ui::GOLDEN, [this] { game->play_story(); }, 21);
		ui::button(panel, "Start a new story", Rect2(476, 320, 314, 48), ui::BROWN, [this] {
			asking = true;
			game->refresh();
		});
	}

private:
	bool asking = false, starting_again = false;
	int start = 0; // of the start_order
};

class BattleScreen : public MenuScreen {
public:
	void build() override {
		backdrop(TOWN_VIEW, 0);
		Control *panel = full_panel("Single battle");
		const Dictionary battle = Rules::get("battle");
		const PackedStringArray maps = battle["maps"];
		row(panel, 0, "Against", { "Computer", "Friends" }, &against);
		row(panel, 1, "Map", maps, &map);
		row(panel, 2, "Start with", { "Only people", "Village", "Full town" }, &size);
		if (against == 0) {
			row(panel, 3, "Computer", battle["levels"], &level);
		} else {
			ui::text(panel, "Friends", Rect2(54, 334, 100, 17), 17);
			ui::text(panel, "You meet them on the next screen.", Rect2(160, 334, 330, 17), 16, ui::MUTED, ui::BODY);
		}
		const String start = Array(Rules::data()["start_order"])[size];
		ui::framed(panel, get_view(start), Rect2(500, 72, 290, 150));
		ui::text(panel, String(maps[map]) + ", " + String(Dictionary(Rules::get("starts")[start])["name"]).to_lower(), Rect2(500, 233, 290, 17), 17);
		ui::text(panel, "You lose when all your people die.", Rect2(500, 256, 290, 16), 16, ui::MUTED, ui::BODY);
		const Rect2 rect = Rect2(500, 314, 290, 54);
		if (against == 0) {
			ui::button(panel, "Start battle", rect, ui::GOLDEN, [this, start] { game->play_battle(start); }, 21);
		} else {
			ui::button(panel, "Find friends", rect, ui::GOLDEN, [this] { game->open(make_friends_screen()); }, 21);
		}
	}

private:
	void row(Control *panel, int number, const String &name, const PackedStringArray &names, int *value) {
		const float y = 72 + number * 82;
		ui::text(panel, name, Rect2(54, y + 16, 100, 17), 17);
		ui::choices(panel, names, Rect2(160, y, 318, 50), *value, [this, value](int i) {
			*value = i;
			game->refresh();
		});
	}

	int against = 0, map = 0, size = 1, level = 1;
};

// Meeting friends. Nothing is sent yet, this only shows how it will look.
class FriendsScreen : public MenuScreen {
public:
	void build() override {
		backdrop(TOWN_VIEW, 0);
		Control *panel = full_panel("Battle with friends");
		ui::choices(panel, { "Same Wi-Fi", "Internet" }, Rect2(54, 72, 357, 46), network, [this](int i) {
			network = i;
			state = NONE;
			game->refresh();
		});
		if (network == 0) {
			ui::text(panel, "Games found near you", Rect2(54, 158, 300, 19), 17, ui::TITLE, ui::HEAD);
			ui::box(panel, Rect2(54, 186, 357, 64));
			ui::text(panel, "Plains, small village", Rect2(65, 200, 230, 17), 17);
			ui::text(panel, "1 of 2 players", Rect2(65, 220, 230, 15), 15, ui::MUTED, ui::BODY);
			ui::button(panel, "Join", Rect2(312, 195, 92, 46), ui::BROWN, [this] { set_state(JOINED); });
			ui::text(panel, "Everyone must be on the same Wi-Fi.", Rect2(54, 260, 357, 16), 16, ui::MUTED, ui::BODY);
			ui::button(panel, "Open my own game", Rect2(54, 318, 357, 50), ui::BROWN, [this] { set_state(HOSTING); });
		} else {
			ui::image(panel, ui::icon("lock"), Rect2(54, 158, 40, 40));
			ui::text(panel, "Playing over the internet comes later.", Rect2(106, 169, 305, 18), 17);
		}

		static const char *TITLES[] = { "No game yet", "Your game", "Game joined" };
		static const char *MESSAGES[] = { "Needs 2 players", "Waiting for a friend", "Your friend starts the battle" };
		ui::text(panel, TITLES[state], Rect2(433, 72, 300, 19), 17, ui::TITLE, ui::HEAD);
		if (state == NONE) {
			ui::paragraph(panel, "Join a game or open your own to see the players here.", Rect2(433, 102, 357, 50), 17);
		} else {
			player(panel, 0, state == HOSTING ? "You" : "Your friend", state == HOSTING ? "Ready" : "Opened the game");
			player(panel, 1, state == HOSTING ? "Free place" : "You", state == HOSTING ? "Waiting" : "Ready");
			ui::button(panel, "Leave this game", Rect2(433, 318, 357, 50), ui::BROWN, [this] { set_state(NONE); });
		}
		ui::message(panel, MESSAGES[state], Rect2(433, state == NONE ? 322 : 262, 357, 46));
	}

private:
	enum State { NONE, HOSTING, JOINED };

	void set_state(State value) {
		state = value;
		game->refresh();
	}

	static void player(Control *panel, int number, const String &name, const String &note) {
		const float y = 100 + number * 54;
		ui::box(panel, Rect2(433, y, 357, 48));
		ui::shade(panel, Rect2(445, y + 12, 24, 24), ui::GOLD);
		ui::shade(panel, Rect2(447, y + 14, 20, 20), Color::hex(number == 0 ? 0x2F56C8FF : 0xB3261EFF));
		ui::text(panel, name, Rect2(481, y + 15, 150, 17), 17);
		ui::text(panel, note, Rect2(620, y + 15, 158, 17), 16, ui::MUTED, ui::BODY, ui::RIGHT);
	}

	int network = 0;
	State state = NONE;
};

/// The two sound sliders, the same when paused and in the settings.
void sound_sliders(Game *game, Control *panel, const Rect2 &area) {
	const char *NAMES[] = { "Music", "Sounds" };
	for (int i = 0; i < 2; i++) {
		const float y = area.position.y + i * 46;
		const auto get_label = [](int value) { return value == 0 ? String("Off") : itos(value) + "%"; };
		const int value = i == 0 ? game->settings.music : game->settings.sounds;
		ui::text(panel, NAMES[i], Rect2(area.position.x, y + 14, 80, 17), 17);
		Label *number = ui::text(panel, get_label(value), Rect2(area.get_end().x - 50, y + 14, 50, 17), 17, ui::TEXT, ui::BOLD, ui::RIGHT);
		ui::slider(panel, Rect2(area.position.x + 86, y, area.size.x - 144, 46), 0, 100, 5, value, [game, i, number, get_label](float chosen) {
			Settings settings = game->settings;
			(i == 0 ? settings.music : settings.sounds) = chosen;
			game->change_settings(settings);
			number->set_text(get_label(chosen));
		});
	}
}

class PauseScreen : public MenuScreen {
public:
	void build() override {
		const Vector2 size = game->get_window_size();
		Control *place = game->at(Game::MIDDLE);
		ui::shade(place, Rect2((Vector2(844, 390) - size) / 2, size), Color(0, 0, 0, 0.5));
		ui::panel(place, Rect2(232, 18, 380, 354));
		ui::text(place, "Game paused", Rect2(232, 38, 380, 26), 24, ui::TITLE, ui::HEAD, ui::CENTER);
		ui::button(place, "Continue", Rect2(260, 85, 324, 54), ui::GOLDEN, [this] { game->back(); }, 21);
		sound_sliders(game, place, Rect2(260, 160, 324, 92));
		const bool story = game->town == game->story;
		ui::button(place, story ? "Save and leave" : "Leave the battle", Rect2(260, 273, 324, 50), ui::BROWN, [this] { game->leave_town(); });
		ui::text(place, story ? "You come back to this same moment." : "This battle ends when you leave.", Rect2(232, 332, 380, 16), 16, ui::MUTED, ui::BODY, ui::CENTER);
	}
};

// Everyone is dead.
class LostScreen : public MenuScreen {
public:
	explicit LostScreen(bool story) :
			story(story) {}

	void build() override {
		const Vector2 size = game->get_window_size();
		Control *place = game->at(Game::MIDDLE);
		ui::shade(place, Rect2((Vector2(844, 390) - size) / 2, size), Color(0, 0, 0, 0.5));
		ui::panel(place, Rect2(232, 48, 380, 294));
		ui::image(place, ui::icon("skull"), Rect2(382, 66, 80, 80));
		ui::text(place, "Nobody is left", Rect2(232, 154, 380, 26), 24, ui::TITLE, ui::HEAD, ui::CENTER);
		ui::text(place, "Your town lived until day " + itos(game->town->day) + ".", Rect2(232, 192, 380, 18), 17, ui::TEXT, ui::BODY, ui::CENTER);
		if (story) {
			ui::button(place, "Start a new story", Rect2(260, 224, 324, 48), ui::GOLDEN, [this] {
				const String start = game->town->start_name;
				game->play_story(start);
			}, 20);
		}
		ui::button(place, "Leave", Rect2(260, 280, 324, 44), ui::BROWN, [this] { game->leave_town(); });
	}

private:
	bool story;
};

class SettingsScreen : public MenuScreen {
public:
	void build() override {
		backdrop(TOWN_VIEW, 0);
		Control *panel = full_panel("Settings");
		ui::text(panel, "Sound", Rect2(54, 72, 200, 19), 17, ui::TITLE, ui::HEAD);
		sound_sliders(game, panel, Rect2(54, 98, 355, 92));
		ui::text(panel, "Picture quality", Rect2(54, 206, 250, 19), 17, ui::TITLE, ui::HEAD);
		ui::choices(panel, { "Low", "Medium", "High" }, Rect2(54, 236, 355, 48), game->settings.quality, [this](int i) {
			Settings settings = game->settings;
			settings.quality = i;
			game->change_settings(settings);
			game->refresh();
		});
		static const char *NOTES[] = { "Smoother on older phones.", "Good for most phones.", "For strong phones and PC." };
		ui::text(panel, NOTES[game->settings.quality], Rect2(54, 294, 355, 16), 16, ui::MUTED, ui::BODY);
		ui::text(panel, "Credits", Rect2(435, 72, 200, 19), 17, ui::TITLE, ui::HEAD);
		ui::box(panel, Rect2(435, 101, 355, 172));
		ui::paragraph(panel,
				"Panels, buttons, icons, ground, tools, weapons and people's movements come from 0 A.D. by Wildfire Games (wildfiregames.com), under the licence CC BY-SA 3.0 "
				"(creativecommons.org/licenses/by-sa/3.0). Some were changed.\n\nFonts: Alegreya Sans by Juan Pablo del Peral, and Cinzel by "
				"Natanael Gama, under the SIL Open Font License.",
				Rect2(450, 113, 326, 150), 16, ui::TEXT);
	}
};

} // namespace

namespace godot {

Screen *make_home_screen() {
	return new HomeScreen;
}
Screen *make_adventure_screen() {
	return new AdventureScreen;
}
Screen *make_battle_screen() {
	return new BattleScreen;
}
Screen *make_friends_screen() {
	return new FriendsScreen;
}
Screen *make_pause_screen() {
	return new PauseScreen;
}
Screen *make_settings_screen() {
	return new SettingsScreen;
}
Screen *make_lost_screen(bool story) {
	return new LostScreen(story);
}

} // namespace godot
