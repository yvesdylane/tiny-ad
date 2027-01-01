#include "game/game.h"
#include "rules/rules.h"
#include "screens/hud.h"

using namespace godot;

namespace {

// Menus stand over a picture of a town, or over the town that waits.
class MenuScreen : public Screen {
public:
	bool is_town_running() const override { return false; }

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

// As in 0 A.D.: a column of stone at the left, and the world behind it.
class HomeScreen : public MenuScreen {
public:
	void build() override {
		backdrop(TOWN_VIEW, 0.1);
		const Vector2 size = game->get_window_size();
		Control *column = ui::group(game->get_layer(), Rect2(60, 0, 240, size.y));
		ui::drawing(column, Rect2(Vector2(), column->get_size()), [](Control *c) {
			const Vector2 size = c->get_size();
			c->draw_rect(Rect2(-14, 0, 14, size.y), Color(0, 0, 0, 0.25));
			c->draw_rect(Rect2(size.x, 0, 14, size.y), Color(0, 0, 0, 0.25));
			c->draw_texture_rect(ui::hud_picture("stone"), Rect2(Vector2(), size), true, Color(0.75, 0.68, 0.6));
			c->draw_rect(Rect2(0, 0, 2, size.y), ui::GOLD);
			c->draw_rect(Rect2(size.x - 2, 0, 2, size.y), ui::GOLD);
		});
		ui::image(column, ui::icon("emblem"), Rect2(68, 14, 104, 104));
		ui::text(column, "Tiny-ad", Rect2(0, 122, 240, 36), 32, ui::TITLE, ui::HEAD, ui::CENTER);
		const struct {
			const char *name;
			ui::Action action;
		} ENTRIES[] = {
			{ "Adventure", [this] { game->open(make_adventure_screen()); } },
			{ "Single battle", [this] { game->open(make_battle_screen()); } },
			{ "Controls", [this] { game->open(make_controls_screen()); } },
			{ "Settings", [this] { game->open(make_settings_screen()); } },
			{ "Leave the game", [this] { game->quit(); } },
		};
		float y = 180;
		for (const auto &entry : ENTRIES) {
			ui::stone_button(column, entry.name, Rect2(10, y, 220, 34), entry.action);
			y += 40;
		}
		ui::paragraph(column, "Art from 0 A.D. by Wildfire Games, CC BY-SA 3.0. See the settings.", Rect2(14, size.y - 44, 214, 40), 13, ui::MUTED, ui::BODY, ui::CENTER);
	}

	void cancel() override {}
};

// What a new game begins with, as the player chooses it.
class NewGameScreen : public MenuScreen {
protected:
	const Array starts = Rules::data()["start_order"], maps = Rules::data()["map_order"], wealths = Rules::data()["wealths"];
	int start = 0, map = 0, wealth = -1; // of these lists. The wealth is that of the start until the player chooses one.

	String get_start() const { return starts[start]; }
	Dictionary get_map() const { return Dictionary(Rules::data()["maps"])[maps[map]]; }
	int get_wealth() const { return wealth < 0 ? (int)Dictionary(Rules::get("starts")[get_start()])["wealth"] : wealth; }
	Dictionary get_choice() const {
		Dictionary choice;
		choice["map"] = maps[map];
		choice["wealth"] = Array(wealths[get_wealth()])[1];
		return choice;
	}

	/// "Very hard, 800 wide"
	String describe_map() const {
		static const char *DANGERS[] = { "No danger", "Very easy", "Easy", "Normal", "Hard", "Very hard" };
		return vformat("%s, %d wide", DANGERS[CLAMP((int)get_map()["danger"], 0, 5)], get_map()["size"]);
	}
	Ref<Texture2D> get_map_picture() const { return ui::load_texture("res://assets/ui/maps/" + String(maps[map]) + ".jpg"); }
	void choose_map(int number) {
		map = (number + maps.size()) % maps.size();
		game->refresh();
	}

