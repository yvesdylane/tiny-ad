#include "game/game.h"
#include "rules/rules.h"
#include "screens/hud.h"

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/classes/config_file.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_mouse.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>

using namespace godot;

namespace {

const char *SETTINGS_FILE = "user://settings.cfg";
const char *STORY_FILE = "user://story.save", *NEW_STORY_FILE = "user://story.new";
const int STORY_VERSION = 1;
const Vector2 DESIGN = Vector2(844, 390);
const float MARGIN = 40; // the design keeps this far from the left and right edges

void set_volume(const char *bus, int percent) {
	AudioServer *audio = AudioServer::get_singleton();
	int number = audio->get_bus_index(bus);
	if (number < 0) {
		number = audio->get_bus_count();
		audio->add_bus();
		audio->set_bus_name(number, bus);
	}
	audio->set_bus_mute(number, percent == 0);
	audio->set_bus_volume_db(number, Math::linear_to_db(MAX(percent, 1) / 100.0));
}

} // namespace

Control *Game::at(Side side) const {
	const Vector2 size = get_window_size(), extra = size - DESIGN;
	// Phones with a camera hole or rounded corners say which part of the screen is safe.
	const Vector2 screen = DisplayServer::get_singleton()->window_get_size();
	const Rect2 safe = DisplayServer::get_singleton()->get_display_safe_area();
	const float hidden = MAX(safe.position.x, screen.x - safe.get_end().x) * size.x / MAX(screen.x, 1.0f);
	const float inset = CLAMP(hidden + 8 - MARGIN, 0.0f, 60.0f);
	const float left = inset, right = extra.x - inset;
	Vector2 position;
	switch (side) {
		case TOP_LEFT: position = Vector2(left, 0); break;
		case TOP: position = Vector2(extra.x / 2, 0); break;
		case TOP_RIGHT: position = Vector2(right, 0); break;
		case BOTTOM_LEFT: position = Vector2(left, extra.y); break;
		case BOTTOM: position = Vector2(extra.x / 2, extra.y); break;
		case BOTTOM_RIGHT: position = Vector2(right, extra.y); break;
		case MIDDLE: position = extra / 2; break;
	}
	return ui::group(content, Rect2(position, DESIGN));
}

void Game::open(Screen *screen) {
	screen->game = this;
	screens.emplace_back(screen);
	needs_refresh = true;
}

void Game::close(size_t count) {
	for (; count > 0 && screens.size() > 1; count--) {
		screens.back()->closing();
		closed.push_back(std::move(screens.back())); // it may still be running, so it goes a little later
		screens.pop_back();
	}
	needs_refresh = true;
}

void Game::back() {
	close(1);
}

void Game::back_to_start() {
	close(screens.size() - 1);
}

void Game::refresh() {
	needs_refresh = true;
}

void Game::show_town(Town *value) {
	if (town && town != story) {
		town->ground->towns[0]->queue_free(); // with the other town of a battle
	} else if (town) {
		remove_child(town);
	}
	town = value;
	is_over = false;
	set_paused(false);
	set_speed(1);
	runs = true;
	if (camera) {
		camera->queue_free();
		camera = nullptr;
	}
	if (town) {
		Town *first = town->ground->towns[0]; // the other one is a part of it
		add_child(first);
		move_child(first, 0);
		camera = memnew(TownCamera);
		camera->set_reach(town->get_map_size() * (town->is_round() ? 0.47 : 0.42), town->is_round());
		const Array view = town->start["view"];
		camera->set_view(town->get_beginning() + Vector3(view[0], 0, view[1]), view[2]);
		camera->add_child(town->make_darkness());
		camera->set_cull_mask(Town::get_seen_layers());
		town->add_child(camera);
		camera->make_current();
	}
}

void Game::play_story(const String &new_start, const Dictionary &choice) {
	back_to_start();
	if (!new_start.is_empty()) {
		erase_story();
	}
	if (!story) {
		story = memnew(Town);
		story->begin(new_start.is_empty() ? (String)saved_story.get("start", "village") : new_start, saved_story, choice);
	}
	show_town(story);
	save_story();
	open(make_session_screen());
}

Dictionary Game::get_story() const {
	return story ? story->save() : saved_story;
}

/// Writes a new file first, so that a phone that stops halfway leaves the old one whole.
void Game::save_story() {
	unsaved = 0;
	if (!story || story->people.empty()) {
		return;
	}
	saved_story = story->save();
	saved_story["version"] = STORY_VERSION;
	const Ref<FileAccess> file = FileAccess::open(NEW_STORY_FILE, FileAccess::WRITE);
	ERR_FAIL_COND_MSG(file.is_null(), "The story can't be saved.");
	const bool written = file->store_var(saved_story);
	file->close();
	ERR_FAIL_COND_MSG(!written, "The story can't be saved.");
	DirAccess::rename_absolute(NEW_STORY_FILE, STORY_FILE);
}

