#include "screens/screens.h"
#include "game/game.h"

using namespace godot;

void Screen::cancel() {
	game->back();
}

void Screen::block() {
	const Vector2 size = game->get_window_size();
	Control *all = ui::group(game->at(Game::MIDDLE), Rect2((Vector2(844, 390) - size) / 2, size));
	all->set_mouse_filter(Control::MOUSE_FILTER_STOP);
	ui::shade(all, Rect2(Vector2(), size), Color(0, 0, 0, is_dialog() ? 0.25 : 0.45));
}

Control *Screen::low_panel(float height, bool closable) {
	block();
	Control *place = game->at(Game::MIDDLE);
	place->set_position(place->get_position() - Vector2(0, (384 - height) / 2)); // in the middle
	ui::panel(place, Rect2(34, 384 - height, 776, height));
	if (closable) {
		ui::close_button(place, Vector2(760, 338 - height), [this] { game->back(); });
	}
	return place;
}

Control *Screen::full_panel(const String &title) {
	block();
	Control *place = game->at(Game::MIDDLE);
	ui::panel(place, Rect2(34, 8, 776, 376));
	ui::text(place, title, Rect2(54, 29, 500, 26), 24, ui::TITLE, ui::HEAD);
	ui::close_button(place, Vector2(746, 20), [this] { game->back(); });
	return place;
}

void Screen::update_live() const {
	for (const std::function<void()> &update : live) {
		update();
	}
}

void Screen::keep(Label *label, const std::function<String()> &text) {
	live.push_back([label, text] {
		const String now = text();
		if (label->get_text() != now) {
			label->set_text(now);
		}
	});
}

void Screen::keep(Control *drawing) {
	live.push_back([drawing] { drawing->queue_redraw(); });
}