	void start_choices(Control *panel, const Rect2 &rect) {
		PackedStringArray names;
		for (int i = 0; i < starts.size(); i++) {
			names.push_back(Dictionary(Rules::get("starts")[starts[i]])["short"]);
		}
		ui::choices(panel, names, rect, start, [this](int i) {
			start = i;
			game->refresh();
		});
	}
	void wealth_choices(Control *panel, const Rect2 &rect) {
		PackedStringArray names;
		for (int i = 0; i < wealths.size(); i++) {
			names.push_back(Array(wealths[i])[0]);
		}
		ui::choices(panel, names, rect, get_wealth(), [this](int i) {
			wealth = i;
			game->refresh();
		});
	}
	String describe_wealth() const { return itos(Array(wealths[get_wealth()])[1]) + " of each: food, wood, stone, iron, leather."; }
};

class AdventureScreen : public NewGameScreen {
public:
	void build() override {
		backdrop(VILLAGE_VIEW, 0);
		Control *panel = full_panel("Adventure");
		const Dictionary story = game->get_story();
		const bool choosing = story.is_empty() || starting_again;
		const String shown = story.get("start", "village");
		if (choosing) {
			for (int i = 0; i < maps.size(); i++) {
				const Dictionary one = Dictionary(Rules::data()["maps"])[maps[i]];
				ui::choice(panel, one["name"], Rect2(54, 72 + i * 33, 150, 30), i == map, [this, i] { choose_map(i); });
			}
			ui::framed(panel, get_map_picture(), Rect2(234, 72, 200, 200));
			ui::text(panel, describe_map(), Rect2(214, 281, 240, 17), 16, ui::TITLE, ui::BOLD, ui::CENTER);
			ui::paragraph(panel, get_map()["about"], Rect2(214, 302, 240, 66), 15, ui::TEXT, ui::BODY, ui::CENTER);
			ui::text(panel, "A new story, begin with", Rect2(476, 72, 300, 19), 17, ui::TITLE, ui::HEAD);
			start_choices(panel, Rect2(476, 97, 314, 42));
			ui::paragraph(panel, Dictionary(Rules::get("starts")[get_start()])["about"], Rect2(476, 147, 314, 66), 15, ui::TEXT);
			ui::text(panel, "Starting resources", Rect2(476, 220, 300, 19), 17, ui::TITLE, ui::HEAD);
			wealth_choices(panel, Rect2(476, 245, 314, 42));
			ui::text(panel, describe_wealth(), Rect2(476, 293, 314, 17), 15, ui::TEXT, ui::BODY);
			ui::button(panel, "Begin", Rect2(476, 320, 314, 48), ui::GOLDEN, [this] { game->play_story(get_start(), get_choice()); }, 21);
			return;
		}
		ui::framed(panel, get_view(shown), Rect2(54, 72, 400, 214));
		ui::paragraph(panel, "The game stops when you close it and goes on from the same moment. The story is lost if all your people die.", Rect2(54, 298, 400, 60));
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
};

class BattleScreen : public NewGameScreen {
public:
	BattleScreen() { start = 1; }

	void build() override {
		backdrop(TOWN_VIEW, 0);
		Control *panel = full_panel("Single battle");
		const Dictionary battle = Rules::get("battle");
		row(panel, 0, "Against", { "Computer", "Friends" }, &against);
		start_choices(panel, name_row(panel, 1, "Start with"));
		wealth_choices(panel, name_row(panel, 2, "Resources"));
		if (against == 0) {
			row(panel, 3, "Computer", battle["levels"], &level);
		} else {
			ui::text(panel, "Friends", Rect2(54, 334, 100, 17), 17);
			ui::text(panel, "You meet them on the next screen.", Rect2(160, 334, 330, 17), 16, ui::MUTED, ui::BODY);
		}
		ui::button(panel, "<", Rect2(500, 72, 40, 36), ui::BROWN, [this] { choose_map(map - 1); });
		ui::text(panel, get_map()["name"], Rect2(544, 81, 202, 18), 18, ui::TITLE, ui::HEAD, ui::CENTER);
		ui::button(panel, ">", Rect2(750, 72, 40, 36), ui::BROWN, [this] { choose_map(map + 1); });
		ui::framed(panel, get_map_picture(), Rect2(500, 116, 150, 150));
		ui::text(panel, describe_map(), Rect2(662, 118, 128, 17), 15, ui::TITLE, ui::BOLD);
		ui::paragraph(panel, get_map()["about"], Rect2(662, 140, 128, 126), 14, ui::TEXT);
		ui::text(panel, describe_wealth(), Rect2(500, 274, 290, 16), 15, ui::TEXT, ui::BODY);
		ui::text(panel, "You lose when all your people die.", Rect2(500, 292, 290, 16), 15, ui::MUTED, ui::BODY);
		const Rect2 rect = Rect2(500, 314, 290, 54);
		if (against == 0) {
			ui::button(panel, "Start battle", rect, ui::GOLDEN, [this] { game->play_battle(get_start(), get_choice()); }, 21);
		} else {
			ui::button(panel, "Find friends", rect, ui::GOLDEN, [this] { game->open(make_friends_screen()); }, 21);
		}
	}

private:
	/// Returns where its choices go.
	Rect2 name_row(Control *panel, int number, const String &name) {
		const float y = 72 + number * 82;
		ui::text(panel, name, Rect2(54, y + 16, 100, 17), 17);
		return Rect2(160, y, 318, 50);
	}
	void row(Control *panel, int number, const String &name, const PackedStringArray &names, int *value) {
		ui::choices(panel, names, name_row(panel, number, name), *value, [this, value](int i) {
			*value = i;
			game->refresh();
		});
	}

