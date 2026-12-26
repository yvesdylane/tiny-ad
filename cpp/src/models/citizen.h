#pragma once

#include <godot_cpp/classes/animation_player.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/templates/hash_map.hpp>

namespace godot {

/// An unarmed townsperson. Choose the sex, build, hair and colours in the
/// inspector, or call randomize_look(). Equipment is attached with equip().
class Citizen : public Node3D {
	GDCLASS(Citizen, Node3D)

public:
	void set_sex(const String &value);
	String get_sex() const { return sex; }
	void set_build(const String &value);
	String get_build() const { return build; }
	/// Men: short, swept, messy, tied, receding, shoulder.
	/// Women: long, ponytail, bun, bob, braid, crown. Anything else means no hair.
	void set_hairstyle(const String &value);
	String get_hairstyle() const { return hairstyle; }
	void set_hair_color(const String &value);
	String get_hair_color() const { return hair_color; }
	void set_skin_color(const String &value);
	String get_skin_color() const { return skin_color; }
	void set_clothes_color(const Color &value);
	Color get_clothes_color() const { return clothes_color; }
	void set_team_color(const Color &value);
	Color get_team_color() const { return team_color; }
	/// idle, walk, run, death or a kind of work: chop, mine, farm, pick_berries, cut_meat, build,
	/// forge, pray, stab, strike, swing_axe, bash, shoot, quarrel.
	void set_animation(const String &value);
	String get_animation() const { return animation; }
	/// Begins the animation again from this second on, so that a blow comes when it should.
	void set_animation_time(double seconds);
	/// What changes the way someone stands and walks: an item in the hands (axe, pickaxe,
	/// farm_tool, lance, sword, shield, bow) or a load (wood, food, stone). Empty for nothing.
	void set_manner(const String &value);
	String get_manner() const { return manner; }
	/// Beyond this distance from the camera, a citizen shows simplified meshes.
	void set_far_distance(float value);
	float get_far_distance() const { return far_distance; }

	/// Gives this citizen a look picked by random, so the same seed gives the same person.
	void randomize_look(const Ref<RandomNumberGenerator> &random);

	/// Attaches an item to a slot (right_hand, left_hand, back, belt, head),
	/// replacing what was there. The item's origin goes in the slot, and it
	/// faces the way the citizen does. null empties the slot.
	void equip(const String &slot, Node3D *item);

	/// Armour of this level over the clothes: 2 leather, 3 and 4 rings, 5 and 6 plates. 0 for none.
	void set_armour(int level);
	int get_armour() const { return armour; }

	/// How high the head is above the ground, in the pose of this moment.
	float get_head_height() const;

	/// Releases the shared models. Called once, when the extension is unloaded.
	static void free_library();

protected:
	static void _bind_methods();
	void _notification(int what);

private:
	enum Part { BODY, BODY_FAR, HAIR, HAIR_FAR, PART_COUNT };

	/// Per sex: the meshes by name, and a scene with only the skeleton, the
	/// animations and one body, so that a citizen never loads all the others.
	struct Library {
		HashMap<String, Ref<Mesh>> meshes;
		Ref<PackedScene> scene;
		HashMap<String, Ref<Mesh>> armours; // by build, made when the first one is worn
		Ref<Shader> shader;
		Ref<Texture2D> texture;
	};

	static HashMap<String, Library> libraries;
	static Library *get_library(const String &sex);
	Ref<Mesh> make_armour() const;
	void show_armour();

	void rebuild();
	void show_meshes();
	void show_colors();
	void show_animation(double blend);
	void attach(const String &slot);
	void detach_all();

	String sex = "man";
	String build = "average";
	String hairstyle = "short";
	String hair_color = "brown";
	String skin_color = "light";
	String animation = "idle";
	String manner;
	int armour = 0;
	Color clothes_color = Color(0.72, 0.60, 0.42);
	Color team_color = Color(0.1, 0.25, 0.75);
	float far_distance = 30.0;

	Node3D *model = nullptr;
	AnimationPlayer *player = nullptr;
	Skeleton3D *skeleton = nullptr;
	MeshInstance3D *parts[PART_COUNT] = {};
	MeshInstance3D *armour_part = nullptr;
	Ref<ShaderMaterial> material; // of all parts, with this citizen's colours
	HashMap<String, ObjectID> equipment; // by slot; items may be freed by someone else
};

} // namespace godot
