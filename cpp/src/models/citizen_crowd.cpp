#include "models/citizen_crowd.h"

#include "models/citizen.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/random_number_generator.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void CitizenCrowd::set_count(int value) {
	count = MAX(value, 0);
	if (people) {
		fill();
	}
}

void CitizenCrowd::fill() {
	static const char *ANIMATIONS[] = { "idle", "walk", "chop", "idle", "farm" };

	if (people) {
		memdelete(people); // at once, so that two crowds never exist together
	}
	people = memnew(Node3D);
	add_child(people);
	Ref<RandomNumberGenerator> random;
	random.instantiate();
	random->set_seed(random_seed);
	const int columns = MAX(1, (int)Math::ceil(Math::sqrt(count * 1.6)));
	for (int i = 0; i < count; i++) {
		Citizen *citizen = memnew(Citizen);
		citizen->randomize_look(random);
		citizen->set_team_color(team_color);
		citizen->set_animation(ANIMATIONS[random->randi() % 5]);
		citizen->set_position(Vector3((i % columns - columns / 2.0) * 2.4, 0, (i / columns - count / columns / 2.0) * 2.8));
		citizen->set_rotation(Vector3(0, random->randf_range(-0.7, 0.7), 0));
		people->add_child(citizen);
	}
	measured_time = 0;
	measured_frames = 0;
}

void CitizenCrowd::add_controls() {
	CanvasLayer *layer = memnew(CanvasLayer);
	add_child(layer);
	VBoxContainer *box = memnew(VBoxContainer);
	box->set_position(Vector2(56, 24)); // clear of rounded corners and camera holes
	layer->add_child(box);
	stats = memnew(Label);
	stats->add_theme_font_size_override("font_size", 28);
	stats->add_theme_color_override("font_outline_color", Color(0, 0, 0));
	stats->add_theme_constant_override("outline_size", 8);
	box->add_child(stats);
	for (const int change : { 50, -50 }) {
		Button *button = memnew(Button);
		button->set_text(change > 0 ? "+50" : "-50");
		button->set_custom_minimum_size(Vector2(120, 64));
		button->add_theme_font_size_override("font_size", 28);
		button->connect("pressed", callable_mp(this, &CitizenCrowd::change_count).bind(change));
		button->set_h_size_flags(Control::SIZE_SHRINK_BEGIN);
		box->add_child(button);
	}
}

void CitizenCrowd::_notification(int what) {
	if (Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	if (what == NOTIFICATION_READY) {
		fill();
		add_controls();
		set_process(true);
	} else if (what == NOTIFICATION_PROCESS) {
		measured_time += get_process_delta_time();
		measured_frames++;
		if (measured_time >= 2.0) {
			const String text = vformat("%d citizens, %.1f fps", count, measured_frames / measured_time);
			stats->set_text(text);
			UtilityFunctions::print(text);
			measured_time = 0;
			measured_frames = 0;
		}
	}
}

void CitizenCrowd::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_count", "value"), &CitizenCrowd::set_count);
	ClassDB::bind_method(D_METHOD("get_count"), &CitizenCrowd::get_count);
	ClassDB::bind_method(D_METHOD("set_random_seed", "value"), &CitizenCrowd::set_random_seed);
	ClassDB::bind_method(D_METHOD("get_random_seed"), &CitizenCrowd::get_random_seed);
	ClassDB::bind_method(D_METHOD("set_team_color", "value"), &CitizenCrowd::set_team_color);
	ClassDB::bind_method(D_METHOD("get_team_color"), &CitizenCrowd::get_team_color);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "count"), "set_count", "get_count");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "random_seed"), "set_random_seed", "get_random_seed");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "team_color"), "set_team_color", "get_team_color");
}