	int against = 0, level = 1;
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
			ui::text(panel, "Green Valley, town centre", Rect2(65, 200, 230, 17), 17);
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

// Asks before something that can't be undone.
class QuestionScreen : public Dialog {
public:
	QuestionScreen(const String &title, const String &text, const String &yes, const ui::Action &action) :
			title(title), text(text), yes(yes), action(action) {}

	void build() override {
		Control *place = low_panel(180, false);
		ui::text(place, title, Rect2(54, 226, 690, 26), 22, ui::TITLE, ui::HEAD);
		ui::paragraph(place, text, Rect2(54, 262, 720, 44), 18, ui::TEXT);
		ui::button(place, "Cancel", Rect2(54, 322, 200, 46), ui::BROWN, [this] { game->back(); });
		ui::button(place, yes, Rect2(590, 322, 200, 46), ui::GOLDEN, [this] {
			const ui::Action todo = action;
			game->back();
			todo();
		});
	}

private:
	String title, text, yes;
	ui::Action action;
};

class ControlsScreen : public Dialog {
public:
	bool is_town_running() const override { return false; }

	void build() override {
		Control *panel = full_panel("Controls");
		const String wasd = ui::key_name(KEY_W) + " " + ui::key_name(KEY_A) + " " + ui::key_name(KEY_S) + " " + ui::key_name(KEY_D);
		const auto key = [](Key value) { return ui::key_name(value); };
		const std::vector<std::pair<String, String>> columns[] = {
			{
					{ "Click, or draw a box", "Select" },
					{ "Double click", "All alike on the screen" },
					{ "Shift, Ctrl and click", "Add, leave out" },
					{ "Right click", "Go there, work there" },
					{ "Double click on a place", "The same" },
					{ "Shift and right click", "Do that afterwards" },
					{ "Right button, and draw a line", "Where a formation stands" },
					{ "Right click, with a building", "Where new people go" },
					{ key(KEY_G) + ", " + key(KEY_P) + ", " + key(KEY_J) + ", " + key(KEY_T) + " and right click", "Guard, patrol, build, attack" },
					{ key(KEY_P) + ", then draw a box", "Patrol that part of the border" },
					{ key(KEY_H) + ", " + key(KEY_Y), "Stop, back to work" },
					{ "Ctrl and 1 to 0", "Number a unit or group" },
					{ "1 to 0", "Select it, twice to see it" },
					{ key(KEY_PERIOD) + ", " + key(KEY_SLASH), "Next idle person, soldier" },
			},
			{
					{ "Arrows, " + wasd + ", edges", "Move the camera" },
					{ "Middle button", "Pull the map along" },
					{ "Wheel", "Closer, farther" },
					{ key(KEY_Q) + ", " + key(KEY_E) + ", Shift and wheel", "Turn the camera" },
					{ key(KEY_R) + ", " + key(KEY_F), "Turn it back, follow someone" },
					{ "Ctrl and F5 to F8, F5 to F8", "Keep a place, go there" },
					{ key(KEY_Z) + " " + key(KEY_X) + " " + key(KEY_C) + " ..., with Shift", "Recruit 1, recruit 5" },
					{ key(KEY_U) + ", " + key(KEY_DELETE), "Let people out, destroy" },
					{ key(KEY_BRACKETLEFT) + " and " + key(KEY_BRACKETRIGHT) + ", or drag", "Turn a new building" },
					{ key(KEY_K), "Send up a flare" },
					{ key(KEY_L), "Units, and what they become" },
					{ "Pause, Shift and space", "Pause the game" },
					{ "Alt and " + key(KEY_G) + ", F10, F11", "Hide panels, menu, full screen" },
			},
		};
		for (int i = 0; i < 2; i++) {
			float y = 74;
			for (const std::pair<String, String> &row : columns[i]) {
				const float x = 54 + i * 378;
				const int size = ui::width_of(row.first, 15) > 188 ? 13 : 15;
				ui::text(panel, row.first, Rect2(x, y, 190, 18), size, ui::TITLE);
				ui::text(panel, row.second, Rect2(x + 194, y, 176, 18), 15, ui::TEXT, ui::BODY);
				y += 22.5;
			}
		}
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
				const Array starts = Rules::data()["start_order"];
				const String start = starts.has(game->town->start_name) ? game->town->start_name : (String)starts[1]; // an older one can't be chosen any more
				Dictionary choice; // the same map again, but new land
				choice["map"] = game->town->land.get("map", Array(Rules::data()["map_order"])[0]);
				choice["wealth"] = game->town->land.get("wealth", Array(Array(Rules::data()["wealths"])[0])[1]);
				game->play_story(start, choice);
			}, 20);
		}
		ui::button(place, "Leave", Rect2(260, 280, 324, 44), ui::BROWN, [this] { game->leave_town(); });
	}

