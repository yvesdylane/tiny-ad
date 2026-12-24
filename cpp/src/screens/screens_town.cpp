#include "game/game.h"
#include "rules/rules.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/time.hpp>

#include <algorithm>

using namespace godot;

namespace {

/// A circle on the ground, as the camera sees it.
PackedVector2Array get_circle(const TownCamera *camera, const Vector3 &center, float radius, int corners = 48) {
	PackedVector2Array points;
	for (int i = 0; i <= corners; i++) {
		points.push_back(camera->get_screen(center + Vector3(radius, 0, 0).rotated(Vector3(0, 1, 0), i * Math::TAU / corners)));
	}
	return points;
}

// The town with nothing open. A finger drawn over people selects them, and a touch on a
// tree, deposit, field or building sends them there to work.
class MapScreen : public Screen {
public:
	void build() override {
		forget_dead();
		top_bar();
		const int idle = game->town->get_idle().size();
		Control *left = game->at(Game::BOTTOM_LEFT), *right = game->at(Game::BOTTOM_RIGHT);
		small_map(left);
		Town *town = game->town;
		const auto get_day = [town] { return "Day " + itos(town->day); };
		keep(ui::text(left, get_day(), Rect2(44, 50, 100, 20), 18, ui::TITLE), get_day);
		if (!selected.empty()) {
			selection_bar();
		} else if (idle > 0) {
			const String label = itos(idle) + " idle";
			ui::button(left, label, Rect2(172, 328, 92 + ui::width_of(label, 19), 50), ui::GOLDEN,
					[this] { game->open(make_task_screen()); }, 19, "people");
		}
		Button *build = ui::button(right, "", Rect2(720, 294, 84, 84), ui::BROWN, [this] { game->open(make_build_screen()); });
		ui::image(build, ui::icon("hammer"), Rect2(18, 9, 48, 48));
		ui::text(build, "Build", Rect2(0, 54, 84, 19), 18, ui::TEXT, ui::BOLD, ui::CENTER);
		if (Place *camp = town->find_camp()) { // the town centre has a button of its own
			Button *forge = ui::button(right, "", Rect2(628, 294, 84, 84), ui::BROWN, [this, camp] { game->open(make_forge_screen(camp)); });
			ui::image(forge, ui::icon("anvil"), Rect2(18, 9, 48, 48));
			ui::text(forge, "Forge", Rect2(0, 54, 84, 19), 18, ui::TEXT, ui::BOLD, ui::CENTER);
		}
	}

	void draw_marks(Control *canvas) override {
		for (const Person *person : selected) {
			const Vector3 place = person->node->get_position();
			if (!person->gone && !game->camera->is_position_behind(place)) {
				const PackedVector2Array ring = get_circle(game->camera, place, 1.6, 20);
				canvas->draw_polyline(ring, Color(0, 0, 0, 0.6), 4, true);
				canvas->draw_polyline(ring, ui::SELECTED, 2, true);
			}
		}
		building_marks(canvas);
		people_marks(canvas);
		draw_goal(canvas);
		if (dragging) {
			const Rect2 area = get_area();
			canvas->draw_rect(area, Color(ui::SELECTED, 0.15));
			canvas->draw_rect(area, ui::SELECTED, false, 2);
		}
		if (marks) {
			marks->queue_redraw();
		}
	}

	void tap(const Vector2 &point) override {
		forget_dead();
		Town *town = game->town;
		TownCamera *camera = game->camera;
		Source *source = selected.empty() ? nullptr : camera->find_source(town, point);
		Place *place = source ? nullptr : camera->find_place(town, point);
		const String task = selected.empty() ? String() : Town::find_task_at(source, place);
		// Others often stand where there is work, so there a touch means the work.
		if (Person *person = task.is_empty() ? camera->find_person(town, point) : nullptr) {
			const auto here = std::find(selected.begin(), selected.end(), person);
			if (here == selected.end()) {
				selected.push_back(person);
			} else {
				selected.erase(here);
			}
		} else if (task.begins_with("train_")) { // there are several weapons to train with
			game->open(make_task_screen(selected, task));
		} else if (!task.is_empty()) {
			const Vector3 where = (source ? (Node3D *)source->node : place->node)->get_position();
			show_goal(where, source ? 3 : 8);
			town->send(selected, source, place);
			selected.clear();
		} else if (place) {
			game->open(make_place_info_screen(place));
			camera->look_at_place(place->node->get_position(), 200);
		} else if (!selected.empty()) {
			go_to(camera->get_ground(point));
		}
		game->refresh();
	}

