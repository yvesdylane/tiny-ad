#include "screens/placement.h"
#include "rules/rules.h"
#include "town/orders.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>

#include <algorithm>

using namespace godot;

namespace {

const float WALL_REACH = 5; // a wall holds on to another one from this far
const float GATE_REACH = 9;
const float TOWER_REACH = 9; // so that anywhere on a wall will do

/// Such as "20 wood, 5 stone".
String describe(const Dictionary &cost) {
	PackedStringArray parts;
	const Array names = cost.keys();
	for (int i = 0; i < names.size(); i++) {
		parts.push_back(vformat("%d %s", cost[names[i]], names[i]));
	}
	return String(", ").join(parts);
}

} // namespace

std::unique_ptr<Placement> Placement::make(Town *town, const String &kind, int level) {
	if (Building::get_line(kind) == kind) {
		return std::make_unique<WallPlacement>(town, kind, level);
	}
	return std::make_unique<BuildingPlacement>(town, kind, level);
}

std::unique_ptr<Placement> Placement::make_move(Town *town, Place *place) {
	return std::make_unique<BuildingPlacement>(town, place->node->get_kind(), place->node->get_level(), place);
}

Building *Placement::add_ghost(const String &kind) const {
	Building *ghost = memnew(Building);
	ghost->set_kind(kind);
	ghost->set_level(level);
	ghost->set_lit(false);
	town->add_child(ghost);
	return ghost;
}

Ref<StandardMaterial3D> Placement::add_floor(Building *ghost, const Vector2 &size) {
	Ref<PlaneMesh> square;
	square.instantiate();
	square->set_size(size);
	return add_mesh(ghost, square, Color(1, 0.95, 0.7, 0.35), 0.12);
}

Ref<StandardMaterial3D> Placement::add_mesh(Building *ghost, const Ref<Mesh> &mesh, const Color &color, float height) {
	Ref<StandardMaterial3D> material;
	material.instantiate();
	material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	material->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
	material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	material->set_albedo(color);
	MeshInstance3D *node = memnew(MeshInstance3D);
	node->set_mesh(mesh);
	node->set_material_override(material);
	node->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	node->set_position(Vector3(0, height, 0));
	ghost->add_child(node);
	return material;
}

void Placement::show_free(const Ref<StandardMaterial3D> &floor, bool free) {
	floor->set_albedo(free ? Color(1, 0.95, 0.7, 0.35) : Color(1, 0.2, 0.1, 0.45));
}

Vector3 Placement::keep_on_map(const Vector3 &place) const {
	return town->keep_on_map(place, 0.45);
}

// One building

BuildingPlacement::BuildingPlacement(Town *town, const String &kind, int level, Place *moved) :
		Placement(town, kind, level), ghost(add_ghost(kind)), moved(moved) {
	if (moved) {
		ghost->set_rotation(moved->node->get_rotation());
	}
	const Array plot = Rules::get_building(kind)["plot"];
	const Vector2 size = Vector2(plot[0], plot[1]) + Vector2(3, 3);
	floor = add_floor(ghost, size);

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
	add_mesh(ghost, arrow, Color(0.95, 0.78, 0.3), 0.2);
	update();
}

void BuildingPlacement::move(const Vector3 &place) {
	Vector3 here = keep_on_map(place);
	if (kind == "wall_tower") {
		town->find_wall_end("wall", here, TOWER_REACH, here);
	} else if (Building::is_gate(kind)) {
		const Place *wall = town->find_wall_for_gate(kind, here, GATE_REACH);
		if (wall) {
			here = wall->node->get_position();
			ghost->set_rotation(wall->node->get_rotation());
		}
		ghost->set_length(wall ? wall->node->get_length() : Building::WALL_LENGTH);
	}
	ghost->set_position(here);
	update();
}

void BuildingPlacement::turn(float angle) {
	ghost->rotate_y(angle);
	update();
}

void BuildingPlacement::drag(const Vector3 &from, const Vector3 &to) {
	move(from);
	const Vector3 way = to - ghost->get_position();
	if (Vector2(way.x, way.z).length() > 1 && !(Building::is_gate(kind) && town->find_wall_for_gate(kind, ghost->get_position(), 0.5))) {
		ghost->set_rotation(Vector3(0, Math::atan2(-way.x, -way.z), 0));
		update();
	}
}

void BuildingPlacement::build(const std::vector<Person *> &group) {
	if (moved) {
		orders::give(town, "move", moved, ghost->get_position(), ghost->get_rotation().y, group);
	} else {
		orders::give(town, "build", kind, ghost->get_position(), ghost->get_rotation().y, group, ghost->get_length(), level);
	}
}

String BuildingPlacement::get_advice() const {
	if (moved) {
		const String trouble = find_trouble();
		return trouble.is_empty() ? vformat("Moving it costs %s. It stays closed until builders set it up again", describe(get_cost())) : trouble;
	}
	if (!Building::is_gate(kind) && kind != "wall_tower") {
		if (town->find_too_near(kind, ghost->get_position())) {
			return find_trouble();
		}
		const bool outside = kind != "town_centre" && !Rules::get_building(kind).has("small") && is_outside(ghost->get_position());
		return outside ? "Outside your border it is easier to capture. Click to build here" : "Click to build here. Drag to turn it, hold Shift to build more";
	}
	const String trouble = find_trouble();
	if (!trouble.is_empty()) {
		return trouble;
	}
	if (town->find_wall_under(kind, ghost->get_position())) {
		return vformat("On this %s it costs only %s. Click to build", Building::get_line(kind) == "fence" ? "fence" : "wall", describe(get_cost()));
	}
	return vformat("It costs %s here, and less on a finished %s", describe(get_cost()), Building::get_line(kind) == "fence" ? "fence" : "wall");
}