void Game::erase_story() {
	saved_story = Dictionary();
	if (story) {
		if (story == town) {
			show_town(nullptr);
		}
		story->queue_free();
		story = nullptr;
	}
	if (FileAccess::file_exists(STORY_FILE)) {
		DirAccess::remove_absolute(STORY_FILE);
	}
}

void Game::play_battle(const String &start_name, const Dictionary &choice) {
	back_to_start();
	Town *battle = memnew(Town);
	battle->all_known = true;
	battle->begin(start_name, Dictionary(), choice);
	show_town(battle);
	open(make_session_screen());
}

void Game::play_with_friend() {
	back_to_start();
	Town *battle = memnew(Town);
	battle->all_known = true;
	battle->begin(link->get_start(), Dictionary(), link->get_choice());
	Town *own = battle->ground->towns[link->is_host() ? 0 : 1];
	if (own != battle) {
		battle->set_viewed(false);
		own->set_viewed(true);
	}
	link->play(own);
	show_town(own);
	open(make_session_screen());
}

void Game::leave_town() {
	link.reset();
	if (town == story) {
		if (story->people.empty()) {
			erase_story();
		} else {
			save_story();
		}
	}
	back_to_start();
	show_town(nullptr);
}

/// What the town has to tell, at the left as messages are in 0 A.D.
void Game::draw_notices(Control *canvas) const {
	const int SIZE = 17;
	const size_t MOST = 4;
	float y = 131;
	for (size_t i = town->notices.size() > MOST ? town->notices.size() - MOST : 0; i < town->notices.size(); i++) {
		const Notice &notice = town->notices[i];
		const float seen = MIN(notice.seconds_left, 1.0);
		canvas->draw_string_outline(ui::font(ui::BOLD), Vector2(8, y), notice.text, HORIZONTAL_ALIGNMENT_LEFT, -1, SIZE, 5, Color(0, 0, 0, seen));
		canvas->draw_string(ui::font(ui::BOLD), Vector2(8, y), notice.text, HORIZONTAL_ALIGNMENT_LEFT, -1, SIZE, Color(1, 1, 1, seen));
		y += 21;
	}
	if (link && link->get_waiting() > 1) {
		const float width = get_window_size().x;
		canvas->draw_rect(Rect2(width / 2 - 150, 96, 300, 40), Color(0, 0, 0, 0.7));
		canvas->draw_string(ui::font(ui::BOLD), Vector2(width / 2 - 150, 122), "Waiting for your friend...", HORIZONTAL_ALIGNMENT_CENTER, 300, 19, ui::TITLE);
	}
}

bool Game::is_mouse_on_panel() const {
	return get_viewport()->gui_get_hovered_control() != nullptr;
}

void Game::set_pointer(const String &name) {
	if (pointer == name) {
		return;
	}
	pointer = name;
	// All pictures point with their upper left corner.
	const Ref<Texture2D> picture = name.is_empty() ? Ref<Texture2D>() : ui::load_texture("res://assets/ui/cursors/" + name + ".png");
	Input::get_singleton()->set_custom_mouse_cursor(picture, Input::CURSOR_ARROW, Vector2());
}

void Game::set_paused(bool value) {
	if (value && link) {
		town->tell("A battle with a friend can't be paused");
		return;
	}
	paused = value;
	refresh();
}

void Game::set_speed(float value) {
	if (value != 1 && link) {
		town->tell("A battle with a friend has one speed");
		return;
	}
	speed = value;
	Engine::get_singleton()->set_time_scale(value);
}

void Game::quit() {
	save_story();
	get_tree()->quit();
}

void Game::change_settings(const Settings &value) {
	settings = value;
	apply_settings();
	Ref<ConfigFile> file;
	file.instantiate();
	file->set_value("sound", "music", settings.music);
	file->set_value("sound", "sounds", settings.sounds);
	file->set_value("picture", "quality", settings.quality);
	file->set_value("picture", "size", settings.size);
	file->set_value("picture", "in_window", !settings.full_screen);
	file->set_value("mouse", "edges", settings.edges);
	file->save(SETTINGS_FILE);
}