	bool uses_drag() const override { return true; }

	void drag(const Vector2 &point) override {
		dragging = true;
		finger = point;
	}

	void drop(const Vector2 &point) override {
		finger = point;
		dragging = false;
		selected.clear();
		const Rect2 area = get_area();
		for (const std::unique_ptr<Person> &person : game->town->people) {
			const Vector3 middle = person->node->get_position() + Vector3(0, 2, 0);
			if (person->school_days <= 0 && !game->camera->is_position_behind(middle) && area.has_point(game->camera->get_screen(middle))) {
				selected.push_back(person.get()); // students stay at school unless they are touched one by one
			}
		}
		game->refresh();
	}

	void cancel_drag() override { dragging = false; }

private:
	Rect2 get_area() const {
		const Vector2 start = game->camera->get_start();
		return Rect2(start, finger - start).abs();
	}

	void forget_dead() {
		selected.erase(std::remove_if(selected.begin(), selected.end(), [](const Person *person) { return person->gone; }), selected.end());
	}

	/// They walk there and stand close together. Workers go back to their task after a while.
	void go_to(Vector3 place) {
		const float reach = game->town->get_map_size() * 0.6;
		place = place.clamp(Vector3(-reach, 0, -reach), Vector3(reach, 0, reach));
		int count = 0;
		for (Person *person : selected) {
			if (person->school_days <= 0 && !person->refusing) {
				const Vector3 beside = Vector3(1.8 * Math::sqrt((float)count), 0, 0).rotated(Vector3(0, 1, 0), count * 2.4);
				game->town->gather(person, place + beside);
				count++;
			}
		}
		show_goal(place, 2);
	}

	/// How many are selected, and what else can be done with them.
	void selection_bar() {
		Control *place = game->at(Game::BOTTOM);
		const bool one = selected.size() == 1;
		ui::panel(place, Rect2(176, 318, 444, 64));
		if (one) {
			ui::framed(place, game->town->get_portrait(selected[0]), Rect2(186, 326, 48, 48));
		} else {
			ui::image(place, ui::icon("people"), Rect2(186, 326, 48, 48));
		}
		ui::text(place, one ? selected[0]->title : itos(selected.size()) + " people", Rect2(243, 328, 150, 20), 18, ui::TITLE, ui::HEAD);
		ui::text(place, "Tap where to work", Rect2(243, 352, 150, 16), 15, ui::MUTED, ui::BODY);
		if (one) {
			ui::button(place, "Details", Rect2(394, 328, 80, 44), ui::BROWN, [this] {
				Person *person = selected[0];
				game->open(make_person_screen(person));
				game->camera->look_at_place(person->node->get_position(), 212);
			}, 17);
		}
		ui::button(place, "Tasks", Rect2(480, 328, 80, 44), ui::BROWN, [this] { game->open(make_task_screen(selected)); }, 17);
		ui::close_button(place, Vector2(566, 328), [this] {
			selected.clear();
			game->refresh();
		});
	}

	void show_goal(const Vector3 &place, float radius) {
		goal = place;
		goal_radius = radius;
		goal_time = Time::get_singleton()->get_ticks_msec();
	}

	/// A ring that closes around the place where people were sent.
	void draw_goal(Control *canvas) const {
		const float age = (Time::get_singleton()->get_ticks_msec() - goal_time) / 900.0;
		if (goal_radius > 0 && age < 1 && !game->camera->is_position_behind(goal)) {
			canvas->draw_polyline(get_circle(game->camera, goal, goal_radius * (1.6 - 0.6 * age)), Color(ui::GOOD, 1 - age * age), 3, true);
		}
	}

