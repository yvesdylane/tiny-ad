#include "screens/screens.h"
#include "game/game.h"

#include <godot_cpp/templates/hash_map.hpp>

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
		const String resource = name;
		keep(ui::amount(left, name, itos(town->stock[name]), Vector2(40 + step * i++, 4), 36, ui::TEXT, 18), [town, resource] { return itos(town->stock[resource]); });
	}
	ui::touch(left, Rect2(40, 0, step, 44), [this] { game->open(make_food_screen()); });
	const int room = town->get_room();
	ui::amount(middle, "people", itos(town->count_people()) + "/" + itos(room), Vector2(474, 4), 36, ui::TEXT, 18);
	keep(ui::amount(middle, "morale", itos(town->morale), Vector2(room > 99 ? 580 : 560, 4), 36, ui::TEXT, 18), [town] { return itos(town->morale); });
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

void Screen::people_marks(Control *canvas) const {
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (person->inside) {
			continue;
		}
		const bool ready = person->ready, waits = person->stage == Person::WAITING;
		const Vector3 head = person->node->get_position() + Vector3(0, 5.4, 0);
		if ((!ready && !waits && !person->is_idle()) || game->camera->is_position_behind(head)) {
			continue;
		}
		// An arrow up for a new class, else one that points at the person.
		const Vector2 tip = game->camera->get_screen(head) - Vector2(0, ready ? 14 : 0);
		const float side = ready ? 14 : -14;
		const PackedVector2Array shape = { tip, tip + Vector2(-8, side), tip + Vector2(8, side) };
		PackedVector2Array line = shape;
		line.push_back(tip);
		canvas->draw_colored_polygon(shape, ready ? ui::SELECTED : waits ? Color::hex(0xE8803CFF) : Color::hex(0xFFF3C4FF));
		canvas->draw_polyline(line, Color::hex(0x1A1208FF), 2, true);
	}
}

void Screen::building_marks(Control *canvas) const {
	for (const std::unique_ptr<Place> &place : game->town->places) {
		const Vector3 above = place->node->get_position() + Vector3(0, place->built ? 9 : 5, 0);
		if (!place->needs_builders() || game->camera->is_position_behind(above)) {
			continue;
		}
		const Rect2 bar = Rect2(game->camera->get_screen(above) - Vector2(26, 5), Vector2(52, 9));
		canvas->draw_rect(bar.grow(1.5), Color(0, 0, 0));
		canvas->draw_rect(bar, Color::hex(0x3A3222FF));
		canvas->draw_rect(Rect2(bar.position, Vector2(bar.size.x * place->get_progress(), bar.size.y)), ui::METER);
	}
	HashMap<const Place *, int> inside;
	for (const std::unique_ptr<Person> &person : game->town->people) {
		if (person->inside) {
			inside[person->place]++;
		}
	}
	for (const KeyValue<const Place *, int> &entry : inside) {
		const Vector3 above = entry.key->node->get_position() + Vector3(0, 5, 0);
		if (!game->camera->is_position_behind(above)) {
			const String count = itos(entry.value);
			const float width = 25 + ui::width_of(count, 16);
			const Rect2 sign = Rect2(game->camera->get_screen(above) - Vector2(width / 2, 30), Vector2(width, 21));
			canvas->draw_rect(sign, Color(0, 0, 0, 0.6));
			canvas->draw_texture_rect(ui::icon("people"), Rect2(sign.position + Vector2(1, 1), Vector2(19, 19)), false);
			canvas->draw_string(ui::font(ui::BOLD), sign.position + Vector2(21, 16), count, HORIZONTAL_ALIGNMENT_LEFT, -1, 16, ui::TITLE);
		}
	}
}

void Screen::select_inside(const Place *place, float y) {
	if (const int count = game->town->get_inside(place).size(); count > 0) {
		const String label = count == 1 ? String("Select the one inside") : vformat("Select the %d inside", count);
		ui::button(game->at(Game::BOTTOM), label, Rect2(34, y - 46, ui::width_of(label, 17) + 62, 42), ui::BROWN, [this, place] {
			game->selected = game->town->get_inside(place);
			game->back_to_start();
			game->open(make_map_screen());
		}, 17, "people");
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
