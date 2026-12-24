#pragma once

#include <godot_cpp/classes/ref_counted.hpp>

namespace godot {

/// Lets tests/check_people.gd try the rules of people without a town. Only in debug builds.
class PersonCheck : public RefCounted {
	GDCLASS(PersonCheck, RefCounted)

public:
	/// Someone does the steps [activity, skill, days] or ["class", name] one after another.
	/// Takes and returns the values that a saved person has.
	static Dictionary live(const Dictionary &person, const Array &steps, int seed);

protected:
	static void _bind_methods();
};

} // namespace godot