	void small_map(Control *parent) {
		const float SIZE = 116;
		ui::drawing(parent, Rect2(40, 256, 126, 126), [](Control *c) {
			c->draw_circle(Vector2(63, 63), 64, ui::GOLD, true, -1, true);
			c->draw_circle(Vector2(63, 63), 62, Color::hex(0x2A2115FF), true, -1, true);
		});
		Control *disc = ui::drawing(parent, Rect2(45, 261, SIZE, SIZE), [SIZE](Control *c) {
			c->draw_circle(Vector2(SIZE, SIZE) / 2, SIZE / 2, Color(0.4, 0.45, 0.26));
		});
		disc->set_clip_children_mode(CanvasItem::CLIP_CHILDREN_AND_DRAW);
		ui::image(disc, game->town->get_map(), Rect2(0, 0, SIZE, SIZE));
		marks = ui::drawing(disc, Rect2(0, 0, SIZE, SIZE), [this, SIZE](Control *c) {
			const float scale = SIZE / game->town->get_map_size();
			const auto spot = [&](const Vector3 &place) { return Vector2(SIZE / 2 - place.x * scale, SIZE / 2 - place.z * scale); };
			const float dot = game->town->count_people() > 30 ? 0.9 : 1.8;
			for (const std::unique_ptr<Person> &person : game->town->people) {
				c->draw_circle(spot(person->node->get_position()), dot + 0.6, Color(0, 0, 0));
				c->draw_circle(spot(person->node->get_position()), dot, Color::hex(0x4A72E8FF));
			}
			const Vector2 size = game->get_window_size();
			PackedVector2Array view;
			for (const Vector2 &corner : { Vector2(0, 44), Vector2(size.x, 44), size, Vector2(0, size.y), Vector2(0, 44) }) {
				view.push_back(spot(game->camera->get_ground(corner)));
			}
			c->draw_polyline(view, Color(1, 1, 1), 1.5, true);
		});
		Control *touches = ui::group(parent, Rect2(45, 261, SIZE, SIZE));
		touches->set_mouse_filter(Control::MOUSE_FILTER_STOP);
		touches->connect("gui_input", ui::input_handler(touches, [this, SIZE](const Ref<InputEvent> &event) {
			const Ref<InputEventMouseButton> click = event;
			if (click.is_valid() && click->is_pressed() && click->get_button_index() == MOUSE_BUTTON_LEFT) {
				const Vector2 point = (Vector2(SIZE, SIZE) / 2 - click->get_position()) * game->town->get_map_size() / SIZE;
				game->camera->go_to(Vector3(point.x, 0, point.y));
			}
		}));
	}

	Control *marks = nullptr;
	std::vector<Person *> selected;
	bool dragging = false;
	Vector2 finger;
	Vector3 goal;
	float goal_radius = 0;
	uint64_t goal_time = 0;
};

// Choosing what to build.
class BuildScreen : public Screen {
public:
	void build() override {
		top_bar();
		Control *panel = bottom_panel(246);
		const Dictionary buildings = Rules::get("buildings");
		if (kind.is_empty()) {
			kind = has_centre() ? "blacksmith" : "town_centre";
		}
		const Dictionary information = buildings[kind];
		ui::framed(panel, ui::picture(kind), Rect2(52, 154, 96, 96));
		ui::text(panel, information["name"], Rect2(160, 153, 180, 21), 19, ui::TITLE, ui::HEAD);
		ui::paragraph(panel, information["info"], Rect2(160, 182, 180, 60));
		const Dictionary cost = information["cost"];
		costs(panel, cost, Vector2(52, 271), 80, 32, 18);
		String missing = find_lock(information);
		if (missing.is_empty()) {
			missing = game->town->find_missing(cost);
		}
		if (missing.is_empty()) {
			ui::button(panel, "Choose a place", Rect2(52, 324, 286, 46), ui::GOLDEN, [this] { game->open(make_place_screen(kind)); });
		} else {
			ui::message(panel, missing, Rect2(52, 324, 286, 46));
		}
		ui::divider(panel, 354, 150, 220);

		const char *TABS[] = { "Town", "Army and defence" };
		for (int i = 0; i < 2; i++) {
			const Rect2 rect = Rect2(372 + i * 213, 150, 207, 42);
			ui::shade(panel, rect, Color(0, 0, 0, tab == i ? 0.5 : 0.2));
			ui::shade(panel, Rect2(rect.position + Vector2(0, 41), Vector2(207, 3)), tab == i ? ui::SELECTED : Color::hex(0x5C4B28FF));
			ui::text(panel, TABS[i], rect, 17, tab == i ? ui::TITLE : ui::MUTED, ui::BOLD, ui::CENTER);
			ui::touch(panel, rect, [this, i] {
				tab = i;
				kind = i == 1 ? "barracks" : has_centre() ? "house" : "town_centre";
				game->refresh();
			});
		}
		const Array kinds = buildings.keys();
		int count = 0;
		for (int i = 0; i < kinds.size(); i++) {
			const String name = kinds[i];
			const Dictionary other = buildings[name];
			if ((int)other.get("tab", -1) != tab || (tab == 0 && (has_centre() ? other.has("once") : !other.has("once") && !other.has("early")))) {
				continue; // a town has one centre, and until then only the first buildings
			}
			const float x = 369 + count % 4 * 106.6, y = 202 + count / 4 * 92;
			const bool locked = !find_lock(other).is_empty();
			ui::framed(panel, ui::picture(name), Rect2(x + 22, y, 62, 62), kind == name, locked ? 0.45 : 1);
			if (locked) {
				ui::image(panel, ui::icon("lock"), Rect2(x + 37, y + 15, 32, 32));
			}
			ui::text(panel, other["name"], Rect2(x, y + 67, 106, 15), 15, locked ? ui::MUTED : ui::TEXT, ui::BOLD, ui::CENTER);
			ui::touch(panel, Rect2(x + 4, y, 98, 86), [this, name] {
				kind = name;
				game->refresh();
			});
			count++;
		}
		if (tab == 0 && !has_centre()) {
			ui::paragraph(panel, "The town centre opens more buildings.", Rect2(600, 304, 180, 50), 17);
		}
	}

private:
	/// Also while it is a building site.
	bool has_centre() const {
		return std::any_of(game->town->places.begin(), game->town->places.end(), [](const std::unique_ptr<Place> &place) { return place->node->get_kind() == "town_centre"; });
	}

