#include "game/game.h"
#include "rules/rules.h"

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
		town->queue_free();
	} else if (town) {
		remove_child(town);
	}
	town = value;
	selected.clear();
	if (camera) {
		camera->queue_free();
		camera = nullptr;
	}
	if (town) {
		add_child(town);
		move_child(town, 0);
		camera = memnew(TownCamera);
		camera->set_reach(town->get_map_size() * 0.42);
		const Array view = town->start["view"];
		camera->set_view(Vector3(view[0], 0, view[1]), view[2]);
		town->add_child(camera);
		camera->make_current();
	}
}

void Game::play_story(const String &new_start) {
	back_to_start();
	if (!new_start.is_empty()) {
		erase_story();
	}
	if (!story) {
		story = memnew(Town);
		story->begin(new_start.is_empty() ? (String)saved_story.get("start", "village") : new_start, saved_story);
	}
	show_town(story);
	save_story();
	open(make_map_screen());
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

void Game::play_battle(const String &start_name) {
	back_to_start();
	Town *battle = memnew(Town);
	battle->begin(start_name);
	show_town(battle);
	open(make_map_screen());
}

void Game::leave_town() {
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

/// What the town has to tell, below the top bar.
void Game::draw_notices(Control *canvas) const {
	float y = 98;
	for (const Notice &notice : town->notices) {
		const float seen = MIN(notice.seconds_left, 1.0), width = ui::width_of(notice.text, 17), middle = get_window_size().x / 2;
		canvas->draw_rect(Rect2(middle - width / 2 - 12, y - 17, width + 24, 24), Color(0, 0, 0, 0.55 * seen));
		canvas->draw_string(ui::font(ui::BOLD), Vector2(middle - width / 2, y), notice.text, HORIZONTAL_ALIGNMENT_LEFT, -1, 17, Color(ui::TITLE, seen));
		y += 27;
	}
}

void Game::change_settings(const Settings &value) {
	settings = value;
	apply_settings();
	Ref<ConfigFile> file;
	file.instantiate();
	file->set_value("sound", "music", settings.music);
	file->set_value("sound", "sounds", settings.sounds);
	file->set_value("picture", "quality", settings.quality);
	file->save(SETTINGS_FILE);
}

void Game::apply_settings() {
	set_volume("Music", settings.music);
	set_volume("Sounds", settings.sounds);
	Viewport *window = get_viewport();
	window->set_scaling_3d_scale(settings.quality == 0 ? 0.7 : 1.0);
	window->set_msaa_3d(settings.quality == 0 ? Viewport::MSAA_DISABLED : settings.quality == 1 ? Viewport::MSAA_2X : Viewport::MSAA_4X);
	RenderingServer::get_singleton()->directional_shadow_atlas_set_size(settings.quality == 0 ? 1024 : settings.quality == 1 ? 2048 : 4096, true);
}

void Game::_unhandled_input(const Ref<InputEvent> &event) {
	if (!camera || screens.empty() || !screens.back()->is_town_running()) {
		return;
	}
	Screen *screen = screens.back().get();
	const Ref<InputEventMouse> mouse = event;
	const Vector2 point = mouse.is_valid() ? mouse->get_position() : Vector2();
	camera->holding = screen->uses_drag();
	switch (camera->handle(event)) {
		case TownCamera::TAP: screen->tap(point); break;
		case TownCamera::DRAG: screen->drag(point); break;
		case TownCamera::DROP: screen->drop(point); break;
		case TownCamera::CANCEL: screen->cancel_drag(); break;
		case TownCamera::NOTHING: break;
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
				screens.back()->draw_marks(canvas);
				if (screens.back()->is_town_running()) {
					draw_notices(canvas);
				}
			}
		});
		content = ui::group(this, Rect2());
		Ref<ConfigFile> file;
		file.instantiate();
		file->load(SETTINGS_FILE); // when there is none yet, the values stay as they are
		settings.music = file->get_value("sound", "music", settings.music);
		settings.sounds = file->get_value("sound", "sounds", settings.sounds);
		settings.quality = file->get_value("picture", "quality", settings.quality);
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
		if (town && !screens.empty() && screens.back()->is_town_running()) {
			if (town->advance(delta)) {
				needs_update = true;
			}
			camera->glide(delta);
			if (town == story && (unsaved += delta) > (double)Rules::data()["save_every_seconds"]) {
				save_story();
			}
			if (town->people.empty()) {
				const bool was_story = town == story;
				back_to_start();
				open(make_lost_screen(was_story));
			}
		}
		if (!screens.empty()) {
			screens.back()->process();
		}
		if (needs_update && !Input::get_singleton()->is_mouse_button_pressed(MOUSE_BUTTON_LEFT)) {
			needs_refresh = true;
		}
		if (needs_refresh) {
			needs_refresh = needs_update = false;
			content->hide(); // freed only after the button that asked for this is done
			content->queue_free();
			content = ui::group(this, Rect2(Vector2(), get_window_size()));
			screens.back()->forget_live();
			screens.back()->build();
		} else if ((texts_age += delta) > 0.2) {
			texts_age = 0;
			screens.back()->update_live();
		}
		overlay->queue_redraw();
	} else if (what == NOTIFICATION_WM_GO_BACK_REQUEST && !screens.empty()) { // Android's back gesture
		if (screens.size() == 1) {
			save_story();
			get_tree()->quit();
		} else if (town && screens.size() == 2) {
			open(make_pause_screen());
		} else {
			back();
		}
	} else if (what == NOTIFICATION_WM_CLOSE_REQUEST || what == NOTIFICATION_APPLICATION_PAUSED) { // phones stop a game without asking
		save_story();
	} else if (what == NOTIFICATION_PREDELETE) {
		if (story && story != town) {
			memdelete(story);
		}
	}
}
