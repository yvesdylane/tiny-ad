#pragma once

#include <godot_cpp/variant/variant.hpp>

namespace godot {

/// A tool, weapon or bag of some level. An entry of "items" in data/items.json, which is only
/// read here. Items of one kind and level are all the same, so the town just counts them.
struct Item {
	static constexpr int LEVELS = 6;

	String kind;
	int level = 0;

	bool is_empty() const { return level == 0; }
	bool operator==(const Item &other) const { return level == other.level && kind == other.kind; }
	bool operator!=(const Item &other) const { return !(*this == other); }

	/// Not every kind begins at level 1.
	bool exists() const;
	Dictionary get_kind_rules() const;
	String get_name() const;
	Dictionary get_cost() const;
	/// The stats it takes to use this, by name.
	Dictionary get_needs() const;
	/// Held in the hands, or else worn on the back.
	bool is_held() const { return String(get_kind_rules()["slot"]) == "hands"; }

	/// How well it does something, 1 for level 2. uses says which kinds suit, and how well.
	double get_use(const Dictionary &uses) const;
	/// How much more its owner carries.
	double get_extra_load() const;

	Array save() const { return is_empty() ? Array() : Array::make(kind, level); }
	static Item load(const Array &saved);
};

} // namespace godot