	String find_lock(const Dictionary &information) const {
		if (!information.has("once") && !information.has("early") && !game->town->has_building("town_centre")) {
			return "Needs a town centre";
		}
		if (information.has("needs")) {
			const Array needs = information["needs"];
			if (game->town->get_field_level(needs[0]) < (int)needs[1]) {
				return vformat("Needs %s level %d", needs[0], (int)needs[1]);
			}
		}
		return "";
	}

	String kind;
	int tab = 0;
};

// Choosing where to build. The building follows the finger.
class PlaceScreen : public Screen {
public:
	explicit PlaceScreen(const String &kind) :
			kind(kind) {}

	void build() override {
		const Dictionary information = Rules::get_building(kind);
		if (!ghost) {
			show_ghost(information);
		}
		const Vector2 size = game->get_window_size();
		ui::panel(game->at(Game::TOP), Rect2(-(size.x - 844) / 2 - 6, -6, size.x + 12, 50));
		Control *top = game->at(Game::TOP_LEFT);
		const String name = information["name"];
		ui::text(top, name, Rect2(44, 11, 200, 21), 19, ui::TITLE, ui::HEAD);
		costs(top, information["cost"], Vector2(58 + ui::width_of(name, 19, ui::HEAD), 5), 68, 34, 18);
		const bool free = game->town->is_free(kind, ghost->get_position(), ghost->get_rotation().y);
		ui::text(game->at(Game::TOP_RIGHT), free ? "Drag to move it. The gold arrow shows the front door." : "Something is in the way here.",
				Rect2(400, 13, 400, 17), 17, free ? ui::MUTED : ui::BAD, ui::BOLD, ui::RIGHT);
		Control *left = game->at(Game::BOTTOM_LEFT), *right = game->at(Game::BOTTOM_RIGHT);
		ui::button(left, "Cancel", Rect2(40, 324, 105, 54), ui::BROWN, [this] { game->back(); });
		for (const int side : { -1, 1 }) {
			Button *turn = ui::button(left, "", Rect2(side < 0 ? 153 : 221, 324, 60, 54), ui::BROWN, [this, side] {
				ghost->rotate_y(-side * Math::PI / 4);
				show_free();
			});
			ui::drawing(turn, Rect2(0, 0, 60, 54), [side](Control *c) {
				const Vector2 center = Vector2(30, 28), tip = center + Vector2(side * 9, -4);
				c->draw_arc(center, 9, side > 0 ? 0.3 : Math::PI - 0.3, side > 0 ? 5.6 : Math::PI - 5.6, 32, ui::TITLE, 2.6, true);
				c->draw_colored_polygon({ tip + Vector2(0, -8), tip + Vector2(0, 2), tip + Vector2(-side * 9, 1) }, ui::TITLE);
			});
		}
		if (free) {
			ui::button(right, "Build here", Rect2(645, 324, 159, 54), ui::GOLDEN, [this] {
				Town *town = game->town;
				const String kind = this->kind;
				const Vector3 position = ghost->get_position();
				const float turn = ghost->get_rotation().y;
				game->back_to_start();
				game->open(make_map_screen());
				town->build(kind, position, turn);
			}, 20);
		} else {
			ui::message(right, "Build here", Rect2(645, 324, 159, 54));
		}
	}