void Game::apply_settings() {
	set_volume("Music", settings.music);
	set_volume("Sounds", settings.sounds);
	Viewport *window = get_viewport();
	window->set_scaling_3d_scale(settings.quality == 0 ? 0.7 : 1.0);
	window->set_msaa_3d(settings.quality == 0 ? Viewport::MSAA_DISABLED : settings.quality == 1 ? Viewport::MSAA_2X : Viewport::MSAA_4X);
	DisplayServer *display = DisplayServer::get_singleton();
	const bool full = display->window_get_mode() == DisplayServer::WINDOW_MODE_FULLSCREEN;
	if (full != settings.full_screen) {
		display->window_set_mode(settings.full_screen ? DisplayServer::WINDOW_MODE_FULLSCREEN : DisplayServer::WINDOW_MODE_MAXIMIZED);
	}
	RenderingServer::get_singleton()->directional_shadow_atlas_set_size(settings.quality == 0 ? 1024 : settings.quality == 1 ? 2048 : 4096, true);
}

/// The panels in a town are as big as in 0 A.D. or a bit bigger, but always fit. Menus fill the window.
void Game::apply_size() {
	Window *window = get_window();
	const Vector2 size = window->get_size();
	const float least = MIN(size.x / 1024, size.y / 600);
	const float wanted = town ? MIN(MAX(1.0f, size.y / 1080) * settings.size / 100, least) : MIN(size.x / 1180, size.y / 560);
	if (Math::abs(window->get_content_scale_factor() - wanted) > 0.001) {
		window->set_content_scale_factor(wanted);
	}
}

void Game::handle_key(const Ref<InputEventKey> &key) {
	if (!key->is_pressed() || key->is_echo()) {
		return;
	}
	const Key code = key->get_keycode();
	if (code == KEY_F11 || (code == KEY_ENTER && key->is_alt_pressed())) {
		Settings changed = settings;
		changed.full_screen = !changed.full_screen;
		change_settings(changed);
	} else if (code == KEY_ESCAPE) {
		screens.back()->cancel();
	} else {
		screens.back()->press(key);
	}
}

void Game::_unhandled_input(const Ref<InputEvent> &event) {
	if (screens.empty()) {
		return;
	}
	if (const Ref<InputEventKey> key = event; key.is_valid()) {
		handle_key(key);
		return;
	}
	Screen *screen = screens.back().get();
	if (!camera || screen->is_dialog() || !screen->is_town_running()) {
		return;
	}
	const Ref<InputEventMouse> mouse = event;
	const Ref<InputEventMouseButton> button = event;
	const Vector2 point = mouse.is_valid() ? mouse->get_position() : Vector2();
	if (mouse.is_valid() && mouse->get_device() != InputEvent::DEVICE_ID_EMULATION) {
		camera->use_mouse();
	}
	if (button.is_valid() && button->is_pressed() && button->get_button_index() == MOUSE_BUTTON_RIGHT) {
		screen->order(point);
		return;
	}
	switch (camera->handle(event)) {
		case TownCamera::TAP: screen->tap(point); break;
		case TownCamera::DRAG: screen->drag(point); break;
		case TownCamera::DROP: screen->drop(point); break;
		case TownCamera::CANCEL: screen->cancel_drag(); break;
		case TownCamera::NOTHING: break;
	}
}

/// The mouse and the keys that are held down. Their speed does not depend on that of the game.
void Game::move_camera(double delta) {
	Screen *screen = screens.back().get();
	if (!screen->is_dialog() && screen->is_town_running()) {
		camera->steer(delta, get_mouse(), settings.edges && mouse_inside && !camera->is_dragging());
		if (camera->is_dragging()) { // also while the mouse is over a panel, which keeps its moves
			if (Input::get_singleton()->is_mouse_button_pressed(MOUSE_BUTTON_LEFT)) {
				screen->drag(get_mouse());
			} else {
				camera->let_go();
				screen->drop(get_mouse());
			}
		}
	}
	camera->glide(delta);
}

void Game::pass_time(double delta) {
	const bool now = link || (screens.back()->is_town_running() && !paused); // a friend does not wait
	if (runs != now) {
		runs = now;
		town->ground->towns[0]->set_process_mode(runs ? PROCESS_MODE_INHERIT : PROCESS_MODE_DISABLED); // people stand still
	}
	if (!runs) {
		return;
	}
	if (link) {
		if (link->advance(delta)) {
			needs_update = true;
		}
		if (link->get_state() == Link::ALONE && !is_over) {
			is_over = true;
			back_to_start();
			open(make_end_screen(false, false, link->get_trouble()));
			link.reset();
			return;
		}
	} else if (town->ground->towns[0]->advance(delta)) {
		needs_update = true;
	}
	if (town == story && (unsaved += delta) > (double)Rules::data()["save_every_seconds"]) {
		save_story();
	}
	look_for_end();
}

void Game::look_for_end() {
	const Town *other = town->get_rival();
	const bool lost = town->people.empty(), won = !lost && other && other->is_beaten();
	if ((lost || won) && !is_over) {
		is_over = true;
		back_to_start();
		open(make_end_screen(town == story, won));
	}
}