Dictionary BuildingPlacement::get_cost() const {
	return moved ? town->get_move_cost(moved) : town->get_build_cost(kind, ghost->get_length(), town->find_wall_under(kind, ghost->get_position()) != nullptr, level);
}

String BuildingPlacement::find_trouble() const {
	if (moved && (moved->gone || !town->find_missing_to_move(moved).is_empty())) {
		return "It can't be moved now";
	}
	if (!town->is_known(ghost->get_position())) {
		return "Nobody has been there yet. Explore it first";
	}
	if (town->find_too_near(kind, ghost->get_position(), moved)) {
		if (kind == "town_centre") {
			return "Another town centre is too near. Build it outside its circle";
		}
		return "Another watchtower already protects this place. Build it outside its circle";
	}
	return free ? town->find_missing(get_cost()) : String("Something is in the way there");
}

void BuildingPlacement::update() {
	free = town->is_known(ghost->get_position()) && town->is_free(kind, ghost->get_position(), ghost->get_rotation().y, ghost->get_length(), moved);
	show_free(floor, free);
}

// A wall, fence or pavement

WallPlacement::WallPlacement(Town *town, const String &kind, int level) :
		Placement(town, kind, level) {
	for (Building *&post : posts) {
		post = add_ghost(kind == "wall" ? String("wall_post") : kind);
		post->set_length(Building::WALL_LENGTH / 2); // the others show a short piece until the first click
	}
	posts[1]->set_visible(false);
}

WallPlacement::~WallPlacement() {
	for (Building *post : posts) {
		post->queue_free();
	}
	for (const Ghost &ghost : ghosts) {
		ghost.node->queue_free();
	}
}

Vector3 WallPlacement::hold_on(const Vector3 &place) const {
	Vector3 end = keep_on_map(place);
	town->find_wall_end(kind, end, WALL_REACH, end);
	return end;
}

void WallPlacement::move(const Vector3 &place) {
	drawing = false;
	to = hold_on(place);
	if (!begun) {
		from = to;
	}
	update();
}

void WallPlacement::drag(const Vector3 &start, const Vector3 &place) {
	if (!begun || (drawn && !drawing)) { // also when the last one could not be built
		from = hold_on(start);
		begun = drawn = true;
	}
	move(place);
	drawing = true;
}

bool WallPlacement::click() {
	if (!begun) {
		begun = true;
		return false;
	}
	return !pieces.empty(); // a second click at the same place does nothing
}

void WallPlacement::update() {
	pieces = town->plan_wall(from, to);
	while (ghosts.size() < pieces.size()) {
		Ghost ghost;
		ghost.node = add_ghost(kind);
		ghost.floor = add_floor(ghost.node, Vector2(Building::WALL_LENGTH, 8));
		ghosts.push_back(ghost);
	}
	free = true;
	for (size_t i = 0; i < ghosts.size(); i++) {
		const Ghost &ghost = ghosts[i];
		ghost.node->set_visible(i < pieces.size());
		if (i >= pieces.size()) {
			continue;
		}
		const WallPiece &piece = pieces[i];
		ghost.node->set_length(piece.length);
		ghost.node->set_position(piece.place);
		ghost.node->set_rotation(Vector3(0, piece.turn, 0));
		const bool fits = town->is_known(piece.place) && town->is_free(kind, piece.place, piece.turn, piece.length);
		show_free(ghost.floor, fits);
		free = free && fits;
	}
	posts[0]->set_position(from);
	posts[1]->set_position(to);
	posts[0]->set_visible(kind == "wall" || pieces.empty());
	posts[1]->set_visible(kind == "wall" && !pieces.empty());
}

String WallPlacement::find_trouble() const {
	if (pieces.empty()) {
		return "Make it a bit longer";
	}
	if (std::any_of(pieces.begin(), pieces.end(), [this](const WallPiece &piece) { return !town->is_known(piece.place); })) {
		return "Nobody has been there yet. Explore it first";
	}
	if (!free) {
		return "Something is in the way of the " + kind;
	}
	return town->find_missing(town->get_wall_cost(kind, pieces, level));
}

void WallPlacement::build(const std::vector<Person *> &group) {
	orders::give(town, "build_wall", kind, from, to, group, level);
	from = to; // with Shift the next one goes on from here
	update();
}

String WallPlacement::get_advice() const {
	if (!begun) {
		return "Press where the " + kind + " begins and drag to its other end";
	}
	if (pieces.empty()) {
		return (drawing ? String("Drag to where the ") : String("Click where the ")) + kind + " ends";
	}
	if (!free) {
		return find_trouble();
	}
	const String trouble = find_trouble();
	const bool outside = kind == "wall" && std::any_of(pieces.begin(), pieces.end(), [this](const WallPiece &piece) { return is_outside(piece.place); });
	return vformat(outside ? "This %s costs %s, and leaves your border. " : "This %s costs %s. ", kind, describe(town->get_wall_cost(kind, pieces, level))) + (!trouble.is_empty() ? trouble : drawing ? String("Let go to build it") : String("Click to build it"));
}