	void tap(const Vector2 &point) override {
		move_ghost(point);
	}

	void drag(const Vector2 &point) override {
		move_ghost(point);
	}

	bool uses_drag() const override { return true; }

	void closing() override {
		if (ghost) {
			ghost->queue_free();
			ghost = nullptr;
		}
	}

private:
	void show_ghost(const Dictionary &information) {
		ghost = memnew(Building);
		ghost->set_kind(kind);
		game->town->add_child(ghost);
		const Vector2 middle = game->get_window_size() / 2;
		ghost->set_position(game->camera->get_ground(middle + Vector2(40, 50)));

		const Array plot = information["plot"];
		const Vector2 size = Vector2(plot[0], plot[1]) + Vector2(3, 3);
		Ref<PlaneMesh> square;
		square.instantiate();
		square->set_size(size);
		floor = add_mesh(square, Color(1, 0.95, 0.7, 0.35), 0.12);

		// The arrow points out of the front door.
		const float y = -size.y / 2 - 1;
		const Vector2 points[] = { Vector2(-1.1, y), Vector2(1.1, y), Vector2(1.1, y - 2.4), Vector2(2.6, y - 2.4), Vector2(0, y - 5), Vector2(-2.6, y - 2.4), Vector2(-1.1, y - 2.4) };
		PackedVector3Array corners, up;
		for (const int i : { 0, 1, 2, 0, 2, 6, 3, 4, 5 }) {
			corners.push_back(Vector3(points[i].x, 0, points[i].y));
			up.push_back(Vector3(0, 1, 0));
		}
		Array arrays;
		arrays.resize(Mesh::ARRAY_MAX);
		arrays[Mesh::ARRAY_VERTEX] = corners;
		arrays[Mesh::ARRAY_NORMAL] = up;
		Ref<ArrayMesh> arrow;
		arrow.instantiate();
		arrow->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
		add_mesh(arrow, Color(0.95, 0.78, 0.3), 0.2);
		show_free();
	}

	Ref<StandardMaterial3D> add_mesh(const Ref<Mesh> &mesh, const Color &color, float height) {
		Ref<StandardMaterial3D> material;
		material.instantiate();
		material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
		material->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
		material->set_transparency(color.a < 1 ? BaseMaterial3D::TRANSPARENCY_ALPHA : BaseMaterial3D::TRANSPARENCY_DISABLED);
		material->set_albedo(color);
		MeshInstance3D *node = memnew(MeshInstance3D);
		node->set_mesh(mesh);
		node->set_material_override(material);
		node->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
		node->set_position(Vector3(0, height, 0));
		ghost->add_child(node);
		return material;
	}

	void move_ghost(const Vector2 &point) {
		const float reach = game->town->get_map_size() * 0.45;
		Vector3 place = game->camera->get_ground(point);
		place.x = CLAMP(place.x, -reach, reach);
		place.z = CLAMP(place.z, -reach, reach);
		ghost->set_position(place);
		show_free();
	}

	void show_free() {
		const bool free = game->town->is_free(kind, ghost->get_position(), ghost->get_rotation().y);
		floor->set_albedo(free ? Color(1, 0.95, 0.7, 0.35) : Color(1, 0.2, 0.1, 0.45));
		if (free != was_free) {
			was_free = free;
			game->refresh();
		}
	}

