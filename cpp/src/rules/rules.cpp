#include "rules/rules.h"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>

#include <memory>

using namespace godot;

namespace {

const char *FILES[] = { "starts", "maps", "economy", "items", "buildings", "technology", "skills", "classes", "units", "creatures", "battle", "computer" };

std::unique_ptr<Dictionary> shared_data;

/// JSON has only one kind of number. This makes the whole ones integers again.
Variant with_integers(const Variant &value) {
	if (value.get_type() == Variant::DICTIONARY) {
		Dictionary dictionary = value;
		const Array keys = dictionary.keys();
		for (int i = 0; i < keys.size(); i++) {
			dictionary[keys[i]] = with_integers(dictionary[keys[i]]);
		}
	} else if (value.get_type() == Variant::ARRAY) {
		Array array = value;
		for (int i = 0; i < array.size(); i++) {
			array[i] = with_integers(array[i]);
		}
	} else if (value.get_type() == Variant::FLOAT && (double)value == Math::floor((double)value)) {
		return (int64_t)(double)value;
	}
	return value;
}

} // namespace

const Dictionary &Rules::data() {
	if (!shared_data) {
		shared_data = std::make_unique<Dictionary>();
		for (const char *name : FILES) {
			const String path = String("res://data/") + name + ".json";
			const Variant part = JSON::parse_string(FileAccess::get_file_as_string(path));
			ERR_CONTINUE_MSG(part.get_type() != Variant::DICTIONARY, vformat("%s is missing or has a mistake in it.", path));
			shared_data->merge(with_integers(part));
		}
	}
	return *shared_data;
}

void Rules::free_library() {
	shared_data.reset();
}
