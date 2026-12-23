#pragma once

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/node3d.hpp>

namespace godot {

/// Fills the scene with random citizens, to see how varied a town looks and how
/// many a device can draw. Shows the frame rate and buttons to change the number.
class CitizenCrowd : public Node3D {
	GDCLASS(CitizenCrowd, Node3D)

public:
	void set_count(int value);
	int get_count() const { return count; }
	void set_random_seed(int value) { random_seed = value; }
	int get_random_seed() const { return random_seed; }
	void set_team_color(const Color &value) { team_color = value; }
	Color get_team_color() const { return team_color; }

protected:
	static void _bind_methods();
	void _notification(int what);

private:
	void fill();
	void add_controls();
	void change_count(int change) { set_count(count + change); }

	int count = 80;
	int random_seed = 7;
	Color team_color = Color(0.1, 0.25, 0.75);

	Node3D *people = nullptr;
	Label *stats = nullptr;
	double measured_time = 0;
	int measured_frames = 0;
};

} // namespace godot
