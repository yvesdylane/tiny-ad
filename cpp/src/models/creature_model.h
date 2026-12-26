#pragma once

#include <godot_cpp/classes/animation_player.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/templates/hash_map.hpp>

#include <vector>

namespace godot {

/// An animal or monster, made by tools/build_animals.py. All of one kind share their model,
/// and those with the same coat their material.
class CreatureModel : public Node3D {
	GDCLASS(CreatureModel, Node3D)

public:
	/// hare, deer, wolf...: a file name below assets/animals.
	void set_kind(const String &value);
	String get_kind() const { return kind; }
	/// Which of its pictures it wears, from 1.
	void set_coat(int value);
	int get_coat() const { return coat; }
	static int count_coats(const String &kind);
	/// Only deer can have them.
	void set_antlers(bool value);
	bool has_antlers() const { return antlers; }
	/// idle, graze, warn, walk, run, attack or death. speed is how many times faster than it was made.
	void set_animation(const String &value, double speed = 1);
	String get_animation() const { return animation; }
	/// Plays an animation from its beginning, and makes it last this long.
	void begin_animation(const String &value, double seconds);
	/// How fast an animation has to be so that the feet don't slide, when one round of it goes this far.
	double get_pace_for(const String &value, double speed, double round) const;
	/// Lies there as if it had died a while ago.
	void skip_animation();

	/// How high above the ground it flies.
	void set_lift(float value);

	/// How far along a line it is hit, or below 0.
	float find_hit(const Vector3 &from, const Vector3 &way) const;

	/// How high its back or head is.
	float get_height() const { return body ? body->get_mesh()->get_aabb().size.y : 2; }

	/// Where its head is now, in the world.
	Vector3 get_head() const;

	/// The place where a kind lives, or what a skill leaves on someone: assets/animals/NAME.glb with the picture NAME.png.
	static MeshInstance3D *make_thing(const String &name);

	static void free_library();

protected:
	static void _bind_methods();
	void _notification(int what);

private:
	static HashMap<String, Ref<PackedScene>> scenes;
	static HashMap<String, Ref<Mesh>> things;
	static HashMap<String, Ref<StandardMaterial3D>> materials; // by kind and coat
	static Ref<StandardMaterial3D> get_material(const String &kind, int coat);

	void rebuild();
	void show_coat();

	String kind = "deer";
	String animation = "idle";
	double pace = 1;
	float lift = 0;
	int coat = 1;
	bool antlers = false;
	Node3D *model = nullptr;
	AnimationPlayer *player = nullptr;
	MeshInstance3D *body = nullptr, *horns = nullptr;
	std::vector<MeshInstance3D *> hair; // with a picture of its own
};

} // namespace godot