	String kind;
	Building *ghost = nullptr;
	Ref<StandardMaterial3D> floor;
	bool was_free = true;
};

// Giving work to certain people, or to those who have none.
class TaskScreen : public Screen {
public:
	TaskScreen(const std::vector<Person *> &given, const String &task) :
			given(given), task(given.size() == 1 && given[0]->task != "idle" && !task.begins_with("train_") ? given[0]->task : task) {}

	void build() override {
		if (people.empty()) {
			people = game->town->get_idle();
			total = people.size();
			nobody_idle = people.empty() && given.empty();
			if (nobody_idle) { // then someone has to leave their work
				for (const std::unique_ptr<Person> &person : game->town->people) {
					people.push_back(person.get());
				}
			}
			if (!given.empty()) { // workers may change work too
				people = given;
				total = people.size();
			} else if (people.size() > MOST) {
				people.resize(MOST);
			}
			chosen.assign(people.size(), !nobody_idle);
			if (task == "forge" && !nobody_idle && given.empty()) { // one smith is enough to begin with
				std::fill(chosen.begin() + 1, chosen.end(), false);
			}
		}
		top_bar();
		Control *panel = bottom_panel(218);
		const String title = given.size() == 1 ? String("Change task") : !given.empty() ? itos(total) + " people" : nobody_idle ? String("Nobody is idle") : itos(total) + (total == 1 ? " idle citizen" : " idle citizens");
		ui::text(panel, title, Rect2(52, 179, 210, 20), 18, ui::TITLE, ui::HEAD);
		const bool few = people.size() <= 3;
		const int columns = few ? 3 : 4;
		const float size = few ? 60 : 43, step = few ? 70 : 52;
		int count = 0;
		const size_t shown = people.size() > MOST ? MOST - 1 : people.size(); // the last field says how many more there are
		if (shown < people.size()) {
			const Rect2 rect = Rect2(52 + shown % columns * step, 211 + shown / columns * 50, size, size);
			ui::box(panel, rect);
			ui::text(panel, "+" + itos(people.size() - shown), rect, 17, ui::TITLE, ui::BOLD, ui::CENTER);
			count = std::count(chosen.begin() + shown, chosen.end(), true);
		}
		for (size_t i = 0; i < shown; i++) {
			const Rect2 rect = Rect2(52 + i % columns * step, 211 + i / columns * 50, size, size);
			ui::framed(panel, game->town->get_portrait(people[i]), rect, chosen[i], chosen[i] ? 1 : 0.45);
			ui::touch(panel, rect.grow(4), [this, i] {
				chosen[i] = !chosen[i];
				game->refresh();
			});
			count += chosen[i];
		}
		if (people.size() > 1) {
			const bool all = count == (int)people.size();
			ui::button(panel, all ? "None" : "All", Rect2(54, few ? 283 : 311, 56, few ? 56 : 40), ui::BROWN, [this, all] {
				chosen.assign(people.size(), !all);
				game->refresh();
			}, 17);
			ui::text(panel, nobody_idle ? "Tap who should change work" : "Tap a face to leave them out", Rect2(52, 353, 210, 15), 15, ui::MUTED, ui::BODY);
		}

		ui::divider(panel, 270, 180, 190);
		const Dictionary tasks = Rules::get("tasks");
		const Dictionary work = tasks[task];
		const String lock = find_lock(work);
		String warning;
		String fit = lock.is_empty() ? describe_fit(work["activity"], warning) : String();
		if (lock.is_empty() && warning.is_empty() && work.has("items") && !game->town->has_item_for(task)) {
			warning = vformat("There is no free %s. Bare hands are very slow", get_item_name(work));
		}
		ui::text(panel, !lock.is_empty() ? lock : !warning.is_empty() ? warning : !fit.is_empty() ? fit : String(work["hint"]), Rect2(286, 181, 330, 16), 16,
				warning.is_empty() ? ui::MUTED : ui::BAD, warning.is_empty() ? ui::BODY : ui::BOLD);
		// The last field goes to the weapons, and back.
		const Array order = Rules::data()[training ? "training_order" : "task_order"], weapons = Rules::data()["training_order"];
		for (int i = 0; i <= order.size(); i++) {
			const bool other_page = i == order.size();
			const Dictionary other = other_page ? Dictionary() : Dictionary(tasks[order[i]]);
			const bool locked = !other_page && !find_lock(other).is_empty();
			const float x = 284.5 + i % 5 * 65.6, y = 212 + i / 5 * 83;
			ui::framed(panel, ui::icon(!other_page ? String(other["icon"]) : training ? "hammer" : "target"), Rect2(x + 5.5, y, 54, 54), !other_page && task == String(order[i]), locked ? 0.35 : 1);
			if (locked) {
				ui::image(panel, ui::icon("lock"), Rect2(x + 16, y + 11, 32, 32));
			}
			int busy = other_page ? 0 : game->town->count_working(order[i]);
			for (int k = 0; other_page && !training && k < weapons.size(); k++) {
				busy += game->town->count_working(weapons[k]);
			}
			if (busy > 0) {
				ui::shade(panel, Rect2(x + 39, y + 34, 18, 17), Color(0, 0, 0, 0.75));
				ui::text(panel, itos(busy), Rect2(x + 39, y + 34, 18, 17), 15, ui::TITLE, ui::HEAVY, ui::CENTER);
			}
			ui::text(panel, !other_page ? String(other["label"]) : training ? "Work" : "Train", Rect2(x, y + 58, 65, 15), 15, locked ? ui::MUTED : ui::TEXT, ui::BOLD, ui::CENTER);
			ui::touch(panel, Rect2(x, y, 65, 76), [this, other_page, name = other_page ? String() : String(order[i])] {
				if (other_page) {
					training = !training;
					task = Array(Rules::data()[training ? "training_order" : "task_order"])[0];
				} else {
					task = name;
				}
				game->refresh();
			});
		}

		ui::divider(panel, 624, 180, 190);
		if (count == 0 || !lock.is_empty()) {
			ui::message(panel, count == 0 ? "Choose people" : "Not possible yet", Rect2(640, 298, 152, 72));
			return;
		}
		ui::button(panel, "Gather first", Rect2(640, 242, 152, 46), ui::BROWN, [this] { game->open(make_gather_screen(get_chosen())); });
		ui::button(panel, "Send " + itos(count) + " to\n" + String(work["send"]), Rect2(640, 298, 152, 72), ui::GOLDEN, [this] {
			game->town->set_task(get_chosen(), task);
			game->back();
		}, 19);
	}

