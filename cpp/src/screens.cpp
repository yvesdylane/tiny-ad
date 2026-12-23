#include "screens.h"

#include "game.h"

using namespace godot;

void Screen::tap(const Vector2 &point) {
	if (Person *person = game->camera->find_person(game->town, point)) {
		game->back_to_start();
		game->open(make_map_screen());
		game->open(make_person_screen(person));
		game->camera->look_at_place(person->node->get_position(), 212);
	} else if (Place *place = game->camera->find_place(game->town, point)) {
		game->back_to_start();
		game->open(make_map_screen());
		game->open(make_place_info_screen(place));
		game->camera->look_at_place(place->node->get_position(), 200);
	}
}

void Screen::top_bar() {
	const Vector2 size = game->get_window_size();
	Town *town = game->town;
	ui::panel(game->at(Game::TOP), Rect2(-(size.x - 844) / 2 - 6, -6, size.x + 12, 50));
	Control *left = game->at(Game::TOP_LEFT), *middle = game->at(Game::TOP), *right = game->at(Game::TOP_RIGHT);
	const int longest = MAX((int)town->stock["food"], (int)town->stock["wood"]);
	const float step = longest > 999 ? 82 : 68; // bigger numbers need more room
	int i = 0;
	for (const char *name : { "food", "wood", "stone", "iron" }) {
		ui::amount(left, name, itos(town->stock[name]), Vector2(40 + step * i++, 4), 36, ui::TEXT, 18);
	}
	ui::touch(left, Rect2(40, 0, step, 44), [this] { game->open(make_food_screen()); });
	ui::amount(middle, "people", itos(town->people_count) + "/" + itos(town->room), Vector2(474, 4), 36, ui::TEXT, 18);
	ui::amount(middle, "morale", itos(town->morale), Vector2(town->room > 99 ? 580 : 560, 4), 36, ui::TEXT, 18);
	ui::touch(middle, Rect2(556, 0, 90, 44), [this] { game->open(make_morale_screen()); });
	ui::button(right, "Menu", Rect2(694, 0, 110, 42), ui::BROWN, [this] { game->open(make_pause_screen()); });
	ui::image(middle, ui::icon("emblem"), Rect2(386, 1, 72, 72));
	ui::touch(middle, Rect2(386, 1, 72, 72), [this] { game->open(make_morale_screen()); });
}

Control *Screen::bottom_panel(float height) {
	Control *place = game->at(Game::BOTTOM);
	ui::panel(place, Rect2(34, 384 - height, 776, height));
	ui::close_button(place, Vector2(760, 338 - height), [this] { game->back(); });
	return place;
}

Control *Screen::full_panel(const String &title) {
	const Vector2 size = game->get_window_size();
	Control *place = game->at(Game::MIDDLE);
	ui::shade(place, Rect2((Vector2(844, 390) - size) / 2, size), Color(0, 0, 0, 0.45));
	ui::panel(place, Rect2(34, 8, 776, 376));
	ui::text(place, title, Rect2(54, 29, 500, 26), 24, ui::TITLE, ui::HEAD);
	ui::close_button(place, Vector2(746, 20), [this] { game->back(); });
	return place;
}

void Screen::idle_marks(Control *canvas) const {
	for (const Person *person : game->town->get_idle()) {
		const Vector3 head = person->node->get_position() + Vector3(0, 5.4, 0);
		if (person->walking || game->camera->is_position_behind(head)) {
			continue;
		}
		const Vector2 tip = game->camera->get_screen(head);
		const PackedVector2Array shape = { tip, tip + Vector2(-8, -13), tip + Vector2(8, -13) };
		PackedVector2Array line = shape;
		line.push_back(tip);
		canvas->draw_colored_polygon(shape, Color::hex(0xFFF3C4FF));
		canvas->draw_polyline(line, Color::hex(0x1A1208FF), 2, true);
	}
}

void Screen::costs(Control *parent, const Dictionary &cost, Vector2 position, float step, float size, int font_size) const {
	for (const char *name : { "food", "wood", "stone", "iron" }) {
		const int price = cost.get(name, 0);
		if (price > 0) {
			const bool enough = (int)game->town->stock[name] >= price;
			ui::amount(parent, name, itos(price), position, size, enough ? ui::TEXT : ui::BAD, font_size);
			position.x += step;
		}
	}
}