/// The open screen, and those below that are still seen.
void Game::build_screens() {
	content->hide(); // freed only after the button that asked for this is done
	content->queue_free();
	content = ui::group(this, Rect2(Vector2(), get_window_size()));
	move_child(hints, -1);
	size_t first = screens.size() - 1;
	while (first > 0 && screens[first]->is_dialog()) {
		first--;
	}
	for (size_t i = first; i < screens.size(); i++) {
		ui::forget_hints(); // only the one on top explains its buttons
		screens[i]->forget_live();
		screens[i]->build();
	}
}

void Game::_notification(int what) {
	if (Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	if (what == NOTIFICATION_READY) {
		set_anchors_and_offsets_preset(PRESET_FULL_RECT);
		set_mouse_filter(MOUSE_FILTER_IGNORE);
		set_texture_filter(TEXTURE_FILTER_LINEAR_WITH_MIPMAPS);
		overlay = ui::drawing(this, Rect2(), [this](Control *canvas) {
			if (camera && !screens.empty()) {
				for (const std::unique_ptr<Screen> &screen : screens) {
					screen->draw_marks(canvas);
				}
				draw_notices(canvas);
			}
		});
		overlay->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
		content = ui::group(this, Rect2());
		hints = ui::drawing(this, Rect2(), [this](Control *canvas) {
			if (mouse_inside && !Input::get_singleton()->is_mouse_button_pressed(MOUSE_BUTTON_LEFT)) {
				ui::draw_hint(canvas, get_mouse(), town ? town->stock : Dictionary());
			}
		});
		hints->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
		Ref<ConfigFile> file;
		file.instantiate();
		file->load(SETTINGS_FILE); // when there is none yet, the values stay as they are
		settings.music = file->get_value("sound", "music", settings.music);
		settings.sounds = file->get_value("sound", "sounds", settings.sounds);
		settings.quality = file->get_value("picture", "quality", settings.quality);
		settings.size = file->get_value("picture", "size", settings.size);
		settings.full_screen = !(bool)file->get_value("picture", "in_window", !settings.full_screen);
		settings.edges = file->get_value("mouse", "edges", settings.edges);
		apply_settings();
		get_tree()->set_quit_on_go_back(false);
		get_viewport()->connect("size_changed", callable_mp(this, &Game::refresh));
		if (FileAccess::file_exists(STORY_FILE)) {
			const Variant saved = FileAccess::open(STORY_FILE, FileAccess::READ)->get_var();
			if (saved.get_type() == Variant::DICTIONARY && (int)Dictionary(saved).get("version", 0) == STORY_VERSION) {
				saved_story = saved;
			} else {
				WARN_PRINT("The saved story can't be read.");
			}
		}
		open(make_home_screen());
		set_process(true);
		set_process_unhandled_input(true);
	} else if (what == NOTIFICATION_PROCESS) {
		closed.clear();
		const double delta = get_process_delta_time();
		if (town) {
			town->draw_portraits();
		}
		const double real_delta = delta / MAX(Engine::get_singleton()->get_time_scale(), 0.01);
		if (link && link->poll(real_delta)) {
			needs_update = true;
		}
		if (town) {
			move_camera(real_delta);
			pass_time(link ? real_delta : delta);
		}
		screens.back()->process(real_delta);
		set_pointer(screens.back()->get_pointer());
		if (needs_update && !Input::get_singleton()->is_mouse_button_pressed(MOUSE_BUTTON_LEFT)) {
			needs_refresh = true;
		}
		apply_size();
		if (needs_refresh) {
			needs_refresh = needs_update = false;
			build_screens();
		} else if ((texts_age += real_delta) > 0.2) {
			texts_age = 0;
			for (const std::unique_ptr<Screen> &screen : screens) {
				screen->update_live();
			}
		}
		overlay->queue_redraw();
		hints->queue_redraw();
	} else if (what == NOTIFICATION_WM_GO_BACK_REQUEST && !screens.empty()) { // Android's back gesture
		if (screens.size() == 1) {
			quit();
		} else {
			screens.back()->cancel();
		}
	} else if (what == NOTIFICATION_WM_MOUSE_ENTER || what == NOTIFICATION_WM_MOUSE_EXIT) {
		mouse_inside = what == NOTIFICATION_WM_MOUSE_ENTER;
	} else if (what == NOTIFICATION_WM_CLOSE_REQUEST || what == NOTIFICATION_APPLICATION_PAUSED) { // phones stop a game without asking
		save_story();
	} else if (what == NOTIFICATION_PREDELETE) {
		set_pointer("");
		if (story && story != town) {
			memdelete(story);
		}
	}
}