	void draw_marks(Control *canvas) override {
		people_marks(canvas);
		building_marks(canvas);
	}

private:
	static constexpr size_t MOST = 8;

	std::vector<Person *> get_chosen() const {
		std::vector<Person *> list;
		for (size_t i = 0; i < people.size(); i++) {
			if (chosen[i] && !people[i]->gone) {
				list.push_back(people[i]);
			}
		}
		return list;
	}

	String find_lock(const Dictionary &work) const {
		if (work.has("needs") && !game->town->has_building(work["needs"])) {
			return work["locked"];
		}
		const String activity = work["activity"];
		const bool trains = Dictionary(Rules::get("activities")[activity]).get("training", false);
		return !trains || !work.has("items") || game->town->has_item_for("train_" + activity) ? String() : vformat("Needs %s. Order one at the forge", Person::with_article(get_item_name(work)));
	}

	static String get_item_name(const Dictionary &work) {
		return String(Dictionary(Rules::get("items")[Dictionary(work["items"]).keys().back()])["name"]).to_lower();
	}

	/// How an activity suits those who are chosen. Opposite training gives a warning.
	String describe_fit(const String &activity, String &warning) const {
		const std::vector<Person *> list = get_chosen();
		for (const Person *person : list) {
			const PersonClass mine = person->get_class();
			if (mine.get_fit(activity) == PersonClass::OPPOSITE) {
				const Array stat = Array(Rules::data()["stats"])[mine.get_lowered_stat()];
				warning = "Opposite to " + Person::with_article(mine.name) + ": costs " + String(stat[1]).to_lower();
				return "";
			}
		}
		int weak = 0;
		String missing;
		for (const Person *person : list) {
			if (const String one = Town::find_weakness(person, task); !one.is_empty()) {
				missing = one;
				weak++;
			}
		}
		if (weak > 0) {
			warning = list.size() == 1 ? "Too weak for this weapon: " + missing.to_lower() : vformat("%d of them can't use the weapon yet", weak);
			return "";
		}
		if (list.size() != 1 || list[0]->title == "Citizen") {
			return "";
		}
		const int more = Math::round(list[0]->get_class().get_gain(activity) * 100 - 100);
		const String name = Person::with_article(list[0]->title);
		return more > 0 ? vformat("Suits %s: grows %d%% faster", name, more) : more < 0 ? vformat("Does not suit %s: grows %d%% slower", name, -more) : String();
	}

