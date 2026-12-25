#include "screens/placement.h"
#include "rules/rules.h"
#include "town/town.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>

using namespace godot;

Placement::Placement(Town *town, const String &kind) :
		town(town), kind(kind) {
	ghost = memnew(Building);
	ghost->set_kind(kind);
	town->add_child(ghost);

	const Array plot = Rules::get_building(kind)["plot"];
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
	update();
}

Placement::~Placement() {
	ghost->queue_free();
}

Ref<StandardMaterial3D> Placement::add_mesh(const Ref<Mesh> &mesh, const Color &color, float height) {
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

void Placement::move(const Vector3 &place) {
	const float reach = town->get_map_size() * 0.45;
	ghost->set_position(Vector3(CLAMP(place.x, -reach, reach), 0, CLAMP(place.z, -reach, reach)));
	update();
}

void Placement::turn(float angle) {
	ghost->rotate_y(angle);
	update();
}

void Placement::face(const Vector3 &point) {
	const Vector3 way = point - ghost->get_position();
	if (Vector2(way.x, way.z).length() > 1) {
		ghost->set_rotation(Vector3(0, Math::atan2(-way.x, -way.z), 0));
		update();
	}
}

void Placement::update() {
	free = town->is_free(kind, ghost->get_position(), get_turn());
	floor->set_albedo(free ? Color(1, 0.95, 0.7, 0.35) : Color(1, 0.2, 0.1, 0.45));
}
