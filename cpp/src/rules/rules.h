#pragma once

#include <godot_cpp/variant/variant.hpp>

namespace godot {

/// What the stores keep, in the order in which it is shown.
constexpr const char *RESOURCES[] = { "food", "wood", "stone", "iron", "leather" };

/// Every number and text of the game, read from the files in data/. Each file holds some
/// of the parts, such as "tasks" or "buildings", and a part is asked for by its name.
class Rules {
public:
	static const Dictionary &data();
	/// One part that is a dictionary, such as "tasks".
	static Dictionary get(const char *part) { return data()[part]; }
	static Dictionary get_task(const String &task) { return get("tasks")[task]; }
	static Dictionary get_building(const String &kind) { return get("buildings")[kind]; }
	static void free_library();
};

} // namespace godot