	void cancel() override { game->leave_town(); }

private:
	bool story;
};

class SettingsScreen : public MenuScreen {
public:
	bool is_dialog() const override { return game->town != nullptr; }

	void build() override {
		if (!game->town) {
			backdrop(TOWN_VIEW, 0);
		}
		Control *panel = full_panel("Settings");
		ui::text(panel, "Sound", Rect2(54, 66, 200, 19), 17, ui::TITLE, ui::HEAD);
		sound_sliders(game, panel, Rect2(54, 86, 355, 92));
		const auto row = [&](float y, const String &name, const PackedStringArray &names, int chosen, const std::function<void(Settings &, int)> &change) {
			ui::text(panel, name, Rect2(54, y + 10, 130, 18), 16);
			ui::choices(panel, names, Rect2(176, y, 233, 38), chosen, [this, change](int i) {
				Settings settings = game->settings;
				change(settings, i);
				game->change_settings(settings);
				game->refresh();
			});
		};
		const Settings &now = game->settings;
		row(186, "Picture", { "Low", "Medium", "High" }, now.quality, [](Settings &settings, int i) { settings.quality = i; });
		row(232, "Size of panels", { "100%", "125%", "150%" }, (now.size - 100) / 25, [](Settings &settings, int i) { settings.size = 100 + i * 25; });
		row(278, "Full screen", { "Off", "On" }, now.full_screen, [](Settings &settings, int i) { settings.full_screen = i == 1; });
		row(324, "Move at the edges", { "Off", "On" }, now.edges, [](Settings &settings, int i) { settings.edges = i == 1; });
		ui::text(panel, "Credits", Rect2(435, 66, 200, 19), 17, ui::TITLE, ui::HEAD);
		ui::box(panel, Rect2(435, 95, 355, 190));
		ui::paragraph(panel,
				"Panels, buttons, icons, mouse pointers, ground, tools, weapons, animals and people's movements come from 0 A.D. by Wildfire Games (wildfiregames.com), under the licence CC BY-SA 3.0 "
				"(creativecommons.org/licenses/by-sa/3.0). Some were changed.\n\nFonts: Alegreya Sans by Juan Pablo del Peral, and Cinzel by "
				"Natanael Gama, under the SIL Open Font License.",
				Rect2(450, 107, 326, 170), 16, ui::TEXT);
		if (!game->town) {
			ui::text(panel, "Panels change their size only in a town.", Rect2(435, 338, 355, 18), 15, ui::MUTED, ui::BODY);
		}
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
Screen *make_controls_screen() {
	return new ControlsScreen;
}
Screen *make_question_screen(const String &title, const String &text, const String &yes, const ui::Action &action) {
	return new QuestionScreen(title, text, yes, action);
}
Screen *make_settings_screen() {
	return new SettingsScreen;
}
Screen *make_lost_screen(bool story) {
	return new LostScreen(story);
}

} // namespace godot