	std::vector<Person *> given;
	std::vector<Person *> people;
	std::vector<bool> chosen;
	int total = 0;
	bool nobody_idle = false;
	String task;
	bool training = task.begins_with("train_"); // shows the weapons
};

// Choosing where people should meet.
class GatherScreen : public Screen {
public:
	explicit GatherScreen(const std::vector<Person *> &people) :
			people(people) {}

	void build() override {
		if (!placed) {
			placed = true;
			flag = game->camera->get_ground(game->get_window_size() * Vector2(0.607, 0.754));
		}
		const Vector2 size = game->get_window_size();
		ui::panel(game->at(Game::TOP), Rect2(-(size.x - 844) / 2 - 6, -6, size.x + 12, 50));
		ui::text(game->at(Game::TOP), "Tap where they should meet", Rect2(0, 11, 844, 21), 19, ui::TITLE, ui::HEAD, ui::CENTER);
		ui::button(game->at(Game::BOTTOM_LEFT), "Back", Rect2(40, 324, 111, 54), ui::BROWN, [this] { game->back(); });
		ui::button(game->at(Game::BOTTOM_RIGHT), "Gather " + itos(people.size()) + " here", Rect2(612, 324, 192, 54), ui::GOLDEN, [this] {
			for (size_t i = 0; i < people.size(); i++) { // side by side, in a ring
				const Vector3 beside = people.size() == 1 ? Vector3() : Vector3(3, 0, 0).rotated(Vector3(0, 1, 0), i * Math::TAU / people.size());
				game->town->gather(people[i], flag + beside);
			}
			game->back_to_start();
			game->open(make_map_screen());
		}, 20);
	}

	void tap(const Vector2 &point) override { flag = game->camera->get_ground(point); }

	void draw_marks(Control *canvas) override {
		people_marks(canvas);
		if (!placed || game->camera->is_position_behind(flag)) {
			return;
		}
		const PackedVector2Array circle = get_circle(game->camera, flag, 6);
		canvas->draw_colored_polygon(circle.slice(0, 48), Color(0.35, 0.5, 0.75, 0.22));
		for (int i = 0; i < 48; i += 2) {
			canvas->draw_line(circle[i], circle[i + 1], Color::hex(0xFFF3C4FF), 2.4, true);
		}
		const Vector2 foot = game->camera->get_screen(flag), top = foot - Vector2(0, 80);
		canvas->draw_line(foot, top, Color::hex(0x1A1208FF), 6);
		canvas->draw_line(foot - Vector2(0, 1), top, Color::hex(0x8A5A2BFF), 3.4);
		canvas->draw_circle(top, 4.5, Color::hex(0x1A1208FF));
		canvas->draw_circle(top, 3.2, ui::METER);
		const PackedVector2Array cloth = { top + Vector2(3, 5), top + Vector2(16, 9), top + Vector2(28, 7), top + Vector2(40, 10),
			top + Vector2(40, 34), top + Vector2(28, 31), top + Vector2(16, 34), top + Vector2(3, 31) };
		canvas->draw_colored_polygon(cloth, Color::hex(0x1F45A8FF));
		PackedVector2Array edge = cloth;
		edge.push_back(cloth[0]);
		canvas->draw_polyline(edge, Color::hex(0xF6F1E1FF), 1.6, true);
	}

private:
	std::vector<Person *> people;
	Vector3 flag;
	bool placed = false;
};

} // namespace

namespace godot {

Screen *make_map_screen() {
	return new MapScreen;
}
Screen *make_build_screen() {
	return new BuildScreen;
}
Screen *make_place_screen(const String &kind) {
	return new PlaceScreen(kind);
}
Screen *make_task_screen(const std::vector<Person *> &people, const String &task) {
	return new TaskScreen(people, task);
}
Screen *make_gather_screen(const std::vector<Person *> &people) {
	return new GatherScreen(people);
}

} // namespace godot
